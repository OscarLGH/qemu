/* irq.h - Interrupt Request operations
 *
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#ifndef DW_AXI_DMAC_IRQ_H
#define DW_AXI_DMAC_IRQ_H

#include "qemu/osdep.h"
#include "hw/pci/pci.h"

#define DW_AXI_DMAC_IRQ_MAX_VECTORS 64

#define DW_AXI_DMAC_HW_IRQ_VECTOR_START 0
#define DW_AXI_DMAC_HW_IRQ_VECTOR_END (DW_AXI_DMAC_IRQ_MAX_VECTORS-1)

/* forward declaration (defined in dw_axi_dmac.h) to avoid circular reference */
typedef struct DW_AXI_DMACDevice DW_AXI_DMACDevice;

/* defines a single MSIVector */
typedef struct MSIVector {
    DW_AXI_DMACDevice *dev;
    bool raised;
} MSIVector;

typedef struct IRQStatusMSI {
    MSIVector msi_vectors[DW_AXI_DMAC_IRQ_MAX_VECTORS];
} IRQStatusMSI;

typedef struct IRQStatusPin {
    /* our simple device has only one interrupt, a more complex one
     * would require us to track in some way which event caused the
     * interrupt. Thus, a bool type would not be appropriate.
     * We would probably need to use a masked scheme .
     */
    bool raised;
} IRQStatusPin;

/* IRQ status -> either msi or pin is being used */
typedef struct IRQStatus {
    union {
        IRQStatusMSI msi;
        IRQStatusPin pin;
    } status;
} IRQStatus;

void dw_axi_dmac_irq_raise(DW_AXI_DMACDevice *dev, unsigned int vector);

void dw_axi_dmac_irq_lower(DW_AXI_DMACDevice *dev, unsigned int vector);

void dw_axi_dmac_irq_reset(DW_AXI_DMACDevice *dev);

void dw_axi_dmac_irq_init(DW_AXI_DMACDevice *dev, Error **errp);

void dw_axi_dmac_irq_fini(DW_AXI_DMACDevice *dev);

void dw_axi_dmac_start_async_irq_listener(DW_AXI_DMACDevice *dev);

#endif /* DW_AXI_DMAC_IRQ_H */
