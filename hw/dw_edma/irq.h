/* irq.h - Interrupt Request operations
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#ifndef DW_EDMA_IRQ_H
#define DW_EDMA_IRQ_H

#include "qemu/osdep.h"
#include "hw/pci/pci.h"

#define DW_EDMA_IRQ_MAX_VECTORS 64

/* forward declaration (defined in dw_edma.h) to avoid circular reference */
typedef struct DW_EDMADevice DW_EDMADevice;

/* defines a single MSIVector */
typedef struct MSIVector {
    DW_EDMADevice *dev;
    bool raised;
} MSIVector;

typedef struct IRQStatusMSI {
    MSIVector msi_vectors[DW_EDMA_IRQ_MAX_VECTORS];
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

void dw_edma_irq_raise(DW_EDMADevice *dev, unsigned int vector);

void dw_edma_irq_lower(DW_EDMADevice *dev, unsigned int vector);

void dw_edma_irq_reset(DW_EDMADevice *dev);

void dw_edma_irq_init(DW_EDMADevice *dev, Error **errp);

void dw_edma_irq_fini(DW_EDMADevice *dev);

void start_async_irq_listener(DW_EDMADevice *dev);

#endif /* DW_EDMA_IRQ_H */
