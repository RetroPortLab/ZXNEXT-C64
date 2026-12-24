//-------------------------------------------------------------------------------
//
// C1541 direct gcr module
// (C) 2021 Alexey Melnikov
//
// ------------------------------------------------------------------------------
// Major Updates 2025/2026 by Robin Wünderlich:
//  - low level read logic (based on schematics)
//  - disk rotation simulation
//  - non blocking track read/write
//  - AGC flux events (weak bits)
//  - 64 bit track buffer
//  - skew preserving track change
//
// NEXTC64 (Tyke / Retro Port Lab): the track is no longer held here.  Its
// bits are asked for by address (bit_addr: 16 + the bit's number, as before,
// the track's two length bytes being bits 0-15) and the store, in the Next's
// SRAM, is c1541_next.sv's.  The drive's speed is fixed at 300 RPM with no
// wobble, and the table of reciprocals is read a clock ahead (a block RAM).
//
// TODO:
// - investigate potential T65 inaccurate so_n handling (e.g. not preventing
// so_n sampling for upto 2 cycles into next instruction after an instruction
// sets/clears overflow)
//
//-------------------------------------------------------------------------------

module c1541_direct_gcr
(
	input        clk,
	input        ce,
	input        reset,

	output [7:0] dout,
	input  [7:0] din,
	input        mode,
	input        mtr,
	input  [1:0] freq,
	input        wps_n,
	output       sync_n,
	output       byte_n,

	input        disk_present,
	output       we,

	input  [12:0] track_new,     // the track's length in bytes (0: nothing there)
	output [15:0] bit_addr,
	input         bit_do,        // the bit at bit_addr
	output        bit_di,
	output        bit_we
);

// (everything declared before it is used: Vivado wants that)
reg [12:0] track_len, len_valid;
reg [15:0] buff_addr;
reg  [7:0] buff_di;
reg        buff_we;
reg  [9:0] shreg;              // UD2 74LS164, UE4A+UE4B 74LS74 (UC1)
reg  [3:0] UF4_enc_phase_cnt;  // 74LS193 (UC1)
reg  [3:0] UE6_enc_clk_cnt;    // 74LS193
reg  [2:0] UE3_bit_cnt;        // 74LS191 (UC1)
reg  [2:0] UD3_bit_cnt_w;      // 74LS165 (UC1)
reg  [9:0] flux_cnt;
reg        hf;                 // data from head
reg        ht;                 // data to head
reg [13:0] recip;
wire       buff_do = bit_do;

assign we          = buff_we;
assign dout        = shreg[7:0];
assign bit_addr    = buff_addr;
assign bit_di      = ht;
assign bit_we      = buff_we;


wire [31:0] random_data;
random_xor lfsr(
	.clock(clk),
	.reset(reset),
	.seed(0),
	.lfsr(random_data)
);

reg [8:0] reload_flux  = 9'd288;
reg [8:0] reload_noise = 9'd32;

// Precompute random noise delays so flux events load the timer.
always @(posedge clk) begin
	if (random_data[20:16] < 5'd31)
		reload_flux <= 9'd288 + {4'd0, random_data[20:16]};

	if (random_data[24:16] < 9'd367)
		reload_noise <= 9'd32 + random_data[24:16];
end

// 1541 part designations are based on the schematics in:
// "Commodore 1541 Troubleshooting & Repair Guide – M. Peltier".
// the UC1 chip integrates several discrete 1540 parts,
// which are referenced by their 1540 designations
assign sync_n = ~&shreg | ~mode;                               // UC2  (UC1)
assign byte_n = ~&UE3_bit_cnt | &shreg | UF4_enc_phase_cnt[1]; // UF3C (UC1) (soe: c1541_logic)


// Three wraps without SYNC request a byte-alignment step.
reg  [1:0] align_revs;
wire       align_step = mode && mtr && disk_present &&
                        (&align_revs) && (UE3_bit_cnt == 3'd0);

// clks per bitcell in relation to track length:
// = (CLK_FREQ / (8 * (BASE_RPM/60))) / track_len
localparam [19:0] rot_target = 20'd400_000;
reg        [19:0] rot_clk_cnt;

// use len_valid as proxy for empty (half) tracks
wire [12:0] track_new_adj = (track_new > 'd6000) ? track_new : len_valid;
wire [12:0] track_len_adj = (track_len > 'd6000) ? track_len : len_valid;
wire buff_do_adj = (track_len > 'd6000) ? buff_do : buff_addr[0];
wire flux_real = mode && disk_present &&
                 (rot_clk_cnt >= rot_target) && buff_do_adj;

// precalc reciprocals for track_len_adj = 6000 .. 8191
(* rom_style = "block" *) reg [13:0] rec[0:2191];
initial begin
	integer i;
	for(i = 0; i < 2192; i = i + 1) begin
		rec[i] = 14'((1 << 26) / (i + 6000));
	end
end
wire [12:0] rec_a = track_len_adj - 13'd6000;
always @(posedge clk) recip <= rec[rec_a[11:0]];

always @(posedge clk) begin
	buff_we <= 0;

	if(reset) begin
		buff_addr           <= 16;
		UE3_bit_cnt         <= 0;
		UD3_bit_cnt_w       <= 0;
		align_revs          <= 0;
		shreg               <= 0;
		hf                  <= 0;
		ht                  <= 0;
		rot_clk_cnt         <= 0;
		UF4_enc_phase_cnt   <= 0;
		UE6_enc_clk_cnt     <= 0;
		flux_cnt            <= 10'd256;
		track_len           <= 0;
		len_valid           <= 'd7142;
	end
	else if(ce) begin

		// simulate independent rotation of disk (usually at 300RPM):
		// let drive read logic self sync on the data,
		// if writing, synchronize to encoder/decoder phase
		if(mode) begin
			if(rot_clk_cnt >= rot_target) begin
				rot_clk_cnt <=  rot_clk_cnt - rot_target + track_len_adj;
				if (track_new_adj == track_len_adj) begin
					if(buff_addr >= {track_len_adj + 1'd1, 3'b111}) begin
						buff_addr <= 16'd16;
						if (!(&align_revs)) align_revs <= align_revs + 2'd1;
					end else begin
						buff_addr <=  buff_addr + 1'd1;
					end
				end
			end else if(mtr)
				rot_clk_cnt <= rot_clk_cnt + track_len_adj;
				else rot_clk_cnt <= 0;
		end else
			if(&UE6_enc_clk_cnt && (UF4_enc_phase_cnt[1:0] == 2'b01)) begin
				if(buff_addr >= {track_len_adj + 1'd1, 3'b111}) buff_addr <= 16;
				else buff_addr <=  buff_addr + 1'd1;
			end

		// drivers of hf (flux reversals from data, or random flux reversals)
		hf <= mode && (flux_real || !flux_cnt);

		// random flux reversal counter (weak bits/bad gcr)
		// Delay noise after real flux, then reload the timer between noise pulses.
		case ({flux_real, !flux_cnt})
			2'b00:   flux_cnt <= flux_cnt - 10'd1;
			2'b01:   flux_cnt <= {1'b0, reload_noise};
			default: flux_cnt <= {1'b0, reload_flux};
		endcase

		// encoder-decoder clock, divider based on freq
		// flux reversals reset UE6 and UF4 counters
		if (hf) begin
			UE6_enc_clk_cnt   <= {2'b00,freq};
			UF4_enc_phase_cnt <= 0;
		end else if (&UE6_enc_clk_cnt) begin
			UE6_enc_clk_cnt   <= {2'b00,freq};
			UF4_enc_phase_cnt <= UF4_enc_phase_cnt + 1'b1;
		end else begin
			UE6_enc_clk_cnt   <= UE6_enc_clk_cnt + 1'b1;
		end

		// encoder-decoder
		// a one bit will be clocked into the shift register in phase b0010.
		// if the allowed time window expires without a flux reversal 0 bits
		// will be clocked into the shift register (phases b0110, b1010 etc.)
		if(&UE6_enc_clk_cnt && !hf) begin
			// transition into phase bxx10
			if(UF4_enc_phase_cnt[1:0] == 2'b01) begin
				shreg          <= {shreg[8:0], ~|UF4_enc_phase_cnt[3:2]}; // UE5a (UC1)
				UE3_bit_cnt    <= align_step ? 3'd2 : UE3_bit_cnt + 3'd1;
				UD3_bit_cnt_w  <= UD3_bit_cnt_w + 1'b1;
				if (align_step) align_revs <= 0;
			end
			// transition into phase bxx11
			else if((UF4_enc_phase_cnt[1:0] == 2'b10) && (&UE3_bit_cnt)) begin
				buff_di        <= din;
				UD3_bit_cnt_w  <= 0;
			end
			// transition into phase bxx00 (writing)
			else if((UF4_enc_phase_cnt[1:0] == 2'b11)) begin
				if(!mode) begin
					ht <= buff_di[~UD3_bit_cnt_w];
					if(wps_n) buff_we <= ~mode;
				end
			end
		end

		if(~sync_n) UE3_bit_cnt <= 0;
		if (!mode || !mtr || !disk_present || !sync_n) align_revs <= 0;

		// adjustment for disk geometry if head moves to new track
		// use valid length of neighbouring track as proxy for empty track
		track_len <= track_new;
		if(track_new_adj != track_len_adj) begin
			if(track_new > 'd6000) len_valid <= track_new;
			buff_addr <= 16'(((43'h0 + ((buff_addr - 16) * track_new_adj)) * recip) >> 26) + 16'd16;
			end
	end
end

endmodule
