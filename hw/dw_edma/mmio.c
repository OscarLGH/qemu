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
#include "dw_edma_hw.h"

#include <fcntl.h>
#include <unistd.h>

/* -----------------------------------------------------------------------------
 *  Private
 * -----------------------------------------------------------------------------
 */

/**
 * dw_edma_bar0_valid_access: Check whether the access is valid
 *
 * The size verification here is not required.
 * (memory_region_access_valid function in QEMU core will filter those out)
 *
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static inline bool dw_edma_bar0_valid_access(hwaddr addr, unsigned int size)
{
    return (addr <= DW_EDMA_HW_BAR0_END);
}

/**
 * dw_edma_bar0_read: Callback for read operations
 *
 * Read from the memory region and return the correspondent value.
 * Only valid for regions with READ operations (mostly regiters)
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static uint64_t dw_edma_bar0_read(void *opaque, hwaddr addr, unsigned int size)
{
    //DW_EDMADevice *dev = opaque;
    uint64_t val = ~0ULL;
    if (!dw_edma_bar0_valid_access(addr, size))
        return val;
    switch (addr - DW_REG_BASE_OFFSET) {
        case DW_REG_CTRL_DMA_CHS:
            return DW_EDMA_RD_CHANNELS | (DW_EDMA_WR_CHANNELS << 16);
            break;
    }
    return val;
}

/**
 * dw_edma_bar0_write: Callback for write operations
 *
 * Write to the memory region.
 * For now, it writes to reg0 regardless of the address.
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being written (relative to the Memory Region)
 * @val: value to be written
 * @size: write size in bytes (1, 2, 4, or 8)
 */
static void dw_edma_bar0_write(void *opaque, hwaddr addr, uint64_t val,
                              unsigned size)
{
    DW_EDMADevice *dev = opaque;
    if (!dw_edma_bar0_valid_access(addr, size))
        return;

    qemu_log_mask(LOG_GUEST_ERROR, "qemu mmio: addr = %lx val = %lx\n", addr, val);
    int i;
    switch (addr - DW_REG_BASE_OFFSET) {
        case DW_REG_WR_ENGINE_EN:
            for (i = 0; i < DW_EDMA_WR_CHANNELS; i++) {
                DMAEngine *dma = &dev->wr_dma_chs[i];
                dma->ch_en = val;
            }
            break;
        case DW_REG_RD_ENGINE_EN:
            for (i = 0; i < DW_EDMA_RD_CHANNELS; i++) {
                DMAEngine *dma = &dev->rd_dma_chs[i];
                dma->ch_en = val;
            }
            break;
        case DW_REG_WR_DOORBELL:
            dw_edma_dma_doorbell_ring(dev, val, 1);
            break;
        case DW_REG_RD_DOORBELL:
            dw_edma_dma_doorbell_ring(dev, val, 0);
            break;
        break;

        default:
            if (addr - DW_REG_BASE_OFFSET > DW_REG_DMA_CTX_BASE) {
                int chan = DW_REG_GET_DMA_CTX_CHANNEL(addr - DW_REG_BASE_OFFSET);
                int rw = !DW_REG_GET_DMA_CTX_RW(addr - DW_REG_BASE_OFFSET);
                qemu_log_mask(LOG_GUEST_ERROR, "qemu mmio: chan = %d rw = %d\n", chan ,rw);
                DMAEngine *dma = rw ? &dev->wr_dma_chs[chan] : &dev->rd_dma_chs[chan];

                switch((addr - DW_REG_BASE_OFFSET - DW_REG_DMA_CTX_BASE) % 0x100) {
                    case DW_REG_DMA_CTX_CTRL_REG1:
                        if (val & (1 << 8))
                            dma->list_dma = true;
                        else
                            dma->list_dma = false;
                        break;
                    case DW_REG_DMA_CTX_CTRL_REG2:
                        break;
                    case DW_REG_DMA_CTX_TRANS_SIZE:
                        dw_edma_dma_config_txdesc_len(dev, val, chan, rw);
                        break;
                    case DW_REG_DMA_CTX_SAR_LO:
                        dw_edma_dma_config_txdesc_src_lo(dev, val, chan, rw);
                        break;
                    case DW_REG_DMA_CTX_SAR_HI:
                        dw_edma_dma_config_txdesc_src_hi(dev, val, chan, rw);
                        break;
                    case DW_REG_DMA_CTX_DAR_LO:
                        dw_edma_dma_config_txdesc_dst_lo(dev, val, chan, rw);
                        break;
                    case DW_REG_DMA_CTX_DAR_HI:
                        dw_edma_dma_config_txdesc_dst_hi(dev, val, chan, rw);
                        break;
                    case DW_REG_DMA_CTX_LINKLIST_PTR_LO:
                        dw_edma_dma_config_linklist_lo(dev, val, chan, rw);
                        break;
                    case DW_REG_DMA_CTX_LINKLIST_PTR_HI:
                        dw_edma_dma_config_linklist_hi(dev, val, chan, rw);
                        break;
                }
            }
    }
}

/* -----------------------------------------------------------------------------
 *  Public
 * -----------------------------------------------------------------------------
 */

/**
 * dw_edma_bar0_reset: bar0 reset
 *
 * As the bar0 block controls the device registers (reg),
 * we just clean them up here.
 *
 * @dev: Instance of DW_EDMADevice object being used
 */
void dw_edma_bar0_reset(DW_EDMADevice *dev)
{
    for (int i = 0; i < DW_EDMA_HW_BAR0_REG_CNT; ++i)
        dev->reg[i] = 0;
}

/**
 * dw_edma_bar0_init: bar0 initialization
 *
 * Initializes the bar0 block for the instantiated DW_EDMADevice object.
 * Note that we receive a pointer for a DW_EDMADevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_EDMADevice object being initialized
 * @errp: pointer to indicate errors
 */
void dw_edma_bar0_init(DW_EDMADevice *dev, Error **errp)
{
    /* BAR 0 will have memory region described in bar0 (dw_edma_bar0_ops) */
    /* Keeping the BAR size as the page size of the guest */
    memory_region_init_io(&dev->bar0, OBJECT(dev), &dw_edma_bar0_ops, dev,
                          "dw_edma-bar0", DW_EDMA_HW_BAR0_END);
    pci_register_bar(&dev->pci_dev, 0, PCI_BASE_ADDRESS_SPACE_MEMORY,
                     &dev->bar0);
}

/**
 * dw_edma_bar0_fini: bar0 finalization
 *
 * Finalizes the bar0 block for the instantiated DW_EDMADevice object.
 * Note that we receive a pointer for a DW_EDMADevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_EDMADevice object being finalized
 */
void dw_edma_bar0_fini(DW_EDMADevice *dev)
{
    dw_edma_bar0_reset(dev);
}

/**
 * dw_edma_bar2_valid_access: Check whether the access is valid
 *
 * The size verification here is not required.
 * (memory_region_access_valid function in QEMU core will filter those out)
 *
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static inline bool dw_edma_bar2_valid_access(hwaddr addr, unsigned int size)
{
    return (addr <= DW_EDMA_HW_BAR2_END);
}

/**
 * dw_edma_bar2_read: Callback for read operations
 *
 * Read from the memory region and return the correspondent value.
 * Only valid for regions with READ operations (mostly regiters)
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static uint64_t dw_edma_bar2_read(void *opaque, hwaddr addr, unsigned int size)
{
    DW_EDMADevice *dev = opaque;
    uint64_t val = ~0ULL;
    if (!dw_edma_bar2_valid_access(addr, size))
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
            qemu_log_mask(LOG_GUEST_ERROR, "bar2 read:write req size:%d\n", size_fifo);

        size_fifo = read(dev->qemu_resp_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            qemu_log_mask(LOG_GUEST_ERROR, "bar2 read:write req size:%d\n", size_fifo);

        val = cmd.data;
    } else {
        //printf("bar2 read:addr = %lx size = %d!\n", addr, size);
        val = 0xdeadbeef;
    }

    return val;
}

/**
 * dw_edma_bar2_write: Callback for write operations
 *
 * Write to the memory region.
 * For now, it writes to reg0 regardless of the address.
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being written (relative to the Memory Region)
 * @val: value to be written
 * @size: write size in bytes (1, 2, 4, or 8)
 */
static void dw_edma_bar2_write(void *opaque, hwaddr addr, uint64_t val,
                              unsigned size)
{
    DW_EDMADevice *dev = opaque;
    if (!dw_edma_bar2_valid_access(addr, size))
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
            qemu_log_mask(LOG_GUEST_ERROR, "bar2 read:write req size:%d\n", size_fifo);

    } else {
        //printf("bar2 write:addr = %lx size = %d!\n", addr, size);
    }
}

/* -----------------------------------------------------------------------------
 *  Public
 * -----------------------------------------------------------------------------
 */

/**
 * dw_edma_bar2_reset: bar2 reset
 *
 * As the bar2 block controls the device registers (reg),
 * we just clean them up here.
 *
 * @dev: Instance of DW_EDMADevice object being used
 */
void dw_edma_bar2_reset(DW_EDMADevice *dev)
{

}

/**
 * dw_edma_bar2_init: bar2 initialization
 *
 * Initializes the bar2 block for the instantiated DW_EDMADevice object.
 * Note that we receive a pointer for a DW_EDMADevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_EDMADevice object being initialized
 * @errp: pointer to indicate errors
 */
void dw_edma_bar2_init(DW_EDMADevice *dev, Error **errp)
{
    /* BAR 1 will have memory region described in bar2 (dw_edma_bar2_ops) */
    /* Keeping the BAR size as the page size of the guest */
    memory_region_init_io(&dev->bar2, OBJECT(dev), &dw_edma_bar2_ops, dev,
                          "dw_edma-bar2", 0x20000000);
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
 * dw_edma_bar0_fini: bar0 finalization
 *
 * Finalizes the bar0 block for the instantiated DW_EDMADevice object.
 * Note that we receive a pointer for a DW_EDMADevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_EDMADevice object being finalized
 */
void dw_edma_bar2_fini(DW_EDMADevice *dev)
{
    dw_edma_bar2_reset(dev);
    close(dev->qemu_req_fd);
    close(dev->qemu_resp_fd);
}

/**
 * dw_edma_bar0_ops: Memory region description
 *
 * Describes the operations and behavior (with callbacks)
 * of the device memory region dedicate for bar0.
 *
 */

/**
 * dw_edma_bar0_ops: Memory region description
 *
 * Describes the operations and behavior (with callbacks)
 * of the device memory region dedicate for bar0.
 *
 */
const MemoryRegionOps dw_edma_bar0_ops = {
    .read = dw_edma_bar0_read,
    .write = dw_edma_bar0_write,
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

const MemoryRegionOps dw_edma_bar2_ops = {
    .read = dw_edma_bar2_read,
    .write = dw_edma_bar2_write,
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
