// for tools/elab_check.py: the VHDL C64 as a black box
module c64_ports(input clk32, reset_n, pause, input [20:0] rtc, output pause_out, input [63:0] keys, output [15:0] ramAddr, input [7:0] ramDin, output [7:0] ramDout, output ramCE, ramWE,
 output [1:0] rom_sel, output [4:0] cyc, output io_cycle, ext_cycle, refresh, input cia_mode, input [1:0] turbo_mode, turbo_speed, vic_variant, input ntscMode, output hsync, vsync, input [2:0] palette, output [7:0] r, g, b,
 input game, exrom, io_rom, io_ext, input [7:0] io_data, input irq_n, nmi_n, output nmi_ack, romL, romH, UMAXromH, IOE, IOF,
 input dma_req, output dma_cycle, input [15:0] dma_addr, input [7:0] dma_dout, output [7:0] dma_din, input dma_we, irq_ext_n,
 input [6:0] joyA, joyB, input [7:0] pot1, pot2, pot3, pot4, output [17:0] audio_l, audio_r, input [1:0] sid_filter, sid_ver, input [2:0] sid_mode, input [3:0] sid_cfg, input [12:0] sid_fc_off_l, sid_fc_off_r,
 input sid_ld_clk, input [11:0] sid_ld_addr, input [15:0] sid_ld_data, input sid_ld_wr, sid_digifix, input [7:0] pb_i, output [7:0] pb_o, input pa2_i, output pa2_o, pc2_n_o, input flag2_n_i, sp2_i, output sp2_o, input sp1_i, output sp1_o,
 input cnt2_i, output cnt2_o, input cnt1_i, output cnt1_o, iec_data_o, input iec_data_i, output iec_clk_o, input iec_clk_i, output iec_atn_o, cass_motor, cass_write, input cass_sense, cass_read); endmodule
// the drive's VHDL parts (its 6502 and its VIAs) as black boxes
module c1541_cpu(input clk, res_n, enable, irq_n, so_n, output r_w_n, output [15:0] a, input [7:0] din, output [7:0] dout); endmodule
module iecdrv_via6522(input clock, rising, falling, reset, input [3:0] addr, input wen, ren, input [7:0] data_in, output [7:0] data_out, output phi2_ref,
 output [7:0] port_a_o, port_a_t, input [7:0] port_a_i, output [7:0] port_b_o, port_b_t, input [7:0] port_b_i, input ca1_i, output ca2_o, input ca2_i, output ca2_t,
 output cb1_o, input cb1_i, output cb1_t, output cb2_o, input cb2_i, output cb2_t, output irq); endmodule
