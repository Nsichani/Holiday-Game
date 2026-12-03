create_clock -name FPGA_CLK1_50 -period 20.000 [get_ports FPGA_CLK1_50]
derive_pll_clocks
derive_clock_uncertainty
# Only cut the asynchronous input of the explicit two-flop synchronizers.
set_false_path -to [get_registers {*|gfx_batch:batch|request_meta *|gfx_batch:batch|active_meta *|gfx_batch:batch|reset_meta *|gfx_batch:batch|ack_meta *|gfx_batch:batch|front_meta}]
