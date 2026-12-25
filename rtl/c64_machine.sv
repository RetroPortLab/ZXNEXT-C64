// NEXTC64: the C64 (MiSTer's, from Peter Wendrich's FPGA64) and the SRAM.
//
// clk_sys is 32 times the 6510's clock: 31.5 MHz (PAL, 27 x 7 / 6) or
// 32.727 MHz (NTSC, 27 x 40 / 33).  The machine asks for memory only in
// clocks 0, 4, 8 ... of each 32 (the VIC-II's fetch at 12, the 6510's at 16,
// 20, 24 and 28 with turbo, at 28 without), so:
//   clocks 0-1 of every four: the C64's access, if it wants one
//   clocks 2-3: everyone else's: the drive's (drv_*, a byte at a time; it
//   goes first) and the control CPU's (host_*); the REU will share it
// An access has its address for two clocks and a read's data is taken at the
// end of the first (30 ns after the address: the SRAM needs 10); a write's WE is low from the middle of the first to the middle of the
// second, and the data stands for both.  Block RAM is left for the machine; there is no clk_mem.
//
// SRAM map (bytes; words are little-endian):
//   0x000000  the C64's 64 KB           0x010000  BASIC 8 KB, KERNAL 8 KB
//   0x014000  character ROM 4 KB        0x018000  drive ROM, up to 32 KB
//   0x020000  the disk, 8 KB a half track 0x0F0000  a cartridge's RAM, 64 KB
//   0x100000  cartridge, 1 MB           0x200000  REU or GeoRAM, 2 MB
//
// (0.7) The cartridge port has MiSTer's cartridge.v in it.  That stands
// between the C64 and its memory as it does there: it turns the C64's
// address into one in its own map (C64 0, cartridge RAM 0x010000, ROM banks
// 0x200000, GeoRAM 0xC00000), which is turned into the SRAM's here.  Its own
// accesses (I/O 1 and 2 at clock 16, an EasyFlash's flash at clock 4) fall on
// the C64's clocks.
//
// (0.9) MiSTer's REU (reu.v) beside it: its memory is the SRAM's 2 MB from
// 0x200000, reached at clock 4 of the 32 while it has the C64 stopped (the
// EasyFlash's clock, but the two are never in the port together).
//
// GPL-3.0 (Tyke / Retro Port Lab)
module c64_machine
(
	input         clk_sys,
	input         reset,
	input         ntsc,
	input         pause,
	input  [20:0] rtc,           // (0.13) the CIAs' time of day at reset: [20] there is one, [19] PM, [18:14] hour, [13:7] minutes, [6:0] seconds (BCD)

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
	// (0.13) a Sound Expander: an OPL2 (YM3812; jotego's jtopl2, as NEXTDOSVAULT's) at DF40 (register),
	// DF50 (data) and DF60 (status, read)
	input         opl_en,
	output signed [15:0] opl_snd,
	input   [1:0] digimax,       // a DigiMax (four 8-bit DACs): 0 none, 1 at DE00, 2 at DF00
	output reg [8:0] dac_l = 0, dac_r = 0,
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
	output reg        pi_req_t = 0,
	input             pi_ack_t,
	output     [23:0] pi_a,
	output            pi_we,
	output      [7:0] pi_d,
	input      [15:0] pi_q,

	// tape
	output        cass_motor, cass_write,
	input         cass_sense, cass_read,

	// the other half of the SRAM's time
	input         host_req,      // held until host_ack
	input         host_we,
	input  [20:0] host_a,        // words
	input  [15:0] host_d,
	input   [1:0] host_be,
	output reg [15:0] host_q = 0,
	output reg    host_ack = 0,  // one clock: done (host_q has the word)

	// the drive's (rtl/c1541/c1541_next.sv)
	input         drv_req,       // held until drv_ack
	input         drv_we,
	input  [19:0] drv_a,         // bytes
	input   [7:0] drv_d,
	output reg [7:0] drv_q = 0,
	output reg    drv_ack = 0,

	output reg [20:0] sram_a = 0,
	output reg [15:0] sram_dout = 0,
	(* dont_touch = "true" *)
	output reg [15:0] sram_drive = 0,  // (a copy for each pin: each goes in its I/O block)
	input  [15:0] sram_din,
	output reg    sram_oe_n = 1,
	output reg    sram_we_n = 1,
	output reg    sram_ub_n = 0,
	output reg    sram_lb_n = 0
);

wire [15:0] ram_a;
wire  [7:0] ram_d;
wire        ram_ce, ram_we;
wire  [1:0] rom_sel;
wire  [4:0] cyc;
wire        game, exrom, io_rom, cart_oe, cart_nmi, nmi_ack, romL, romH, umax_romh, ioe, iof, x_ce, x_we;
wire  [7:0] cart_io, cart_q, x_d;
wire [24:0] x_a;
wire        ext_cycle, dma_req, dma_cycle, dma_we, reu_we, reu_irq;
wire [15:0] dma_addr;
wire  [7:0] dma_dout, dma_din, reu_d, reu_q;
wire [24:0] reu_a;
reg   [7:0] ram_q = 0;

c64_ports c64
(
	.clk32(clk_sys), .reset_n(~reset), .pause(pause), .pause_out(), .rtc(rtc),
	.keys(keys),
	.ramAddr(ram_a), .ramDin(cart_q), .ramDout(ram_d), .ramCE(ram_ce), .ramWE(ram_we), .rom_sel(rom_sel), .cyc(cyc),
	.io_cycle(), .ext_cycle(ext_cycle), .refresh(),
	.cia_mode(cia_new), .turbo_mode(turbo_mode), .turbo_speed(turbo_speed),
	.vic_variant(vic_variant), .ntscMode(ntsc), .hsync(hsync), .vsync(vsync), .palette(palette), .r(r), .g(g), .b(b),
	.game(game), .exrom(exrom), .io_rom(io_rom), .io_ext(cart_oe | reu_oe | opl_oe), .io_data(cart_oe ? cart_io : opl_oe ? opl_q : reu_q), .irq_n(1'b1), .nmi_n(~(restore | cart_nmi)), .nmi_ack(nmi_ack),
	.romL(romL), .romH(romH), .UMAXromH(umax_romh), .IOE(ioe), .IOF(iof),
	.dma_req(dma_req), .dma_cycle(dma_cycle), .dma_addr(dma_addr), .dma_dout(dma_dout), .dma_din(dma_din), .dma_we(dma_we), .irq_ext_n(~reu_irq),
	.joyA(joy_a), .joyB(joy_b), .pot1(pot1), .pot2(pot2), .pot3(pot3), .pot4(pot4),
	.audio_l(audio_l), .audio_r(audio_r), .sid_filter(sid_filter), .sid_ver(sid_ver), .sid_mode(sid_mode), .sid_cfg(sid_cfg),
	.sid_fc_off_l(sid_fc_off), .sid_fc_off_r(sid_fc_off), .sid_ld_clk(clk_sys), .sid_ld_addr(12'd0), .sid_ld_data(16'd0), .sid_ld_wr(1'b0),
	.sid_digifix(sid_digifix),
	.pb_i(user_pb_i), .pb_o(user_pb_o), .pa2_i(1'b1), .pa2_o(), .pc2_n_o(user_pc2_n), .flag2_n_i(user_flag2_n), .sp2_i(1'b1), .sp2_o(), .sp1_i(1'b1), .sp1_o(),
	.cnt2_i(1'b1), .cnt2_o(), .cnt1_i(1'b1), .cnt1_o(),
	.iec_data_o(iec_data_o), .iec_data_i(iec_data_i), .iec_clk_o(iec_clk_o), .iec_clk_i(iec_clk_i), .iec_atn_o(iec_atn_o),
	.cass_motor(cass_motor), .cass_write(cass_write), .cass_sense(cass_sense), .cass_read(cass_read)
);

cartridge cartridge
(
	.clk32(clk_sys), .reset_n(~reset),
	.cart_loading(cart_loading), .cart_id(cart_id), .cart_exrom(cart_exrom), .cart_game(cart_game),
	.cart_bank_hi(cart_bank_hi), .cart_bank_16k(cart_bank_16k), .cart_bank_num(cart_bank_num), .cart_bank_addr(cart_bank_addr),
	.cart_bank_wr(cart_bank_wr), .cart_boot(1'b1),
	.exrom(exrom), .game(game),
	.romL(romL), .romH(romH), .UMAXromH(umax_romh), .IOE(ioe), .IOF(iof),
	.mem_write(ram_we), .mem_ce(ram_ce), .mem_ce_out(x_ce), .mem_write_out(x_we),
	.mem_in(ram_q), .mem_out(x_d), .mem_addr(x_a), .mem_req(), .mem_cycle(cyc[4:2] == 3'd1),
	.IO_rom(io_rom), .IO_rd(cart_oe), .IO_data(cart_io),
	.addr_in(ram_a), .data_in(ram_d), .data_out(cart_q),
	.freeze_key(cart_button), .mod_key(1'b0), .nmi(cart_nmi), .nmi_ack(nmi_ack)
);

// (0.13) the Sound Expander's OPL2.  Its clock is 3.58 MHz, as an enable:
// 7447 / 65536 of 31.5 MHz (PAL), 7168 / 65536 of 32.727 MHz (NTSC).
wire        opl_sel = opl_en & iof & (ram_a[7:6] == 2'b01);        // DF40-DF7F
wire        opl_oe  = opl_sel & ~ram_we & (ram_a[5:4] == 2'b10);   // DF60: the status
wire  [7:0] opl_q;
reg  [15:0] opl_acc = 0;
reg         opl_cen = 0;
always @(posedge clk_sys) {opl_cen, opl_acc} <= {1'b0, opl_acc} + (ntsc ? 17'd7168 : 17'd7447);
jtopl2 opl
(
	.rst(reset | ~opl_en), .clk(clk_sys), .cen(opl_cen),
	.din(ram_d), .addr(ram_a[4]), .cs_n(~(opl_sel & ~ram_a[5])), .wr_n(~ram_we),
	.dout(opl_q), .irq_n(), .snd(opl_snd), .sample()
);

// the DigiMax (as MiSTer's: one, two or four channels, guessed from which have been written)
reg  [7:0] dm[0:3];
reg  [3:0] dm_act = 0;
reg        dm_io_d = 0;
wire       dm_io = (digimax[1] ? iof : ioe) & ram_we;
always @(posedge clk_sys) begin
	dm_io_d <= dm_io;
	if (!digimax || reset) begin
		dm[0] <= 0; dm[1] <= 0; dm[2] <= 0; dm[3] <= 0;
		dm_act <= 0;
	end
	else if (dm_io & ~dm_io_d & ~ram_a[2]) begin
		dm[ram_a[1:0]] <= ram_d;
		if (ram_d != 0) dm_act[ram_a[1:0]] <= 1;
	end
	if (dm_act[3:1] == 0) begin dac_l <= {dm[0], 1'b0}; dac_r <= {dm[0], 1'b0}; end
	else if (dm_act[3:2] == 0) begin dac_l <= {dm[1], 1'b0}; dac_r <= {dm[0], 1'b0}; end
	else                    begin dac_l <= dm[1] + dm[2]; dac_r <= dm[0] + dm[3]; end
end

wire reu_oe = iof && |reu_cfg && !opl_sel;
wire reu_pi = reu_cfg == 2'd3;
wire       reu_ram_go;
reg        pi_wait = 0;
reg  [2:0] pi_hold = 0;
reg  [7:0] pi_byte = 8'hFF;
reu reu
(
	.clk(clk_sys), .reset(reset), .cfg(reu_cfg), .wrap(reu_cfg == 2'd2),
	.dma_req(dma_req), .dma_cycle(dma_cycle), .dma_addr(dma_addr), .dma_dout(dma_dout), .dma_din(dma_din), .dma_we(dma_we),
	.ram_cycle(reu_pi ? |pi_hold : ext_cycle), .ram_addr(reu_a), .ram_dout(reu_d), .ram_din(reu_pi ? pi_byte : ram_q), .ram_we(reu_we), .ram_go(reu_ram_go),
	.cpu_addr(ram_a), .cpu_dout(ram_d), .cpu_din(reu_q), .cpu_we(ram_we), .cpu_cs(iof),
	.irq(reu_irq)
);
// the REU's own memory access: once in each of the C64's cycles while it has the bus
wire reu_go = cyc == 5'd4 && dma_req && !x_ce && !reu_pi;

// (0.11) 16 MB: the memory is the Pi's.  The REU says when it starts an access
// (ram_go); the byte goes to or comes from the bridge, however long that
// takes (the C64's processor is stopped for the whole transfer anyway), and
// the REU then gets its five clocks of "cycle" with the byte.
assign pi_a  = reu_a[23:0];
assign pi_we = reu_we;
assign pi_d  = reu_d;
always @(posedge clk_sys) begin
	if (pi_hold != 0) pi_hold <= pi_hold - 3'd1;
	if (reu_pi && reu_ram_go) begin pi_req_t <= ~pi_req_t; pi_wait <= 1; end
	else if (pi_wait && pi_ack_t == pi_req_t) begin
		pi_wait <= 0;
		pi_byte <= reu_a[0] ? pi_q[7:0] : pi_q[15:8];
		pi_hold <= 3'd5;
	end
end

// where the C64's byte is: in the cartridge's GeoRAM, ROM or RAM, else in a
// ROM of the C64's or its RAM
wire [21:0] c_a = x_a[23]    ? {1'b1, x_a[20:0]} :
                  x_a[21]    ? {2'b01, x_a[19:0]} :
                  x_a[16]    ? {6'h0F, x_a[15:0]} :
                  rom_sel[1] ? {10'h014, ram_a[11:0]} :
                  rom_sel[0] ? {8'h04, ram_a[14], ram_a[12:0]} :        // A000-BFFF: BASIC, E000-FFFF: KERNAL
                               {6'd0, ram_a};
reg   c_rd = 0, c_hi = 0, h_run = 0, d_run = 0, d_hi = 0, we_now = 0;
wire  slot_c = cyc[1:0] == 2'd0;
wire  slot_h = cyc[1:0] == 2'd2;
wire  d_go   = slot_h & drv_req & ~drv_ack;
wire  h_go   = slot_h & host_req & ~host_ack & ~d_go;

always @(posedge clk_sys) begin
	c_rd     <= 0;
	host_ack <= 0;
	we_now   <= 0;
	if (!cyc[0]) begin sram_drive <= 16'd0; sram_oe_n <= 0; end   // (an access's two clocks are over)
	if (slot_c & x_ce) begin
		sram_a     <= c_a[21:1];
		sram_dout  <= {x_d, x_d};
		sram_ub_n  <= x_we & ~c_a[0];
		sram_lb_n  <= x_we &  c_a[0];
		sram_drive <= {16{x_we}};
		sram_oe_n  <= x_we;
		we_now     <= x_we;
		c_rd       <= ~x_we;
		c_hi       <= c_a[0];
	end
	if (reu_go) begin
		sram_a     <= {1'b1, reu_a[20:1]};
		sram_dout  <= {reu_d, reu_d};
		sram_ub_n  <= reu_we & ~reu_a[0];
		sram_lb_n  <= reu_we &  reu_a[0];
		sram_drive <= {16{reu_we}};
		sram_oe_n  <= reu_we;
		we_now     <= reu_we;
		c_rd       <= ~reu_we;
		c_hi       <= reu_a[0];
	end
	if (c_rd) ram_q <= c_hi ? sram_din[15:8] : sram_din[7:0];

	if (h_go) begin
		h_run      <= 1;
		sram_a     <= host_a;
		sram_dout  <= host_d;
		sram_ub_n  <= host_we & ~host_be[1];
		sram_lb_n  <= host_we & ~host_be[0];
		sram_drive <= {16{host_we}};
		sram_oe_n  <= host_we;
		we_now     <= host_we;
	end
	if (h_run) begin host_q <= sram_din; host_ack <= 1; h_run <= 0; end

	drv_ack <= 0;
	if (d_go) begin
		d_run      <= 1;
		d_hi       <= drv_a[0];
		sram_a     <= {2'b00, drv_a[19:1]};
		sram_dout  <= {drv_d, drv_d};
		sram_ub_n  <= drv_we & ~drv_a[0];
		sram_lb_n  <= drv_we &  drv_a[0];
		sram_drive <= {16{drv_we}};
		sram_oe_n  <= drv_we;
		we_now     <= drv_we;
	end
	if (d_run) begin drv_q <= d_hi ? sram_din[15:8] : sram_din[7:0]; drv_ack <= 1; d_run <= 0; end
end
always @(negedge clk_sys) sram_we_n <= ~we_now;
endmodule
