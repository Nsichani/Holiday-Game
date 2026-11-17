# Draft Quartus Standard Edition Platform Designer custom component.
# NOT integrated with existing team's .qsys. Verify interface assignments.
package require -exact qsys 17.1
set_module_property NAME gfx_rect_accel
set_module_property DISPLAY_NAME "ENEB454 RGB332 Rectangle Accelerator"
set_module_property VERSION 1.0
set_module_property GROUP "ENEB454"
set_module_property INSTANTIATE_IN_SYSTEM_MODULE true
set_module_property EDITABLE true
set_module_property OPAQUE_ADDRESS_MAP true
add_fileset synthesis_fileset QUARTUS_SYNTH
set_fileset_property synthesis_fileset TOP_LEVEL gfx_rect_accel
add_fileset_file gfx_rect_accel.v VERILOG PATH gfx_rect_accel.v

add_interface clock clock end
set_interface_property clock clockRate 0
add_interface_port clock clk clk Input 1
add_interface reset reset end
set_interface_property reset associatedClock clock
add_interface_port reset reset_n reset_n Input 1

add_interface control avalon slave
set_interface_property control associatedClock clock
set_interface_property control associatedReset reset
set_interface_property control addressUnits WORDS
set_interface_property control readLatency 0
add_interface_port control avs_address address Input 4
add_interface_port control avs_read read Input 1
add_interface_port control avs_readdata readdata Output 32
add_interface_port control avs_write write Input 1
add_interface_port control avs_writedata writedata Input 32

add_interface memory avalon master
set_interface_property memory associatedClock clock
set_interface_property memory associatedReset reset
set_interface_property memory addressUnits SYMBOLS
add_interface_port memory avm_address address Output 32
add_interface_port memory avm_write write Output 1
add_interface_port memory avm_writedata writedata Output 32
add_interface_port memory avm_byteenable byteenable Output 4
add_interface_port memory avm_waitrequest waitrequest Input 1
