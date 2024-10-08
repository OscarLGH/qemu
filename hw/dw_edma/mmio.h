/* mmio.h - Memory Mapped IO operations
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#ifndef DW_EDMA_MMIO_H
#define DW_EDMA_MMIO_H

#include "dw_edma.h"

/* forward declaration (defined in dw_edma.h) to avoid circular reference */
typedef struct DW_EDMADevice DW_EDMADevice;

void dw_edma_bar0_reset(DW_EDMADevice *dev);

void dw_edma_bar0_init(DW_EDMADevice *dev, Error **errp);

void dw_edma_bar0_fini(DW_EDMADevice *dev);

void dw_edma_bar2_reset(DW_EDMADevice *dev);

void dw_edma_bar2_init(DW_EDMADevice *dev, Error **errp);

void dw_edma_bar2_fini(DW_EDMADevice *dev);

extern const MemoryRegionOps dw_edma_bar0_ops;
extern const MemoryRegionOps dw_edma_bar2_ops;

typedef struct qemuMmioCmd {
    bool rw;
    int length;
    uint64_t addr;
    uint64_t data;
} qemuMmioCmd;

#endif /* DW_EDMA_MMIO_H */
