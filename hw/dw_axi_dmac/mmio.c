/* bar0.c - Memory Mapped IO operations
 *
 * Official documentation on bar0 and memory operations can be found in :
 *    https://qemu.readthedocs.io/en/latest/devel/memory.html
 *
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
#include "dw_axi_dmac_hw.h"

#include <fcntl.h>
#include <unistd.h>

/* -----------------------------------------------------------------------------
 *  Private
 * -----------------------------------------------------------------------------
 */

/**
 * dw_axi_dmac_bar0_valid_access: Check whether the access is valid
 *
 * The size verification here is not required.
 * (memory_region_access_valid function in QEMU core will filter those out)
 *
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static inline bool dw_axi_dmac_bar0_valid_access(hwaddr addr, unsigned int size)
{
    return (addr <= DW_AXI_DMAC_HW_BAR0_END);
}

/**
 * dw_axi_dmac_bar0_read: Callback for read operations
 *
 * Read from the memory region and return the correspondent value.
 * Only valid for regions with READ operations (mostly regiters)
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static uint64_t dw_axi_dmac_bar0_read(void *opaque, hwaddr addr, unsigned int size)
{
    DW_AXI_DMACDevice *dev = opaque;
    uint64_t val = ~0ULL;
    if (!dw_axi_dmac_bar0_valid_access(addr, size))
        return val;

    //printf("qemu mmio bar0 read: addr = %lx val = %lx\n", addr, val);

    switch(addr) {
        case CARD_SN:
            val = dev->sn;
            break;
    }

    return val;
}

static uint64_t dw_axi_dmac_reg_rd_ops(DW_AXI_DMACDevice *dev, hwaddr addr, unsigned size)
{
    uint64_t val = 0;
    DMAEngine *dma;

    if (addr < COMMON_REG_LEN) {
        if (size == 8) {
            switch(addr) {
                case DMAC_CHEN:
                    val = dev->ch_en.reg64;
                    break;
            }
        } else if (size == 4) {
            switch(addr) {
                case DMAC_CHEN_L:
                    val = dev->ch_en.reg32.lo32;
                    for (int i = 0; i < 32; i++) {
                        if (val & (1 << i)) {
                            dw_axi_dmac_dma_doorbell_ring(dev, i);
                        }
                    }
                    break;
                case DMAC_CHEN_H:
                    val = dev->ch_en.reg32.hi32;
                    for (int i = 32; i < 64; i++) {
                        if (val & (1 << i)) {
                            dw_axi_dmac_dma_doorbell_ring(dev, i);
                        }
                    }
                    break;
            }
        }
    } else if (addr > COMMON_REG_LEN) {

        int chan = DW_AXI_DMAC_REG_GET_DMA_CTX_CHANNEL(addr);
        dma = &dev->dma_chs[chan];

        if (size == 8) {
            switch ((addr - COMMON_REG_LEN) % CHAN_REG_LEN) {
            case CH_SAR:
                val = dma->sar.reg64;
                break;
            case CH_DAR:
                val = dma->dar.reg64;
                break;
            case CH_BLOCK_TS:
                val = dma->block_ts.reg64;
                break;
            case CH_CTL:
                val = dma->ctl.reg64;
                break;
            case CH_LLP:
                val = dma->llp.reg64;
                break;
            case CH_INTSTATUS_ENA:
                break;
            case CH_INTSTATUS:
                val = dma->int_status.reg64;
                break;
            case CH_INTCLEAR:
                break;

            default:
                break;
            }
        } else if (size == 4) {
            switch ((addr - COMMON_REG_LEN) % CHAN_REG_LEN) {
            case CH_SAR_L:
                val = dma->sar.reg32.lo32;
                break;
            case CH_SAR_H:
                val = dma->sar.reg32.hi32;
                break;
            case CH_DAR_L:
                val = dma->dar.reg32.lo32;
                break;
            case CH_DAR_H:
                val = dma->dar.reg32.hi32;
                break;
            case CH_BLOCK_TS_L:
                val = dma->block_ts.reg32.lo32;
                break;
            case CH_BLOCK_TS_H:
                val = dma->block_ts.reg32.hi32;
                break;
            case CH_CTL_L:
                val = dma->ctl.reg32.lo32;
                break;
            case CH_CTL_H:
                val = dma->ctl.reg32.hi32;
                break;
            case CH_CFG_L:
                val = dma->cfg.reg32.lo32;
                break;
            case CH_CFG_H:
                val = dma->cfg.reg32.hi32;
                break;
            case CH_LLP_L:
                val = dma->dar.reg32.lo32;
                break;
            case CH_LLP_H:
                val = dma->dar.reg32.hi32;
                break;
            case CH_INTSTATUS_ENA_L:
            case CH_INTSTATUS_ENA_H:
                break;
            case CH_INTSTATUS_L:
                val = dma->int_status.reg32.lo32;
                break;
            case CH_INTSTATUS_H:
                val = dma->int_status.reg32.hi32;
                break;
            case CH_INTCLEAR_L:
            case CH_INTCLEAR_H:
                break;
            }
        }
    }
    return val;
}

static void dw_axi_dmac_reg_wr_ops(DW_AXI_DMACDevice *dev, hwaddr addr, uint64_t val, unsigned size)
{
    qemu_log_mask(LOG_GUEST_ERROR, "qemu mmio bar0: addr = %lx val = %lx\n", addr, val);
    DMAEngine *dma;
    if (addr < COMMON_REG_LEN) {
        if (size == 8) {
            switch(addr) {
                case DMAC_CHEN:
                    dev->ch_en.reg64 = val;
                    for (int i = 0; i < 64 && i < DMAC_MAX_CHANNELS; i++) {
                        if (val & (1 << i)) {
                            dw_axi_dmac_dma_doorbell_ring(dev, i);
                        }
                    }
                    break;
            }
        } else if (size == 4) {
            switch(addr) {
                case DMAC_CHEN_L:
                    dev->ch_en.reg32.lo32 = val;
                    for (int i = 0; i < 32 && i < DMAC_MAX_CHANNELS; i++) {
                        if (val & (1 << i)) {
                            dw_axi_dmac_dma_doorbell_ring(dev, i);
                        }
                    }
                    break;
                case DMAC_CHEN_H:
                    dev->ch_en.reg32.hi32 = val;
                    for (int i = 32; i < 64 && i < DMAC_MAX_CHANNELS; i++) {
                        if (val & (1 << i)) {
                            dw_axi_dmac_dma_doorbell_ring(dev, i);
                        }
                    }
                    break;
            }
        }
    } else if (addr > COMMON_REG_LEN) {

        int chan = DW_AXI_DMAC_REG_GET_DMA_CTX_CHANNEL(addr);
        dma = &dev->dma_chs[chan];

        if (size == 8) {
            switch ((addr - COMMON_REG_LEN) % CHAN_REG_LEN) {
            case CH_SAR:
                dma->sar.reg64 = val;
                break;
            case CH_DAR:
                dma->dar.reg64 = val;
                break;
            case CH_BLOCK_TS:
                dma->block_ts.reg64 = val;
                break;
            case CH_CTL:
                dma->ctl.reg64 = val;
                break;
            case CH_LLP:
                dma->llp.reg64 = val;
                break;
            case CH_INTSTATUS_ENA:
                break;
            case CH_INTSTATUS:
                break;
            case CH_INTCLEAR:
                dma->int_status.reg64 ^= val;
                break;

            default:
                break;
            }
        } else if (size == 4) {
            switch ((addr - COMMON_REG_LEN) % CHAN_REG_LEN) {
            case CH_SAR_L:
                dma->sar.reg32.lo32 = val;
                break;
            case CH_SAR_H:
                dma->sar.reg32.hi32 = val;
                break;
            case CH_DAR_L:
                dma->dar.reg32.lo32 = val;
                break;
            case CH_DAR_H:
                dma->dar.reg32.hi32 = val;
                break;
            case CH_BLOCK_TS_L:
                dma->block_ts.reg32.lo32 = val;
                break;
            case CH_BLOCK_TS_H:
                dma->block_ts.reg32.hi32 = val;
                break;
            case CH_CTL_L:
                dma->ctl.reg32.lo32 = val;
                break;
            case CH_CTL_H:
                dma->ctl.reg32.hi32 = val;
                break;
            case CH_CFG_L:
                dma->cfg.reg32.lo32 = val;
                break;
            case CH_CFG_H:
                dma->cfg.reg32.hi32 = val;
                break;
            case CH_LLP_L:
                dma->dar.reg32.lo32 = val;
                break;
            case CH_LLP_H:
                dma->dar.reg32.hi32 = val;
                break;
            case CH_INTSTATUS_ENA_L:
            case CH_INTSTATUS_ENA_H:
                break;
            case CH_INTSTATUS_L:
                dma->int_status.reg32.lo32 = val;
                break;
            case CH_INTSTATUS_H:
                dma->int_status.reg32.hi32 = val;
                break;
            case CH_INTCLEAR_L:
                dma->int_status.reg32.lo32 ^= val;
                break;
            case CH_INTCLEAR_H:
                dma->int_status.reg32.hi32 ^= val;
                break;
            }
        }
    }
}

/**
 * dw_axi_dmac_bar0_write: Callback for write operations
 *
 * Write to the memory region.
 * For now, it writes to reg0 regardless of the address.
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being written (relative to the Memory Region)
 * @val: value to be written
 * @size: write size in bytes (1, 2, 4, or 8)
 */
static void dw_axi_dmac_bar0_write(void *opaque, hwaddr addr, uint64_t val,
                              unsigned size)
{
    if (!dw_axi_dmac_bar0_valid_access(addr, size))
        return;

    printf("qemu mmio bar0 write: addr = %lx val = %lx size = %d\n", addr, val, size);
}

/* -----------------------------------------------------------------------------
 *  Public
 * -----------------------------------------------------------------------------
 */

/**
 * dw_axi_dmac_bar0_reset: bar0 reset
 *
 * As the bar0 block controls the device registers (reg),
 * we just clean them up here.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being used
 */
void dw_axi_dmac_bar0_reset(DW_AXI_DMACDevice *dev)
{
    for (int i = 0; i < DW_AXI_DMAC_HW_BAR0_REG_CNT; ++i)
        dev->reg[i] = 0;
}

/**
 * dw_axi_dmac_bar0_init: bar0 initialization
 *
 * Initializes the bar0 block for the instantiated DW_AXI_DMACDevice object.
 * Note that we receive a pointer for a DW_AXI_DMACDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being initialized
 * @errp: pointer to indicate errors
 */
void dw_axi_dmac_bar0_init(DW_AXI_DMACDevice *dev, Error **errp)
{
    /* BAR 0 will have memory region described in bar0 (dw_axi_dmac_bar0_ops) */
    /* Keeping the BAR size as the page size of the guest */
    memory_region_init_io(&dev->bar0, OBJECT(dev), &dw_axi_dmac_bar0_ops, dev,
                          "dw_axi_dmac-bar0", DW_AXI_DMAC_HW_BAR0_END);
    pci_register_bar(&dev->pci_dev, 0, PCI_BASE_ADDRESS_SPACE_MEMORY,
                     &dev->bar0);
}

/**
 * dw_axi_dmac_bar0_fini: bar0 finalization
 *
 * Finalizes the bar0 block for the instantiated DW_AXI_DMACDevice object.
 * Note that we receive a pointer for a DW_AXI_DMACDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being finalized
 */
void dw_axi_dmac_bar0_fini(DW_AXI_DMACDevice *dev)
{
    dw_axi_dmac_bar0_reset(dev);
}

/**
 * dw_axi_dmac_bar2_valid_access: Check whether the access is valid
 *
 * The size verification here is not required.
 * (memory_region_access_valid function in QEMU core will filter those out)
 *
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static inline bool dw_axi_dmac_bar2_valid_access(hwaddr addr, unsigned int size)
{
    return (addr <= DW_AXI_DMAC_HW_BAR2_END);
}

/**
 * dw_axi_dmac_bar2_read: Callback for read operations
 *
 * Read from the memory region and return the correspondent value.
 * Only valid for regions with READ operations (mostly regiters)
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being accessed (relative to the Memory Region)
 * @size: read size in bytes (1, 2, 4, or 8)
 */
static uint64_t dw_axi_dmac_bar2_read(void *opaque, hwaddr addr, unsigned int size)
{
    DW_AXI_DMACDevice *dev = opaque;
    uint64_t val = ~0ULL;
    if (!dw_axi_dmac_bar2_valid_access(addr, size))
        return val;

    if (addr > AXI_DMAC_REG_BASE && addr < AXI_DMAC_REG_BASE + AXI_DMAC_REG_SIZE) {
        return dw_axi_dmac_reg_rd_ops(dev, addr - AXI_DMAC_REG_BASE, size);
    }

    // comm with peer
    if (dev->has_soc_backend) {
        exPktCmd cmd;
        cmd.type = EX_PKT_RD;
        cmd.addr = addr + dev->bar2_atu_base;
        cmd.length = size;
        cmd.data = 0;

        int size_fifo = write(dev->tx_req_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            qemu_log_mask(LOG_GUEST_ERROR, "bar2 read:write req size:%d\n", size_fifo);

        size_fifo = read(dev->tx_resp_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            qemu_log_mask(LOG_GUEST_ERROR, "bar2 read:write req size:%d\n", size_fifo);

        val = cmd.data;
    } else {
        //printf( "bar2 read:addr = %lx size = %d!\n", addr, size);
        uint64_t *dptr_64 = (uint64_t *)dev->device_buffer;
        uint32_t *dptr_32 = (uint32_t *)dev->device_buffer;
        uint16_t *dptr_16 = (uint16_t *)dev->device_buffer;
        uint8_t *dptr_8 = (uint8_t *)dev->device_buffer;
        uint64_t offset = addr / size;
        switch(size) {
            case 1:
                val = dptr_8[offset];
                break;
            case 2:
                val = dptr_16[offset];
                break;
            case 4:
                val = dptr_32[offset];
                break;
            case 8:
                val = dptr_64[offset];
                break;
            default:
                qemu_log_mask(LOG_GUEST_ERROR, "bar2 read:unsupported size:%d\n", size);
                break;
        }
    }

    return val;
}

/**
 * dw_axi_dmac_bar2_write: Callback for write operations
 *
 * Write to the memory region.
 * For now, it writes to reg0 regardless of the address.
 *
 * @opaque: opaque pointer that points to instantiated object
 * @addr: address being written (relative to the Memory Region)
 * @val: value to be written
 * @size: write size in bytes (1, 2, 4, or 8)
 */
static void dw_axi_dmac_bar2_write(void *opaque, hwaddr addr, uint64_t val,
                              unsigned size)
{
    DW_AXI_DMACDevice *dev = opaque;
    if (!dw_axi_dmac_bar2_valid_access(addr, size))
        return;

    if (addr > AXI_DMAC_REG_BASE && addr < AXI_DMAC_REG_BASE + AXI_DMAC_REG_SIZE) {
        dw_axi_dmac_reg_wr_ops(dev, addr - AXI_DMAC_REG_BASE, val, size);
        return;
    }

    // comm with peer
    if (dev->has_soc_backend) {
        exPktCmd cmd;
        cmd.type = EX_PKT_WR;
        cmd.addr = addr + dev->bar2_atu_base;
        cmd.length = size;
        cmd.data = val;

        int size_fifo = write(dev->tx_req_fd, (void *)&cmd, sizeof(cmd));
        if (size_fifo != sizeof(cmd))
            qemu_log_mask(LOG_GUEST_ERROR, "bar2 read:write req size:%d\n", size_fifo);

    } else {
        //printf( "bar2 write:addr = %lx size = %d, value = %lx\n", addr, size, val);
        uint64_t *dptr_64 = (uint64_t *)dev->device_buffer;
        uint32_t *dptr_32 = (uint32_t *)dev->device_buffer;
        uint16_t *dptr_16 = (uint16_t *)dev->device_buffer;
        uint8_t *dptr_8 = (uint8_t *)dev->device_buffer;
        uint64_t offset = addr / size;
        switch(size) {
            case 1:
                dptr_8[offset] = val;
                break;
            case 2:
                dptr_16[offset] = val;
                break;
            case 4:
                dptr_32[offset] = val;
                break;
            case 8:
                dptr_64[offset] = val;
                break;
            default:
                qemu_log_mask(LOG_GUEST_ERROR, "bar2 write:unsupported size:%d\n", size);
                break;
        }
    }
}

/* -----------------------------------------------------------------------------
 *  Public
 * -----------------------------------------------------------------------------
 */

/**
 * dw_axi_dmac_bar2_reset: bar2 reset
 *
 * As the bar2 block controls the device registers (reg),
 * we just clean them up here.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being used
 */
void dw_axi_dmac_bar2_reset(DW_AXI_DMACDevice *dev)
{

}

/**
 * dw_axi_dmac_bar2_init: bar2 initialization
 *
 * Initializes the bar2 block for the instantiated DW_AXI_DMACDevice object.
 * Note that we receive a pointer for a DW_AXI_DMACDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being initialized
 * @errp: pointer to indicate errors
 */
void dw_axi_dmac_bar2_init(DW_AXI_DMACDevice *dev, Error **errp)
{
    /* BAR 1 will have memory region described in bar2 (dw_axi_dmac_bar2_ops) */
    /* Keeping the BAR size as the page size of the guest */
    memory_region_init_io(&dev->bar2, OBJECT(dev), &dw_axi_dmac_bar2_ops, dev,
                          "dw_axi_dmac-bar2", DW_AXI_DMAC_HW_BAR2_END);
    dev->bar2.disable_reentrancy_guard = true;
    pci_register_bar(&dev->pci_dev, 2, PCI_BASE_ADDRESS_MEM_TYPE_64 | PCI_BASE_ADDRESS_MEM_PREFETCH,
                     &dev->bar2);

    if (dev->has_soc_backend) {
        if (dev->tx_req_fd_name) {
            dev->tx_req_fd = open(dev->tx_req_fd_name, O_RDWR, 0644);
            if (dev->tx_req_fd == -1) {
                printf("open fifo %s failed.\n", dev->tx_req_fd_name);
            }
        }
        if (dev->tx_resp_fd_name) {
            dev->tx_resp_fd = open(dev->tx_resp_fd_name, O_RDWR, 0644);
            if (dev->tx_resp_fd == -1) {
                printf("open fifo %s failed.\n", dev->tx_resp_fd_name);
            }
        }
    }
}

/**
 * dw_axi_dmac_bar0_fini: bar0 finalization
 *
 * Finalizes the bar0 block for the instantiated DW_AXI_DMACDevice object.
 * Note that we receive a pointer for a DW_AXI_DMACDevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_AXI_DMACDevice object being finalized
 */
void dw_axi_dmac_bar2_fini(DW_AXI_DMACDevice *dev)
{
    dw_axi_dmac_bar2_reset(dev);
    close(dev->tx_req_fd);
    close(dev->tx_resp_fd);
}

/**
 * dw_axi_dmac_bar0_ops: Memory region description
 *
 * Describes the operations and behavior (with callbacks)
 * of the device memory region dedicate for bar0.
 *
 */

/**
 * dw_axi_dmac_bar0_ops: Memory region description
 *
 * Describes the operations and behavior (with callbacks)
 * of the device memory region dedicate for bar0.
 *
 */
const MemoryRegionOps dw_axi_dmac_bar0_ops = {
    .read = dw_axi_dmac_bar0_read,
    .write = dw_axi_dmac_bar0_write,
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

const MemoryRegionOps dw_axi_dmac_bar2_ops = {
    .read = dw_axi_dmac_bar2_read,
    .write = dw_axi_dmac_bar2_write,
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
