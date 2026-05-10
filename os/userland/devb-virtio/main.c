/*
 * QRV Operating System
 *
 * devb-virtio — Virtio block device driver
 *
 * Userspace resource manager for QEMU's virtio-blk-device (legacy interface).
 * Registers as /dev/vblk0 and handles read/write via the virtqueue.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/qrv_core.h>
#include <sys/iomsg.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <hw/hwinfo_lookup.h>
#include <sys/procmgr.h>

#include "virtio_blk.h"

/* Global device state */
static struct virtio_blk_dev vblk;

static dispatch_t *dpp;

/*
 * IST (Interrupt Service Thread)
 *
 * Waits for virtio interrupts, processes completions,
 * and sends a pulse to wake the dispatch thread.
 */
static void *ist_thread(void *arg)
{
    (void)arg;
    int iid;

    /* Elevate above the default user priority so we preempt worker
     * threads when the device completes — per QNX driver convention. */
    {
        struct sched_param sp = { 0 };
        sp.sched_priority = 21;
        (void) SchedSet(0, 0, SCHED_RR, &sp);
    }

    ThreadCtl(QRV_TCTL_IO, 0);
    iid = InterruptAttachThread(vblk.vector, 0);
    if (iid == -1) {
        printf("devb-virtio: InterruptAttachThread failed\n");
        return NULL;
    }

    for (;;) {
        InterruptWait(0, NULL);
        virtio_blk_complete(&vblk);
        InterruptUnmask(vblk.vector, iid);
    }
    return NULL;
}

/*
 * Resource manager handlers
 */

static int blk_open(resmgr_context_t *ctp, io_open_t *msg,
                    iofunc_attr_t *attr, void *extra)
{
    return iofunc_open_default(ctp, msg, attr, extra);
}

static int blk_read(resmgr_context_t *ctp, io_read_t *msg,
                    iofunc_ocb_t *ocb)
{
    size_t nbytes = (size_t)msg->i.nbytes;
    uint8_t buf[VIRTIO_BLK_SECTOR_SIZE];

    /* Bounds check */
    if (nbytes == 0)
        return _RESMGR_NPARTS(0);

    if (nbytes > sizeof(buf))
        nbytes = sizeof(buf);

    /* Compute sector from file offset */
    uint64_t sector = (uint64_t)ocb->offset / VIRTIO_BLK_SECTOR_SIZE;

    int err = virtio_blk_rw(&vblk, sector, buf, nbytes, 0);
    if (err) {
        return err;
    }

    /* Handle sub-sector offset */
    unsigned off_in_sector = (unsigned)(ocb->offset % VIRTIO_BLK_SECTOR_SIZE);
    size_t avail = VIRTIO_BLK_SECTOR_SIZE - off_in_sector;
    if (nbytes > avail)
        nbytes = avail;

    MsgReply(ctp->rcvid, (int)nbytes, buf + off_in_sector, (int)nbytes);
    ocb->offset += (off_t)nbytes;
    return _RESMGR_NOREPLY;
}

static int blk_write(resmgr_context_t *ctp, io_write_t *msg,
                     iofunc_ocb_t *ocb)
{
    size_t nbytes = (size_t)msg->i.nbytes;
    uint8_t buf[VIRTIO_BLK_SECTOR_SIZE];

    if (nbytes == 0)
        return _RESMGR_NPARTS(0);

    if (nbytes > sizeof(buf))
        nbytes = sizeof(buf);

    /* Read data from client message */
    int n = resmgr_msgread(ctp, buf, (int)nbytes, sizeof(io_write_t));
    if (n < 0)
        return errno;
    nbytes = (size_t)n;

    uint64_t sector = (uint64_t)ocb->offset / VIRTIO_BLK_SECTOR_SIZE;

    int err = virtio_blk_rw(&vblk, sector, buf, nbytes, 1);
    if (err)
        return err;

    _IO_SET_WRITE_NBYTES(ctp, (int)nbytes);
    ocb->offset += (off_t)nbytes;
    return EOK;
}

static int blk_lseek(resmgr_context_t *ctp, io_lseek_t *msg,
                     iofunc_ocb_t *ocb)
{
    return iofunc_lseek_default(ctp, msg, ocb);
}

/*
 * main
 */
int main(int argc, char *argv[])
{
    uint64_t phys_addr = 0;
    int irq = -1;
    int opt;

    /* Probe all virtio-mmio devices from hwinfo to find a block device.
     * QEMU virt has 8 virtio-mmio slots but only some have real devices.
     * We mmap each, check the device ID register, and use the first
     * one that reports VIRTIO_DEVID_BLK (2). */
    {
        hwi_tag *vdev = NULL;
        while ((vdev = hwinfo_find_device("virtio", vdev)) != NULL) {
            hwi_tag *loc = hwinfo_find_tag_after(vdev, HWI_TAG_NAME_location);
            if (!loc) continue;

            /* Probe: map the device registers temporarily */
            volatile uint32_t *probe = mmap(0, 0x1000,
                PROT_READ | PROT_NOCACHE, MAP_PHYS | MAP_SHARED,
                NOFD, (off_t)loc->location.base);
            if (probe == MAP_FAILED) continue;

            uint32_t devid = probe[VIRTIO_MMIO_DEVICE_ID / 4];
            munmap((void *)probe, 0x1000);

            if (devid == VIRTIO_DEVID_BLK) {
                hwi_tag *iv = hwinfo_find_tag_after(vdev, HWI_TAG_NAME_irq);
                phys_addr = loc->location.base;
                if (iv) irq = (int)iv->irq.vector;
                break;
            }
        }
    }

    /* Command-line overrides */
    while ((opt = getopt(argc, argv, "p:i:")) != -1) {
        switch (opt) {
        case 'p':
            phys_addr = strtoul(optarg, NULL, 0);
            break;
        case 'i':
            irq = (int)strtol(optarg, NULL, 0);
            break;
        default:
            printf("Usage: devb-virtio [-p mmio_addr] [-i irq]\n");
            return 1;
        }
    }

    if (phys_addr == 0 || irq < 0) {
        printf("devb-virtio: no virtio device in hwinfo and no -p/-i given\n");
        return 1;
    }

    vblk.irq = irq;
    vblk.vector = PLIC_VECTOR_BASE + irq;

    /* Map MMIO registers */
    vblk.regs = mmap(0, 0x1000,
                     PROT_READ | PROT_WRITE | PROT_NOCACHE,
                     MAP_PHYS | MAP_SHARED,
                     NOFD, (off_t)phys_addr);
    if (vblk.regs == MAP_FAILED) {
        printf("devb-virtio: mmap MMIO failed\n");
        return 1;
    }

    /* Allocate DMA region dynamically — let the allocator pick a PA
     * that doesn't collide with kernel page tables or other users. */
    vblk.dma_va = mmap(0, DMA_SIZE,
                       PROT_READ | PROT_WRITE | PROT_NOCACHE,
                       MAP_ANON | MAP_SHARED,
                       NOFD, 0);
    if (vblk.dma_va == MAP_FAILED) {
        printf("devb-virtio: mmap DMA region failed\n");
        return 1;
    }
    {
        off_t pa;
        if (mem_offset(vblk.dma_va, NOFD, DMA_SIZE, &pa, NULL) == -1) {
            printf("devb-virtio: mem_offset failed\n");
            return 1;
        }
        vblk.dma_pa = (uint64_t)pa;
    }

    /* Initialize virtio device */
    if (virtio_blk_init(&vblk) != 0) {
        printf("devb-virtio: init failed\n");
        return 1;
    }

    /* Set up dispatch + resource manager */
    dpp = dispatch_create();
    if (!dpp) {
        printf("devb-virtio: dispatch_create failed\n");
        return 1;
    }

    static iofunc_attr_t blk_attr;
    iofunc_attr_init(&blk_attr, S_IFCHR | 0666, NULL, NULL);

    static const resmgr_connect_funcs_t connect_funcs = {
        _RESMGR_CONNECT_NFUNCS,
        blk_open
    };
    static const resmgr_io_funcs_t io_funcs = {
        _RESMGR_IO_NFUNCS,
        blk_read,
        blk_write,
        NULL,       /* close_dup */
        iofunc_stat_default, /* stat */
        NULL,       /* notify */
        NULL,       /* devctl */
        NULL,       /* unblock */
        NULL,       /* pathconf */
        blk_lseek
    };

    int id = resmgr_attach(dpp, NULL, "/dev/vblk0", _FTYPE_ANY, 0,
                           &connect_funcs, &io_funcs, &blk_attr);
    if (id == -1) {
        printf("devb-virtio: resmgr_attach failed\n");
        return 1;
    }

    /* Start IST */
    pthread_t tid;
    pthread_create(&tid, NULL, ist_thread, NULL);

    printf("devb-virtio: /dev/vblk0 ready (MMIO=%lx IRQ=%d DMA=%lx)\n",
           phys_addr, irq, vblk.dma_pa);

    /* Detach from parent — we're initialized and ready to serve */
    procmgr_detach(EXIT_SUCCESS);

    /* Dispatch loop */
    dispatch_context_t *dctp = dispatch_context_alloc(dpp);
    for (;;) {
        dctp = dispatch_block(dctp);
        if (dctp)
            dispatch_handler(dctp);
    }

    return 0;
}
