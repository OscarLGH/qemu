/* dw_axi_dmac.h
 *
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */
#ifndef DW_AXI_DMAC_H
#define DW_AXI_DMAC_H

#include "qemu/osdep.h"
#include "hw/pci/pci.h"
#include "hw/pci/pci_device.h"
#include "dw_axi_dmac_hw.h"
#include "dma.h"
#include "irq.h"

#define TYPE_DW_AXI_DMAC_DEVICE "dw_axi_dmac"
#define DW_AXI_DMAC_DEVICE_DESC "DW_AXI_DMAC Device"
/*
 * Declare the object type for DW_AXI_DMACDevice and all boilerplate code
 * See https://qemu.readthedocs.io/en/latest/devel/qom.html for details
 *
 */
OBJECT_DECLARE_TYPE(DW_AXI_DMACDevice, DW_AXI_DMACDeviceClass, DW_AXI_DMAC_DEVICE);

/* Struct that defines our class
 */
typedef struct DW_AXI_DMACDeviceClass {
    /*
     * OOP hack : Our parent class (PCIDeviceClass) is part of the strutct
     * The idea is to be able to access it from our own class
     */
    PCIDeviceClass parent_class;
} DW_AXI_DMACDeviceClass;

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

typedef struct DW_AXI_DMACDevice {
    /*< private >*/
    /* OOP hack : Our parent (PCIDevice) is part of the struct */
    PCIDevice pci_dev;
    /*< public >*/

    /* IRQs */
    IRQStatus irq;

    /* DMAs */
    DMAEngine wr_dma_chs[DW_AXI_DMAC_WR_CHANNELS];
    DMAEngine rd_dma_chs[DW_AXI_DMAC_RD_CHANNELS];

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
    uint64_t reg[DW_AXI_DMAC_HW_BAR0_REG_CNT];
} DW_AXI_DMACDevice;

#endif /* DW_AXI_DMAC_H */
