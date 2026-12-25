// NEXTC64 core: the C64 (rtl/c64_machine.sv) with the Next's I/O.  The shell
// is NEXTMSX's (from NEXTGX4000 and NEXT7800): the control CPU and its
// firmware, the pads (next_joystick, Start + Z for the menu), the sound's
// low-pass and jack DAC.
//
// Clock: clk_sys is 31.5 MHz (PAL) or 32.727 MHz (NTSC), 32 to the 6510's one
// (clocks_c64.v).  The SRAM's sequencer runs on it (rtl/c64_machine.sv).
//
// core_cfg (control CPU register 0x1C):
//   [0]     run (0 holds the C64 in reset)
//   [1]     NTSC (with the clock)
//   [3:2]   VIC-II: 0 656x, 1 856x, 2 early 856x
//   [6:4]   palette
//   [7]     CIA 8521 (else 6526)
//   [9:8]   turbo: {always, as a C128's ($D030)}
//   [11:10] its speed: 0 2x, 1 3x, 2 4x
//   [13:12] SID: {right, left} 8580 (else 6581)
//   [16:14] the second SID: 0 none (the same as the first), 1 DE00, 2 D420, 3 D500, 4 DF00
//   [17]    8580 digi fix
//   [18]    SID filters
//   [19]    Mega Drive pads (else Atari sticks)
//   [20]    player 1 on the right-hand port of the Next
//   [21]    player 1 in the C64's control port 1 (else 2, as most games want)
//   [23:22] low-pass: 0 off, 1 light, 2 strong
//   [24]    mono
//   [26:25] a 1351 mouse: 0 none, 1 in control port 1, 2 in port 2
//   [27]    the pads held off (the menu is open)
//   [28]    the border shown
//   [29]    paused (the menu is open, with "pause with the menu" on)
//   [30]    the 1541 is there: its ROM is in the SRAM (else it is held in reset)
//   [31]    the drive's light and track shown in the picture's corner
// core_cfg2 (0x2D): a job for each pad button, 4 bits each: B, C, Z, Y, X,
//   A, Start, Mode (bits 3:0 = B): 0 none, 1 fire, 2 up (jump), 3 pause,
//   4 SPACE, 5 reset, 6 the second fire button (C64GS: pot X)
// core_cfg3, 4 (0x2E, 0x2F): the keyboard's matrix, a bit a key (1 =
//   pressed): PA line x 8 + PB line (fw/c64keys.c);  core_cfg5 [0]: RESTORE
// core_cfg6 (0x31): the mouse's packets as MiSTer's ps2_mouse
// core_cfg8 (0x33): [11:0] player 1's joystick bits from the keyboard,
//   [23:12] 2's
//
// core_status (0x1D): [15] paused
// core_status2 (0x1E): [9:0] the C64's lines a frame, [10] clk_sys is locked
// core_status3 (0x28): the 1541 (see below)
//
// The SRAM's map is at the top of rtl/c64_machine.sv.
//
// GPL-3.0 (Tyke / Retro Port Lab)

module c64next_core
(
	input         clk_sys,
	output        sel_ntsc,
	input         reset,

	// SRAM
	output [20:0] sram_a,
	output [15:0] sram_dout,
	output [15:0] sram_dout_en,
	input  [15:0] sram_din,
	output        sram_ce_n,
	output        sram_oe_n,
	output        sram_we_n,
	output        sram_ub_n,
	output        sram_lb_n,

	// SD card
	output        sd_cs_n,
	output        sd_cs1_n,
	output        sd_sclk,
	output        sd_mosi,
	input         sd_miso,

	// PS/2
	input   [1:0] ps2_clk_in,
	input   [1:0] ps2_dat_in,
	output  [1:0] ps2_clk_low,
	output  [1:0] ps2_dat_low,

	// Next keyboard, joysticks, buttons
	output  [7:0] keyb_row_n,
	input   [6:0] keyb_col_n,
	input   [5:0] joy_pins,
	output        joy_sel,
	input   [2:0] buttons_n,
	output        uart_tx,
	// (0.11) the Raspberry Pi accelerator header
	input  [27:0] pi_in,
	output [27:0] pi_out,
	output [27:0] pi_oe,

	// video (to video_c64, clk_sys)
	output  [5:0] vid_r, vid_g, vid_b,
	output        vid_ce,
	output        vid_hbl, vid_vbl,
	output        vid_hs, vid_vs,
	output        vid_blank,
	output        vid_border,
	input         locked_sys,
	input   [9:0] vid_lines,
	output        io_osd,
	output        io_strobe,
	output [15:0] io_din,

	// audio
	output        audio_l,
	output        audio_r,
	output [15:0] pcm_l,
	output [15:0] pcm_r,
	output reg    pcm_ce = 0,

	output  [7:0] misc,
	output [15:0] video_cfg,
	output [31:0] pos_cfg,     // the picture's position (0x32)
	output  [1:0] i2c_low
);

assign sram_ce_n = 1'b0;

// ------------------------------------------------------------------ control CPU
wire [55:0] keyb_matrix;
wire  [5:0] joy_l, joy_r, ext_l, ext_r;
wire [31:0] core_cfg, core_cfg2, core_cfg3, core_cfg4, core_cfg5, core_cfg6, core_cfg8;
wire [31:0] core_status3;
wire        soc_uart_tx;
// (0.11) the Pi: its console's TXD (GPIO 14), and the memory bridge's state
wire [15:0] pi_ctrl;
wire [20:0] rtc_time;
wire        pi_present, pi_big;
reg         pi_txd0 = 1, pi_txd = 1;
always @(posedge clk_sys) begin pi_txd0 <= pi_in[14]; pi_txd <= pi_txd0; end
wire  [7:0] post_code;
wire        dl_req_t;
reg         dl_ack_t = 0;
wire        dl_rd;
wire [20:0] dl_addr;
wire [15:0] dl_data;
reg  [15:0] dl_q = 0;
wire [10:0] ps2_key;
wire [31:0] core_status, core_status2;
wire  [3:0] img_mounted;
wire        tape_read, tape_err, cass_motor;
wire [12:0] tape_free;
wire [31:0] img_size;
wire        img_readonly;
wire        c_data, c_clk, c_atn, d_data, d_clk, d_led, d_motor, d_modified;
wire        drv_req, drv_we, drv_ack;
wire [19:0] drv_a;
wire  [7:0] drv_d, drv_q;
wire  [6:0] d_track, d_saved_track;
wire  [3:0] d_saved;

reg [2:0] btn_s1 = 0, btn_s2 = 0;
always @(posedge clk_sys) begin btn_s1 <= ~buttons_n; btn_s2 <= btn_s1; end

wire soc_sd_cs_n, soc_sd_card, soc_flash;
assign sd_cs_n  = soc_sd_cs_n |  soc_sd_card | soc_flash;
assign sd_cs1_n = soc_sd_cs_n | ~soc_sd_card | soc_flash;

localparam FW_WORDS = 22528;    // 88 KB, 22 block RAMs (fw_a.hex ... fw_v.hex)
host_soc #(
	.RAM_WORDS(FW_WORDS),
`ifdef SIM_FAST
	.MS_DIV   (314),            // (simulation: the firmware's milliseconds a hundred times shorter)
`else
	.MS_DIV   (32113),          // clocks a ms: between PAL's 31500 and NTSC's 32727
`endif
	.UART_DIV (278),            // about 115200 baud
	.STACK    (FW_WORDS * 4)
) soc (
	.clk          (clk_sys),
	.reset        (reset),
	.io_osd       (io_osd),
	.io_strobe    (io_strobe),
	.io_din       (io_din),
	.sd_cs_n      (soc_sd_cs_n),
	.sd_card      (soc_sd_card),
	.sd_flash     (soc_flash),
	.sd_sclk      (sd_sclk),
	.sd_mosi      (sd_mosi),
	.sd_miso      (sd_miso),
	.ps2_clk_in   (ps2_clk_in),
	.ps2_dat_in   (ps2_dat_in),
	.ps2_clk_low  (ps2_clk_low),
	.ps2_dat_low  (ps2_dat_low),
	.keyb_matrix  (keyb_matrix),
	.joy_l        (joy_l),
	.joy_r        (joy_r),
	.buttons      (btn_s2),
	.joy_raw      ({ext_r[5], ext_l[5], ext_r[4:0], joy_r, ext_l[4:0], joy_l}),
	.uart_tx      (soc_uart_tx),
	.pi_ctrl      (pi_ctrl),
	.rtc_time     (rtc_time),
	.pi_status    ({1'b0, pi_big, pi_present, pi_txd}),
	.i2c_in       (2'b11),
	.i2c_low      (i2c_low),
	.post_code    (post_code),
	.trap         (),
	.misc         (misc),
	.video_cfg    (video_cfg),
	.core_cfg     (core_cfg),
	.core_status  (core_status),
	.core_status2 (core_status2),
	.core_status3 (core_status3),
	.dl_req_t     (dl_req_t),
	.dl_ack_t     (dl_ack_t),
	.dl_rd        (dl_rd),
	.dl_addr      (dl_addr),
	.dl_data      (dl_data),
	.dl_q         (dl_q),
	.dl_last      (),
	.core_cfg2    (core_cfg2),
	.core_cfg3    (core_cfg3),
	.core_cfg4    (core_cfg4),
	.core_cfg5    (core_cfg5),
	.core_cfg6    (core_cfg6),
	.core_cfg7    (pos_cfg),
	.core_cfg8    (core_cfg8),
	.key          (ps2_key),
	.blk_rd       (4'd0),
	.blk_wr       (4'd0),
	.blk_lba      (128'd0),
	.blk_ack      (),
	.blk_res      (),
	.buff_addr    (),
	.buff_dout    (),
	.buff_wr      (),
	.buff_din     (32'd0),
	.img_mounted  (img_mounted),
	.img_size     (img_size),
	.img_readonly (img_readonly)
);


next_keyb keyb (.clk(clk_sys), .row_n(keyb_row_n), .col_n(keyb_col_n), .matrix(keyb_matrix));

reg  [31:0] cfg = 0, cfg2 = 0, cfg3 = 0, cfg4 = 0, cfg6 = 0, cfg8 = 0;
reg         k_restore = 0;
reg         k_cart = 0;
// core_cfg5's other settings (k5): [9:8] the 6581's filter curve, [10] its
// cutoff adjustable by [13:11], [15:14] a DigiMax (1 at DE00, 2 at DF00),
// [18:17] paddles on the mouse (1 in port 1, 2 in port 2), [19] the drive's
// parallel cable (a 32 KB drive ROM: DolphinDOS, SpeedDOS)
reg  [31:0] k5 = 0;
wire  [8:0] dac_l, dac_r;
wire signed [15:0] opl_snd;        // the Sound Expander (core_cfg5 [16])
wire  [7:0] u_pb_o, par_d;
wire        u_pc2_n, par_s;
reg   [1:0] k_reu = 0;             // core_cfg5[7:6]: a REU in the port: 1 512 KB, 2 2 MB
reg   [3:0] k_tape = 4'b1000;      // (the player starts as a new tape does)
reg  [7:0] cart_id = 8'd255;
reg        cart_exrom = 1, cart_game = 1, cart_loading = 0, cart_bank_wr = 0;
reg [17:0] cart_bank = 0;
always @(posedge clk_sys) begin
	cfg <= core_cfg; cfg2 <= core_cfg2; cfg3 <= core_cfg3; cfg4 <= core_cfg4; cfg6 <= core_cfg6;
	cfg8 <= core_cfg8; k_restore <= core_cfg5[0]; k_cart <= core_cfg5[1]; k_tape <= core_cfg5[5:2]; k_reu <= core_cfg5[7:6]; k5 <= core_cfg5;
end

wire md_en = cfg[19];
wire joy_p7;
next_joystick #(.SLOT(62999), .STEP(377), .MID(330)) joy   // 2 ms, 12 us at 31.5 MHz
(
	.clk  (clk_sys),
	.p1(joy_pins[0]), .p2(joy_pins[1]), .p3(joy_pins[2]), .p4(joy_pins[3]), .p6(joy_pins[4]), .p9(joy_pins[5]),
	.md_en(md_en),
	.sel  (joy_sel),
	.p7   (joy_p7),
	.joy_l(joy_l),
	.joy_r(joy_r),
	.ext_l(ext_l),
	.ext_r(ext_r)
);
// (pin 7 is the pads' select line with Mega Drive pads, else the debug UART)
assign uart_tx = md_en ? joy_p7 : soc_uart_tx;

// ------------------------------------------------------------------ settings
wire       run        = cfg[0];
wire       joyswap    = cfg[20];
wire       p1_port1   = cfg[21];
wire [1:0] lp_mode    = cfg[23:22];
wire       mono       = cfg[24];
wire [1:0] mouse_port = cfg[26:25];
wire       pads_off   = cfg[27];
wire       menu_pause = cfg[29];
assign     sel_ntsc   = cfg[1];

reg  [3:0] run_s = 0;
always @(posedge clk_sys) run_s <= {run_s[2:0], run & ~reset};
wire       core_reset_c = ~run_s[3];

// ------------------------------------------------------------------ pads
// A port's buttons, a bit each: {Mode, Start, A, X, Y, Z, C, B}
function [7:0] pad_btn(input [5:0] j, input [5:0] e);
	pad_btn = {e[5], e[4], e[3], e[2], e[1], e[0], j[5], j[4]};
endfunction
// the jobs (core_cfg2): [0] right [1] left [2] down [3] up [4] fire
// [5] second fire [6] pause [8] reset [9] SPACE
function [11:0] pad_joy(input [5:0] j, input [5:0] e, input [31:0] map);
	integer b;
	reg [7:0] p;
	begin
		p = pad_btn(j, e);
		pad_joy = {8'd0, j[3:0]};
		for (b = 0; b < 8; b = b + 1)
			if (p[b])
				case (map[b * 4 +: 4])
					4'd1: pad_joy[4] = 1'b1;
					4'd2: pad_joy[3] = 1'b1;
					4'd3: pad_joy[6] = 1'b1;
					4'd4: pad_joy[9] = 1'b1;
					4'd5: pad_joy[8] = 1'b1;
					4'd6: pad_joy[5] = 1'b1;
					default: ;
				endcase
	end
endfunction

wire [11:0] kjoy  = cfg8[11:0];
wire [11:0] kjoy2 = cfg8[23:12];
// Start + Z opens the menu (NEXT7800 0.21's start_gate: neither goes
// through to the game on the way to the chord)
wire [7:0] pb_l0 = pad_btn(joy_l, md_en ? ext_l : 6'd0);
wire [7:0] pb_r0 = pad_btn(joy_r, md_en ? ext_r : 6'd0);
wire       st_l, st_r, zt_l, zt_r;
start_gate sg_l (.clk(clk_sys), .start(pb_l0[6]), .z(pb_l0[2]), .out(st_l));
start_gate sg_r (.clk(clk_sys), .start(pb_r0[6]), .z(pb_r0[2]), .out(st_r));
start_gate zg_l (.clk(clk_sys), .start(pb_l0[2]), .z(pb_l0[6]), .out(zt_l));
start_gate zg_r (.clk(clk_sys), .start(pb_r0[2]), .z(pb_r0[6]), .out(zt_r));
reg  chord_l = 0, chord_r = 0;
always @(posedge clk_sys) begin
	if (pb_l0[6] & pb_l0[2]) chord_l <= 1; else if (~|pb_l0 && ~|joy_l[3:0]) chord_l <= 0;
	if (pb_r0[6] & pb_r0[2]) chord_r <= 1; else if (~|pb_r0 && ~|joy_r[3:0]) chord_r <= 0;
end
wire  [5:0] ext_lg = md_en ? {ext_l[5], st_l, ext_l[3:1], zt_l} : 6'd0;
wire  [5:0] ext_rg = md_en ? {ext_r[5], st_r, ext_r[3:1], zt_r} : 6'd0;
wire [11:0] pj_l = (chord_l | (pb_l0[6] & pb_l0[2])) ? 12'd0 : pad_joy(joy_l, ext_lg, cfg2);
wire [11:0] pj_r = (chord_r | (pb_r0[6] & pb_r0[2])) ? 12'd0 : pad_joy(joy_r, ext_rg, cfg2);
wire [11:0] joy0 = pads_off ? 12'd0 : (joyswap ? pj_r : pj_l) | kjoy;   // player 1
wire [11:0] joy1 = pads_off ? 12'd0 : (joyswap ? pj_l : pj_r) | kjoy2;  // player 2

// a pad's reset job: the C64 restarts
reg  [21:0] pad_rst = 0;
always @(posedge clk_sys) begin
	if (joy0[8] | joy1[8]) pad_rst <= 22'h3FFFFF;
	else if (pad_rst != 0) pad_rst <= pad_rst - 1'd1;
end
wire core_reset = core_reset_c | (pad_rst != 0);

// paused: a pad's pause job flips it, or the menu while it is open
reg  pz_d = 0, halt = 0;
always @(posedge clk_sys) begin
	pz_d <= joy0[6] | joy1[6];
	if (core_reset) halt <= 0;
	else if ((joy0[6] | joy1[6]) & ~pz_d) halt <= ~halt;
end
wire paused = (halt | menu_pause) & ~core_reset;
// (the VIC-II stands still with the rest, so there is no picture then)
assign vid_blank = paused;

// ------------------------------------------------------------------ the control ports
// {pot Y's button, pot X's button, fire, right, left, down, up}, 1 = pressed
wire [6:0] cj0 = {1'b0, joy0[5], joy0[4], joy0[0], joy0[1], joy0[2], joy0[3]};
wire [6:0] cj1 = {1'b0, joy1[5], joy1[4], joy1[0], joy1[1], joy1[2], joy1[3]};
wire [7:0] m_x, m_y;
wire [1:0] m_b;             // {right, left}
c1351 mouse (.clk_sys(clk_sys), .reset(core_reset), .ps2_mouse(cfg6[24:0]), .potX(m_x), .potY(m_y), .button(m_b));
// (a 1351's left button is fire, its right one up)
wire       ms1 = mouse_port == 2'd1, ms2 = mouse_port == 2'd2;
// (0.10) paddles: the mouse moves a pair of them (left and right one, up and
// down the other; 0 to 255 and no further), its buttons are their buttons
reg  [7:0] pd_x = 8'd128, pd_y = 8'd128;
reg        pd_t = 0;
wire signed [9:0] pd_nx = $signed({2'b00, pd_x}) + $signed({cfg6[4], cfg6[4], cfg6[15:8]});
wire signed [9:0] pd_ny = $signed({2'b00, pd_y}) - $signed({cfg6[5], cfg6[5], cfg6[23:16]});
always @(posedge clk_sys) begin
	pd_t <= cfg6[24];
	if (pd_t != cfg6[24]) begin
		pd_x <= pd_nx < 0 ? 8'd0 : pd_nx > 255 ? 8'd255 : pd_nx[7:0];
		pd_y <= pd_ny < 0 ? 8'd0 : pd_ny > 255 ? 8'd255 : pd_ny[7:0];
	end
end
wire       pd1 = k5[18:17] == 2'd1, pd2 = k5[18:17] == 2'd2;
wire [6:0] cp1 = (p1_port1 ? cj0 : cj1) | (ms1 ? {2'b00, m_b[0], 3'b000, m_b[1]} : 7'd0) | (pd1 ? {3'b000, m_b[1], m_b[0], 2'b00} : 7'd0);
wire [6:0] cp2 = (p1_port1 ? cj1 : cj0) | (ms2 ? {2'b00, m_b[0], 3'b000, m_b[1]} : 7'd0) | (pd2 ? {3'b000, m_b[1], m_b[0], 2'b00} : 7'd0);

// the keyboard: the firmware's matrix, and SPACE from a pad (PA7, PB4)
wire [63:0] keys = {cfg4, cfg3} | {3'd0, joy0[9] | joy1[9], 60'd0};

// ------------------------------------------------------------------ the C64
wire        hsync, vsync;
wire  [7:0] c_r, c_g, c_b;
wire [17:0] sid_l, sid_r;
reg         h_req = 0, dl_d = 0;
wire        h_ack;
wire [15:0] h_q;
// (0.11) the 16 MB REU's memory is on the Next's Pi Zero: NEXTAmiga's Pi
// memory bridge (next/pi_bridge.v, unchanged; its pager is not used) with
// pi/piram.c on the Pi.  A byte of the REU is half of one of its words (the
// even address the high one).  With no Pi program running every read is FF.
wire        pm_req, pm_ack, pm_we;
wire [23:0] pm_a;
wire  [7:0] pm_d;
wire [15:0] pm_q;
wire [27:0] pb_out, pb_oe;
pi_bridge pi_bridge
(
	.clk(clk_sys), .reset(core_reset),
	.req_t(pm_req), .ack_t(pm_ack), .addr({2'b00, pm_a[23:1]}), .we(pm_we), .u_n(pm_a[0]), .l_n(~pm_a[0]),
	.wdata({pm_d, pm_d}), .fetch(1'b0), .rdata(pm_q),
	.enable(pi_ctrl[1]), .setup_n(pi_ctrl[11:8]), .latch_n(pi_ctrl[15:12]), .present(pi_present), .big(pi_big),
	.pg_en(1'b0), .gap(4'd0), .pg_on(), .s_req(), .s_ack(1'b0), .s_addr(), .s_we(), .s_u_n(), .s_l_n(), .s_wdata(), .s_rdata(16'd0),
	.pi_in(pi_in), .pi_out(pb_out), .pi_oe(pb_oe)
);
// GPIO 15 is the Pi console's RXD: the firmware's UART while it types there
assign pi_out = {pb_out[27:16], soc_uart_tx, pb_out[14:0]};
assign pi_oe  = {pb_oe[27:16], pi_ctrl[0], pb_oe[14:0]};

c64_machine c64
(
	.clk_sys(clk_sys), .reset(core_reset), .ntsc(cfg[1]), .pause(paused),
	.vic_variant(cfg[3:2]), .palette(cfg[6:4]), .cia_new(cfg[7]), .turbo_mode(cfg[9:8]), .turbo_speed(cfg[11:10]),
	.sid_ver(cfg[13:12]), .sid_mode(cfg[16:14]), .sid_digifix(cfg[17]), .sid_filter({2{cfg[18]}}),
	.keys(keys), .restore(k_restore), .joy_a({2'b00, cp1[4:0]}), .joy_b({2'b00, cp2[4:0]}),
	.pot1(pd1 ? pd_x : ms1 ? m_x : {8{cp1[5]}}), .pot2(pd1 ? pd_y : ms1 ? m_y : {8{cp1[6]}}), .pot3(pd2 ? pd_x : ms2 ? m_x : {8{cp2[5]}}), .pot4(pd2 ? pd_y : ms2 ? m_y : {8{cp2[6]}}),
	.hsync(hsync), .vsync(vsync), .r(c_r), .g(c_g), .b(c_b), .audio_l(sid_l), .audio_r(sid_r),
	// (nothing on the serial bus or the cassette port yet)
	.iec_data_o(c_data), .iec_clk_o(c_clk), .iec_atn_o(c_atn), .iec_data_i(d_data), .iec_clk_i(d_clk),
	.drv_req(drv_req), .drv_we(drv_we), .drv_a(drv_a), .drv_d(drv_d), .drv_q(drv_q), .drv_ack(drv_ack),
	.cart_id(cart_id), .cart_exrom(cart_exrom), .cart_game(cart_game), .cart_loading(cart_loading),
	.cart_bank_wr(cart_bank_wr), .cart_bank_num(cart_bank[7:0]), .cart_bank_addr(cart_bank[15:8]), .cart_bank_hi(cart_bank[16]), .cart_bank_16k(cart_bank[17]),
	.rtc(rtc_time),
	.cart_button(k_cart), .reu_cfg(k_reu),
	.pi_req_t(pm_req), .pi_ack_t(pm_ack), .pi_a(pm_a), .pi_we(pm_we), .pi_d(pm_d), .pi_q(pm_q),
	.digimax(k5[15:14]), .dac_l(dac_l), .dac_r(dac_r),
	.opl_en(k5[16]), .opl_snd(opl_snd),
	.user_pb_o(u_pb_o), .user_pb_i(k5[19] ? par_d : 8'hFF), .user_pc2_n(u_pc2_n), .user_flag2_n(k5[19] ? par_s : 1'b1),
	.sid_cfg({k5[9:8], k5[9:8]}), .sid_fc_off(k5[10] ? 13'h600 - {k5[13:11], 7'd0} : 13'd0),
	.cass_motor(cass_motor), .cass_write(), .cass_sense(~k_tape[0]), .cass_read(tape_read),
	.host_req(h_req), .host_we(~dl_rd), .host_a(dl_addr), .host_d(dl_data), .host_be(2'b11), .host_q(h_q), .host_ack(h_ack),
	.sram_a(sram_a), .sram_dout(sram_dout), .sram_drive(sram_dout_en), .sram_din(sram_din),
	.sram_oe_n(sram_oe_n), .sram_we_n(sram_we_n), .sram_ub_n(sram_ub_n), .sram_lb_n(sram_lb_n)
);
// the control CPU's words
always @(posedge clk_sys) begin
	dl_d <= dl_req_t;
	if (dl_req_t != dl_d) h_req <= 1;
	if (h_ack) begin
		h_req    <= 0;
		dl_ack_t <= ~dl_ack_t;
		if (dl_rd) dl_q <= h_q;
	end
end

// ------------------------------------------------------------------ the picture's place
// The VIC-II gives a sync at the start of each line and frame; the blanking
// is made here, as MiSTer's video_sync does: 384 pixels (the screen's 320 in
// the middle), and 270 lines (PAL) or 240 (NTSC) with the screen's 200 in
// the middle.  A pixel is four clocks.
localparam [9:0] PAL_X = 10'd108, NTSC_X = 10'd124;
localparam [8:0] PAL_Y = 9'd27,   NTSC_Y = 9'd18;
reg  [1:0] pc = 0;
reg  [9:0] dot = 0;
reg  [8:0] ln = 0;
reg        hs_d = 0, vs_d = 0, fr = 0;
always @(posedge clk_sys) if (!paused) begin
	hs_d <= hsync;
	pc   <= pc + 1'd1;
	if (hsync & ~hs_d) begin
		pc  <= 0;
		dot <= 0;
		fr  <= 0;
		ln  <= fr ? 9'd0 : ln + 1'd1;
	end
	else if (&pc) dot <= dot + 1'd1;
	vs_d <= vsync;
	if (vsync & ~vs_d) fr <= 1;
end
wire [9:0] x0 = cfg[1] ? NTSC_X : PAL_X;
wire [8:0] y0 = cfg[1] ? NTSC_Y : PAL_Y;
wire [8:0] yn = cfg[1] ? 9'd240 : 9'd270;
wire [9:0] hs0 = cfg[1] ? 10'd16 : 10'd10;

// (0.6) the drive's light and track, in the bottom right corner of the C64's
// 320 x 200 (so it shows with the border hidden too) while the light or the
// motor is on: a black box 14 x 7 with the light (green; red when the track
// has been written) and the track's two digits, 3 x 5 each.  core_cfg[31].
function [14:0] digit3x5(input [3:0] d);
	case (d)
		4'd0: digit3x5 = 15'b111_101_101_101_111;
		4'd1: digit3x5 = 15'b010_110_010_010_111;
		4'd2: digit3x5 = 15'b111_001_111_100_111;
		4'd3: digit3x5 = 15'b111_001_111_001_111;
		4'd4: digit3x5 = 15'b101_101_111_001_001;
		4'd5: digit3x5 = 15'b111_100_111_001_111;
		4'd6: digit3x5 = 15'b111_100_111_101_111;
		4'd7: digit3x5 = 15'b111_001_001_001_001;
		4'd8: digit3x5 = 15'b111_101_111_101_111;
		default: digit3x5 = 15'b111_101_111_001_111;
	endcase
endfunction
wire [5:0] dl_trk  = d_track[6:1] + 6'd1;
wire [2:0] dl_tens = dl_trk >= 6'd40 ? 3'd4 : dl_trk >= 6'd30 ? 3'd3 : dl_trk >= 6'd20 ? 3'd2 : dl_trk >= 6'd10 ? 3'd1 : 3'd0;
wire [5:0] dl_unit = dl_trk - {dl_tens, 3'b000} - {dl_tens, 1'b0};
wire [9:0] dl_x = dot - x0 - 10'd337;                       // 32 of border, 320 less the box's 15
wire [8:0] dl_y = ln - y0 - (cfg[1] ? 9'd212 : 9'd227);     // 20 or 35 of border, 200 less 8
wire       dl_box  = cfg[31] && (d_led || d_motor) && dl_x < 10'd14 && dl_y < 9'd7;
wire [3:0] dl_ix = dl_x[3:0] - 4'd1;                        // 0-11 inside the box (15: its edge)
wire [2:0] dl_iy = dl_y[2:0] - 3'd1;                        // 0-4 (7: its edge)
wire       dl_in   = dl_ix < 4'd12 && dl_iy < 3'd5;
wire       dl_lamp = dl_in && dl_ix < 4'd3 && d_led;
wire [14:0] dl_t = digit3x5({1'b0, dl_tens}), dl_u = digit3x5(dl_unit[3:0]);
wire [3:0] dl_row = {dl_iy, 1'b0} + dl_iy;                   // 3 bits a row
wire       dl_ink  = dl_in && ((dl_ix >= 4'd5 && dl_ix < 4'd8 && dl_tens != 0 && dl_t[4'd14 - dl_row - (dl_ix - 4'd5)]) ||
                               (dl_ix >= 4'd9 && dl_u[4'd14 - dl_row - (dl_ix - 4'd9)]));
// (0.13) the tape's counter, left of the drive's box: three digits from
// core_cfg5 [31:20] (BCD; the hundreds one more than it is, 0: none), white on black
wire [9:0] tc_x = dot - x0 - 10'd322;                        // 13 wide, 2 clear of the drive's box
wire       tc_box  = cfg[31] && k5[31:28] != 4'd0 && tc_x < 10'd13 && dl_y < 9'd7;
wire [3:0] tc_ix = tc_x[3:0] - 4'd1;                         // 0-10: three digits of 3 with 1 between
wire       tc_in   = tc_ix < 4'd11 && tc_ix[1:0] != 2'd3 && dl_iy < 3'd5;
wire [3:0] tc_dig  = tc_ix[3:2] == 2'd0 ? k5[31:28] - 4'd1 : tc_ix[3:2] == 2'd1 ? k5[27:24] : k5[23:20];
wire [14:0] tc_pat = digit3x5(tc_dig);
wire       tc_ink  = tc_in && tc_pat[4'd14 - dl_row - {2'b00, tc_ix[1:0]}];
reg        r_hbl = 1, r_vbl = 1, r_hs = 0, r_vs = 0, r_ce = 0;
reg  [5:0] r_r = 0, r_g = 0, r_b = 0;
always @(posedge clk_sys) begin
	r_ce <= (pc == 2'd1) && !paused;
	if (pc == 2'd1) begin
		r_r <= c_r[7:2]; r_g <= c_g[7:2]; r_b <= c_b[7:2];
		if (dl_box) begin
			r_r <= dl_lamp ? (d_modified ? 6'd63 : 6'd8) : {6{dl_ink}};
			r_g <= dl_lamp ? (d_modified ? 6'd8 : 6'd63) : {6{dl_ink}};
			r_b <= dl_lamp ? 6'd8 : {6{dl_ink}};
		end
		if (tc_box) begin r_r <= {6{tc_ink}}; r_g <= {6{tc_ink}}; r_b <= {6{tc_ink}}; end
		r_hbl <= !(dot >= x0 && dot < x0 + 10'd384);
		// (the vertical blanking changes in the horizontal one)
		if (dot == 10'd4) r_vbl <= !(ln >= y0 && ln < y0 + yn);
		r_hs <= dot >= hs0 && dot < hs0 + 10'd38;
		if (dot == hs0) r_vs <= cfg[1] ? ln < 9'd4 : (ln >= 9'd307 && ln < 9'd311);
	end
end
assign vid_r = r_r;  assign vid_g = r_g;  assign vid_b = r_b;
assign vid_ce = r_ce;
assign vid_hbl = r_hbl;  assign vid_vbl = r_vbl;
assign vid_hs = r_hs;    assign vid_vs = r_vs;
assign vid_border = cfg[28];

// ------------------------------------------------------------------ sound
// Each SID's 18 bits, halved; what stands still taken away (a one-pole
// high-pass at about 2 Hz, as the capacitor on a C64's sound output); to
// signed 16 bits
// (0.10) the DigiMax's 9 bits added at MiSTer's level (a quarter of a SID's
// full swing each DAC), held within 18 bits
wire signed [18:0] xl = $signed({sid_l[17], sid_l}) + $signed({2'b00, dac_l, 8'd0}) + $signed({opl_snd[15], opl_snd, 2'b00});
wire signed [18:0] xr = $signed({sid_r[17], sid_r}) + $signed({2'b00, dac_r, 8'd0}) + $signed({opl_snd[15], opl_snd, 2'b00});
wire signed [17:0] sl = xl[18] != xl[17] ? {xl[18], {17{~xl[18]}}} : xl[17:0];
wire signed [17:0] sr = xr[18] != xr[17] ? {xr[18], {17{~xr[18]}}} : xr[17:0];
wire signed [17:0] sm = $signed({sl[17], sl[17:1]}) + $signed({sr[17], sr[17:1]});
wire signed [15:0] h_l, h_r;
hipass_c64 hpl (.clk(clk_sys), .ce(pcm_ce), .x(mono ? sm : sl), .y(h_l));
hipass_c64 hpr (.clk(clk_sys), .ce(pcm_ce), .x(mono ? sm : sr), .y(h_r));
reg [1:0] lp_div = 0;
always @(posedge clk_sys) lp_div <= lp_div == 2'd2 ? 2'd0 : lp_div + 1'd1;   // (about 10.6 MHz)
lowpass_c64 lpl (.clk(clk_sys), .ce(lp_div == 2'd0), .mode(lp_mode), .x(h_l), .y(pcm_l));
lowpass_c64 lpr (.clk(clk_sys), .ce(lp_div == 2'd0), .mode(lp_mode), .x(h_r), .y(pcm_r));
sigma_delta2 dacl (.clk(clk_sys), .din(pcm_l), .dout(audio_l));
sigma_delta2 dacr (.clk(clk_sys), .din(pcm_r), .dout(audio_r));
// a sample for HDMI about every 48 kHz
reg [9:0] snd_div = 0;
always @(posedge clk_sys) begin
	pcm_ce  <= snd_div == 10'd655;
	snd_div <= (snd_div == 10'd655) ? 10'd0 : snd_div + 1'd1;
end

assign core_status  = {1'b0, tape_err, ~cass_motor, tape_free, paused, 15'd0};
assign core_status2 = {21'd0, locked_sys, vid_lines};
assign core_status3 = {10'd0, d_modified, 1'b0, d_saved, d_saved_track, d_motor, d_led, d_track};

// ------------------------------------------------------------ the tape
// MiSTer's 1530 (Dar's and Slingshot's), fed with the .tap file's bytes by the
// control CPU: the size register (0x27) with a byte, then the mount register
// (0x26) written with 3, while core_status[28:16] (the FIFO's room) is not 0.
// core_cfg5: [2] PLAY is down, [4:3] the .tap's version, [5] a new tape
// (the FIFO emptied, the player back at the start).
// core_status: [28:16] the room in the FIFO (4096: empty), [29] the C64's
// tape motor is on, [30] the player wanted a byte that wasn't there yet.
c1530 tape
(
	.clk32(clk_sys), .restart_tape(k_tape[3]), .wav_mode(1'b0), .tap_version(k_tape[2:1]),
	.host_tap_in(img_size[7:0]), .host_tap_wrreq(img_mounted[3]), .tap_fifo_wrfull(), .tap_fifo_free(tape_free), .tap_fifo_error(tape_err),
	.cass_sense(~k_tape[0]), .cass_read(tape_read), .cass_write(1'b1), .cass_motor(cass_motor), .cass_run()
);

// ------------------------------------------------------------ the cartridge
// The control CPU has put the .crt file's ROMs in the SRAM (0x100000 on) and
// says what it read, with the size register (0x27) and then the mount
// register (0x26) written with:
//   1: the cartridge: [7:0] its type (255 none, 99 GeoRAM), [8] EXROM,
//      [9] GAME, [10] a new one is about to be described (banks forgotten)
//   2: a CHIP packet: [7:0] bank, [15:8] where it is in 8 KB from 0x100000,
//      [16] at A000 or E000, [17] 16 KB
// core_cfg5[1] is the cartridge's freeze button.
always @(posedge clk_sys) begin
	cart_bank_wr <= img_mounted[2];
	if (img_mounted[2]) cart_bank <= img_size[17:0];
	if (img_mounted[1]) begin cart_id <= img_size[7:0]; cart_exrom <= img_size[8]; cart_game <= img_size[9]; end
	cart_loading <= img_mounted[1] ? img_size[10] : 1'b0;
end

// ------------------------------------------------------------ the 1541
// core_cfg[30]: the drive is there (its ROM is in the SRAM).  A disk is put
// in by writing its size (0: none) and then the mount register.
// core_status3: [6:0] the head's half track, [7] the drive's light, [8] its
// motor, [15:9] the half track to put back in the file, [19:16] how many
// have been asked for (it goes round), [21] the track under the head has
// been written and not yet asked for
reg drive_reset = 1, d_mount = 0, d_present = 0, d_ro = 0;
always @(posedge clk_sys) begin
	drive_reset <= core_reset | ~core_cfg[30];
	d_mount     <= img_mounted[0];
	if (img_mounted[0]) begin d_present <= |img_size; d_ro <= img_readonly; end
end
c1541_next drive
(
	.clk(clk_sys), .reset(drive_reset), .ntsc(cfg[1]), .pause(paused),
	.mounted(d_mount), .present(d_present), .readonly(d_ro),
	.ext_en(k5[19]), .par_data_i(u_pb_o), .par_stb_i(u_pc2_n), .par_data_o(par_d), .par_stb_o(par_s),
	.iec_atn_i(c_atn), .iec_data_i(c_data), .iec_clk_i(c_clk), .iec_data_o(d_data), .iec_clk_o(d_clk),
	.led(d_led), .motor(d_motor), .track(d_track), .modified(d_modified), .saved(d_saved), .saved_track(d_saved_track),
	.mem_req(drv_req), .mem_we(drv_we), .mem_a(drv_a), .mem_d(drv_d), .mem_q(drv_q), .mem_ack(drv_ack)
);

endmodule

// halved, and a one-pole high-pass (its state steps at ce, 48 kHz)
module hipass_c64
(
	input                    clk, ce,
	input      signed [17:0] x,
	output reg signed [15:0] y = 0
);
reg  signed [28:0] acc = 0;
wire signed [16:0] h  = x[17:1];
wire signed [16:0] dc = acc[28:12];
wire signed [17:0] d  = $signed({h[16], h}) - $signed({dc[16], dc});
always @(posedge clk) begin
	if (ce) acc <= acc + $signed({{11{d[17]}}, d});
	y <= d > 18'sd32767 ? 16'sd32767 : d < -18'sd32768 ? -16'sd32768 : d[15:0];
end
endmodule

// One-pole low-pass (NEXT7800's lowpass_a78, run on a clock enable): at
// 10.76 MHz b = 2 puts the pole at 13.4 kHz, b = 1 at 6.7 kHz.
(* use_dsp = "yes" *)
module lowpass_c64
(
	input                    clk,
	input                    ce,
	input             [1:0]  mode,     // 0 off, 1 light, 2 strong
	input      signed [15:0] x,
	output reg signed [15:0] y = 0
);
reg  signed [24:0] acc = 0;
wire signed [16:0] d = $signed({x[15], x}) - $signed(acc[24:8]);
always @(posedge clk) begin
	if (ce) acc <= acc + d * $signed({1'b0, mode[0], ~mode[0]});
	y   <= mode != 0 ? acc[23:8] : x;
end
endmodule

// Start, held back a little (NEXT7800's): through when held T without Z;
// a shorter press (no Z) goes through for T when let go
module start_gate #(parameter [22:0] T = 23'd3150000)   // 0.1 s at 31.5 MHz
(
	input      clk,
	input      start,
	input      z,
	output reg out = 0
);
reg [22:0] held = 0, pulse = 0;
reg        zs = 0, was = 0;
always @(posedge clk) begin
	was <= start;
	if (start) begin
		if (z) zs <= 1;
		if (held != T) held <= held + 1'd1;
	end
	else begin
		if (was && !zs && held != T) pulse <= T;
		held <= 0;
		zs   <= 0;
	end
	if (pulse != 0) pulse <= pulse - 1'd1;
	out <= (start && held == T && !zs && !z) || pulse != 0;
end
endmodule
