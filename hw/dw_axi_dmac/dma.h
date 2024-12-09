/* dma.h - Direct Memory Access (DMA) operations
 *
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#ifndef DW_AXI_DMAC_DMA_H
#define DW_AXI_DMAC_DMA_H

#include "qemu/osdep.h"
#include "hw/pci/pci.h"
#include "dw_axi_dmac_hw.h"

#define DMA_BIT_MASK(n) (((n) == 64) ? ~0ULL : ((1ULL << (n)) - 1))

/* forward declaration (defined in dw_axi_dmac.h) to avoid circular reference */
typedef struct DW_AXI_DMACDevice DW_AXI_DMACDevice;

/* dma command */
typedef uint64_t dma_cmd_t;

/* dma size */
typedef dma_addr_t dma_size_t;

/* dma mask */
typedef uint64_t dma_mask_t;

/* transfer descriptor */
typedef struct DMATransferDesc {
    uint32_t ctrl;
    uint32_t size;
    dma_addr_t sar;
    dma_addr_t dar;
} DMATransferDesc;

/* configuration of the DMA engine pre-execution */
typedef struct DMAConfig {
    dma_mask_t mask;
} DMAConfig;

/* status of the DMA engine */
typedef enum DMAStatus {
    DMA_STATUS_IDLE,
    DMA_STATUS_EXECUTING,
    DMA_STATUS_OFF,
} DMAStatus;

typedef struct DMAEngine {
    DMAConfig config;
    DMAStatus status;
    bool ch_en;
    bool intr_enable;
    bool remote_intr_enable;
    bool list_dma;

    DMATransferDesc txdesc;
    dma_addr_t linklist_addr;
    DMATransferDesc *txdesc_head;
    uint8_t *buff;
} DMAEngine;


void dw_axi_dmac_dma_config_txdesc_src_lo(DW_AXI_DMACDevice *dev, dma_addr_t src, int chan, bool rw);
void dw_axi_dmac_dma_config_txdesc_src_hi(DW_AXI_DMACDevice *dev, dma_addr_t src, int chan, bool rw);
void dw_axi_dmac_dma_config_txdesc_src(DW_AXI_DMACDevice *dev, dma_addr_t src, int chan, bool rw);

void dw_axi_dmac_dma_config_txdesc_dst_lo(DW_AXI_DMACDevice *dev, dma_addr_t dst, int chan, bool rw);
void dw_axi_dmac_dma_config_txdesc_dst_hi(DW_AXI_DMACDevice *dev, dma_addr_t dst, int chan, bool rw);
void dw_axi_dmac_dma_config_txdesc_dst(DW_AXI_DMACDevice *dev, dma_addr_t dst, int chan, bool rw);

void dw_axi_dmac_dma_config_linklist_lo(DW_AXI_DMACDevice *dev, dma_addr_t dst, int chan, bool rw);
void dw_axi_dmac_dma_config_linklist_hi(DW_AXI_DMACDevice *dev, dma_addr_t dst, int chan, bool rw);
void dw_axi_dmac_dma_config_linklist(DW_AXI_DMACDevice *dev, dma_addr_t dst, int chan, bool rw);

void dw_axi_dmac_dma_config_txdesc_len(DW_AXI_DMACDevice *dev, dma_size_t size, int chan, bool rw);

void dw_axi_dmac_dma_doorbell_ring(DW_AXI_DMACDevice *dev, int chan, bool rw);

void dw_axi_dmac_dma_reset(DW_AXI_DMACDevice *dev);

void dw_axi_dmac_dma_init(DW_AXI_DMACDevice *dev, Error **errp);

void dw_axi_dmac_dma_fini(DW_AXI_DMACDevice *dev);

#endif /* DW_AXI_DMAC_DMA_H */
