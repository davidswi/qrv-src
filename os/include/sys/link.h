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



/*
 *  sys/link.h
 *

 */
#ifndef __LINK_H_INCLUDED
#define __LINK_H_INCLUDED

#ifndef __ELF_H_INCLUDED
#include <sys/elf.h>
#endif

#ifndef __ELF_DYN_H_INCLUDED
#include <sys/elf_dyn.h>
#endif

#include <inttypes.h>
#include <stddef.h>

typedef struct link_map Link_map;
struct link_map {
    _Uintptrt l_addr;           /* base address */
    char *l_name;               /* full soname of lib */
    Elf32_Dyn *l_ld;            /* _DYNAMIC in lib */
    Link_map *l_next;
    Link_map *l_prev;
    char *l_refname;            /* matching soname of lib */
    time_t l_loaded;            /* time lib was loaded */
    char *l_path;               /* full pathname of lib */
};

typedef enum {
    RT_CONSISTENT,              /* link_maps are consistent */
    RT_ADD,                     /* Adding to link_map */
    RT_DELETE                   /* Removeing a link_map */
} r_state_e;

typedef enum {
    RD_FL_NONE = 0,
    RD_FL_DBG = (1 << 1)        /* process may be being debugged */
} rd_flags_e;

typedef enum {
    RD_NONE = 0,
    RD_PREINIT,                 /* Before .init() */
    RD_POSTINIT,                /* After .init() */
    RD_DLACTIVITY               /* dlopen() or dlclose() occured */
} rd_event_e;

#define	R_DEBUG_VERSION	2

struct r_debug {
    int r_version;              /* R_DEBUG_VERSION */
    Link_map *r_map;            /* Global link_map */
    _Uintptrt r_brk;            /* void (*r_brk)(void) */
    r_state_e r_state;          /* RT_* */
    _Uintptrt r_ldbase;         /* ldqnx.so.1 base address */
    Link_map *r_ldsomap;        /* ldqnx.so.1 link map */
    rd_event_e r_rdevent;       /* RD_* */
    rd_flags_e r_flags;         /* RD_FL_* */
};

#define LDD_EH_DLL_REPLAY 0x0001

#define LDD_EH_DLL_LOAD   0x0002
#define LDD_EH_DLL_UNLOAD 0x0004

/* this is what is passed to the event handler */
typedef struct ldd_eh_data {
    Link_map *l_map;
    uintptr_t text_addr;
    size_t text_size;
    ptrdiff_t data_offset;
    size_t data_size;
} Ldd_Eh_Data_t;

/* this is the prototype for the event handler */
typedef int (*Ldd_Eh_t)(Ldd_Eh_Data_t * ehd, void *eh_d_handle, unsigned flags);

/* register an event handler */
void *__ldd_register_eh(Ldd_Eh_t eh, void *eh_d_handle, unsigned flags);
/* deregister an event handler */
int __ldd_deregister_eh(void *ehh);

#endif
