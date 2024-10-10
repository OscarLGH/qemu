/* dma.h - Direct Memory Access (DMA) operations
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#ifndef DW_EDMA_DMA_H
#define DW_EDMA_DMA_H

#include "qemu/osdep.h"
#include "hw/pci/pci.h"
#include "dw_edma_hw.h"

#define DMA_BIT_MASK(n) (((n) == 64) ? ~0ULL : ((1ULL << (n)) - 1))

/* forward declaration (defined in dw_edma.h) to avoid circular reference */
typedef struct DW_EDMADevice DW_EDMADevice;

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


void dw_edma_dma_config_txdesc_src_lo(DW_EDMADevice *dev, dma_addr_t src, int chan, bool rw);
void dw_edma_dma_config_txdesc_src_hi(DW_EDMADevice *dev, dma_addr_t src, int chan, bool rw);
void dw_edma_dma_config_txdesc_src(DW_EDMADevice *dev, dma_addr_t src, int chan, bool rw);

void dw_edma_dma_config_txdesc_dst_lo(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw);
void dw_edma_dma_config_txdesc_dst_hi(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw);
void dw_edma_dma_config_txdesc_dst(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw);

void dw_edma_dma_config_linklist_lo(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw);
void dw_edma_dma_config_linklist_hi(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw);
void dw_edma_dma_config_linklist(DW_EDMADevice *dev, dma_addr_t dst, int chan, bool rw);

void dw_edma_dma_config_txdesc_len(DW_EDMADevice *dev, dma_size_t size, int chan, bool rw);

void dw_edma_dma_doorbell_ring(DW_EDMADevice *dev, int chan, bool rw);

void dw_edma_dma_reset(DW_EDMADevice *dev);

void dw_edma_dma_init(DW_EDMADevice *dev, Error **errp);

void dw_edma_dma_fini(DW_EDMADevice *dev);

#endif /* DW_EDMA_DMA_H */
