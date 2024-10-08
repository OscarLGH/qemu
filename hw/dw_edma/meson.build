dw_edma_ss = ss.source_set()
dw_edma_ss.add(files(
    'dma.c',
    'irq.c',
    'mmio.c',
    'dw_edma.c',
))

system_ss.add_all(when: 'CONFIG_DW_EDMA', if_true: dw_edma_ss)
