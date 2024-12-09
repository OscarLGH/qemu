/* dw_axi_dmac.c - A PCIe device emulator.
 *
 * The dw_axi_dmac can be considered as a tutorial/template for the creation
 * of virtual PCIe devices in QEMU.
 *
 * It has basic functionalities :
 *   - MMIO (Memory Mapped I/O) capabilities to access device registers/memory
 *   - DMA to and from a dedicated device buffer area
 *   - IRQ generation to inform the conclusion of DMA
 *
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#include "dw_axi_dmac.h"
#include "dw_axi_dmac_hw.h"
#include "dma.h"
#include "irq.h"
#include "mmio.h"

#include "hw/qdev-properties.h"
#include "hw/qdev-properties-system.h"

/* -----------------------------------------------------------------------------
 *  Internal functions
 * -----------------------------------------------------------------------------
 */

/**
 * dw_axi_dmac_reset: resets the DW_AXI_DMACDevice
 *
 * @dev: Instance of DW_AXI_DMACDevice object being reset
 */
static void dw_axi_dmac_reset(DW_AXI_DMACDevice *dev)
{
    dw_axi_dmac_irq_reset(dev);
    dw_axi_dmac_dma_reset(dev);
    dw_axi_dmac_bar0_reset(dev);
    dw_axi_dmac_bar2_reset(dev);
}

/* -----------------------------------------------------------------------------
 *  Object related functions
 * -----------------------------------------------------------------------------
 */

/**
 * dw_axi_dmac_device_init: Device initialization
 *
 * Initializes the newly instantiated DW_AXI_DMACDevice object. This can be seen
 * as a constructor of the DW_AXI_DMACDevice.
 * Note that we receive a pointer for a PCIDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily cast to a DW_AXI_DMACDevice.
 *
 * @pci_dev: Instance of PCIDevice object being initialized
 * @errp: pointer to indicate errors
 */
static void dw_axi_dmac_device_init(PCIDevice *pci_dev, Error **errp)
{
    DW_AXI_DMACDevice *dev = DW_AXI_DMAC_DEVICE(pci_dev);
    dw_axi_dmac_bar0_init(dev, errp);
    dw_axi_dmac_bar2_init(dev, errp);
    dw_axi_dmac_irq_init(dev, errp);
    dw_axi_dmac_dma_init(dev, errp);

    return;

    Error *local_err = NULL;
    int offset = 0x60;
    int ret = pci_add_capability(pci_dev, PCI_EXT_CAP_ID_VNDR, offset,
                                 0x18, &local_err);
    if (ret) {
        printf("add capability failed.\n");
    }
    pci_set_long(pci_dev->config + offset + PCI_VNDR_HEADER,
                 DW_PCIE_VSEC_DMA_ID | (0x18 << 20)
                 );
    int dma_reg_bar = 0;
    pci_set_long(pci_dev->config + offset + 8,
                 AXI_DMAC_MF_HDMA_NATIVE | (dma_reg_bar << 8)
                 );

    int rd_ch = 8;
    int wr_ch = 8;
    pci_set_long(pci_dev->config + offset + 0xc,
                 wr_ch | (rd_ch << 16)
                 );

    unsigned long reg_offset = 0x10000;
    pci_set_long(pci_dev->config + offset + 0x14,
                 reg_offset
                 );
    pci_set_long(pci_dev->config + offset + 0x10,
                 reg_offset << 32
                 );
}

/**
 * dw_axi_dmac_device_fini: Device finalization
 *
 * Finalizes the instantiated DW_AXI_DMACDevice object. This can be seen
 * as a destructor of the DW_AXI_DMACDevice.
 * Note that we receive a pointer for a PCIDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily cast to a DW_AXI_DMACDevice.
 *
 * @pci_dev: Instance of PCIDevice object being initialized
 */
static void dw_axi_dmac_device_fini(PCIDevice *pci_dev)
{
    DW_AXI_DMACDevice *dev = DW_AXI_DMAC_DEVICE(pci_dev);
    dw_axi_dmac_irq_fini(dev);
    dw_axi_dmac_dma_fini(dev);
    dw_axi_dmac_bar0_fini(dev);
    dw_axi_dmac_bar2_fini(dev);
}

/**
 * dw_axi_dmac_device_reset: Device reset
 *
 * Note that we receive a pointer for a DeviceState, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily cast to a DW_AXI_DMACDevice.
 *
 * @dev: Instance of DeviceState object being reset
 */
static void dw_axi_dmac_device_reset(DeviceState *dev)
{
    dw_axi_dmac_reset(DW_AXI_DMAC_DEVICE(dev));
}

static Property dw_axi_dmac_dev_properties[] = {
    DEFINE_PROP_BOOL("has_soc_backend", DW_AXI_DMACDevice, has_soc_backend,
                     false),
    DEFINE_PROP_STRING("tx_req_fd_name", DW_AXI_DMACDevice, tx_req_fd_name),
    DEFINE_PROP_STRING("tx_resp_fd_name", DW_AXI_DMACDevice, tx_resp_fd_name),
    DEFINE_PROP_STRING("rx_req_fd_name", DW_AXI_DMACDevice, rx_req_fd_name),
    DEFINE_PROP_STRING("rx_resp_fd_name", DW_AXI_DMACDevice, rx_resp_fd_name),
    DEFINE_PROP_STRING("soc_backend_shm_name", DW_AXI_DMACDevice, soc_backend_shm_name),
    DEFINE_PROP_UNSIGNED("sn", DW_AXI_DMACDevice, sn, 0, qdev_prop_uint32, uint32_t),
    DEFINE_PROP_END_OF_LIST(),
};

/* -----------------------------------------------------------------------------
 *  Class related functions
 * -----------------------------------------------------------------------------
 */

/**
 * dw_axi_dmac_class_init: Class initialization
 *
 * Initializes the class DW_AXI_DMACDeviceClass.
 * Note that we receive a pointer for an ObjectClass, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily cast to a DW_AXI_DMACDeviceClass.
 *
 * @klass: ObjectClass being initialized
 * @class_data: the data passed during initialization
 */
static void dw_axi_dmac_class_init(ObjectClass *klass, void *class_data)
{
    DeviceClass *device_class = DEVICE_CLASS(klass);
    PCIDeviceClass *pci_device_class = PCI_DEVICE_CLASS(klass);

    pci_device_class->realize = dw_axi_dmac_device_init;
    pci_device_class->exit = dw_axi_dmac_device_fini;
    pci_device_class->vendor_id = DW_AXI_DMAC_HW_VENDOR_ID;
    pci_device_class->device_id = DW_AXI_DMAC_HW_DEVICE_ID;
    pci_device_class->revision = DW_AXI_DMAC_HW_REVISION;
    pci_device_class->class_id = PCI_CLASS_OTHERS;

    set_bit(DEVICE_CATEGORY_MISC, device_class->categories);
    device_class->desc = DW_AXI_DMAC_DEVICE_DESC;
    device_class->reset = dw_axi_dmac_device_reset;

    device_class_set_props(device_class, dw_axi_dmac_dev_properties);
}

/* -----------------------------------------------------------------------------
 *  Declaration, definition and registration of type information
 * -----------------------------------------------------------------------------
 */

/**
 * dw_axi_dmac_info: Description of the new dw_axi_dmac type
 *
 * Specifies the dw_axi_dmac type with information about DW_AXI_DMACDevice object and
 * how to initialize the class (DW_AXI_DMACDeviceClass), the parent of this object
 * and the interfaces it eventually implements.
 * This is information is used to create the ObjectClass and Object instance
 * of the DW_AXI_DMAC device.
 *
 * Check [1] for more information on the QEMU Object Model (QOM).
 *
 * References:
 *  [1] https://qemu.readthedocs.io/en/latest/devel/qom.html
 *
 */
static const TypeInfo dw_axi_dmac_info = {
    .name = TYPE_DW_AXI_DMAC_DEVICE,
    .parent = TYPE_PCI_DEVICE,
    .instance_size = sizeof(DW_AXI_DMACDevice),
    .class_init = dw_axi_dmac_class_init,
    .interfaces =
        (InterfaceInfo[]){
            { INTERFACE_PCIE_DEVICE },
            {},
        },
};

/**
 * dw_axi_dmac_register_types: Register the dw_axi_dmac type with QOM
 *
 * With the registration of the dw_axi_dmac type, QEMU can now create the
 * ObjectClass (DW_AXI_DMACDeviceClass) and Object (DW_AXI_DMACDevice) instance
 * with the correct information on their size, the parent relationship
 * with other instances and how to initialize them.
 *
 * Check [1] for more information.
 *
 * References:
 *  [1] https://qemu.readthedocs.io/en/latest/devel/qom.html
 *
 */
static void dw_axi_dmac_register_types(void)
{
    type_register_static(&dw_axi_dmac_info);
}

type_init(dw_axi_dmac_register_types)
