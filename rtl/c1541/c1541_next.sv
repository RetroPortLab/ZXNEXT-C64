// NEXTC64: a 1541 (MiSTer's: Dar's and Sorgelig's drive with Robin
// Wünderlich's reading of the disk as flux), one drive, with nothing of its
// own in block RAM but its 2 KB of RAM.
//
// Its ROM and its disk are in the Next's SRAM, read and written through the
// half of the SRAM's time the C64 doesn't use (rtl/c64_machine.sv):
//   0x018000  the drive's ROM, 32 KB as the 6502 sees 8000-FFFF (a 16 KB ROM
//             is there twice)
//   0x020000  the disk as it is on the surface: 8 KB for each half track
//             (0-83), a G64's track: two bytes of length, then the GCR bytes
// The control CPU puts a disk there whole (fw/d64.c) and says so (mounted);
// the head then reads bytes as the disk turns and writes them back a bit at a
// time.  When a track has been written and the drive has gone back to
// reading for half a second (or the head or the motor moves on), saved goes
// up by one with the half track's number, and the control CPU puts that
// track back in the file.
//
// clk is clk_sys (31.5 or 32.727 MHz); the drive's own 16 MHz is one clock
// in about two (ce).
//
// GPL-3.0 (Tyke / Retro Port Lab)
module c1541_next
(
	input         clk,
	input         reset,         // (the drive's: with the C64's, or no ROM)
	input         ntsc,          // clk is 32.727 MHz
	input         pause,

	input         mounted,       // one clock: a disk was put in (present) or taken out
	input         present,
	input         readonly,

	// the parallel cable to the C64's user port (ext_en: it and its 8 KB of RAM are fitted)
	input         ext_en,
	input   [7:0] par_data_i,
	input         par_stb_i,
	output  [7:0] par_data_o,
	output        par_stb_o,

	input         iec_atn_i, iec_data_i, iec_clk_i,
	output        iec_data_o, iec_clk_o,

	output        led,
	output        motor,
	output reg [6:0] track = 7'd34,          // half tracks (34: track 18)
	output reg    modified = 0,              // the track under the head has been written
	output reg [3:0] saved = 0,              // goes up by one for each track to put back,
	output reg [6:0] saved_track = 0,        // this one

	// the SRAM (bytes)
	output reg        mem_req = 0,           // held until mem_ack
	output reg        mem_we = 0,
	output reg [19:0] mem_a = 0,
	output reg  [7:0] mem_d = 0,
	input       [7:0] mem_q,
	input             mem_ack
);

// ------------------------------------------------------------ clocks
reg ce = 0;
reg [5:0] acc = 0;
// 16 MHz: 32 clocks in 63 (PAL), 22 in 45 (NTSC)
wire [6:0] acc_n = acc + (ntsc ? 6'd22 : 6'd32);
wire       acc_o = acc_n >= (ntsc ? 7'd45 : 7'd63);
always @(posedge clk) begin
	ce  <= acc_o;
	acc <= acc_o ? acc_n - (ntsc ? 6'd45 : 6'd63) : acc_n[5:0];
end

reg ph2_r = 0, ph2_f = 0;
always @(posedge clk) begin : phases
	reg [3:0] div;
	reg       ena, ena1;
	ena1 <= ~pause;
	if (div[2:0]) ena <= ena1;
	ph2_r <= 0;
	ph2_f <= 0;
	if (ce) begin
		div   <= div + 1'd1;
		ph2_r <= ena && !div[3] && !div[2:0];
		ph2_f <= ena &&  div[3] && !div[2:0];
	end
end

wire iec_atn, iec_data, iec_clk, reset_drv;
iecdrv_sync atn_sync(clk, iec_atn_i,  iec_atn);
iecdrv_sync dat_sync(clk, iec_data_i, iec_data);
iecdrv_sync clk_sync(clk, iec_clk_i,  iec_clk);
iecdrv_sync rst_sync(clk, reset, reset_drv);

// ------------------------------------------------------------ the disk in the slot
// (c1541_drv's: a change of disk is seen by the drive as the write-protect
// light going dark, light, dark)
localparam IDLE = 2'd0, MOUNT_REMOVED = 2'd1, MOUNT_EMPTY = 2'd2;
reg  [1:0] state = IDLE;
reg        ro = 0, disk_present = 0, has_disk = 0, wps_reg = 0;
reg [21:0] phase_timer = 0;

always @(posedge clk) begin
	if (mounted) begin
		ro <= readonly;
		if (present) begin
			state        <= has_disk ? MOUNT_REMOVED : MOUNT_EMPTY;
			disk_present <= 0;
			wps_reg      <= has_disk;
			phase_timer  <= 22'h3FFFFF;       // ~262 ms
		end
		else begin
			state        <= IDLE;
			disk_present <= 0;
			wps_reg      <= has_disk;
			phase_timer  <= has_disk ? 22'h3FFFFF : 22'd0;
		end
		has_disk <= present;
	end
	else if (ce) begin
		if (phase_timer != 0) phase_timer <= phase_timer - 1'd1;
		else case (state)
			MOUNT_REMOVED: begin state <= MOUNT_EMPTY; phase_timer <= 22'h3FFFFF; disk_present <= 0; wps_reg <= 0; end
			MOUNT_EMPTY:   begin state <= IDLE;        phase_timer <= 22'h3FFFFF; disk_present <= 0; wps_reg <= 1; end
			default:       begin state <= IDLE; disk_present <= has_disk; wps_reg <= has_disk ? ro : 1'b0; end
		endcase
	end
end

// ------------------------------------------------------------ the drive
wire        mode, mtr, act, rom_cs;
wire  [1:0] stp, freq;
wire [14:0] rom_addr;
reg   [7:0] rom_data = 0;
wire  [7:0] gcr_do, gcr_di;
wire        sync_n, byte_n, gcr_we;
wire        iec_data_d, iec_clk_d;

assign iec_data_o = iec_data_d | reset_drv;
assign iec_clk_o  = iec_clk_d  | reset_drv;
wire        ext_on = ext_en & ~reset_drv;
wire  [7:0] par_d;
wire        par_s;
assign par_data_o = ext_on ? par_d : 8'hFF;
assign par_stb_o  = par_s | ~ext_on;
assign led   = act & ~reset_drv;
assign motor = mtr & ~reset_drv;

c1541_logic c1541_logic
(
	.clk(clk), .reset(reset_drv), .ce(ce), .ph2_r(ph2_r), .ph2_f(ph2_f),
	.iec_clk_in(iec_clk & iec_clk_o), .iec_data_in(iec_data & iec_data_o), .iec_atn_in(iec_atn),
	.iec_clk_out(iec_clk_d), .iec_data_out(iec_data_d),
	.ext_en(ext_on), .par_data_in(par_data_i), .par_stb_in(par_stb_i), .par_data_out(par_d), .par_stb_out(par_s),
	.rom_cs(rom_cs), .rom_addr(rom_addr), .rom_data(rom_data),
	.ds(2'd0), .din(gcr_do), .dout(gcr_di), .mode(mode), .stp(stp), .mtr(mtr), .freq(freq),
	.sync_n(sync_n), .byte_n(byte_n), .wps_n(~wps_reg), .tr00_sense_n(|track), .act(act)
);

reg  [12:0] track_new = 0;
wire [15:0] bit_addr;
wire        bit_di, bit_we;
reg   [7:0] cur = 0;                // the byte the head is over
reg  [12:0] cur_idx = 13'h1FFF;     // (none)
wire [12:0] idx = bit_addr[15:3];

c1541_direct_gcr c1541_direct_gcr
(
	.clk(clk), .ce(ce), .reset(reset_drv),
	.dout(gcr_do), .din(gcr_di), .mode(mode), .mtr(mtr), .freq(freq), .wps_n(~wps_reg), .sync_n(sync_n), .byte_n(byte_n),
	.disk_present(disk_present), .we(gcr_we),
	.track_new(track_new), .bit_addr(bit_addr), .bit_do(cur[~bit_addr[2:0]]), .bit_di(bit_di), .bit_we(bit_we)
);

// the head's arm, and when a written track is to be put back in the file
// (c1541_drv's; here a reset leaves the head where it is and loses nothing)
reg [23:0] read_timer = 0;
reg  [1:0] stp_old = 2'b11, move = 0;
reg        armed = 0;            // the drive has been through a reset (not before: the stepper's lines are not yet its own)
reg        track_chg = 1;
wire       save_now = modified && ((mode && read_timer == 24'd16_000_000) || !mtr || reset_drv);
always @(posedge clk) begin
	track_chg <= 0;
	stp_old <= stp;
	move    <= stp - stp_old;
	if (reset_drv) begin armed <= 1; move <= 0; end

	if (gcr_we && disk_present) modified <= 1;
	if (mounted) begin modified <= 0; track_chg <= 1; end

	if (armed && !reset_drv && mtr && move[0]) begin
		if (~move[1] && track < 7'd83) begin track <= track + 1'b1; track_chg <= 1; end
		if ( move[1] && track > 7'd0)  begin track <= track - 1'b1; track_chg <= 1; end
		if (modified) begin saved <= saved + 1'd1; saved_track <= track; end
		modified <= 0;
	end
	else if (save_now) begin saved <= saved + 1'd1; saved_track <= track; modified <= 0; end

	if (!mode) read_timer <= 0;
	else if (read_timer != 24'd16_000_000) read_timer <= read_timer + 1'd1;
end

// ------------------------------------------------------------ the SRAM
// One thing at a time, the most pressing first: a written byte, the track's
// length (after the head moves or the disk changes), the byte under the
// head, the 6502's ROM byte (wanted within a 1 MHz cycle: an access takes at
// most 8 clocks, so all four fit with room).
localparam K_WR = 2'd0, K_LEN = 2'd1, K_RD = 2'd2, K_ROM = 2'd3;
reg  [1:0] kind = 0;
reg        wr_pend = 0, rom_pend = 0, len_pend = 1, len_hi = 0, stale = 0, ph2_d = 0;
reg [12:0] wr_idx = 0, rd_idx = 0;
reg  [6:0] wr_slot = 0;
reg  [7:0] wr_d = 0, len_lo = 0;
wire [6:0] slot = track + 7'd16;    // 0x020000 + 0x2000 a half track
wire [7:0] base = cur_idx == idx ? cur : 8'h55;
wire [7:0] newb = (base & ~(8'h80 >> bit_addr[2:0])) | ({8{bit_di}} & (8'h80 >> bit_addr[2:0]));

always @(posedge clk) begin
	ph2_d <= ph2_f;
	if (!mem_req) begin
		stale <= 0;
		if (wr_pend)       begin mem_req <= 1; kind <= K_WR;  mem_we <= 1; mem_a <= {wr_slot, wr_idx}; mem_d <= wr_d; wr_pend <= 0; end
		else if (len_pend) begin mem_req <= 1; kind <= K_LEN; mem_we <= 0; mem_a <= {slot, 12'd0, len_hi}; end
		else if (cur_idx != idx)
		                   begin mem_req <= 1; kind <= K_RD;  mem_we <= 0; mem_a <= {slot, idx}; rd_idx <= idx; end
		else if (rom_pend) begin mem_req <= 1; kind <= K_ROM; mem_we <= 0; mem_a <= {5'b00011, rom_addr}; rom_pend <= 0; end
	end
	else if (mem_ack) begin
		mem_req <= 0;
		mem_we  <= 0;
		case (kind)
			K_WR:  ;
			K_LEN: if (!stale) begin
			           if (!len_hi) begin len_lo <= mem_q; len_hi <= 1; end
			           else begin track_new <= {mem_q[4:0], len_lo}; len_pend <= 0; len_hi <= 0; cur_idx <= 13'h1FFF; end
			       end
			K_RD:  if (!stale) begin cur <= mem_q; cur_idx <= rd_idx; end
			K_ROM: rom_data <= mem_q;
		endcase
	end

	if (ph2_d && rom_cs) rom_pend <= 1;              // (the 6502's address is new)

	// a bit written: the whole byte goes back
	if (bit_we) begin
		cur     <= newb;
		cur_idx <= idx;
		wr_d    <= newb;
		wr_idx  <= idx;
		wr_slot <= slot;
		wr_pend <= 1;
		stale    <= 1;                                // (a byte on its way from the SRAM is an old one)
	end
	// the head moved or the disk changed: the track's length again, then its byte
	if (track_chg) begin len_pend <= 1; len_hi <= 0; cur_idx <= 13'h1FFF; stale <= 1; end
end
endmodule

module iecdrv_sync #(parameter WIDTH = 1)
(
	input                  clk,
	input      [WIDTH-1:0] in,
	output reg [WIDTH-1:0] out
);
reg [WIDTH-1:0] s1,s2;
always @(posedge clk) begin
	s1 <= in;
	s2 <= s1;
	if(s1 == s2) out <= s2;
end
endmodule
