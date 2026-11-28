# AmigaNext Vivado build (non-project mode)
#
#   cd vivado
#   vivado -mode batch -source build.tcl
#
# Output: build/amiganext.bit (copy to the SD card as /machines/amiga/core3.bit,
# see README).  Needs Vivado 2020.2 or newer (free Standard/WebPACK edition
# covers the XC7A35T).  Build the firmware first (fw/Makefile) or use the
# fw/build/fw.hex committed in the repository.

set part xc7a35tcsg324-2
set root [file normalize [file dirname [info script]]/..]
set out  [file normalize [file dirname [info script]]/build]
file mkdir $out

# ---- sources
set minimig [glob $root/rtl/minimig/*.v]
read_verilog $minimig
read_vhdl    $root/rtl/minimig/dpram.vhd
read_verilog -sv [list \
	$root/rtl/fx68k/fx68k.sv \
	$root/rtl/fx68k/fx68kAlu.sv \
	$root/rtl/fx68k/uaddrPla.sv ]
read_verilog [list \
	$root/next/amiganext_top.v \
	$root/next/amiganext_core.v \
	$root/next/clocks.v \
	$root/next/cpu68k.v \
	$root/next/sram_ctrl.v \
	$root/next/linedoubler.v \
	$root/next/hdmi_out.v \
	$root/next/host_ide.v \
	$root/next/next_io.v \
	$root/next/host_soc.v \
	$root/next/picorv32.v \
	$root/next/osd.v \
	$root/next/stubs.v \
	$root/next/denise_colortable_ram_mf.v ]
# HDMI packets (hdl-util/hdmi, MIT) and the transmitter
read_verilog -sv [glob $root/next/hdmi/*.sv]

# ROM/RAM images read with $readmem*: fx68k microcode and the firmware
foreach f [list $root/rtl/fx68k/microrom.mem $root/rtl/fx68k/nanorom.mem] { file copy -force $f $out/ }
if {[file exists $root/fw/build/fw.hex]} {
	file copy -force $root/fw/build/fw.hex $out/fw.hex
} else {
	file copy -force $root/fw/fw.hex $out/fw.hex
}
read_mem [list $out/microrom.mem $out/nanorom.mem $out/fw.hex]

read_xdc $root/vivado/amiganext_ks3.xdc

# Vivado looks for $readmem files relative to the run directory
cd $out

# ---- synthesis
synth_design -top amiganext_top -part $part -include_dirs [list $root/rtl/minimig $root/rtl/fx68k] \
	-flatten_hierarchy rebuilt -directive Default
write_checkpoint -force $out/post_synth.dcp
report_utilization -file $out/utilization_synth.rpt

# ---- implementation
opt_design
place_design
phys_opt_design
route_design
write_checkpoint -force $out/post_route.dcp
report_utilization    -file $out/utilization.rpt
report_timing_summary -file $out/timing.rpt -max_paths 20
report_drc            -file $out/drc.rpt

set wns [get_property SLACK [get_timing_paths -max_paths 1 -nworst 1 -setup]]
puts "AmigaNext: worst setup slack $wns ns"
if {$wns < 0} { puts "WARNING: timing not met, see build/timing.rpt" }

# ---- bitstream
set_property BITSTREAM.GENERAL.COMPRESS TRUE [current_design]
write_bitstream -force $out/amiganext.bit
puts "AmigaNext: wrote $out/amiganext.bit"
