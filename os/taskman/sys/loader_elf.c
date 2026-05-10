/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <share.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/elf.h>
#include <elf/elf_dyn.h>
#include <elf/elf_notes.h>
#include <elf/elf_nto.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <libgen.h>
#include "externs.h"
#include "cpudeps.h"
#include <log.h>


struct seg {
    uintptr_t addr;
    size_t size;
    size_t filesz;
    intptr_t reloc;
    int prot;
    int read_in;
};


static void debug_info(const void *vaddr, const Elf64_Phdr *phdr, int fd, const char *name)
{
    mem_debug_info_t msg;
    iov_t iov[2];

    msg.i.type = _MEM_DEBUG_INFO;
    msg.i.zero = 0;
    msg.i.reserved = 0;
    msg.i.offset = (off64_t)phdr->p_offset;
    msg.i.ino = 0;
    msg.i.vaddr = (uintptr_t) vaddr;
    msg.i.size = phdr->p_memsz;
    msg.i.flags = 0;
    msg.i.dev = 0;
    msg.i.old_vaddr = phdr->p_vaddr;
    SETIOV(iov + 0, &msg.i, offsetof(mem_debug_info_t, i.path));
    SETIOV(iov + 1, name, strlen(name) + 1);

    MsgSendv(MEMMGR_COID, iov, 2, 0, 0);
}

int
elf_load(int fd, const char *path, struct loader_startup *lsp, struct stat *statlocal,
         struct inheritance *parms)
{
    Elf64_Ehdr ehdr;
    Elf64_Phdr *phdr, *phdrs;
    uintptr_t base_addr;
    intptr_t base_reloc;
    char *addr;
    auxv_t *auxv;
    int i;
    size_t size;
    int prot;
    int flags;
    char *interp;
    struct seg *seg;
    int text_seg, data_seg;
    char buffer[1024];
    struct {
        Elf32_Nhdr nhdr;
        char strings[1];
    } *note = (void *) buffer;
    struct {
        struct _proc_spawn_debug i;
        char filler[_POSIX_PATH_MAX];
    } debug_msg;


    if (strlen(path) > ((sizeof(debug_msg) - offsetof(struct _proc_spawn_debug, name)) - 1)) {
        return ENAMETOOLONG;
    }
    {
        ssize_t nread = proc_read(fd, &ehdr, sizeof ehdr, 0);
        if (nread <= 0 || (size_t)nread != sizeof ehdr) {
            return -1;  /* not ELF — let caller try #! interpreter */
        }
    }
    if (memcmp(ehdr.e_ident, ELFMAG, SELFMAG)
        || ehdr.e_ident[EI_DATA] != ELFDATANATIVE || ehdr.e_phentsize != sizeof *phdr) {
        return -1;
    }
    switch (ehdr.e_machine) {
    case CPU_ELF_NUMBERS:
        break;
    default:
        return ENOEXEC;
    }
    switch (ehdr.e_type) {
    case ET_DYN:
    case ET_EXEC:
        break;
    default:
        return ENOEXEC;
    }

    if (!(phdrs = alloca(sizeof *phdrs * ehdr.e_phnum))
        || !(seg = alloca(sizeof *seg * ehdr.e_phnum))) {
        return ENOEXEC;
    }
    memset(seg, 0x00, sizeof *seg * ehdr.e_phnum);
    memset(&debug_msg, 0x00, sizeof debug_msg);

    auxv = 0;
    interp = 0;

    if (lsp) {
        auxv = lsp->aux;
        while (auxv->a_type != AT_NULL) {
            auxv++;
        }
        lsp->stackalloc = 0;
        if (SYSPAGE_ENTRY(cpuinfo)->flags & CPU_FLAG_MMU) {
            lsp->stacksize = DEF_VIRTUAL_FIRST_THREAD_STACKSIZE;
        } else {
            lsp->stacksize = DEF_PHYSICAL_FIRST_THREAD_STACKSIZE;
        }
        lsp->stackaddr = 0x80000000;
    }

    size = ehdr.e_phnum * sizeof(*phdrs);
    LOGF_T("elf_load: %s: %d phdrs, phentsz=%u (expect %u), phoff=%lu\n",
            path, ehdr.e_phnum, ehdr.e_phentsize,
            (unsigned)sizeof(*phdrs), (unsigned long)ehdr.e_phoff);
    if ((size_t)proc_read(fd, phdrs, (ssize_t)size, (off64_t)ehdr.e_phoff) != size) {
        LOGF_T("elf_load: failed to read program headers\n");
        return ENOEXEC;
    }

    base_reloc = 0;
    base_addr = ~(uintptr_t)0;
    text_seg = data_seg = -1;
    for (i = 0; i < ehdr.e_phnum; i++) {
        phdr = phdrs + i;
#ifdef CONFIG_ULTRA_VERBOSE
        LOGF_T("elf_load: phdr[%d] type=%u\n", i, phdr->p_type);
#endif
        switch (phdr->p_type) {
        case PT_LOAD:
            if (phdr->p_filesz > phdr->p_memsz) {
                return ENOEXEC;
            }

            if (phdr->p_flags & PF_W) {
                if (data_seg == -1)
                    data_seg = i;
                flags = MAP_ELF | MAP_FIXED | MAP_PRIVATE | MAP_NOSYNCFILE;
                prot = PROT_WRITE;
            } else {
                flags = MAP_ELF | MAP_FIXED | MAP_SHARED | MAP_NOSYNCFILE;
                prot = 0;
            }
            if (phdr->p_flags & PF_X) {
                if (text_seg == -1)
                    text_seg = i;
                prot |= PROT_EXEC;
            }
            if (phdr->p_flags & PF_R)
                prot |= PROT_READ;
            seg[i].addr = phdr->p_vaddr;
            seg[i].size = phdr->p_memsz;
            seg[i].filesz = phdr->p_filesz;
            seg[i].prot = prot;

            if (lsp != NULL) {
                /*
                 * QRV-OS has no demand paging, so we can't use file-backed
                 * mmap (which creates lazy PTEs). Instead, allocate anonymous
                 * pages and read the file data into them directly.
                 */
                addr =
                    mmap((void *)(uintptr_t) phdr->p_vaddr, phdr->p_memsz, prot | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANON | MAP_ELF | MAP_FIXED, NOFD, 0);
                if (addr == MAP_FAILED) {
                    return errno;
                }
#ifdef CONFIG_ULTRA_VERBOSE
                LOGF_T("elf_load: anon mmap(%p, %lx) = %p\n",
                       (void *)(uintptr_t)phdr->p_vaddr,
                       (unsigned long)phdr->p_memsz, addr);
#endif
                if (phdr->p_filesz > 0) {
                    ssize_t got = proc_read(fd, addr, (ssize_t)phdr->p_filesz,
                                            (off64_t)phdr->p_offset);
#ifdef CONFIG_ULTRA_VERBOSE
                    LOGF_T("elf_load: proc_read(fd=%d off=%lx sz=%lx dst=%p) = %ld\n",
                           fd,
                           (unsigned long)phdr->p_offset,
                           (unsigned long)phdr->p_filesz, addr, (long)got);
#endif
                    if ((size_t)got != phdr->p_filesz) {
                        kprintf("elf_load: FAILED fd=%d off=%lx sz=%lx got=%ld errno=%d\n",
                                fd, (unsigned long)phdr->p_offset,
                                (unsigned long)phdr->p_filesz, (long)got, errno);
                        return ENOEXEC;
                    }
                }
                seg[i].read_in = 1;
                seg[i].reloc = (intptr_t)((uintptr_t) addr - phdr->p_vaddr);
                if (base_addr == ~(uintptr_t)0) {
                    base_addr = seg[i].addr;
                    base_reloc = seg[i].reloc;
                }
            } else {
                void *vaddr;
                size_t lsize;

                (void) memmgr.mmap(NULL, (phdr->p_vaddr), (phdr->p_memsz), prot,
                                   MAP_PHYS + MAP_SHARED + MAP_SYSRAM, NULL, 0, 0, 0, NOFD,
                                   &vaddr, &lsize);
            }
            break;

        case PT_NOTE:
            if (0 == phdr->p_filesz)
                break;
            if (phdr->p_filesz >= sizeof *note) {
                size = min(phdr->p_filesz, sizeof buffer);
                if ((size_t)proc_read(fd, note, (ssize_t)size,
                                     (off64_t)phdr->p_offset) == size) {
                    while (size > 0) {
                        size_t len;
                        Elf32_Word *p;

                        if (note->nhdr.n_namesz == sizeof QNX_NOTE_NAME
                            && !strcmp(note->strings, QNX_NOTE_NAME)) {
                            p = (Elf32_Word *) & note->strings[(note->nhdr.n_namesz + 3) & ~3U];
                            switch (note->nhdr.n_type) {
                            case QNT_STACK:
                                if (lsp) {
                                    lsp->stackalloc = lsp->stacksize = *p;
                                    if ((note->nhdr.n_descsz > sizeof(Elf32_Word)) && *(++p)) {
                                        lsp->flags |= PROC_LF_LAZYSTACK;
                                        lsp->stackalloc = (*p + (__PAGESIZE - 1)) & ~(__PAGESIZE - 1);
                                    }
                                }
                                break;

                            case QNT_DEBUG_FULLPATH:
                                break;

                            case QNT_DEBUG_RELOC:
                                if (fpathconf(fd, _PC_IMAGE_VADDR) != -1) {
                                    if (text_seg != -1) {
                                        seg[text_seg].reloc = p[text_seg];
                                    }
                                    if (data_seg != -1) {
                                        seg[data_seg].reloc = p[data_seg];
                                    }
                                }
                                break;

                            default:
                                break;
                            }
                        }
                        len =
                            sizeof note->nhdr + ((note->nhdr.n_namesz + 3) & ~3U) +
                            ((note->nhdr.n_descsz + 3) & ~3U);
                        note = (void *) ((char *) note + len);
                        if (len > size) {
                            break;
                        }
                        size -= len;
                    }
                } else {
                    return ENOEXEC;
                }
            } else {
                return ENOEXEC;
            }
            break;

        case PT_PHDR:
            if (auxv) {
                auxv->a_type = AT_PHDR;
                auxv->a_un.a_ptr = (void *)(uintptr_t) phdr->p_vaddr;
                auxv++;
                auxv->a_type = AT_PHENT;
                auxv->a_un.a_val = ehdr.e_phentsize;
                auxv++;
                auxv->a_type = AT_PHNUM;
                auxv->a_un.a_val = (long)(phdr->p_memsz / ehdr.e_phentsize);
                auxv++;
            }
            break;

        case PT_INTERP:
            if (auxv) {
                interp = (char *)(uintptr_t) phdr->p_vaddr;
                auxv->a_type = AT_ENTRY;
                auxv->a_un.a_fcn = (void (*)(void))(uintptr_t) ehdr.e_entry;
                auxv++;
            }
            break;

        default:
            break;
        }
    }

    if (text_seg == -1 || data_seg == -1) {
        return ENOEXEC;
    }

    if (lsp) {
        for (i = 0; i < ehdr.e_phnum; i++) {
            if ((seg[i].size != 0) && seg[i].read_in) {
                if ((seg[i].prot & PROT_WRITE) == 0) {
                    mprotect((void *) seg[i].addr, seg[i].size, seg[i].prot);
                }
                if (seg[i].prot & PROT_EXEC) {
                    (void) msync((void *) seg[i].addr, seg[i].filesz, MS_INVALIDATE_ICACHE);
                }
            }
        }

        lsp->start_ip = ehdr.e_entry + (uintptr_t)base_reloc;
        LOGF_T("elf_load: main exe start_ip=%p (e_entry=%p base_reloc=%p)\n",
                (void *)lsp->start_ip, (void *)(uintptr_t)ehdr.e_entry,
                (void *)base_reloc);
    }

    if (lsp && interp) {
        struct stat interpstat;
        int fd2;

        CRASHCHECK(auxv == NULL);

        if (seg[text_seg].reloc) {
            auxv_t *p;

            interp += seg[text_seg].reloc;
            for (p = lsp->aux; p < auxv; p++) {
                switch (p->a_type) {
                case AT_ENTRY:
                case AT_PHDR:
                    p->a_un.a_ptr = (char *) p->a_un.a_ptr + seg[text_seg].reloc;
                    break;
                default:
                    break;
                }
            }
        }
        if (seg[text_seg].reloc != seg[data_seg].reloc) {
            auxv->a_type = AT_DATA;
            auxv->a_un.a_ptr = (void *) seg[data_seg].addr;
            auxv++;
        }
        auxv->a_type = AT_PAGESZ;
        auxv->a_un.a_val = memmgr.pagesize;
        auxv++;

        LOGF_T("elf_load: interp=%s\n", interp);

        if ((fd2 = sopen(interp, O_RDONLY, SH_DENYWR)) == -1) {
            LOGF_T("elf_load: cannot open interpreter: %d\n", errno);
            return errno == EBUSY ? ETXTBSY : ELIBACC;
        }

        if (proc_read(fd2, &ehdr, sizeof ehdr, 0) != sizeof ehdr
            || memcmp(ehdr.e_ident, ELFMAG, SELFMAG) || ehdr.e_ident[EI_DATA] != ELFDATANATIVE
            || ehdr.e_phentsize != sizeof *phdr) {
            close(fd2);
            return ELIBBAD;
        }
        if (ehdr.e_type != ET_DYN) {
            kprintf("elf_load: interpreter %s is not ET_DYN (type=%d)\n",
                    interp, ehdr.e_type);
            close(fd2);
            return ELIBBAD;
        }
        if (ehdr.e_phnum * sizeof *phdrs > sizeof buffer) {
            close(fd2);
            return ELIBBAD;
        }
        phdrs = (Elf64_Phdr *) buffer;
        if ((size_t)proc_read(fd2, phdrs, (ssize_t)(sizeof *phdrs * ehdr.e_phnum),
                             (off64_t)ehdr.e_phoff) !=
            sizeof *phdrs * ehdr.e_phnum) {
            close(fd2);
            return ELIBBAD;
        }

        base_addr = ~(uintptr_t)0;
        for (i = 0, phdr = phdrs; i < ehdr.e_phnum; i++, phdr++) {
            if (phdr->p_type == PT_LOAD) {
                void *vaddr;
                uintptr_t start;

                start = phdr->p_vaddr;
                if (phdr->p_flags & PF_W) {
                    if (base_addr == ~(uintptr_t)0) {
                        close(fd2);
                        return ELIBBAD;
                    }
                    prot = PROT_READ | PROT_WRITE;
                    start += (uintptr_t)base_reloc;
                } else {
                    prot = PROT_READ | PROT_EXEC;
                    if (start == 0) {
                        start = ROUNDDOWN(CPU_LIBC_BASE, __PAGESIZE);
                        start |= phdr->p_offset & (__PAGESIZE - 1);
                    }
                }

                /*
                 * No demand paging: allocate anonymous pages and read
                 * the interpreter data in directly, same as the main exe.
                 */
                flags = MAP_ANON | MAP_PRIVATE | MAP_ELF;
                if (base_addr != ~(uintptr_t)0)
                    flags |= MAP_FIXED;
                vaddr = mmap((void *) start, phdr->p_memsz,
                             prot | PROT_WRITE, flags, NOFD, 0);
#ifdef CONFIG_ULTRA_VERBOSE
                LOGF_T("elf_load: interp mmap(start=%p, memsz=%lx) = %p\n",
                        (void *)start, (unsigned long)phdr->p_memsz, vaddr);
#endif
                if (vaddr == MAP_FAILED) {
                    int orig_errno = errno;
                    close(fd2);
                    return (orig_errno == ENOMEM) ? ENOMEM : ELIBBAD;
                }
                if (base_addr == ~(uintptr_t)0) {
                    base_addr = (uintptr_t) vaddr;
                    base_reloc = (intptr_t)((uintptr_t) vaddr - phdr->p_vaddr);
                    start = (uintptr_t) vaddr;
                }
                if (phdr->p_filesz > 0) {
                    if ((size_t)proc_read(fd2, (void *)start,
                                          (ssize_t)phdr->p_filesz,
                                          (off64_t)phdr->p_offset) != phdr->p_filesz) {
                        close(fd2);
                        return ENOEXEC;
                    }
                }
                /* Remove PROT_WRITE from text segments now that content
                 * is loaded — same as the main exe path (line 318). */
                if ((prot & PROT_WRITE) == 0) {
                    mprotect(vaddr, phdr->p_memsz, prot);
                    if (prot & PROT_EXEC)
                        msync(vaddr, phdr->p_filesz, MS_INVALIDATE_ICACHE);
                }
                {
                    char interp_copy[PATH_MAX];
                    strlcpy(interp_copy, interp, sizeof(interp_copy));
                    debug_info(vaddr, phdr, fd2, basename(interp_copy));
                }
            }
        }
        /*
         * Sanity check: the interpreter must be self-contained (no PLT
         * imports).  An rtld with JUMP_SLOT relocations would infinitely
         * recurse when lazy binding tries to resolve symbols through
         * itself.  Scan PT_DYNAMIC for DT_PLTRELSZ > 0.
         */
        for (i = 0, phdr = phdrs; i < ehdr.e_phnum; i++, phdr++) {
            if (phdr->p_type == PT_DYNAMIC) {
                Elf64_Dyn *dyn = (Elf64_Dyn *)(phdr->p_vaddr + (uintptr_t)base_reloc);
                for (; dyn->d_tag != DT_NULL; dyn++) {
                    if (dyn->d_tag == DT_PLTRELSZ && dyn->d_un.d_val > 0) {
                        kprintf("elf_load: interpreter %s has PLT relocations"
                                " (DT_PLTRELSZ=%lu) — not self-contained!\n",
                                interp, (unsigned long)dyn->d_un.d_val);
                        close(fd2);
                        return ELIBBAD;
                    }
                }
                break;
            }
        }

        auxv->a_type = AT_BASE;
        auxv->a_un.a_ptr = (void *) base_addr;
        auxv++;

        /* Stuff the aux vector with the DEVICE/INODE of the interpreter */
        interpstat.st_dev = 0;
        interpstat.st_ino = 0;
        (void) fstat(fd2, &interpstat);
        auxv->a_type = AT_INTP_DEVICE;
        auxv->a_un.a_val = interpstat.st_dev;
        auxv++;
        auxv->a_type = AT_INTP_INODE;
        auxv->a_un.a_val = (long)interpstat.st_ino;
        auxv++;

        close(fd2);

        lsp->start_ip = ehdr.e_entry + (uintptr_t)base_reloc;
        LOGF_T("elf_load: interp start_ip=%p (e_entry=%p base_reloc=%p base_addr=%p)\n",
                (void *)lsp->start_ip, (void *)(uintptr_t)ehdr.e_entry,
                (void *)base_reloc, (void *)base_addr);
    }

    if (auxv) {
        auxv->a_type = AT_NULL;
        auxv->a_un.a_val = 0;
    }

    debug_msg.i.type = _PROC_SPAWN;
    debug_msg.i.subtype = _PROC_SPAWN_DEBUG;
    debug_msg.i.text_addr = seg[text_seg].addr;
    debug_msg.i.text_size = seg[text_seg].size;
    debug_msg.i.text_reloc = 0;
    debug_msg.i.data_addr = seg[data_seg].addr;
    debug_msg.i.data_size = seg[data_seg].size;
    debug_msg.i.data_reloc = 0;
    if (!debug_msg.i.name[0]) {
        const char *base = strrchr(path, '/');
        base = base ? base + 1 : path;
        STRLCPY(debug_msg.i.name, base,
                sizeof(debug_msg) - offsetof(struct _proc_spawn_debug, name));
    }
    (void) MsgSend(MEMMGR_COID, &debug_msg.i,
                   offsetof(struct _proc_spawn_debug, name) + strlen(debug_msg.i.name) + 1, 0, 0);

    return EOK;
}
