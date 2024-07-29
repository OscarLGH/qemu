#include "qemu/osdep.h"
#include "hw/sysbus.h"
#include "hw/irq.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "sysemu/device_tree.h"
#include "qapi/error.h"
#include "qemu/typedefs.h"

#define SOC_DEVICE_NAME "dts_platform_device"
#define SOC_DEVICE(obj) OBJECT_CHECK(socDeviceState, (obj), SOC_DEVICE_NAME)

typedef struct socDeviceState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    uint64_t registers[16];
    void *dts;
    qemu_irq irq;
} socDeviceState;

static uint64_t soc_device_read(void *opaque, hwaddr addr, unsigned size)
{
    socDeviceState *s = opaque;
    uint32_t index = addr / 4;

    return s->registers[index];
}

static void soc_device_write(void *opaque, hwaddr addr, uint64_t value, unsigned size)
{
    socDeviceState *s = opaque;
    uint32_t index = addr / 4;

    s->registers[index] = value;
    printf("%s: addr = %lx value = %lx\n", __FUNCTION__, addr, value);
    //qemu_set_irq(s->irq, 1);
    qemu_irq_lower(s->irq);
    qemu_irq_raise(s->irq);
    //qemu_irq_lower(s->irq);
}

static const MemoryRegionOps soc_device_ops = {
    .read = soc_device_read,
    .write = soc_device_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid.max_access_size = 8,
    .valid.min_access_size = 8,
};


static void soc_device_realize(DeviceState *dev, Error **errp)
{
    socDeviceState *s = SOC_DEVICE(dev);

    memory_region_init_io(&s->mmio, OBJECT(s), &soc_device_ops, s, "soc_device", 0x1000);
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &s->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(dev), &s->irq);
}

static void soc_device_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->realize = soc_device_realize;
}

static const TypeInfo soc_device_into = {
    .name = SOC_DEVICE_NAME,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(socDeviceState),
    .class_init = soc_device_class_init,
};

static void soc_device_register_types(void)
{
    type_register_static(&soc_device_into);
}

type_init(soc_device_register_types)

/*
 * Create Test device.
 */
DeviceState *soc_device_create(hwaddr addr, qemu_irq irq);
DeviceState *soc_device_create(hwaddr addr, qemu_irq irq)
{
    DeviceState *dev = qdev_new(SOC_DEVICE_NAME);
    sysbus_realize_and_unref(SYS_BUS_DEVICE(dev), &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(dev), 0, addr);
    sysbus_connect_irq(SYS_BUS_DEVICE(dev), 0, irq);
    return dev;
}