/* mmio.h - Memory Mapped IO operations
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#ifndef PCIEMU_MMIO_H
#define PCIEMU_MMIO_H

#include "pciemu.h"

/* forward declaration (defined in pciemu.h) to avoid circular reference */
typedef struct PCIEMUDevice PCIEMUDevice;

void pciemu_bar0_reset(PCIEMUDevice *dev);

void pciemu_bar0_init(PCIEMUDevice *dev, Error **errp);

void pciemu_bar0_fini(PCIEMUDevice *dev);

void pciemu_bar2_reset(PCIEMUDevice *dev);

void pciemu_bar2_init(PCIEMUDevice *dev, Error **errp);

void pciemu_bar2_fini(PCIEMUDevice *dev);

extern const MemoryRegionOps pciemu_bar0_ops;
extern const MemoryRegionOps pciemu_bar2_ops;

typedef struct qemuMmioCmd {
    bool rw;
    int length;
    uint64_t addr;
    uint64_t data;
} qemuMmioCmd;

#endif /* PCIEMU_MMIO_H */
