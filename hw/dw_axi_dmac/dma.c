/* dma.c - Direct Memory Access (DMA) operations
 *
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#include "qemu/osdep.h"
//#include "qemu/log.h"
#include "dma.h"
#include "irq.h"
#include "dw_axi_dmac.h"
#include "math.h"

/* -----------------------------------------------------------------------------
 *  Private
 * -----------------------------------------------------------------------------
 */
#define qemu_log_mask(MASK, FMT, ...)                   \
    do {                                                \
            printf(FMT, ## __VA_ARGS__);                \
    } while (0)

/**
 * dw_axi_dmac_dma_execute: Execute the DMA operation
 *
 * Effectively executes the DMA operation according to the configurations
 * in the transfer descriptor.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being used
 */
static void dw_axi_dmac_shadow_reg_mblk_transfer(DW_AXI_DMACDevice *dev, int chan)
{
    //TODO
    int err = 0;
    DMAEngine *dma = &dev->dma_chs[chan];

    //printf("%s:%d\n", __FUNCTION__, __LINE__);
    qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma execute,chan = %d.\n", chan);
    qemu_log_mask(LOG_GUEST_ERROR, "shadow_reg_mblk:\n");
    if (dma->cfg.reg_field.TT_FC == DWAXIDMAC_TT_FC_MEM_TO_PER_DMAC) {
        qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write to device: sar = %lx dar = %lx len = %lx\n \n", dma->sar.reg64, dma->dar.reg64, dma->block_ts.reg64);
        err = pci_dma_read(&dev->pci_dev, dma->dar.reg64, dev->device_buffer + dma->sar.reg64,
                                dma->block_ts.reg64 * pow(2, dma->ctl.reg_field.SRC_TR_WIDTH));
        if (err) {
            qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_write err=%d\n", err);
        }
    } else {
        qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma read from device: sar = %lx dar = %lx len = %lx\n \n", dma->sar.reg64, dma->dar.reg64, dma->block_ts.reg64);
        err = pci_dma_write(&dev->pci_dev, dma->dar.reg64, dev->device_buffer + dma->sar.reg64,
                                dma->block_ts.reg64 * pow(2, dma->ctl.reg_field.SRC_TR_WIDTH));
        if (err) {
            qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
        }
    }
    dw_axi_dmac_irq_raise(dev, chan);
}

/**
 * dw_axi_dmac_dma_execute: Execute the DMA operation
 *
 * Effectively executes the DMA operation according to the configurations
 * in the transfer descriptor.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being used
 */
static void dw_axi_dmac_linklist_mblk_transfer(DW_AXI_DMACDevice *dev, int chan)
{
    int err = 0;
    DMAEngine *dma = &dev->dma_chs[chan];

    qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma execute,chan = %d.\n", chan);

    qemu_log_mask(LOG_GUEST_ERROR, "list dma:\n");
    dma_addr_t linklist_addr = dma->llp.reg64;
    uint64_t offset = 0;
    DMATransferDesc *linklist_desc = malloc(sizeof(*linklist_desc));
    while(1) {
        
        //printf( "qemu: dma descriptor fetch addr:%lx \n", linklist_addr + offset);
        err = pci_dma_read(&dev->pci_dev, linklist_addr + offset, linklist_desc,
                                sizeof(*linklist_desc));
        if (err) {
            qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
        }
        //linklist_desc = (DMATransferDesc *)&dev->device_buffer[linklist_addr + offset];
        dma->sar.reg64 = linklist_desc->SAR;
        dma->dar.reg64 = linklist_desc->DAR;
        dma->block_ts.reg64 = linklist_desc->BLOCK_TS;
        dma->ctl.reg64 = linklist_desc->CTL;
        dma->llp.reg64 = linklist_desc->LLP;

        //printf("qemu: dma descriptor: sar:%lx dar:%lx size:%x\n", linklist_desc->SAR, linklist_desc->DAR, linklist_desc->BLOCK_TS);
        // perform dma opeartions.
        if (dma->cfg.reg_field.TT_FC == DWAXIDMAC_TT_FC_MEM_TO_MEM_DMAC
        && dma->ctl.reg_field.DMS == 1 && dma->ctl.reg_field.SMS == 0) {
            qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma read: dar = %lx sar = %lx len = %x\n \n", linklist_desc->DAR, linklist_desc->SAR, linklist_desc->BLOCK_TS * (1 << dma->ctl.reg_field.SRC_TR_WIDTH));
            err = pci_dma_read(&dev->pci_dev, linklist_desc->SAR, dev->device_buffer + linklist_desc->DAR,
                                    linklist_desc->BLOCK_TS * (1 << dma->ctl.reg_field.SRC_TR_WIDTH));
            if (err) {
                qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_write err=%d\n", err);
            }
        } else if (dma->cfg.reg_field.TT_FC == DWAXIDMAC_TT_FC_MEM_TO_MEM_DMAC
        && dma->ctl.reg_field.DMS == 0 && dma->ctl.reg_field.SMS == 1) {
            qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write: dar = %lx sar = %lx len = %x\n \n", linklist_desc->DAR, linklist_desc->SAR, linklist_desc->BLOCK_TS * (1 << dma->ctl.reg_field.SRC_TR_WIDTH));
            err = pci_dma_write(&dev->pci_dev,linklist_desc->DAR, dev->device_buffer + linklist_desc->SAR,
                                    linklist_desc->BLOCK_TS * (1 << dma->ctl.reg_field.SRC_TR_WIDTH));
            if (err) {
                qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
            }
        } else {
            printf("Unsupport DMA type.\n");
            break;
        }
        // LAST DESC
        if (linklist_desc->CTL & (CH_CTL_H_LLI_LAST << 32)) {
            //Write to shadow registers.
            break;
        } else {
            linklist_addr = linklist_desc->LLP;
            offset = 0;
        }
        //offset += sizeof(*linklist_desc);
    }
    free(linklist_desc);
    dma->int_status.reg_field.BLOCK_TRR_DONE_IntStat = 0x1;
    dma->int_status.reg_field.DMA_TFR_DONE_IntStat = 0x1;
    dw_axi_dmac_irq_raise(dev, chan);
}

static void dw_axi_dmac_sblk_transfer(DW_AXI_DMACDevice *dev, int chan)
{
    int err = 0;
    DMAEngine *dma = &dev->dma_chs[chan];

    //printf("%s:%d\n", __FUNCTION__, __LINE__);
    qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma execute,chan = %d.\n", chan);

    qemu_log_mask(LOG_GUEST_ERROR, "sblk transfer:\n");
    if (dma->cfg.reg_field.TT_FC == DWAXIDMAC_TT_FC_MEM_TO_PER_DMAC) {
        qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write to device: sar = %lx dar = %lx len = %lx\n \n", dma->sar.reg64, dma->dar.reg64, dma->block_ts.reg64);
        err = pci_dma_read(&dev->pci_dev, dma->sar.reg64, dev->device_buffer + dma->dar.reg64,
                                dma->block_ts.reg64 * (1 << dma->ctl.reg_field.SRC_TR_WIDTH));
        if (err) {
            qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_write err=%d\n", err);
        }
    } else {
        qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma read from device: sar = %lx dar = %lx len = %lx\n \n", dma->sar.reg64, dma->dar.reg64, dma->block_ts.reg64);
        err = pci_dma_write(&dev->pci_dev, dma->dar.reg64, dev->device_buffer + dma->sar.reg64,
                                dma->block_ts.reg64 * (1 << dma->ctl.reg_field.SRC_TR_WIDTH));
        if (err) {
            qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
        }
    }

    dw_axi_dmac_irq_raise(dev, chan);
}

/**
 * dw_axi_dmac_dma_execute: Execute the DMA operation
 *
 * Effectively executes the DMA operation according to the configurations
 * in the transfer descriptor.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being used
 */
static void dw_axi_dmac_dma_execute(DW_AXI_DMACDevice *dev, int chan)
{
    //int err = 0;
    DMAEngine *dma = &dev->dma_chs[chan];
    switch (dma->cfg.reg_field.SRC_MULTBLK_TYPE) {
        case DWAXIDMAC_MBLK_TYPE_LL:
            dw_axi_dmac_linklist_mblk_transfer(dev, chan);
            break;
        case DWAXIDMAC_MBLK_TYPE_CONTIGUOUS:
            dw_axi_dmac_sblk_transfer(dev, chan);
            break;
        case DWAXIDMAC_MBLK_TYPE_SHADOW_REG:
            dw_axi_dmac_shadow_reg_mblk_transfer(dev, chan);
            break;
    }
    dev->ch_en.reg64 &= (~(1ULL << chan));
}

/**
 * dw_axi_dmac_dma_doorbell_ring: Reception of a doorbell
 *
 * When the host (or other device) writes to the doorbell register
 * it is signaling to the DMA engine to start executing the DMA.
 * At this point, it is assumed that the host has already (and properly)
 * configured all necessary DMA engine registers.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being used
 */
void dw_axi_dmac_dma_doorbell_ring(DW_AXI_DMACDevice *dev, int chan)
{
    /* atomic access of dma.status may not be neeeded as the MMIO access
     * will be normally serialized.
     * Though not really necessary, it can show that we need to think of
     * atomic accessing regions, especially if the device is a bit more
     * complex.
     */
    DMAEngine *dma = &dev->dma_chs[chan];
    //DMAStatus status = qatomic_cmpxchg(&dma->status, DMA_STATUS_IDLE,
    //                                   DMA_STATUS_EXECUTING);
    //if (status == DMA_STATUS_EXECUTING)
    //    return;
    //printf("dma doorbell ring\n");
    dw_axi_dmac_dma_execute(dev, chan);
    qatomic_set(&dma->status, DMA_STATUS_IDLE);
}

/**
 * dw_axi_dmac_dma_reset: DMA reset
 *
 * Resets the DMA block for the instantiated DW_AXI_DMACDevice object.
 * This can be considered a hard reset as we do not wait for the
 * current operation to finish.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being used
 */
void dw_axi_dmac_dma_reset(DW_AXI_DMACDevice *dev)
{
    int i;
    for (i = 0; i < DMAC_MAX_CHANNELS; i++) {
        DMAEngine *dma = &dev->dma_chs[i];
        memset(dma, 0, sizeof(*dma));
    }
    
    /* clear the internal buffer */
    //memset(dma->buff, 0, DW_AXI_DMAC_HW_DMA_AREA_SIZE);
}

/**
 * dw_axi_dmac_dma_init: DMA initialization
 *
 * Initializes the DMA block for the instantiated DW_AXI_DMACDevice object.
 * Note that we receive a pointer for a DW_AXI_DMACDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being initialized
 * @errp: pointer to indicate errors
 */
void dw_axi_dmac_dma_init(DW_AXI_DMACDevice *dev, Error **errp)
{
    int i = 0;
    /* Basically reset the DMA engine */
    dw_axi_dmac_dma_reset(dev);

    /* and set the DMA mask, which does not change */
    for (i = 0; i < DMAC_MAX_CHANNELS; i++) {
        DMAEngine *dma = &dev->dma_chs[i];
        dma->config.mask = DMA_BIT_MASK(DW_AXI_DMAC_HW_DMA_ADDR_CAPABILITY);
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
        dev->device_buffer = mmap(NULL, 0x400000000, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    }
}


/**
 * dw_axi_dmac_dma_fini: DMA finalization
 *
 * Finalizes the DMA block for the instantiated DW_AXI_DMACDevice object.
 * Note that we receive a pointer for a DW_AXI_DMACDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being finalized
 */
void dw_axi_dmac_dma_fini(DW_AXI_DMACDevice *dev)
{
    int i;
    dw_axi_dmac_dma_reset(dev);
    for (i = 0; i < DMAC_MAX_CHANNELS; i++) {
        DMAEngine *dma = &dev->dma_chs[i];
        dma->status = DMA_STATUS_OFF;
    }

    if (dev->has_soc_backend)
        munmap(dev->device_buffer, 0x400000000);
    else
        munmap(dev->device_buffer, 0x400000000);
}
