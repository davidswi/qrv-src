/*
 * QRV Operating System
 *
 * virtio_blk.h — Virtio block device definitions (legacy interface)
 *
 * Based on the virtio 1.1 specification (legacy/transitional device).
 * Only tested with QEMU virt machine.
 */

#ifndef _VIRTIO_BLK_H_
#define _VIRTIO_BLK_H_

#include <stdint.h>
#include <pthread.h>

/* MMIO register offsets (from qemu virtio_mmio.h) */
#define VIRTIO_MMIO_MAGIC_VALUE         0x000
#define VIRTIO_MMIO_VERSION             0x004
#define VIRTIO_MMIO_DEVICE_ID           0x008
#define VIRTIO_MMIO_VENDOR_ID           0x00c
#define VIRTIO_MMIO_DEVICE_FEATURES     0x010
#define VIRTIO_MMIO_DRIVER_FEATURES     0x020
#define VIRTIO_MMIO_GUEST_PAGE_SIZE     0x028
#define VIRTIO_MMIO_QUEUE_SEL           0x030
#define VIRTIO_MMIO_QUEUE_NUM_MAX       0x034
#define VIRTIO_MMIO_QUEUE_NUM           0x038
#define VIRTIO_MMIO_QUEUE_ALIGN         0x03c
#define VIRTIO_MMIO_QUEUE_PFN           0x040
#define VIRTIO_MMIO_QUEUE_READY         0x044
#define VIRTIO_MMIO_QUEUE_NOTIFY        0x050
#define VIRTIO_MMIO_INTERRUPT_STATUS    0x060
#define VIRTIO_MMIO_INTERRUPT_ACK       0x064
#define VIRTIO_MMIO_STATUS              0x070

/* Status register bits */
#define VIRTIO_STATUS_ACKNOWLEDGE       1
#define VIRTIO_STATUS_DRIVER            2
#define VIRTIO_STATUS_DRIVER_OK         4
#define VIRTIO_STATUS_FEATURES_OK       8

/* Device feature bits */
#define VIRTIO_BLK_F_RO                 5
#define VIRTIO_BLK_F_SCSI               7
#define VIRTIO_BLK_F_CONFIG_WCE         11
#define VIRTIO_BLK_F_MQ                 12
#define VIRTIO_F_ANY_LAYOUT             27
#define VIRTIO_RING_F_INDIRECT_DESC     28
#define VIRTIO_RING_F_EVENT_IDX         29

/* Expected magic/vendor */
#define VIRTIO_MAGIC                    0x74726976
#define VIRTIO_VENDOR_QEMU              0x554d4551
#define VIRTIO_DEVID_BLK                2

/* Queue depth (must be power of two) */
#define VIRTQ_NUM   8

/* Block request types */
#define VIRTIO_BLK_T_IN                 0   /* read */
#define VIRTIO_BLK_T_OUT                1   /* write */

/* Block sector size */
#define VIRTIO_BLK_SECTOR_SIZE          512

/* Descriptor flags */
#define VRING_DESC_F_NEXT               1
#define VRING_DESC_F_WRITE              2

/* Virtqueue descriptor (16 bytes) */
struct virtq_desc {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
};

/* Available ring (driver → device) */
struct virtq_avail {
    uint16_t flags;
    uint16_t idx;
    uint16_t ring[VIRTQ_NUM];
    uint16_t unused;
};

/* Used ring element */
struct virtq_used_elem {
    uint32_t id;
    uint32_t len;
};

/* Used ring (device → driver) */
struct virtq_used {
    uint16_t flags;
    uint16_t idx;
    struct virtq_used_elem ring[VIRTQ_NUM];
};

/* Block request header (first descriptor in chain) */
struct virtio_blk_req {
    uint32_t type;
    uint32_t reserved;
    uint64_t sector;
};

/*
 * DMA region layout (2 physically contiguous pages):
 *
 * Page 0: descriptors (NUM * 16 = 128 bytes)
 *         + avail ring (6 + NUM*2 = 22 bytes)
 *         + request headers (NUM * 16 = 128 bytes)
 *         + status bytes (NUM * 1 = 8 bytes)
 *         + data buffers (NUM * 512 = 4096 bytes)  -- won't fit in page 0!
 *
 * Page 1: used ring (4 + NUM*8 = 68 bytes)
 *
 * We also need a data bounce buffer page for transfers.
 * Total: 3 pages at a fixed PA.
 */
#define DMA_PAGES       4
#define DMA_SIZE        (DMA_PAGES * 4096)

/* Default hardware parameters (QEMU virt machine) */
#define DEFAULT_VIRTIO_PA       0x10001000
#define DEFAULT_VIRTIO_IRQ      1
#define PLIC_VECTOR_BASE        32

/* DMA ring memory is allocated dynamically via mmap(MAP_ANON) +
 * mem_offset() to discover its physical address.  Never use a
 * hardcoded PA — it can collide with kernel page-table pages. */

/* Driver state */
struct virtio_blk_dev {
    /* MMIO register access */
    volatile uint32_t *regs;

    /* Ring structures (point into DMA region) */
    struct virtq_desc  *desc;
    struct virtq_avail *avail;
    struct virtq_used  *used;

    /* DMA region base addresses */
    void     *dma_va;           /* virtual address of DMA region */
    uint64_t  dma_pa;           /* physical address of DMA region */

    /* Pre-allocated request headers (in DMA region) */
    struct virtio_blk_req *ops;

    /* Status bytes (in DMA region, device-writable) */
    uint8_t *status;

    /* Data bounce buffer (in DMA region) */
    uint8_t *databuf;

    /* Descriptor tracking */
    uint8_t  free[VIRTQ_NUM];
    uint16_t used_idx;

    /* In-flight request tracking */
    struct {
        int      active;
        int      write;
    } inflight[VIRTQ_NUM];

    /* Synchronization */
    pthread_mutex_t lock;
    pthread_cond_t  done_cv;    /* signaled when request completes */
    int             completed;  /* set by IST on completion */

    /* Interrupt */
    int irq;
    int vector;
};

/* API */
int  virtio_blk_init(struct virtio_blk_dev *dev);
int  virtio_blk_rw(struct virtio_blk_dev *dev, uint64_t sector,
                   void *buf, size_t len, int write);
void virtio_blk_complete(struct virtio_blk_dev *dev);

#endif /* _VIRTIO_BLK_H_ */
