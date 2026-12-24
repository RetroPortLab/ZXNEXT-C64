// (the drive bench runs without the SID: most of the simulation's time goes on it)
module sid_top(input reset, clk, ce_1m, input [1:0] cs, input we, input [4:0] addr, input [7:0] data_in, output [7:0] data_out,
	input [12:0] fc_offset_l, input [7:0] pot_x_l, pot_y_l, input [17:0] ext_in_l, output [17:0] audio_l,
	input [12:0] fc_offset_r, input [7:0] pot_x_r, pot_y_r, input [17:0] ext_in_r, output [17:0] audio_r,
	input [1:0] filter_en, mode, input [3:0] cfg, input ld_clk, input [11:0] ld_addr, input [15:0] ld_data, input ld_wr);
assign data_out = 8'hFF; assign audio_l = 0; assign audio_r = 0;
endmodule
