/* COSIM_BRIDGE.h
 *
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */
#ifndef COSIM_BRIDGE_H
#define COSIM_BRIDGE_H

#include "qemu/osdep.h"
#include "hw/sysbus.h"
#include "qemu/thread.h"
#include "qemu/main-loop.h"
#include "migration/vmstate.h"

/*
 * Declare the object type for COSIM_BRIDGEDevice and all boilerplate code
 * See https://qemu.readthedocs.io/en/latest/devel/qom.html for details
 *
 */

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

typedef struct CoSimBridgeDevice {
    SysBusDevice parent;
    uint64_t start_address;
    uint64_t size;
    /* Memory Regions */
    MemoryRegion io_mem;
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

    //irq
    qemu_irq irq[1024];
} CoSimBridgeDevice;

#define TYPE_COSIM_BRIDGE_DEVICE "riscv.cosim_bridge"
#define COSIM_BRIDGE_DEVICE_DESC "co-sim bridge for outter simulator."

OBJECT_DECLARE_TYPE(CoSimBridgeDevice, CoSimBridgeDeviceClass, COSIM_BRIDGE_DEVICE);

/* Struct that defines our class
 */
typedef struct CoSimBridgeDeviceClass {
    /*
     * OOP hack : Our parent class (PCIDeviceClass) is part of the strutct
     * The idea is to be able to access it from our own class
     */
    SysBusDeviceClass parent_class;
} CoSimBridgeDeviceClass;


void cosim_bridge_start_async_irq_listener(CoSimBridgeDevice *dev);

#endif /* COSIM_BRIDGE_H */
