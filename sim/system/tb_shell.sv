// the core at its pins: the SRAM as a chip (its data 10 ns after the address)
module tb_shell(output [7:0] krow_n, input [6:0] kcol_n, input clk_sys, input reset, output sd_cs_n, output sd_sclk, output sd_mosi, input sd_miso, input ps2c, ps2d,
	output [5:0] r, g, b, output ce, hbl, vbl, hs, vs, output [15:0] pcm, output reg [31:0] bad, output reg [31:0] bad2,
	output [31:0] d_cfg, d_cfg5, d_cfg8, output [17:0] d_cfg9, output [7:0] d_post, output d_trap, d_osd, output [31:0] d_k3, d_k4, output [7:0] d_tput, output d_tput_wr, d_tread, output [31:0] d_misc);
assign d_misc = {core.paused, core.k_restore, core.k_cart, core.core_reset, |core.keys, 3'd0, 1'b0, core.cp2[6:0], 1'b0, core.cp1[6:0], 8'd0};
assign d_tput = core.img_size[7:0]; assign d_tput_wr = core.img_mounted[3]; assign d_tread = core.tape_read;
assign d_cfg = core.soc.core_cfg; assign d_cfg5 = core.soc.core_cfg5; assign d_cfg8 = core.soc.core_cfg8; reg [15:0] tape_puts = 0; always @(posedge clk_sys) if (core.img_mounted[3]) tape_puts <= tape_puts + 1'd1;
assign d_cfg9 = {core.tape_err, ~core.cass_motor, core.k_tape, tape_puts[15:4]};   // (the tape, for the bench's log)
 assign d_post = core.soc.post_code; assign d_trap = core.soc.trap; assign d_osd = core.soc.io_osd; assign d_k3 = core.soc.core_cfg3; assign d_k4 = core.soc.core_cfg4;
wire [20:0] a; wire [15:0] dout, den; wire oe_n, we_n, ub_n, lb_n;
reg [15:0] mem [0:2097151] /*verilator public_flat_rw*/;
// the chip, looked at on both edges of clk_sys (15 ns): a read's
// data is there once the address has stood for a look
reg [20:0] a1 = 0, a2 = 0; reg oe1 = 1, oe2 = 1;
wire [15:0] q = (a == a1 && !oe_n) ? mem[a] : 16'hDEAD;
reg we1 = 1; reg [20:0] wa = 0;
initial begin bad = 0; bad2 = 0; end
always @(posedge clk_sys or negedge clk_sys) begin
	a1 <= a; a2 <= a1; oe1 <= oe_n; oe2 <= oe1; we1 <= we_n;
	if (!we_n) begin
		if (!ub_n) mem[a][15:8] <= dout[15:8];
		if (!lb_n) mem[a][7:0]  <= dout[7:0];
		if (!we1 && a != wa) bad <= bad + 1;         // the address moved under WE
		if (den != 16'hFFFF) bad <= bad + 1;         // writing without driving
		if (!oe_n) bad <= bad + 1;                   // OE low under WE
		wa <= a;
	end
	if (!oe_n && den != 0) bad2 <= bad2 + 1;          // both driving (half a step, as a read slot gives way to a write: NEXTOric's too)
end
c64next_core core(.clk_sys(clk_sys), .sel_ntsc(), .reset(reset),
	.sram_a(a), .sram_dout(dout), .sram_dout_en(den), .sram_din(q), .sram_ce_n(), .sram_oe_n(oe_n), .sram_we_n(we_n), .sram_ub_n(ub_n), .sram_lb_n(lb_n),
	.sd_cs_n(sd_cs_n), .sd_cs1_n(), .sd_sclk(sd_sclk), .sd_mosi(sd_mosi), .sd_miso(sd_miso), .ps2_clk_in({1'b1,ps2c}), .ps2_dat_in({1'b1,ps2d}), .ps2_clk_low(), .ps2_dat_low(),
	.keyb_row_n(krow_n), .keyb_col_n(kcol_n), .joy_pins(6'h3F), .joy_sel(), .buttons_n(3'b111), .uart_tx(),
	.vid_r(r), .vid_g(g), .vid_b(b), .vid_ce(ce), .vid_hbl(hbl), .vid_vbl(vbl), .vid_hs(hs), .vid_vs(vs), .vid_blank(), .vid_border(),
	.locked_sys(1'b1), .vid_lines(10'd312), .io_osd(), .io_strobe(), .io_din(), .audio_l(), .audio_r(), .pcm_l(pcm), .pcm_r(), .pcm_ce(),
	.misc(), .video_cfg(), .pos_cfg(), .i2c_low());
endmodule
