dw_axidmac_ss = ss.source_set()
dw_axidmac_ss.add(files(
    'dma.c',
    'irq.c',
    'mmio.c',
    'dw_axi_dmac.c',
))

system_ss.add_all(when: 'CONFIG_DW_AXI_DMAC', if_true: dw_axidmac_ss)
