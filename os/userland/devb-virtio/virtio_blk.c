/*
 * QRV Operating System
 *
 * virtio_blk.c — Virtio block device: queue management and I/O
 *
 * Legacy virtio interface for QEMU virt machine.
 * Based on xv6's virtio_disk.c, adapted for QRV userspace.
 */

#include <stdio.h>
#include <string.h>
#include <errno.h>

#include "virtio_blk.h"

/* Read a 32-bit MMIO register */
#define REG(dev, off) ((dev)->regs[(off) / 4])

/*
 * Descriptor allocation
 */

static int alloc_desc(struct virtio_blk_dev *dev)
{
    for (int i = 0; i < VIRTQ_NUM; i++) {
        if (dev->free[i]) {
            dev->free[i] = 0;
            return i;
        }
    }
    return -1;
}

static void free_desc(struct virtio_blk_dev *dev, int i)
{
    dev->desc[i].addr = 0;
    dev->desc[i].len = 0;
    dev->desc[i].flags = 0;
    dev->desc[i].next = 0;
    dev->free[i] = 1;
}

static void free_chain(struct virtio_blk_dev *dev, int i)
{
    while (1) {
        int flags = dev->desc[i].flags;
        int next = dev->desc[i].next;
        free_desc(dev, i);
        if (flags & VRING_DESC_F_NEXT)
            i = next;
        else
            break;
    }
}

static int alloc3_desc(struct virtio_blk_dev *dev, int idx[3])
{
    for (int i = 0; i < 3; i++) {
        idx[i] = alloc_desc(dev);
        if (idx[i] < 0) {
            for (int j = 0; j < i; j++)
                free_desc(dev, idx[j]);
            return -1;
        }
    }
    return 0;
}

/*
 * virtio_blk_init — Initialize the virtio block device
 *
 * Performs the legacy virtio handshake and sets up the virtqueue.
 * dev->regs and dev->dma_va/dma_pa must be set before calling.
 */
int virtio_blk_init(struct virtio_blk_dev *dev)
{
    uint32_t status = 0;

    /* Verify magic, version, device type */
    if (REG(dev, VIRTIO_MMIO_MAGIC_VALUE) != VIRTIO_MAGIC) {
        printf("devb-virtio: bad magic %x\n",
               REG(dev, VIRTIO_MMIO_MAGIC_VALUE));
        return ENODEV;
    }
    if (REG(dev, VIRTIO_MMIO_VERSION) != 1) {
        printf("devb-virtio: unsupported version %u (need legacy)\n",
               REG(dev, VIRTIO_MMIO_VERSION));
        return ENODEV;
    }
    if (REG(dev, VIRTIO_MMIO_DEVICE_ID) != VIRTIO_DEVID_BLK) {
        printf("devb-virtio: not a block device (id=%u)\n",
               REG(dev, VIRTIO_MMIO_DEVICE_ID));
        return ENODEV;
    }

    /* Reset device */
    REG(dev, VIRTIO_MMIO_STATUS) = 0;

    /* Acknowledge */
    status |= VIRTIO_STATUS_ACKNOWLEDGE;
    REG(dev, VIRTIO_MMIO_STATUS) = status;

    /* Driver loaded */
    status |= VIRTIO_STATUS_DRIVER;
    REG(dev, VIRTIO_MMIO_STATUS) = status;

    /* Negotiate features — strip everything we don't need */
    uint32_t features = REG(dev, VIRTIO_MMIO_DEVICE_FEATURES);
    features &= ~(1u << VIRTIO_BLK_F_RO);
    features &= ~(1u << VIRTIO_BLK_F_SCSI);
    features &= ~(1u << VIRTIO_BLK_F_CONFIG_WCE);
    features &= ~(1u << VIRTIO_BLK_F_MQ);
    features &= ~(1u << VIRTIO_F_ANY_LAYOUT);
    features &= ~(1u << VIRTIO_RING_F_EVENT_IDX);
    features &= ~(1u << VIRTIO_RING_F_INDIRECT_DESC);
    REG(dev, VIRTIO_MMIO_DRIVER_FEATURES) = features;

    /* Features OK */
    status |= VIRTIO_STATUS_FEATURES_OK;
    REG(dev, VIRTIO_MMIO_STATUS) = status;

    /* Driver OK */
    status |= VIRTIO_STATUS_DRIVER_OK;
    REG(dev, VIRTIO_MMIO_STATUS) = status;

    /* Set guest page size (legacy interface) */
    REG(dev, VIRTIO_MMIO_GUEST_PAGE_SIZE) = 4096;

    /* Initialize queue 0 */
    REG(dev, VIRTIO_MMIO_QUEUE_SEL) = 0;
    uint32_t max = REG(dev, VIRTIO_MMIO_QUEUE_NUM_MAX);
    if (max == 0) {
        printf("devb-virtio: device has no queue 0\n");
        return ENODEV;
    }
    if (max < VIRTQ_NUM) {
        printf("devb-virtio: max queue size %u < %u\n", max, VIRTQ_NUM);
        return ENODEV;
    }

    REG(dev, VIRTIO_MMIO_QUEUE_NUM) = VIRTQ_NUM;

    /* Clear DMA region */
    memset(dev->dma_va, 0, DMA_SIZE);

    /* Tell device the PFN of the ring pages */
    REG(dev, VIRTIO_MMIO_QUEUE_PFN) = (uint32_t)(dev->dma_pa >> 12);

    /*
     * Legacy ring layout:
     *   Page 0: descriptors + avail ring
     *   Page 1: used ring
     *   Page 2: request headers + status bytes
     *   Page 3: data bounce buffer (512 * NUM = 4096)
     */
    uint8_t *base = dev->dma_va;
    dev->desc  = (struct virtq_desc *)base;
    dev->avail = (struct virtq_avail *)(base + VIRTQ_NUM * sizeof(struct virtq_desc));
    dev->used  = (struct virtq_used *)(base + 4096);
    dev->ops   = (struct virtio_blk_req *)(base + 2 * 4096);
    dev->status = (uint8_t *)(base + 2 * 4096 +
                              VIRTQ_NUM * sizeof(struct virtio_blk_req));
    dev->databuf = base + 3 * 4096;

    /* All descriptors start free */
    for (int i = 0; i < VIRTQ_NUM; i++)
        dev->free[i] = 1;

    dev->used_idx = 0;
    dev->completed = 0;

    pthread_mutex_init(&dev->lock, NULL);
    pthread_cond_init(&dev->done_cv, NULL);

    printf("devb-virtio: initialized, queue depth=%u\n", VIRTQ_NUM);
    return 0;
}

/*
 * virtio_blk_rw — Submit a read or write request (synchronous)
 *
 * Builds a 3-descriptor chain, submits to the available ring,
 * kicks the device, and waits for completion.
 */
int virtio_blk_rw(struct virtio_blk_dev *dev, uint64_t sector,
                  void *buf, size_t len, int write)
{
    if (len > VIRTIO_BLK_SECTOR_SIZE)
        len = VIRTIO_BLK_SECTOR_SIZE;

    pthread_mutex_lock(&dev->lock);

    /* Allocate 3 descriptors */
    int idx[3];
    while (alloc3_desc(dev, idx) < 0) {
        /* All descriptors busy — wait for IST to free some */
        pthread_cond_wait(&dev->done_cv, &dev->lock);
    }

    /* PA offsets for structures within the DMA region */
    uint64_t ops_pa = dev->dma_pa + 2 * 4096 +
                      (unsigned)idx[0] * sizeof(struct virtio_blk_req);
    uint64_t status_pa = dev->dma_pa + 2 * 4096 +
                         VIRTQ_NUM * sizeof(struct virtio_blk_req) +
                         (unsigned)idx[0];
    uint64_t data_pa = dev->dma_pa + 3 * 4096;

    /* Fill request header */
    dev->ops[idx[0]].type = write ? VIRTIO_BLK_T_OUT : VIRTIO_BLK_T_IN;
    dev->ops[idx[0]].reserved = 0;
    dev->ops[idx[0]].sector = sector;

    /* Descriptor 0: request header (device-readable) */
    dev->desc[idx[0]].addr = ops_pa;
    dev->desc[idx[0]].len = sizeof(struct virtio_blk_req);
    dev->desc[idx[0]].flags = VRING_DESC_F_NEXT;
    dev->desc[idx[0]].next = (uint16_t)idx[1];

    /* Copy write data to bounce buffer */
    if (write)
        memcpy(dev->databuf, buf, len);

    /* Descriptor 1: data buffer */
    dev->desc[idx[1]].addr = data_pa;
    dev->desc[idx[1]].len = (uint32_t)len;
    dev->desc[idx[1]].flags = write ? 0 : VRING_DESC_F_WRITE;
    dev->desc[idx[1]].flags |= VRING_DESC_F_NEXT;
    dev->desc[idx[1]].next = (uint16_t)idx[2];

    /* Descriptor 2: status byte (device-writable) */
    dev->status[idx[0]] = 0xFF;
    dev->desc[idx[2]].addr = status_pa;
    dev->desc[idx[2]].len = 1;
    dev->desc[idx[2]].flags = VRING_DESC_F_WRITE;
    dev->desc[idx[2]].next = 0;

    /* Track in-flight */
    dev->inflight[idx[0]].active = 1;
    dev->inflight[idx[0]].write = write;
    dev->completed = 0;

    /* Submit to available ring */
    dev->avail->ring[dev->avail->idx % VIRTQ_NUM] = (uint16_t)idx[0];
    __sync_synchronize();
    dev->avail->idx += 1;
    __sync_synchronize();

    /* Kick the device */
    REG(dev, VIRTIO_MMIO_QUEUE_NOTIFY) = 0;

    /* Wait for completion (IST sets dev->completed) */
    while (!dev->completed)
        pthread_cond_wait(&dev->done_cv, &dev->lock);

    /* Check status */
    int err = (dev->status[idx[0]] != 0) ? EIO : 0;

    /* Copy read data from bounce buffer */
    if (!write && !err)
        memcpy(buf, dev->databuf, len);

    dev->inflight[idx[0]].active = 0;
    free_chain(dev, idx[0]);

    pthread_mutex_unlock(&dev->lock);
    return err;
}

/*
 * virtio_blk_complete — Process completed requests from the used ring
 *
 * Called by the IST after an interrupt. Wakes threads blocked in
 * virtio_blk_rw().
 */
void virtio_blk_complete(struct virtio_blk_dev *dev)
{
    pthread_mutex_lock(&dev->lock);

    /* ACK the interrupt */
    uint32_t isr = REG(dev, VIRTIO_MMIO_INTERRUPT_STATUS);
    REG(dev, VIRTIO_MMIO_INTERRUPT_ACK) = isr & 0x3;
    __sync_synchronize();

    /* Drain the used ring */
    while (dev->used_idx != dev->used->idx) {
        __sync_synchronize();
        dev->used_idx++;
    }

    dev->completed = 1;
    pthread_cond_broadcast(&dev->done_cv);

    pthread_mutex_unlock(&dev->lock);
}
