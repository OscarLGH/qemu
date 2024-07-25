#include "qemu/osdep.h"
#include "qemu/units.h"
#include "qemu/error-report.h"
#include "qemu/guest-random.h"
#include "qapi/error.h"
#include "hw/boards.h"
#include "hw/loader.h"
#include "hw/sysbus.h"
#include "hw/qdev-properties.h"
#include "hw/char/serial.h"
#include "target/riscv/cpu.h"
#include "hw/core/sysbus-fdt.h"
#include "target/riscv/pmu.h"
#include "hw/riscv/riscv_hart.h"
#include "hw/riscv/virt.h"
#include "hw/riscv/boot.h"
#include "hw/riscv/numa.h"
#include "kvm/kvm_riscv.h"
#include "hw/firmware/smbios.h"
#include "hw/intc/riscv_aclint.h"
#include "hw/intc/riscv_aplic.h"
#include "hw/intc/sifive_plic.h"
#include "hw/misc/sifive_test.h"
#include "hw/platform-bus.h"
#include "chardev/char.h"
#include "sysemu/device_tree.h"
#include "sysemu/sysemu.h"
#include "sysemu/tcg.h"
#include "sysemu/kvm.h"
#include "sysemu/tpm.h"
#include "sysemu/qtest.h"
#include "hw/pci/pci.h"
#include "hw/pci-host/gpex.h"
#include "hw/display/ramfb.h"
#include "hw/acpi/aml-build.h"
#include "qapi/qapi-visit-common.h"
#include "hw/virtio/virtio-iommu.h"

#define NR_NODES 16
#define PER_NODE_ADDR_SIZE 0x100000000

#define SOC_SPI_OFFSET 0x0
#define SOC_SPI_SIZE 0x10000000

#define SOC_DRAM_OFFSET 0x80000000
#define SOC_DRAM_SIZE 0x20000000

#define SOC_DEVICE_OFFSET 0x100000000
#define SOC_DEVICE_SIZE 0x1000

#define SOC_DEVICE_IRQ 0

typedef struct NOC_NODE {
    MemoryRegion *spi;
    MemoryRegion *dram;
    MemoryRegion *device;
} NOC_NODE;

static void soc_init(MachineState *ms)
{
    Error *error;
    //DeviceState *ds;
    int i;
    NOC_NODE noc_nodes[16];

    MemoryRegion *system_memory = get_system_memory();

    for (i = 0; i < NR_NODES; i++) {
        noc_nodes[i].spi = g_new(MemoryRegion, 1);
        noc_nodes[i].dram = g_new(MemoryRegion, 1);
        noc_nodes[i].device = g_new(MemoryRegion, 1);

        memory_region_init_ram(noc_nodes[i].spi, NULL, "spi", SOC_SPI_SIZE, &error);
        memory_region_set_readonly(noc_nodes[i].spi, true);
        memory_region_add_subregion(system_memory, i * PER_NODE_ADDR_SIZE + SOC_SPI_OFFSET, noc_nodes[i].spi);

        memory_region_init_ram(noc_nodes[i].dram, NULL, "dram", SOC_DRAM_SIZE, &error);
        //memory_region_set_readonly(noc_nodes[i].dram, false);
        memory_region_add_subregion(system_memory, i * PER_NODE_ADDR_SIZE + SOC_DRAM_OFFSET, noc_nodes[i].dram);
    }
}

static void soc_class_init(ObjectClass *oc, void *data)
{
    MachineClass *mc = MACHINE_CLASS(oc);
    mc->desc = "soc";
    mc->init = soc_init;
    mc->ignore_memory_transaction_failures = true;
    mc->default_cpu_type = TYPE_RISCV_CPU_BASE;
}

static const TypeInfo soc_type = {
    .name = MACHINE_TYPE_NAME("soc"),
    .parent = TYPE_MACHINE,
    .class_init = soc_class_init,
};

static void soc_class_reg(void)
{
    type_register_static(&soc_type);
}

type_init(soc_class_reg)