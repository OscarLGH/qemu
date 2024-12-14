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
} DMAConfig;

typedef union {
    struct {
        uint64_t SRC_MULTBLK_TYPE:2;
        uint64_t DST_MULTBLK_TYPE:2;
        uint64_t reserved0:13;
        uint64_t LLI_AUTO_RESUME_REQ_EN:1;
        uint64_t RD_UID:3;
        uint64_t reserved1:4;
        uint64_t WR_UID:3;
        uint64_t reserved2:4; //[31:28]
        uint64_t TT_FC:3; //[34:32]
        uint64_t HS_SEL_SRC:1;
        uint64_t HS_SEL_DST:1;
        uint64_t SRC_HWHS_POL:1;
        uint64_t DST_HWHS_POL:1;
        uint64_t reserved3:10;
        uint64_t CH_PRIOR:3;
        uint64_t LOCK_CH:1;
        uint64_t LOCK_CH_L:2;
        uint64_t SRC_OSR_LMT:4;
        uint64_t DST_OSR_LMT:4;
        uint64_t reserved4:1; //[63]
    } reg_field;
    struct {
        uint32_t lo32;
        uint32_t hi32;
    } reg32;
    uint64_t reg64;
} CHx_CFG;

typedef union {
    struct {
        uint64_t SMS:1;
        uint64_t reserved0:1;
        uint64_t DMS:1;
        uint64_t reserved1:1;
        uint64_t SNIC:1;
        uint64_t reserved2:1;
        uint64_t DNIC:1;
        uint64_t CRC_EN:1;
        uint64_t SRC_TR_WIDTH:3; //[10:8]
        uint64_t DST_TR_WIDTH:3;
        uint64_t SRC_MSIZE:4;
        uint64_t DST_MSIZE:4;
        uint64_t AR_CACHE:4;
        uint64_t AW_CACHE:4;
        uint64_t NonPosted_LastWrite_En:1;
        uint64_t reserved3:1; //[31]
        uint64_t AR_PROT:3;
        uint64_t AW_PROT:3;
        uint64_t ARLEN_EN:1;
        uint64_t ARLEN:8;
        uint64_t AWLEN_EN:1; //[47]
        uint64_t AWLEN:8;
        uint64_t SRC_STAT_EN:1;
        uint64_t DST_STAT_EN:1;
        uint64_t IOC_BlkTfr:1;
        uint64_t reserved4:3;
        uint64_t SHADOWREG_OR_LLI_LAST:1;
        uint64_t SHADOWREG_OR_LLI_VALID:1;
    } reg_field;
    struct {
        uint32_t lo32;
        uint32_t hi32;
    } reg32;
    uint64_t reg64;
} CHx_CTL;

typedef union {
    struct {
        uint64_t BLOCK_TRR_DONE_IntStat:1;
        uint64_t DMA_TFR_DONE_IntStat:1;
        uint64_t reserved:62;
    } reg_field;
    struct {
        uint32_t lo32;
        uint32_t hi32;
    } reg32;
    uint64_t reg64;
} CHx_INTSTATUS;

/* status of the DMA engine */
typedef enum DMAStatus {
    DMA_STATUS_IDLE,
    DMA_STATUS_EXECUTING,
    DMA_STATUS_OFF,
} DMAStatus;

typedef struct DMAEngine {
    DMAConfig config;
    DMAStatus status;

    reg sar;
    reg dar;
    reg block_ts;
    reg llp;

    CHx_CFG cfg;
    CHx_CTL ctl;
    CHx_INTSTATUS int_status;
} DMAEngine;

#define DW_AXI_DMAC_REG_GET_DMA_CTX_CHANNEL(addr) ((addr-COMMON_REG_LEN)/CHAN_REG_LEN)

void dw_axi_dmac_dma_doorbell_ring(DW_AXI_DMACDevice *dev, int chan);

void dw_axi_dmac_dma_reset(DW_AXI_DMACDevice *dev);

void dw_axi_dmac_dma_init(DW_AXI_DMACDevice *dev, Error **errp);

void dw_axi_dmac_dma_fini(DW_AXI_DMACDevice *dev);

#endif /* DW_AXI_DMAC_DMA_H */
