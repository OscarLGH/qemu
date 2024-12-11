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
    uint64_t SAR;
    uint64_t DAR;
    uint32_t BLOCK_TS;
    uint32_t reserved;
    uint64_t LLP;
    uint64_t CTL;
    uint32_t WB_SSTAT;
    uint32_t WB_DSTAT;
    uint64_t LLP_STATUS;
    uint64_t CRCREG;
} DMATransferDesc;


/* configuration of the DMA engine pre-execution */
typedef struct DMAConfig {
    dma_mask_t mask;
    int transfer_type_flow_ctrl;
    int multblk_type;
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

    uint64_t cfg;
    uint64_t ctl;
    bool ch_en;
    bool intr_enable;
    bool remote_intr_enable;
    bool list_dma;

    DMATransferDesc txdesc;
    dma_addr_t linklist_addr;
    DMATransferDesc *txdesc_head;
    uint8_t *buff;
} DMAEngine;

#define DW_AXI_DMAC_REG_GET_DMA_CTX_CHANNEL(addr) ((addr-COMMON_REG_LEN)/CHAN_REG_LEN)

void dw_axi_dmac_dma_doorbell_ring(DW_AXI_DMACDevice *dev, int chan);

void dw_axi_dmac_dma_reset(DW_AXI_DMACDevice *dev);

void dw_axi_dmac_dma_init(DW_AXI_DMACDevice *dev, Error **errp);

void dw_axi_dmac_dma_fini(DW_AXI_DMACDevice *dev);

#endif /* DW_AXI_DMAC_DMA_H */
