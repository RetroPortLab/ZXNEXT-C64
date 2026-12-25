// The C64 with the 16 MB REU's path to the Pi: c64_machine and NEXTAmiga's
// pi_bridge, the header's pins brought out for the bench's model of the Pi
// (which runs the real pi/piram.c).  Made by sim/reupi/build.sh's script.
module tb_reupi
(

	input         clk_sys,
	input         reset,
	input         ntsc,
	input         pause,

	// options
	input   [1:0] vic_variant,   // 0 656x, 1 856x, 2 early 856x
	input   [2:0] palette,
	input         cia_new,       // 8521
	input   [1:0] turbo_mode,
	input   [1:0] turbo_speed,
	input   [1:0] sid_ver,       // {right, left}: 8580
	input   [2:0] sid_mode,      // the second SID: 0 same address, 1 DE00, 2 D420, 3 D500, 4 DF00
	input         sid_digifix,
	input   [1:0] sid_filter,    // {right, left}: on


	input  [63:0] keys,          // the keyboard's matrix, 1 = pressed
	input         restore,       // the RESTORE key
	input   [6:0] joy_a, joy_b,
	input   [7:0] pot1, pot2, pot3, pot4,

	// picture
	output        hsync, vsync,
	output  [7:0] r, g, b,
	output [17:0] audio_l, audio_r,

	// the serial bus
	output        iec_data_o, iec_clk_o, iec_atn_o,
	input         iec_data_i, iec_clk_i,

	// the cartridge port: what the control CPU read from the .crt file
	input   [7:0] cart_id,       // the cartridge's type (255: none, 99: a GeoRAM)
	input         cart_exrom, cart_game,
	input         cart_loading,  // (its rise: the banks are forgotten)
	input         cart_bank_wr,  // one clock: a CHIP packet,
	input   [7:0] cart_bank_num, //   its bank,
	input   [7:0] cart_bank_addr,//   where it is in the cartridge's 1 MB, in 8 KB,
	input         cart_bank_hi,  //   at A000 or E000 (else 8000),
	input         cart_bank_16k, //   16 KB long
	input         cart_button,   // the freeze button
	input   [1:0] digimax,       // a DigiMax (four 8-bit DACs): 0 none, 1 at DE00, 2 at DF00
	output     [8:0] dac_l, dac_r,
	// the user port's parallel lines (the drive's parallel cable)
	output  [7:0] user_pb_o,
	input   [7:0] user_pb_i,
	output        user_pc2_n,
	input         user_flag2_n,
	// the 6581's filter: [1:0], [3:2] each SID's curve (0 the usual one); an offset to its cutoff
	input   [3:0] sid_cfg,
	input  [12:0] sid_fc_off,
	input   [1:0] reu_cfg,       // a REU in the port (with no cartridge): 0 none, 1 512 KB, 2 2 MB, 3 16 MB on the Pi
	// (0.11) the 16 MB REU's memory: a byte at a time, toggle handshake (next/pi_bridge.v)

	// tape
	output        cass_motor, cass_write,
	input         cass_sense, cass_read,

	// the other half of the SRAM's time
	input         host_req,      // held until host_ack
	input         host_we,
	input  [20:0] host_a,        // words
	input  [15:0] host_d,
	input   [1:0] host_be,
	output     [15:0] host_q,
	output        host_ack,  // one clock: done (host_q has the word)

	// the drive's (rtl/c1541/c1541_next.sv)
	input         drv_req,       // held until drv_ack
	input         drv_we,
	input  [19:0] drv_a,         // bytes
	input   [7:0] drv_d,
	output     [7:0] drv_q,
	output        drv_ack,

	output     [20:0] sram_a,
	output     [15:0] sram_dout,
	output     [15:0] sram_drive,  // (a copy for each pin: each goes in its I/O block)
	input  [15:0] sram_din,
	output        sram_oe_n,
	output        sram_we_n,
	output        sram_ub_n,
	output        sram_lb_n,
	input         pi_enable,
	output        pi_present, pi_big,
	input  [27:0] pi_in,
	output [27:0] pi_out, pi_oe
);
wire        pi_req_t, pi_ack_t, pi_we;
wire [23:0] pi_a;
wire  [7:0] pi_d;
wire [15:0] pi_q;
c64_machine m (.*);
pi_bridge bridge
(
	.clk(clk_sys), .reset(reset),
	.req_t(pi_req_t), .ack_t(pi_ack_t), .addr({2'b00, pi_a[23:1]}), .we(pi_we), .u_n(pi_a[0]), .l_n(~pi_a[0]),
	.wdata({pi_d, pi_d}), .fetch(1'b0), .rdata(pi_q),
	.enable(pi_enable), .setup_n(4'd9), .latch_n(4'd9), .present(pi_present), .big(pi_big),
	.pg_en(1'b0), .gap(4'd0), .pg_on(), .s_req(), .s_ack(1'b0), .s_addr(), .s_we(), .s_u_n(), .s_l_n(), .s_wdata(), .s_rdata(16'd0),
	.pi_in(pi_in), .pi_out(pi_out), .pi_oe(pi_oe)
);
endmodule
