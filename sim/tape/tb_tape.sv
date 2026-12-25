// the C64 and its tape recorder (the bench is the SRAM and the control CPU)
module tb_tape(input clk_sys, input reset, input [63:0] keys, input play, new_tape, input [1:0] version, input [7:0] put, input put_wr,
	output hsync, vsync, output [20:0] sram_a, output [15:0] sram_dout, sram_drive, input [15:0] sram_din, output sram_oe_n, sram_we_n, sram_ub_n, sram_lb_n,
	output [12:0] room, output motor, err, tape_read);
wire cass_motor; assign motor = ~cass_motor;
c64_machine c64(.clk_sys(clk_sys), .reset(reset), .ntsc(1'b0), .pause(1'b0), .vic_variant(2'd0), .palette(3'd0), .cia_new(1'b0), .turbo_mode(2'd0), .turbo_speed(2'd0),
	.sid_ver(2'd0), .sid_mode(3'd0), .sid_digifix(1'b1), .sid_filter(2'd3), .keys(keys), .restore(1'b0), .joy_a(7'd0), .joy_b(7'd0), .pot1(8'd255), .pot2(8'd255), .pot3(8'd255), .pot4(8'd255),
	.hsync(hsync), .vsync(vsync), .r(), .g(), .b(), .audio_l(), .audio_r(),
	.iec_data_o(), .iec_clk_o(), .iec_atn_o(), .iec_data_i(1'b1), .iec_clk_i(1'b1),
	.cass_motor(cass_motor), .cass_write(), .cass_sense(~play), .cass_read(tape_read),
	.cart_id(8'd255), .cart_exrom(1'b1), .cart_game(1'b1), .cart_loading(1'b0), .cart_bank_wr(1'b0), .cart_bank_num(8'd0), .cart_bank_addr(8'd0), .cart_bank_hi(1'b0), .cart_bank_16k(1'b0), .cart_button(1'b0), .reu_cfg(2'd0), .digimax(2'd0), .dac_l(), .dac_r(), .user_pb_o(), .user_pb_i(8'hFF), .user_pc2_n(), .user_flag2_n(1'b1), .sid_cfg(4'd0), .sid_fc_off(13'd0),
	.host_req(1'b0), .host_we(1'b0), .host_a(21'd0), .host_d(16'd0), .host_be(2'b11), .host_q(), .host_ack(),
	.drv_req(1'b0), .drv_we(1'b0), .drv_a(20'd0), .drv_d(8'd0), .drv_q(), .drv_ack(),
	.sram_a(sram_a), .sram_dout(sram_dout), .sram_drive(sram_drive), .sram_din(sram_din), .sram_oe_n(sram_oe_n), .sram_we_n(sram_we_n), .sram_ub_n(sram_ub_n), .sram_lb_n(sram_lb_n));
c1530 tape(.clk32(clk_sys), .restart_tape(new_tape), .wav_mode(1'b0), .tap_version(version), .host_tap_in(put), .host_tap_wrreq(put_wr), .tap_fifo_wrfull(), .tap_fifo_free(room), .tap_fifo_error(err),
	.cass_sense(~play), .cass_read(tape_read), .cass_write(1'b1), .cass_motor(cass_motor), .cass_run());
endmodule
