/* dma.c - Direct Memory Access (DMA) operations
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#include "qemu/osdep.h"
#include "qemu/log.h"
#include "dma.h"
#include "irq.h"
#include "dw_edma.h"

/* -----------------------------------------------------------------------------
 *  Private
 * -----------------------------------------------------------------------------
 */

/**
 * dw_edma_dma_addr_mask: Mask the DMA address according to device's capability
 *
 * @dev: Instance of DW_EDMADevice object being used
 * @addr: Address to be masked
 */
static inline dma_addr_t dw_edma_dma_addr_mask(DW_EDMADevice *dev, int chan, bool rw,
                                              dma_addr_t addr)
{
    dma_addr_t masked = addr & rw ? dev->rd_dma_chs[chan].config.mask :
        dev->wr_dma_chs[chan].config.mask;
    if (masked != addr) {
        qemu_log_mask(LOG_GUEST_ERROR,
                      "masked (%" PRIx64 ") != addr (%" PRIx64 ") \n", masked,
                      addr);
    }
    return masked;
}

/**
 * dw_edma_dma_inside_device_boundaries: Check if addr is inside boundaries
 *
 * @addr: Address to be checked (address in device address space)
 */
static inline bool dw_edma_dma_inside_device_boundaries(dma_addr_t addr)
{
    return (//DW_EDMA_HW_DMA_AREA_START <= addr &&
            addr <= DW_EDMA_HW_DMA_AREA_START + DW_EDMA_HW_DMA_AREA_SIZE);
}

/**
 * dw_edma_dma_execute: Execute the DMA operation
 *
 * Effectively executes the DMA operation according to the configurations
 * in the transfer descriptor.
 *
 * @dev: Instance of DW_EDMADevice object being used
 */
static void dw_edma_dma_execute(DW_EDMADevice *dev, int chan, bool rw)
{
    int err = 0;
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma execute,chan = %d rw = %d\n", chan, rw);
    if (!dma->list_dma) {
        qemu_log_mask(LOG_GUEST_ERROR, "non list dma:\n");
        if (rw) {
            qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write to device: sar = %lx dar = %lx len = %x\n \n", dma->txdesc.sar, dma->txdesc.dar, dma->txdesc.size);
            err = pci_dma_read(&dev->pci_dev, dma->txdesc.sar, dev->device_buffer + dma->txdesc.dar,
                                    dma->txdesc.size);
            if (err) {
                qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_write err=%d\n", err);
            }
        } else {
            qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma read from device: sar = %lx dar = %lx len = %x\n \n", dma->txdesc.sar, dma->txdesc.dar, dma->txdesc.size);
            err = pci_dma_write(&dev->pci_dev, dma->txdesc.dar, dev->device_buffer + dma->txdesc.sar,
                                    dma->txdesc.size);
            if (err) {
                qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
            }
        }
    } else {
        qemu_log_mask(LOG_GUEST_ERROR, "list dma:\n");
        dma_addr_t lintlist_addr = dma->linklist_addr;
        uint64_t offset = 0;
        while(1) {
            DMATransferDesc *linklist_desc;
            qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma descriptor fetch addr:%lx \n", lintlist_addr + offset);
            //err = pci_dma_read(&dev->pci_dev, lintlist_addr + offset, &linklist_desc,
            //                        sizeof(linklist_desc));
            //if (err) {
            //    qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
            //}
            linklist_desc = (DMATransferDesc *)&dev->device_buffer[lintlist_addr + offset];
            if  (linklist_desc->size == 0) {
                break;
            }
            qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma descriptor: sar:%lx dar:%lx size:%x\n", linklist_desc->sar, linklist_desc->dar, linklist_desc->size);
            // perform dma opeartions.
            if (rw) {
                qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write: dar = %lx sar = %lx len = %x\n \n", linklist_desc->dar, linklist_desc->sar, linklist_desc->size);
                err = pci_dma_write(&dev->pci_dev, linklist_desc->dar, dev->device_buffer + linklist_desc->sar,
                                        linklist_desc->size);
                if (err) {
                    qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_write err=%d\n", err);
                }
            } else {
                qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write: dar = %lx sar = %lx len = %x\n \n", linklist_desc->dar, linklist_desc->sar, linklist_desc->size);
                err = pci_dma_read(&dev->pci_dev,linklist_desc->sar, dev->device_buffer + linklist_desc->dar,
                                        linklist_desc->size);
                if (err) {
                    qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
                }
            }

            // LINK NODE
            if (linklist_desc->ctrl & (1 << 2)) {
                if (linklist_desc->sar == dma->linklist_addr) {
                    break;
                }

                lintlist_addr = linklist_desc->sar;
                offset = 0;
                continue;
            }

            offset += sizeof(*linklist_desc);
        }
    }
    dw_edma_irq_raise(dev, chan * 2 + (!rw));
}

/* -----------------------------------------------------------------------------
 *  Public
 * -----------------------------------------------------------------------------
 */

/**
 * dw_edma_dma_config_txdesc_src: Configure the source register
 *
 * The source register inside the transfer descriptor (txdesc)
 * describes source of the DMA operation. It can be :
 *  - the bus address pointing to RAM (or other) when direction is "to device"
 *  - the offset inside the DMA memory area when direction is "from device"
 *
 * @dev: Instance of DW_EDMADevice object being used
 */
void dw_edma_dma_config_txdesc_src_lo(DW_EDMADevice *dev, dma_addr_t src, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE)
        dma->txdesc.sar = src;
}

void dw_edma_dma_config_txdesc_src_hi(DW_EDMADevice *dev, dma_addr_t src, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE) {
        dma->txdesc.sar &= 0xffffffff;
        dma->txdesc.sar |= (src << 32);
    }
}

void dw_edma_dma_config_txdesc_src(DW_EDMADevice *dev, dma_addr_t src, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE) {
        dma->txdesc.sar = src;
    }
}

/**
 * dw_edma_dma_config_txdesc_dst: Configure the destination register
 *
 * The destination register inside the transfer descriptor (txdesc)
 * describes destination of the DMA operation. It can be :
 *  - the offset inside the DMA memory area when direction is "to device"
 *  - the bus address pointing to RAM (or other) when direction is "from device"
 *
 * @dev: Instance of DW_EDMADevice object being used
 */
void dw_edma_dma_config_txdesc_dst_lo(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE)
        dma->txdesc.dar = dst;
}

void dw_edma_dma_config_txdesc_dst_hi(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE) {
        dma->txdesc.dar &= 0xffffffff;
        dma->txdesc.dar |= (dst << 32);
    }
}

void dw_edma_dma_config_txdesc_dst(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE) {
        dma->txdesc.dar = dst;
    }
}

void dw_edma_dma_config_linklist_lo(DW_EDMADevice *dev, dma_addr_t addr, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE)
        dma->linklist_addr = addr;
}

void dw_edma_dma_config_linklist_hi(DW_EDMADevice *dev, dma_addr_t addr, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE) {
        dma->linklist_addr &= 0xffffffff;
        dma->linklist_addr |= (addr << 32);
    }
}

void dw_edma_dma_config_linklist(DW_EDMADevice *dev, dma_addr_t addr, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE) {
        dma->linklist_addr = addr;
    }
}

/**
 * dw_edma_dma_config_txdesc_len: Configure the length register
 *
 * The length register inside the transfer descriptor (txdesc) describes
 * the size of the DMA operation in bytes.
 *
 * @dev: Instance of DW_EDMADevice object being used
 */
void dw_edma_dma_config_txdesc_len(DW_EDMADevice *dev, dma_size_t size, int chan, bool rw)
{
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_read(&dma->status);
    if (status == DMA_STATUS_IDLE)
        dma->txdesc.size = size;
}

/**
 * dw_edma_dma_doorbell_ring: Reception of a doorbell
 *
 * When the host (or other device) writes to the doorbell register
 * it is signaling to the DMA engine to start executing the DMA.
 * At this point, it is assumed that the host has already (and properly)
 * configured all necessary DMA engine registers.
 *
 * @dev: Instance of DW_EDMADevice object being used
 */
void dw_edma_dma_doorbell_ring(DW_EDMADevice *dev, int chan, bool rw)
{
    /* atomic access of dma.status may not be neeeded as the MMIO access
     * will be normally serialized.
     * Though not really necessary, it can show that we need to think of
     * atomic accessing regions, especially if the device is a bit more
     * complex.
     */
    DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];
    DMAStatus status = qatomic_cmpxchg(&dma->status, DMA_STATUS_IDLE,
                                       DMA_STATUS_EXECUTING);
    if (status == DMA_STATUS_EXECUTING)
        return;
    dw_edma_dma_execute(dev, chan, rw);
    qatomic_set(&dma->status, DMA_STATUS_IDLE);
}

/**
 * dw_edma_dma_reset: DMA reset
 *
 * Resets the DMA block for the instantiated DW_EDMADevice object.
 * This can be considered a hard reset as we do not wait for the
 * current operation to finish.
 *
 * @dev: Instance of DW_EDMADevice object being used
 */
void dw_edma_dma_reset(DW_EDMADevice *dev)
{
    int i;
    for (i = 0; i < DW_EDMA_RD_CHANNELS; i++) {
        DMAEngine *dma = &dev->rd_dma_chs[i];
        dma->status = DMA_STATUS_IDLE;
        dma->ch_en = false;
        dma->txdesc.sar = 0;
        dma->txdesc.dar = 0;
        dma->txdesc.size = 0;
        dma->txdesc_head = NULL;
        //memset(dma->buff, i, 0x1000);
    }
    
    for (i = 0; i < DW_EDMA_WR_CHANNELS; i++) {
        DMAEngine *dma = &dev->wr_dma_chs[i];
        dma->status = DMA_STATUS_IDLE;
        dma->ch_en = false;
        dma->txdesc.sar = 0;
        dma->txdesc.dar = 0;
        dma->txdesc.size = 0;
        dma->txdesc_head = NULL;
        //memset(dma->buff, i, 0x1000);
    }

    /* clear the internal buffer */
    //memset(dma->buff, 0, DW_EDMA_HW_DMA_AREA_SIZE);
}

/**
 * dw_edma_dma_init: DMA initialization
 *
 * Initializes the DMA block for the instantiated DW_EDMADevice object.
 * Note that we receive a pointer for a DW_EDMADevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_EDMADevice object being initialized
 * @errp: pointer to indicate errors
 */
void dw_edma_dma_init(DW_EDMADevice *dev, Error **errp)
{
    int i = 0;
    /* Basically reset the DMA engine */
    dw_edma_dma_reset(dev);

    /* and set the DMA mask, which does not change */
    for (i = 0; i < DW_EDMA_RD_CHANNELS; i++) {
        DMAEngine *dma = &dev->rd_dma_chs[i];
        dma->config.mask = DMA_BIT_MASK(DW_EDMA_HW_DMA_ADDR_CAPABILITY);
    }

    for (i = 0; i < DW_EDMA_WR_CHANNELS; i++) {
        DMAEngine *dma = &dev->wr_dma_chs[i];
        dma->config.mask = DMA_BIT_MASK(DW_EDMA_HW_DMA_ADDR_CAPABILITY);
    }

    if (dev->has_soc_backend) {
        if (dev->soc_backend_shm_name) {
            dev->shm_fd = shm_open(dev->soc_backend_shm_name, O_RDWR, 0666);
            if (dev->shm_fd != -1) {
                dev->device_buffer = mmap(0x0, 0x400000000, PROT_READ | PROT_WRITE, MAP_SHARED, dev->shm_fd, 0);
                if (dev->device_buffer == MAP_FAILED) {
                    printf("mmap shm:%s failed\n", dev->soc_backend_shm_name);
                    dev->device_buffer = malloc(0x200000);
                }
            } else {
                printf("open shm %s failed.\n", dev->soc_backend_shm_name);
                dev->device_buffer = malloc(0x200000);
            }
        }
    } else {
        dev->device_buffer = mmap(NULL, 0x400000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    }
}


/**
 * dw_edma_dma_fini: DMA finalization
 *
 * Finalizes the DMA block for the instantiated DW_EDMADevice object.
 * Note that we receive a pointer for a DW_EDMADevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_EDMADevice object being finalized
 */
void dw_edma_dma_fini(DW_EDMADevice *dev)
{
    int i;
    dw_edma_dma_reset(dev);
    for (i = 0; i < DW_EDMA_RD_CHANNELS; i++) {
        DMAEngine *dma = &dev->rd_dma_chs[i];
        dma->status = DMA_STATUS_OFF;
    }
    
    for (i = 0; i < DW_EDMA_WR_CHANNELS; i++) {
        DMAEngine *dma = &dev->wr_dma_chs[i];
        dma->status = DMA_STATUS_OFF;
    }

    if (dev->has_soc_backend)
        munmap(dev->device_buffer, 0x400000000);
    else
        munmap(dev->device_buffer, 0x400000000);
}
