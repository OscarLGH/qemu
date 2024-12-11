/* dma.c - Direct Memory Access (DMA) operations
 *
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#include "qemu/osdep.h"
#include "qemu/log.h"
#include "dma.h"
#include "irq.h"
#include "dw_axi_dmac.h"

/* -----------------------------------------------------------------------------
 *  Private
 * -----------------------------------------------------------------------------
 */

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
    int err = 0;
    DMAEngine *dma = &dev->dma_chs[chan];
    qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma execute,chan = %d.\n", chan);
    if (!dma->list_dma) {
        qemu_log_mask(LOG_GUEST_ERROR, "non list dma:\n");
        if (dma->config.transfer_type_flow_ctrl == DWAXIDMAC_TT_FC_MEM_TO_PER_DMAC) {
            qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write to device: sar = %lx dar = %lx len = %x\n \n", dma->txdesc.SAR, dma->txdesc.DAR, dma->txdesc.BLOCK_TS);
            err = pci_dma_read(&dev->pci_dev, dma->txdesc.DAR, dev->device_buffer + dma->txdesc.SAR,
                                    dma->txdesc.BLOCK_TS);
            if (err) {
                qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_write err=%d\n", err);
            }
        } else {
            qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma read from device: sar = %lx dar = %lx len = %x\n \n", dma->txdesc.SAR, dma->txdesc.DAR, dma->txdesc.BLOCK_TS);
            err = pci_dma_write(&dev->pci_dev, dma->txdesc.DAR, dev->device_buffer + dma->txdesc.SAR,
                                    dma->txdesc.BLOCK_TS);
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
            printf( "qemu: dma descriptor fetch addr:%lx \n", lintlist_addr + offset);
            //err = pci_dma_read(&dev->pci_dev, lintlist_addr + offset, &linklist_desc,
            //                        sizeof(linklist_desc));
            //if (err) {
            //    qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
            //}
            linklist_desc = (DMATransferDesc *)&dev->device_buffer[lintlist_addr + offset];

            printf("qemu: dma descriptor: sar:%lx dar:%lx size:%x\n", linklist_desc->SAR, linklist_desc->DAR, linklist_desc->BLOCK_TS);
            // perform dma opeartions.
            if (dma->config.transfer_type_flow_ctrl == DWAXIDMAC_TT_FC_MEM_TO_PER_DMAC) {
                qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write: dar = %lx sar = %lx len = %x\n \n", linklist_desc->DAR, linklist_desc->SAR, linklist_desc->BLOCK_TS);
                err = pci_dma_write(&dev->pci_dev, linklist_desc->DAR, dev->device_buffer + linklist_desc->SAR,
                                        linklist_desc->BLOCK_TS);
                if (err) {
                    qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_write err=%d\n", err);
                }
            } else {
                qemu_log_mask(LOG_GUEST_ERROR, "qemu: dma write: dar = %lx sar = %lx len = %x\n \n", linklist_desc->DAR, linklist_desc->SAR, linklist_desc->BLOCK_TS);
                err = pci_dma_read(&dev->pci_dev,linklist_desc->SAR, dev->device_buffer + linklist_desc->DAR,
                                        linklist_desc->BLOCK_TS);
                if (err) {
                    qemu_log_mask(LOG_GUEST_ERROR, "pci_dma_read err=%d\n", err);
                }
            }

            // LAST DESC
            if (linklist_desc->CTL & (CH_CTL_H_LLI_LAST << 32)) {
                //Write to shadow registers.
                break;
            } else {
                lintlist_addr = linklist_desc->LLP;
                offset = 0;
            }

            offset += sizeof(*linklist_desc);
        }
    }
    dw_axi_dmac_irq_raise(dev, chan);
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
    DMAStatus status = qatomic_cmpxchg(&dma->status, DMA_STATUS_IDLE,
                                       DMA_STATUS_EXECUTING);
    if (status == DMA_STATUS_EXECUTING)
        return;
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
        dma->status = DMA_STATUS_IDLE;
        dma->ch_en = false;
        dma->txdesc.SAR = 0;
        dma->txdesc.DAR = 0;
        dma->txdesc.BLOCK_TS = 0;
        dma->txdesc_head = NULL;
        //memset(dma->buff, i, 0x1000);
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
