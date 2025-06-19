
#include "cosim_bridge.h"

#include "hw/qdev-properties.h"
#include "hw/qdev-properties-system.h"
#include "qemu/osdep.h"
#include "exec/target_page.h"
#include "hw/sysbus.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/units.h"

/* -----------------------------------------------------------------------------
 *  Internal functions
 * -----------------------------------------------------------------------------
 */


 /**
 * cosim_bridge_read: Callback for read operations
 *
 * Read from the memory region and return the correspondent value.
 * Only valid for regions with READ operations (mostly regiters)
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static uint64_t cosim_bridge_read(void *opaque, hwaddr addr, unsigned int size)
{
    CoSimBridgeDevice *dev = opaque;
    uint64_t val = 0;

    if (addr < dev->start_address ||
        addr >= dev->start_address + dev->size) {
        qemu_log_mask(LOG_GUEST_ERROR, "cosim read:invalid address:%lx\n", addr);
        return -1;
    }

    // comm with peer
    if (dev->has_soc_backend) {
        exPktCmd cmd;
        cmd.type = EX_PKT_RD;
        cmd.addr = addr;
        cmd.length = size;
        cmd.data = 0;

        int size_fifo = write(dev->tx_req_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            qemu_log_mask(LOG_GUEST_ERROR, "cosim read:write req size:%d\n", size_fifo);

        size_fifo = read(dev->tx_resp_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            qemu_log_mask(LOG_GUEST_ERROR, "cosim read:write req size:%d\n", size_fifo);

        val = cmd.data;
    } else {
        printf( "cosim read:addr = %lx size = %d!\n", addr, size);
    }

    return val;
}

/**
 * cosim_bridge_write: Callback for write operations
 *
 * Write to the memory region.
 * For now, it writes to reg0 regardless of the address.
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being written (relative to the Memory Region)
 * @val: value to be written
 * @size: write size in bytes (1, 2, 4, or 8)
 */
static void cosim_bridge_write(void *opaque, hwaddr addr, uint64_t val,
                              unsigned size)
{
    CoSimBridgeDevice *dev = opaque;

    if (addr < dev->start_address ||
        addr >= dev->start_address + dev->size) {
        qemu_log_mask(LOG_GUEST_ERROR, "cosim bridge read:invalid address:%lx\n", addr);
        return;
    }

    // comm with peer
    if (dev->has_soc_backend) {
        exPktCmd cmd;
        cmd.type = EX_PKT_WR;
        cmd.addr = addr;
        cmd.length = size;
        cmd.data = val;

        int size_fifo = write(dev->tx_req_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            qemu_log_mask(LOG_GUEST_ERROR, "cosim bridge write:write req size:%d\n", size_fifo);
    } else {
        printf( "cosim bridge write:addr = %lx size = %d, value = %lx\n", addr, size, val);
    }
}

const MemoryRegionOps cosim_bridge_ops = {
    .read = cosim_bridge_read,
    .write = cosim_bridge_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
	.min_access_size = 1,
	.max_access_size = 8,
    },
    .impl = {
        .min_access_size = 1,
        .max_access_size = 8,
    },
};

static void cosim_bridge_realize(DeviceState *dev, Error **errp)
{
    printf("%s %d\n", __FUNCTION__, __LINE__);
    CoSimBridgeDevice *co_dev = COSIM_BRIDGE_DEVICE(dev);
    int i;

    //co_dev->start_address = qdev_get_prop_uint64(dev, "cosim_bridge_start_addr");
    //co_dev->size = qdev_get_prop_uint64(dev, "cosim_bridge_win_size");
    printf("cosim_bridge init: base = %lx, size = %lx\n", co_dev->start_address, co_dev->size);

    memory_region_init_io(&co_dev->io_mem, OBJECT(dev), &cosim_bridge_ops, co_dev,
                          TYPE_COSIM_BRIDGE_DEVICE, co_dev->size);
                          
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &co_dev->io_mem);

    //MemoryRegion *mmio_alias = g_new0(MemoryRegion, 1);
    MemoryRegion *mmio_reg = sysbus_mmio_get_region(SYS_BUS_DEVICE(dev), 1);
    memory_region_init_alias(&co_dev->io_mem, OBJECT(dev), "pcie-mmio",
                             mmio_reg, co_dev->start_address, co_dev->size);
    //memory_region_add_subregion(get_system_memory(), co_dev->start_address, mmio_alias);

    for (i = 0; i < 1024; i++) {
        sysbus_init_irq(SYS_BUS_DEVICE(dev), &co_dev->irq[i]);
    }
}

static Property cosim_bridge_dev_properties[] = {
    DEFINE_PROP_BOOL("has_soc_backend", CoSimBridgeDevice, has_soc_backend,
                     false),
    DEFINE_PROP_UINT64("cosim_bridge_start_addr", CoSimBridgeDevice, start_address,
                     0),
    DEFINE_PROP_UINT64("cosim_bridge_win_size", CoSimBridgeDevice, size,
                     0x10000),
    DEFINE_PROP_STRING("tx_req_fd_name", CoSimBridgeDevice, tx_req_fd_name),
    DEFINE_PROP_STRING("tx_resp_fd_name", CoSimBridgeDevice, tx_resp_fd_name),
    DEFINE_PROP_STRING("rx_req_fd_name", CoSimBridgeDevice, rx_req_fd_name),
    DEFINE_PROP_STRING("rx_resp_fd_name", CoSimBridgeDevice, rx_resp_fd_name),
    DEFINE_PROP_STRING("soc_backend_shm_name", CoSimBridgeDevice, soc_backend_shm_name),
    DEFINE_PROP_END_OF_LIST(),
};

/* -----------------------------------------------------------------------------
 *  Class related functions
 * -----------------------------------------------------------------------------
 */

/**
 * cosim_bridge_class_init: Class initialization
 *
 * Initializes the class CoSimBridgeDeviceClass.
 * Note that we receive a pointer for an ObjectClass, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily cast to a CoSimBridgeDeviceClass.
 *
 * @klass: ObjectClass being initialized
 * @class_data: the data passed during initialization
 */
static void cosim_bridge_class_init(ObjectClass *klass, void *class_data)
{
    DeviceClass *device_class = DEVICE_CLASS(klass);

    set_bit(DEVICE_CATEGORY_MISC, device_class->categories);
    device_class->desc = COSIM_BRIDGE_DEVICE_DESC;
    device_class->realize = cosim_bridge_realize;

    device_class_set_props(device_class, cosim_bridge_dev_properties);
}


/* -----------------------------------------------------------------------------
 *  Declaration, definition and registration of type information
 * -----------------------------------------------------------------------------
 */

/**
 * cosim_bridge_info: Description of the new dw_axi_dmac type
 *
 * Specifies the dw_axi_dmac type with information about CoSimBridgeDevice object and
 * how to initialize the class (CoSimBridgeDeviceClass), the parent of this object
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
static const TypeInfo cosim_bridge_info = {
    .name = TYPE_COSIM_BRIDGE_DEVICE,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(CoSimBridgeDevice),
    .class_init = cosim_bridge_class_init,
};

/**
 * cosim_bridge_register_types: Register the dw_axi_dmac type with QOM
 *
 * With the registration of the dw_axi_dmac type, QEMU can now create the
 * ObjectClass (CoSimBridgeDeviceClass) and Object (CoSimBridgeDevice) instance
 * with the correct information on their size, the parent relationship
 * with other instances and how to initialize them.
 *
 * Check [1] for more information.
 *
 * References:
 *  [1] https://qemu.readthedocs.io/en/latest/devel/qom.html
 *
 */
static void cosim_bridge_register_types(void)
{
    type_register_static(&cosim_bridge_info);
}

type_init(cosim_bridge_register_types)
