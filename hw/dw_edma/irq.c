/* irq.c - Interrupt Request operations
 *
 * Copyright (c) 2023 Luiz Henrique Suraty Filho <luiz-dev@suraty.com>
 *
 * SPDX-License-Identifier: GPL-2.0
 *
 */

#include "qemu/osdep.h"
#include "qemu/log.h"
#include "hw/pci/msix.h"
#include "dw_edma.h"
#include "irq.h"

#include "qemu/osdep.h"
#include "qemu/thread.h"
#include "qemu/main-loop.h"
#include "qapi/error.h"
#include <fcntl.h>
#include <unistd.h>

/* -----------------------------------------------------------------------------
 *  Private
 * -----------------------------------------------------------------------------
 */

/**
 * dw_edma_irq_init_msix: IRQ initialization in MSI mode
 *
 * Initialize the prefered MSI mode if the host is able to handle MSI.
 *
 * @dev: Instance of DW_EDMADevice object being initialized
 * @errp: pointer to indicate errors
 */
static inline void dw_edma_irq_init_msix(DW_EDMADevice *dev, Error **errp)
{
    if(msix_init(&dev->pci_dev, 64, &dev->bar0, 0, 0x2000, &dev->bar0, 0, 0x3000, 0x80, errp)) {
        qemu_log_mask(LOG_GUEST_ERROR, "MSIX Init Error\n");
        return;
    }

    for (int i = 0; i < 64; i++) {
        msix_vector_use(&dev->pci_dev, i);
    }
}

/**
 * dw_edma_irq_init_intx: IRQ initialization in PIN-IRQ mode
 *
 * Use classic PIN-IRQ assertion mode in case the host is not able
 * to handle MSI. This is disabled automatically by msi_init() if
 * MSI initialization was successful.
 *
 * 0 <= irq_num <= 3, with INTA = 0, INTB = 1, INTC = 2, INTD = 3
 *
 * However, when using pci_set_irq, QEMU calls pci_intx, which
 * performs the following to get the INTX :
 *   pci_get_byte(pci_dev->config + PCI_INTERRUPT_PIN) - 1;
 *
 * Thus, we need to add 1 to whatever INTX we decide to use.
 *
 * @dev: Instance of DW_EDMADevice object being initialized
 * @errp: pointer to indicate errors
 */
static inline void dw_edma_irq_init_intx(DW_EDMADevice *dev, Error **errp)
{
    uint8_t *pci_conf = dev->pci_dev.config;
    pci_config_set_interrupt_pin(pci_conf, DW_EDMA_HW_IRQ_INTX + 1);
}

/**
 * dw_edma_irq_raise_intx: Raise the IRQ if MSI is disabled
 *
 * @dev: Instance of DW_EDMADevice object
 */
static inline void dw_edma_irq_raise_intx(DW_EDMADevice *dev)
{
    dev->irq.status.pin.raised = true;
    pci_set_irq(&dev->pci_dev, 1);
}

/**
 * dw_edma_irq_raise_msix: Raise the IRQ if MSI is enabled
 *
 * @dev: Instance of DW_EDMADevice object
 * @vector: the IRQ vector being raised
 */
static inline void dw_edma_irq_raise_msix(DW_EDMADevice *dev, unsigned int vector)
{
    if (vector >= DW_EDMA_IRQ_MAX_VECTORS)
        return;
    //MSIVector *msi_vector = &dev->irq.status.msi.msi_vectors[vector];

    //msi_vector->raised = true;
    msix_notify(&dev->pci_dev, vector);
}

/**
 * dw_edma_irq_lower_intx: Lower the IRQ if MSI is disabled
 *
 * @dev: Instance of DW_EDMADevice object
 */
static inline void dw_edma_irq_lower_intx(DW_EDMADevice *dev)
{
    dev->irq.status.pin.raised = false;
    pci_set_irq(&dev->pci_dev, 0);
}

/**
 * dw_edma_irq_lower_msix: Lower the IRQ if MSI is enabled
 *
 * @dev: Instance of DW_EDMADevice object
 * @vector: the IRQ vector being lowered
 */
static inline void dw_edma_irq_lower_msix(DW_EDMADevice *dev, unsigned int vector)
{
    if (vector >= DW_EDMA_IRQ_MAX_VECTORS)
        return;
    MSIVector *msi_vector = &dev->irq.status.msi.msi_vectors[vector];
    //if (!msi_vector->raised)
    //    return;
    msi_vector->raised = false;
}

/* -----------------------------------------------------------------------------
 *  Public
 * -----------------------------------------------------------------------------
 */

/**
 * dw_edma_irq_raise: Raise the IRQ
 *
 * Used to raise an interrupt.
 *
 * @dev: Instance of DW_EDMADevice object being used
 * @vector: the IRQ vector being raised
 */
void dw_edma_irq_raise(DW_EDMADevice *dev, unsigned int vector)
{
    /* If no MSI available on host, we should fallback to pin IRQ assertion */
    if (!msix_enabled(&dev->pci_dev)) {
        dw_edma_irq_raise_intx(dev);
        return;
    }
    /* MSI is available */
    dw_edma_irq_raise_msix(dev, vector);
}

/**
 * dw_edma_irq_lower: Lower the IRQ
 *
 * Used to receive the ACK from the kernel module (device driver).
 *
 * @dev: Instance of DW_EDMADevice object being used
 * @vector: the IRQ vector being lowered
 */
void dw_edma_irq_lower(DW_EDMADevice *dev, unsigned int vector)
{
    /* If no MSI available on host, we should fallback to pin IRQ assertion */
    if (!msix_enabled(&dev->pci_dev)) {
        dw_edma_irq_lower_intx(dev);
        return;
    }
    /* MSI is available */
    dw_edma_irq_lower_msix(dev, vector);
}

/**
 * dw_edma_irq_reset: IRQ reset
 *
 * Basically resets (lowers) all IRQ vectors
 *
 * @dev: Instance of DW_EDMADevice object being reset
 */
void dw_edma_irq_reset(DW_EDMADevice *dev)
{
    for (int i = DW_EDMA_HW_IRQ_VECTOR_START; i <= DW_EDMA_HW_IRQ_VECTOR_END; ++i)
        dw_edma_irq_lower(dev, i);
}


static void pipe_read_event(void *opaque)
{
    DW_EDMADevice *dev = opaque;
    int fd = dev->rx_req_fd;
    exPktCmd cmd;
    ssize_t n = read(fd, (char *)&cmd, sizeof(cmd));

    if (n > 0) {
        if (cmd.type == EX_PKT_IRQ)
            dw_edma_irq_raise((DW_EDMADevice *)opaque, cmd.data);
        //printf("trigger interrupt:%x\n", buf[0]);
    } else if (n == 0) {
        qemu_set_fd_handler(fd, NULL, NULL, NULL);
        close(fd);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
        perror("read");
        qemu_set_fd_handler(fd, NULL, NULL, NULL);
        close(fd);
    }
}

void start_async_irq_listener(DW_EDMADevice *dev)
{
    if (dev->has_soc_backend) {
        dev->rx_req_fd = open(dev->rx_req_fd_name, O_RDWR, 0644);
        if (dev->rx_req_fd < 0) {
            fprintf(stderr, "Failed to open pipe: %s\n", dev->rx_req_fd_name);
            return;
        }
    } else {
        return;
    }

    //AioContext *aio_context = qemu_get_aio_context();
    qemu_set_fd_handler(dev->rx_req_fd, pipe_read_event, NULL, (void *)dev);
}

/**
 * dw_edma_irq_init: IRQ initialization
 *
 * Initializes the IRQ block for the instantiated DW_EDMADevice object.
 * Note that we receive a pointer for a DW_EDMADevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_EDMADevice object being initialized
 * @errp: pointer to indicate errors
 */
void dw_edma_irq_init(DW_EDMADevice *dev, Error **errp)
{
    /* configure line based interrupt if fallback is needed */
    dw_edma_irq_init_intx(dev, errp);
    /* try to confingure MSI based interrupt (preferred) */
    dw_edma_irq_init_msix(dev, errp);

    start_async_irq_listener(dev);
}

/**
 * dw_edma_irq_fini: IRQ finalization
 *
 * Finalizes the IRQ block for the instantiated DW_EDMADevice object.
 * Note that we receive a pointer for a DW_EDMADevice, but, due to the OOP hack
 * done by the QEMU Object Model, we can easily get the parent PCIDevice.
 *
 * @dev: Instance of DW_EDMADevice object being finalized
 */
void dw_edma_irq_fini(DW_EDMADevice *dev)
{
    dw_edma_irq_reset(dev);
    msix_uninit(&dev->pci_dev, &dev->bar0, &dev->bar0);
}
