// the C64 and its 1541 with the SRAM outside (the bench is the chip)
module tb_drive(input clk_sys, input reset, input ntsc, input [63:0] keys, input mounted, present, readonly, drive_reset, par,
	output hsync, vsync, output [20:0] sram_a, output [15:0] sram_dout, sram_drive, input [15:0] sram_din, output sram_oe_n, sram_we_n, sram_ub_n, sram_lb_n,
	output led, motor, modified, output [6:0] track, saved_track, output [3:0] saved, output c_atn, c_clk, c_data, d_clk, d_data,
	output [15:0] dbg_pc, output [12:0] dbg_len, output [1:0] dbg_stp, output dbg_present, dbg_wps, dbg_sync_n, dbg_mode);
wire drv_req, drv_we, drv_ack; wire [19:0] drv_a; wire [7:0] drv_d, drv_q;
assign dbg_stp = drive.stp; assign dbg_present = drive.disk_present; assign dbg_wps = drive.wps_reg; assign dbg_sync_n = drive.sync_n; assign dbg_mode = drive.mode; assign dbg_pc = {1'b1, drive.rom_addr}; assign dbg_len = drive.track_new;
c64_machine c64(.clk_sys(clk_sys), .reset(reset), .ntsc(ntsc), .pause(1'b0), .vic_variant(2'd0), .palette(3'd0), .cia_new(1'b0), .turbo_mode(2'd0), .turbo_speed(2'd0),
	.sid_ver(2'd0), .sid_mode(3'd0), .sid_digifix(1'b1), .sid_filter(2'd3), .keys(keys), .restore(1'b0), .joy_a(7'd0), .joy_b(7'd0), .pot1(8'd255), .pot2(8'd255), .pot3(8'd255), .pot4(8'd255),
	.hsync(hsync), .vsync(vsync), .r(), .g(), .b(), .audio_l(), .audio_r(),
	.iec_data_o(c_data), .iec_clk_o(c_clk), .iec_atn_o(c_atn), .iec_data_i(d_data), .iec_clk_i(d_clk),
	.cass_motor(), .cass_write(), .cass_sense(1'b1), .cass_read(1'b1),
	.host_req(1'b0), .host_we(1'b0), .host_a(21'd0), .host_d(16'd0), .host_be(2'b11), .host_q(), .host_ack(),
	.cart_id(8'd255), .cart_exrom(1'b1), .cart_game(1'b1), .cart_loading(1'b0), .cart_bank_wr(1'b0), .cart_bank_num(8'd0), .cart_bank_addr(8'd0), .cart_bank_hi(1'b0), .cart_bank_16k(1'b0), .cart_button(1'b0), .reu_cfg(2'd0), .digimax(2'd0), .dac_l(), .dac_r(), .user_pb_o(u_pb), .user_pb_i(par ? par_d : 8'hFF), .user_pc2_n(u_pc2), .user_flag2_n(par ? par_s : 1'b1), .sid_cfg(4'd0), .sid_fc_off(13'd0),
	.drv_req(drv_req), .drv_we(drv_we), .drv_a(drv_a), .drv_d(drv_d), .drv_q(drv_q), .drv_ack(drv_ack),
	.sram_a(sram_a), .sram_dout(sram_dout), .sram_drive(sram_drive), .sram_din(sram_din), .sram_oe_n(sram_oe_n), .sram_we_n(sram_we_n), .sram_ub_n(sram_ub_n), .sram_lb_n(sram_lb_n));
wire [7:0] u_pb, par_d; wire u_pc2, par_s;
c1541_next drive(.clk(clk_sys), .reset(drive_reset), .ntsc(ntsc), .pause(1'b0), .ext_en(par), .par_data_i(u_pb), .par_stb_i(u_pc2), .par_data_o(par_d), .par_stb_o(par_s), .mounted(mounted), .present(present), .readonly(readonly),
	.iec_atn_i(c_atn), .iec_data_i(c_data), .iec_clk_i(c_clk), .iec_data_o(d_data), .iec_clk_o(d_clk),
	.led(led), .motor(motor), .track(track), .modified(modified), .saved(saved), .saved_track(saved_track),
	.mem_req(drv_req), .mem_we(drv_we), .mem_a(drv_a), .mem_d(drv_d), .mem_q(drv_q), .mem_ack(drv_ack));
endmodule
