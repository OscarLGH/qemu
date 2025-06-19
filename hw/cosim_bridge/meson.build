cosim_bridge_ss = ss.source_set()
cosim_bridge_ss.add(files(
    'cosim_bridge.c',
))

system_ss.add_all(when: 'CONFIG_COSIM_BRIDGE', if_true: cosim_bridge_ss)
