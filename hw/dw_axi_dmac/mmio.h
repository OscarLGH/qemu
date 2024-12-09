/* mmio.h - Memory Mapped IO operations
 *
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#ifndef DW_AXI_DMAC_MMIO_H
#define DW_AXI_DMAC_MMIO_H

#include "dw_axi_dmac.h"

/* forward declaration (defined in dw_axi_dmac.h) to avoid circular reference */
typedef struct DW_AXI_DMACDevice DW_AXI_DMACDevice;

void dw_axi_dmac_bar0_reset(DW_AXI_DMACDevice *dev);

void dw_axi_dmac_bar0_init(DW_AXI_DMACDevice *dev, Error **errp);

void dw_axi_dmac_bar0_fini(DW_AXI_DMACDevice *dev);

void dw_axi_dmac_bar2_reset(DW_AXI_DMACDevice *dev);

void dw_axi_dmac_bar2_init(DW_AXI_DMACDevice *dev, Error **errp);

void dw_axi_dmac_bar2_fini(DW_AXI_DMACDevice *dev);

extern const MemoryRegionOps dw_axi_dmac_bar0_ops;
extern const MemoryRegionOps dw_axi_dmac_bar2_ops;

#endif /* DW_AXI_DMAC_MMIO_H */
