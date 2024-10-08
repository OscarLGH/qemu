/* dw_edma_hw.h - Header file describing HW resources
 *
 * This header can be used by different parts :
 *   - the qemu implementation of the device
 *   - the kernel module driving the device (acting as a datasheet)
 *   - potentially the userspace application when accessing HW directly.
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */
#ifndef DW_EDMA_HW_H
#define DW_EDMA_HW_H

/* As explained in [1], we are using VENDOR_ID 0x1b36 and DEVICE_ID 0x1100
 * References :
 *  [1] qemu/docs/specs/pci-ids.txt
 *  [2] qemu/include/hw/pci/pci.h
 */
#define DW_EDMA_HW_VENDOR_ID 0x16c3
#define DW_EDMA_HW_DEVICE_ID 0xedda
#define DW_EDMA_HW_REVISION 0x01

/* BAR */
#define DW_EDMA_HW_BAR0 0
#define DW_EDMA_HW_BAR_CNT 2

/* DMA Engine channels. */
#define DW_EDMA_RD_CHANNELS 8
#define DW_EDMA_WR_CHANNELS 8

/* MMIO - HARDWARE REGISTERS */
#define DW_EDMA_HW_BAR0_REG_CNT 4
#define DW_EDMA_HW_BAR0_REG_BAR2_ATU_BASE 0x00
#define DW_EDMA_HW_BAR0_REG_1 0x08
#define DW_EDMA_HW_BAR0_REG_2 0x10
#define DW_EDMA_HW_BAR0_REG_3 0x18

#define DW_REG_BASE_OFFSET 0x1000
#define DW_REG_CTRL_DATA_ARB_PRIOR 0x0
#define DW_REG_CTRL_DMA_CHS 0x8
#define DW_REG_WR_ENGINE_EN 0xc
#define DW_REG_WR_DOORBELL 0x10
#define DW_REG_WR_CH_ARB_WEIGHT 0x18
#define DW_REG_WR_CH_ARB_WEIGHT_HI 0x1c

#define DW_REG_RD_ENGINE_EN 0x2c
#define DW_REG_RD_DOORBELL 0x30
#define DW_REG_RD_CTRL	0x34
#define DW_REG_RD_CH_ARB_WEIGHT 0x38
#define DW_REG_RD_CH_ARB_WEIGHT_HI 0x3c

#define DW_REG_WR_INTR_STATUS 0x4c
#define DW_REG_WR_INTR_MASK 0x54
#define DW_REG_WR_INTR_CLEAR 0x58
#define DW_REG_WR_ERR_STATUS 0x5c
#define DW_REG_WR_DONE_IMWR_ADDR 0x60
#define DW_REG_WR_DONE_IMWR_ADDR_HI 0x64
#define DW_REG_WR_ABORT_IMWR_ADDR 0x68
#define DW_REG_WR_ABORT_IMWR_ADDR_HI 0x6c
#define DW_REG_WR_CH10_IMWR_DATA 0x70
#define DW_REG_WR_CH32_IMWR_DATA 0x84
#define DW_REG_WR_CH54_IMWR_DATA 0x88
#define DW_REG_WR_CH76_IMWR_DATA 0x8c
#define DW_REG_WR_LINKED_LIST_ERR_EN 0x90

#define DW_REG_RD_INTR_STATUS 0xa0
#define DW_REG_RD_INTR_MASK 0xa8
#define DW_REG_RD_INTR_CLEAR 0xac
#define DW_REG_RD_ERR_STATUS 0xb4
#define DW_REG_RD_ERR_STATUS_HI 0xb8
#define DW_REG_RD_LINKED_LIST_ERR_EN 0xc4
#define DW_REG_RD_DONE_IMWR_ADDR 0xcc
#define DW_REG_RD_DONE_IMWR_ADDR_HI 0xd0
#define DW_REG_RD_ABORT_IMWR_ADDR 0xd4
#define DW_REG_RD_ABORT_IMWR_ADDR_HI 0xd8
#define DW_REG_RD_CH10_IMWR_DATA 0xdc
#define DW_REG_RD_CH32_IMWR_DATA 0xe0
#define DW_REG_RD_CH54_IMWR_DATA 0xe4
#define DW_REG_RD_CH76_IMWR_DATA 0xe8

#define DW_REG_DMA_CTX_BASE 0x200
#define DW_REG_GET_DMA_CTX_CHANNEL(x) ((x-DW_REG_DMA_CTX_BASE)/0x200)
#define DW_REG_GET_DMA_CTX_RW(x) ((x-DW_REG_DMA_CTX_BASE)%0x200 >> 8)

#define DW_REG_DMA_CTX_CTRL_REG1 0x0
#define DW_REG_DMA_CTX_CTRL_REG2 0x4
#define DW_REG_DMA_CTX_TRANS_SIZE 0x8
#define DW_REG_DMA_CTX_SAR_LO 0xc
#define DW_REG_DMA_CTX_SAR_HI 0x10
#define DW_REG_DMA_CTX_DAR_LO 0x14
#define DW_REG_DMA_CTX_DAR_HI 0x18
#define DW_REG_DMA_CTX_LINKLIST_PTR_LO 0x1c
#define DW_REG_DMA_CTX_LINKLIST_PTR_HI 0x20



/* MMIO BAR0 Boundaries */
#define DW_EDMA_HW_BAR0_START DW_EDMA_HW_BAR0_REG_0
#define DW_EDMA_HW_BAR0_END 0x1000

/* BAR2 Boundaries*/
#define DW_EDMA_HW_BAR2_END 0x200000000
/* DMA */
#define DW_EDMA_HW_DMA_ADDR_CAPABILITY 64
#define DW_EDMA_HW_DMA_AREA_START 0x0
#define DW_EDMA_HW_DMA_AREA_SIZE DW_EDMA_HW_BAR2_END

/* DMA Commands expliciting direction of transfer */
#define DW_EDMA_HW_DMA_DIRECTION_TO_DEVICE 0x1
#define DW_EDMA_HW_DMA_DIRECTION_FROM_DEVICE 0x2

/* IRQs */
#define DW_EDMA_HW_IRQ_CNT 32
#define DW_EDMA_HW_IRQ_VECTOR_START 0
#define DW_EDMA_HW_IRQ_VECTOR_END 0
#define DW_EDMA_HW_IRQ_INTX 0 /* INTA */

/* IRQs for DMA */
#define DW_EDMA_HW_IRQ_DMA_ENDED_VECTOR 0
#define DW_EDMA_HW_IRQ_DMA_ENDED_ADDR DW_EDMA_HW_BAR0_IRQ_0_RAISE
#define DW_EDMA_HW_IRQ_DMA_ACK_ADDR DW_EDMA_HW_BAR0_IRQ_0_LOWER

#define DW_PCIE_VSEC_DMA_ID 6

enum dw_edma_map_format {
	EDMA_MF_EDMA_LEGACY = 0x0,
	EDMA_MF_EDMA_UNROLL = 0x1,
	EDMA_MF_HDMA_COMPAT = 0x5,
	EDMA_MF_HDMA_NATIVE = 0x7,
};

#endif /* DW_EDMA_HW_H */
