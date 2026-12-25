# NEXTC64 Vivado build (non-project mode)
#
#   Vivado Tcl Shell:   cd C:/RetroPortLab/NextCores/NEXTC64/nextc64/vivado
#                       source build.tcl
#   Command Prompt:     vivado -mode batch -source build.tcl
#
# Output: build/nextc64.bit.  The menu firmware comes ready-built
# (fw/hex/fw_?.hex); a newer fw/build/fw_?.hex from your own build is used
# instead.
#
# The version: VERSION (one line, e.g. 0.1) is the only place it is kept.
# From it: the .bit's UserID (corever 1.1: 0.1 -> 0x00010000, decimal digit
# pairs), core.cfg's name, and the firmware's VERSION (fw/version.h, made by
# the firmware build; the hex files are checked here).  (0.8) The Tcl for it
# is the Next cores' shared one, NextCores/tools_misc/corever, or this
# repository's copy, tools/make_version.tcl.

set start_dir [pwd]
catch {close_design -quiet}
catch {close_project -quiet}
set part xc7a35tcsg324-2
set root [file normalize [file dirname [info script]]/..]
set out  [file normalize [file dirname [info script]]/build]
set name nextc64
puts "NEXTC64: Commodore 64 build"
file mkdir $out

# ---- the version (and no lower than release/last_version.txt)
set mvtcl [file normalize $root/../../tools_misc/corever/make_version.tcl]
if {![file exists $mvtcl]} { set mvtcl $root/tools/make_version.tcl }
source $mvtcl
set ver [nextcore_version $root]
set cfgfile $root/sdcard/machines/nextc64/core.cfg
set fh [open $cfgfile r]; fconfigure $fh -translation binary; set cfgtxt [read $fh]; close $fh
regsub -line {^name=[^\r\n]*} $cfgtxt "name=NEXTC64 $ver" newtxt
if {$newtxt ne $cfgtxt} {
	set fh [open $cfgfile w]; fconfigure $fh -translation binary; puts -nonewline $fh $newtxt; close $fh
}

# ---- sources: the C64 (rtl/) and the shell (next/)
set rtl $root/rtl
read_vhdl -vhdl2008 [list $rtl/t65/T65_Pack.vhd $rtl/t65/T65_ALU.vhd $rtl/t65/T65_MCode.vhd $rtl/t65/T65.vhd]
read_vhdl -vhdl2008 [list $rtl/c64/spram.vhd $rtl/c64/cpu_6510.vhd $rtl/c64/fpga64_rgbcolor.vhd $rtl/c64/c64_matrix.vhd \
	$rtl/c64/fpga64_buslogic.vhd $rtl/c64/video_vicII_656x.vhd $rtl/c64/fpga64_sid_iec.vhd $rtl/c64/c64_ports.vhd]
read_verilog -sv [lsort [glob $rtl/sid/*.sv]]
read_vhdl -vhdl2008 [list $rtl/c1541/c1541_cpu.vhd $rtl/c1541/iecdrv_via6522.vhd]
read_verilog -sv [list $rtl/c1541/lfsr.v $rtl/c1541/c1541_direct_gcr.sv $rtl/c1541/c1541_logic.sv $rtl/c1541/c1541_next.sv]
read_verilog -sv [list $rtl/c64/mos6526.v $rtl/c64/c1351.v $rtl/c64/cartridge.v $rtl/c64/am29f040.sv $rtl/c64/c1530.sv $rtl/c64/reu.v {*}[lsort [glob $rtl/jtopl/*.v]] $rtl/c64_machine.sv $root/next/c64next_core.sv]
read_verilog [list \
	$root/next/c64next_top.v \
	$root/next/clocks_c64.v \
	$root/next/video_c64.v \
	$root/next/next_io.v \
	$root/next/host_soc.v \
	$root/next/pi_bridge.v \
	$root/next/picorv32.v \
	$root/next/osd.v ]
read_verilog -sv [glob $root/next/hdmi/*.sv]
# the firmware: 18 block RAMs of 1K words, fw_a.hex ... (the newer of a
# local fw/build and the committed fw/hex copy)
set fwdir $root/fw/hex
if {[file exists $root/fw/build/fw_a.hex] && [file mtime $root/fw/build/fw_a.hex] > [file mtime $fwdir/fw_a.hex]} {
	set fwdir $root/fw/build
}
puts "firmware: $fwdir/fw_*.hex"
nextcore_check_fw [glob $fwdir/fw_?.hex] "NEXTC64 $ver"
set mems [list]
foreach f [glob $fwdir/fw_?.hex] { file copy -force $f $out/; lappend mems $out/[file tail $f] }
read_mem $mems

read_xdc $root/vivado/nextc64_ks3.xdc

cd $out

# ---- synthesis
synth_design -top c64next_top -part $part -flatten_hierarchy rebuilt -directive Default -include_dirs [list $rtl]
write_checkpoint -force $out/post_synth.dcp
report_utilization -file $out/utilization_synth.rpt
report_utilization -hierarchical -hierarchical_depth 4 -file $out/utilization_synth_hier.rpt

# ---- implementation
opt_design
place_design
phys_opt_design
route_design
write_checkpoint -force $out/post_route.dcp
report_utilization    -file $out/utilization.rpt
report_utilization -hierarchical -hierarchical_depth 4 -file $out/utilization_hier.rpt
report_timing_summary -file $out/timing.rpt -max_paths 20
report_drc            -file $out/drc.rpt

set wns [get_property SLACK [get_timing_paths -max_paths 1 -nworst 1 -setup]]
puts "NEXTC64: worst setup slack $wns ns"
if {$wns < 0} { puts "WARNING: timing not met, see build/timing.rpt" }

# ---- bitstream (the version in the UserID: corever 1.1)
set_property BITSTREAM.GENERAL.COMPRESS TRUE [current_design]
nextcore_set_userid $ver $out
write_bitstream -force $out/$name.bit
puts "NEXTC64: wrote $out/$name.bit (version $ver)"
close_design -quiet

cd $start_dir
