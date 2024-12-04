/* dw_edma.h
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */
#ifndef DW_EDMA_H
#define DW_EDMA_H

#include "qemu/osdep.h"
#include "hw/pci/pci.h"
#include "hw/pci/pci_device.h"
#include "dw_edma_hw.h"
#include "dma.h"
#include "irq.h"

#define TYPE_DW_EDMA_DEVICE "dw_edma"
#define DW_EDMA_DEVICE_DESC "DW_EDMA Device"
/*
 * Declare the object type for DW_EDMADevice and all boilerplate code
 * See https://qemu.readthedocs.io/en/latest/devel/qom.html for details
 *
 */
OBJECT_DECLARE_TYPE(DW_EDMADevice, DW_EDMADeviceClass, DW_EDMA_DEVICE);

/* Struct that defines our class
 */
typedef struct DW_EDMADeviceClass {
    /*
     * OOP hack : Our parent class (PCIDeviceClass) is part of the strutct
     * The idea is to be able to access it from our own class
     */
    PCIDeviceClass parent_class;
} DW_EDMADeviceClass;

enum exPktType {
      EX_PKT_RD = 0,
      EX_PKT_WR = 1,
      EX_PKT_IRQ = 2
};

typedef struct exPktCmd {
    enum exPktType type;
    int length;
    uint64_t addr;
    uint64_t data;
} exPktCmd;

typedef struct DW_EDMADevice {
    /*< private >*/
    /* OOP hack : Our parent (PCIDevice) is part of the struct */
    PCIDevice pci_dev;
    /*< public >*/

    /* IRQs */
    IRQStatus irq;

    /* DMAs */
    DMAEngine wr_dma_chs[DW_EDMA_WR_CHANNELS];
    DMAEngine rd_dma_chs[DW_EDMA_RD_CHANNELS];

    char *device_buffer;

    /* Memory Regions */
    MemoryRegion bar0; /* BAR 0 (registers) */
    MemoryRegion bar2; /* BAR 2 (noc address space) */

    /* IPC comm interface.*/
    bool has_soc_backend;
    char *tx_req_fd_name;
    char *tx_resp_fd_name;

    char *rx_req_fd_name;
    char *rx_resp_fd_name;

    char *soc_backend_shm_name;

    int tx_req_fd;
    int tx_resp_fd;
    int rx_req_fd;
    int rx_resp_fd;
    int shm_fd;

    /* ATU reg. */
    uint64_t bar2_atu_base;

    uint32_t sn;

    /* Registers in BAR0 */
    uint64_t reg[DW_EDMA_HW_BAR0_REG_CNT];
} DW_EDMADevice;

#endif /* DW_EDMA_H */
