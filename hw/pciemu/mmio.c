/* bar0.c - Memory Mapped IO operations
 *
 * Official documentation on bar0 and memory operations can be found in :
 *    https://qemu.readthedocs.io/en/latest/devel/memory.html
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */
#include "qemu/osdep.h"
#include "exec/target_page.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/units.h"
#include "mmio.h"
#include "irq.h"
#include "pciemu_hw.h"

#include <fcntl.h>
#include <unistd.h>

/* -----------------------------------------------------------------------------
 *  Private
 * -----------------------------------------------------------------------------
 */

/**
 * pciemu_bar0_valid_access: Check whether the access is valid
 *
 * The size verification here is not required.
 * (memory_region_access_valid function in QEMU core will filter those out)
 *
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static inline bool pciemu_bar0_valid_access(hwaddr addr, unsigned int size)
{
    return (addr <= PCIEMU_HW_BAR0_END);
}

/**
 * pciemu_bar0_read: Callback for read operations
 *
 * Read from the memory region and return the correspondent value.
 * Only valid for regions with READ operations (mostly regiters)
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static uint64_t pciemu_bar0_read(void *opaque, hwaddr addr, unsigned int size)
{
    PCIEMUDevice *dev = opaque;
    uint64_t val = ~0ULL;
    if (!pciemu_bar0_valid_access(addr, size))
        return val;
    switch (addr) {
    case PCIEMU_HW_BAR0_REG_BAR2_ATU_BASE:
        val = dev->reg[0];
        break;
    case PCIEMU_HW_BAR0_REG_1:
        val = dev->reg[1];
        break;
    case PCIEMU_HW_BAR0_REG_2:
        val = dev->reg[2];
        break;
    case PCIEMU_HW_BAR0_REG_3:
        val = dev->reg[3];
        break;
    }
    return val;
}

/**
 * pciemu_bar0_write: Callback for write operations
 *
 * Write to the memory region.
 * For now, it writes to reg0 regardless of the address.
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being written (relative to the Memory Region)
 * @val: value to be written
 * @size: write size in bytes (1, 2, 4, or 8)
 */
static void pciemu_bar0_write(void *opaque, hwaddr addr, uint64_t val,
                              unsigned size)
{
    PCIEMUDevice *dev = opaque;
    if (!pciemu_bar0_valid_access(addr, size))
        return;
    switch (addr) {
    case PCIEMU_HW_BAR0_REG_BAR2_ATU_BASE:
        dev->reg[0] = val;
        dev->bar2_atu_base = val;
        break;
    case PCIEMU_HW_BAR0_REG_1:
        dev->reg[1] = val;
        break;
    case PCIEMU_HW_BAR0_REG_2:
        dev->reg[2] = val;
        break;
    case PCIEMU_HW_BAR0_REG_3:
        dev->reg[3] = val;
        break;
    /* Left here for debug purposes only
     * Attempting to raise the IRQ0 when using the default device
     * driver may cause a crash during the unpinning process.
     */
    case PCIEMU_HW_BAR0_IRQ_0_RAISE:
        pciemu_irq_raise(dev, 0);
        break;
    case PCIEMU_HW_BAR0_IRQ_0_LOWER:
        pciemu_irq_lower(dev, 0);
        break;
    case PCIEMU_HW_BAR0_DMA_CFG_TXDESC_SRC:
        pciemu_dma_config_txdesc_src(dev, val);
        break;
    case PCIEMU_HW_BAR0_DMA_CFG_TXDESC_DST:
        pciemu_dma_config_txdesc_dst(dev, val);
        break;
    case PCIEMU_HW_BAR0_DMA_CFG_TXDESC_LEN:
        pciemu_dma_config_txdesc_len(dev, val);
        break;
    case PCIEMU_HW_BAR0_DMA_CFG_CMD:
        pciemu_dma_config_cmd(dev, val);
        break;
    case PCIEMU_HW_BAR0_DMA_DOORBELL_RING:
        pciemu_dma_doorbell_ring(dev);
        break;
    }
}

/* -----------------------------------------------------------------------------
 *  Public
 * -----------------------------------------------------------------------------
 */

/**
 * pciemu_bar0_reset: bar0 reset
 *
 * As the bar0 block controls the device registers (reg),
 * we just clean them up here.
 *
 * @dev: Instance of PCIEMUDevice object being used
 */
void pciemu_bar0_reset(PCIEMUDevice *dev)
{
    for (int i = 0; i < PCIEMU_HW_BAR0_REG_CNT; ++i)
        dev->reg[i] = 0;
}

/**
 * pciemu_bar0_init: bar0 initialization
 *
 * Initializes the bar0 block for the instantiated PCIEMUDevice object.
 * Note that we receive a pointer for a PCIEMUDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of PCIEMUDevice object being initialized
 * @errp: pointer to indicate errors
 */
void pciemu_bar0_init(PCIEMUDevice *dev, Error **errp)
{
    /* BAR 0 will have memory region described in bar0 (pciemu_bar0_ops) */
    /* Keeping the BAR size as the page size of the guest */
    memory_region_init_io(&dev->bar0, OBJECT(dev), &pciemu_bar0_ops, dev,
                          "pciemu-bar0", qemu_target_page_size());
    pci_register_bar(&dev->pci_dev, 0, PCI_BASE_ADDRESS_SPACE_MEMORY,
                     &dev->bar0);
}

/**
 * pciemu_bar0_fini: bar0 finalization
 *
 * Finalizes the bar0 block for the instantiated PCIEMUDevice object.
 * Note that we receive a pointer for a PCIEMUDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of PCIEMUDevice object being finalized
 */
void pciemu_bar0_fini(PCIEMUDevice *dev)
{
    pciemu_bar0_reset(dev);
}

/**
 * pciemu_bar2_valid_access: Check whether the access is valid
 *
 * The size verification here is not required.
 * (memory_region_access_valid function in QEMU core will filter those out)
 *
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static inline bool pciemu_bar2_valid_access(hwaddr addr, unsigned int size)
{
    return (addr <= PCIEMU_HW_BAR2_END);
}

/**
 * pciemu_bar2_read: Callback for read operations
 *
 * Read from the memory region and return the correspondent value.
 * Only valid for regions with READ operations (mostly regiters)
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static uint64_t pciemu_bar2_read(void *opaque, hwaddr addr, unsigned int size)
{
    PCIEMUDevice *dev = opaque;
    uint64_t val = ~0ULL;
    if (!pciemu_bar2_valid_access(addr, size))
        return val;
    // comm with peer
    if (dev->has_soc_backend) {
        qemuMmioCmd cmd;
        cmd.rw = 0;
        cmd.addr = addr + dev->bar2_atu_base;
        cmd.length = size;
        cmd.data = 0;

        int size_fifo = write(dev->qemu_req_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            printf("bar2 read:write req size:%d\n", size_fifo);

        size_fifo = read(dev->qemu_resp_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            printf("bar2 read:write req size:%d\n", size_fifo);

        val = cmd.data;
    } else {
        //printf("bar2 read:addr = %lx size = %d!\n", addr, size);
        val = 0xdeadbeef;
    }

    return val;
}

/**
 * pciemu_bar2_write: Callback for write operations
 *
 * Write to the memory region.
 * For now, it writes to reg0 regardless of the address.
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being written (relative to the Memory Region)
 * @val: value to be written
 * @size: write size in bytes (1, 2, 4, or 8)
 */
static void pciemu_bar2_write(void *opaque, hwaddr addr, uint64_t val,
                              unsigned size)
{
    PCIEMUDevice *dev = opaque;
    if (!pciemu_bar2_valid_access(addr, size))
        return;
    // comm with peer
    if (dev->has_soc_backend) {
        qemuMmioCmd cmd;
        cmd.rw = 1;
        cmd.addr = addr + dev->bar2_atu_base;
        cmd.length = size;
        cmd.data = val;

        int size_fifo = write(dev->qemu_req_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            printf("bar2 read:write req size:%d\n", size_fifo);

    } else {
        //printf("bar2 write:addr = %lx size = %d!\n", addr, size);
    }
}

/* -----------------------------------------------------------------------------
 *  Public
 * -----------------------------------------------------------------------------
 */

/**
 * pciemu_bar2_reset: bar2 reset
 *
 * As the bar2 block controls the device registers (reg),
 * we just clean them up here.
 *
 * @dev: Instance of PCIEMUDevice object being used
 */
void pciemu_bar2_reset(PCIEMUDevice *dev)
{

}

/**
 * pciemu_bar2_init: bar2 initialization
 *
 * Initializes the bar2 block for the instantiated PCIEMUDevice object.
 * Note that we receive a pointer for a PCIEMUDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of PCIEMUDevice object being initialized
 * @errp: pointer to indicate errors
 */
void pciemu_bar2_init(PCIEMUDevice *dev, Error **errp)
{
    /* BAR 1 will have memory region described in bar2 (pciemu_bar2_ops) */
    /* Keeping the BAR size as the page size of the guest */
    memory_region_init_io(&dev->bar2, OBJECT(dev), &pciemu_bar2_ops, dev,
                          "pciemu-bar2", 0x20000000);
    pci_register_bar(&dev->pci_dev, 2, PCI_BASE_ADDRESS_MEM_TYPE_64 | PCI_BASE_ADDRESS_MEM_PREFETCH,
                     &dev->bar2);

    if (dev->has_soc_backend) {
        if (dev->qemu_req_fd_name) {
            dev->qemu_req_fd = open(dev->qemu_req_fd_name, O_RDWR, 0644);
            if (dev->qemu_req_fd == -1) {
                printf("open fifo %s failed.\n", dev->qemu_req_fd_name);
            }
        }
        if (dev->qemu_resp_fd_name) {
            dev->qemu_resp_fd = open(dev->qemu_resp_fd_name, O_RDWR, 0644);
            if (dev->qemu_req_fd == -1) {
                printf("open fifo %s failed.\n", dev->qemu_resp_fd_name);
            }
        }
    }
}

/**
 * pciemu_bar0_fini: bar0 finalization
 *
 * Finalizes the bar0 block for the instantiated PCIEMUDevice object.
 * Note that we receive a pointer for a PCIEMUDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of PCIEMUDevice object being finalized
 */
void pciemu_bar2_fini(PCIEMUDevice *dev)
{
    pciemu_bar2_reset(dev);
    close(dev->qemu_req_fd);
    close(dev->qemu_resp_fd);
}

/**
 * pciemu_bar0_ops: Memory region description
 *
 * Describes the operations and behavior (with callbacks)
 * of the device memory region dedicate for bar0.
 *
 */

/**
 * pciemu_bar0_ops: Memory region description
 *
 * Describes the operations and behavior (with callbacks)
 * of the device memory region dedicate for bar0.
 *
 */
const MemoryRegionOps pciemu_bar0_ops = {
    .read = pciemu_bar0_read,
    .write = pciemu_bar0_write,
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

const MemoryRegionOps pciemu_bar2_ops = {
    .read = pciemu_bar2_read,
    .write = pciemu_bar2_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
	.min_access_size = 4,
	.max_access_size = 8,
    },
    .impl = {
        .min_access_size = 4,
        .max_access_size = 8,
    },
};
