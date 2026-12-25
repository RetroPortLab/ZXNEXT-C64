// AmigaNext Pi memory: the Next's Raspberry Pi Zero (accelerator header) as
// a memory board for the AGA core's 68020 (64 MB Zorro III, or 4 MB Zorro II).
//
// The Pi runs a program (pi/piram.c: a Linux program the firmware types into
// NextPi's console, or bare metal on a Pi SD card of its own) that keeps the
// memory in the Pi's RAM and answers steps on its GPIO pins.  The Pi's GPIO
// n is the FPGA's accel_io[n].
//
//   GPIO  0-13  AD13:0 } address bits 16:1, then data (both directions)
//   GPIO 26-27  AD15:14 }
//   GPIO 14-15  left alone: the Pi's serial console (the firmware starts
//               the Pi program through it; amiganext_core drives GPIO 15)
//   GPIO 16-20  A21:A17, from the FPGA
//   GPIO 21-22  command, from the FPGA: 0 read, 1 write low byte (LDS),
//               2 write high byte (UDS), 3 write word
//   GPIO 23     REQ, from the FPGA: toggles once per step
//   GPIO 24     ACK, from the Pi: copies REQ when the Pi has done the step
//   GPIO 25     READY, from the Pi: high while the program runs (pulled
//               down on the FPGA side, so NextPi or no Pi reads as absent)
//
// The pager (0.12.84).  With a 512 KB Kickstart the SRAM has 512 KB that
// nothing uses (the "$E0 half" of the Kickstart space, SRAM words
// $100000-$13FFFF).  While the firmware allows it and the Pi program knows
// page steps, the board is kept there in 4 KB pages (a pool of 64 sets x 2
// ways), and the 68020 reads and writes it at SRAM speed, through cd32.v's
// SRAM arbiter while the CPU waits.  Only a page that is not in the pool
// goes to the Pi, whole: first the page it replaces if that was written to,
// then the page wanted.  The pool is emptied when the pager comes on (a new
// Pi program has a cleared memory); an Amiga reset keeps it, as it keeps
// the Pi's memory.
//
// Page steps: an address step whose A21 pin (GPIO 20) is set, then a step
// with command 3 (which with A21 clear sets the Pi's 4 MB page, below):
//   address step: AD13:0 the page (4 KB, in 64 MB), AD15:14 the operation
//   (1 page in, 2 page out), A20:A17 (GPIO 16-19) how long the Pi waits
//   between pushed words
//   page in:  the FPGA lets go of AD and moves REQ once; the Pi drives AD
//             and toggles ACK once per word without waiting: 2048 words and
//             a checksum (the FPGA takes AD as it was in the clock the ACK
//             edge arrived); then a last step in which the Pi lets go of AD
//   page out: 2048 words and the checksum, a step each; a report step (the
//             Pi drives 0: the page is kept); a last step (it lets go of AD)
//   checksum = $4000 + page + the sum of the words, 16 bits
// A bad checksum, or words coming faster than the SRAM takes them, is tried
// again, up to eight times, and then the board stops as after a timeout.
//
// Without the pager (a 1 MB Kickstart, pi_pager=0 in the config file, or an
// older Pi program) each access is its own steps, as in the first version
// of this link (the read streams and the write queue of 0.12.83 made way for
// the pager: the core has no room for both):
//   write: address + command, then the data (FPGA drives AD both times)
//   read:  address, then a step in which the FPGA lets go of AD and the Pi
//          drives the word (command 0: a single read), then a step in which
//          the Pi lets go
//   pages: the pins carry 21 address bits (4 MB); a program with 64 MB keeps
//          the upper bits as its page, set by an address step with the page
//          number on the pins followed by a step with command 3, sent only
//          when an access needs another page than the last one
//
// The FPGA drives nothing until the firmware has enabled the bridge and the
// Pi program has announced itself (pulses on READY, then high: eight from a
// program that knows single words only, twelve with read streams, fifteen
// with 64 MB, eighteen with page steps).  A step that takes longer than
// about 2.4 s (the Pi program stopped; Linux on the Pi can pause it now and
// then, for milliseconds or, rarely, much longer) ends the access with $FFFF
// and turns the bridge off until the next reset.
//
// GPL-3.0

module pi_bridge
(
	input             clk,          // clk_sys
	input             reset,        // Amiga reset: re-arms after a timeout

	// CPU side (toggle handshake, as the SRAM port)
	input             req_t,
	output reg        ack_t = 0,
	input      [25:1] addr,         // within the board: 64 MB, or 4 MB (A21:A1) with a program that has no pages
	input             we,
	input             u_n,
	input             l_n,
	input      [15:0] wdata,
	input             fetch,        // (a read: an instruction fetch; not used since the read streams went)
	output reg [15:0] rdata = 16'hFFFF,
	input             enable,       // from the firmware: it has started the Pi program
	input       [3:0] setup_n,      // clocks the pins settle before REQ moves (9: about 350 ns)
	input       [3:0] latch_n,      // clocks from ACK to taking the Pi's data (9)
	output            present,      // Pi program running: offer the board
	output            big,          // that program has 64 MB

	// the pager
	input             pg_en,        // firmware: the pager may be used (and a 512 KB Kickstart: the pool is free)
	input       [3:0] gap,          // the Pi's wait between the words of a page it pushes
	output            pg_on,        // the pager has the board
	output reg        s_req = 0,    // the pool in the SRAM (cd32.v): held until s_ack
	input             s_ack,        // (one clock; s_rdata then)
	output     [23:1] s_addr,
	output reg        s_we = 0,
	output reg        s_u_n = 0,
	output reg        s_l_n = 0,
	output reg [15:0] s_wdata = 0,
	input      [15:0] s_rdata,

	// accelerator header
	input      [27:0] pi_in,
	output     [27:0] pi_out,
	output     [27:0] pi_oe
);

// ------------------------------------------------------------------ inputs
reg  [2:0] ready_s = 0, ack_s = 0;
reg [15:0] ad_s1 = 0, ad_s2 = 0;
always @(posedge clk) begin
	ready_s <= {ready_s[1:0], pi_in[25]};
	ack_s   <= {ack_s[1:0],   pi_in[24]};
	ad_s1   <= {pi_in[27:26], pi_in[13:0]};
	ad_s2   <= ad_s1;
end

reg  dead = 0;                       // timed out: off until reset

// The Pi's own system (AlpineNext's SPI link, NextPi's audio) may drive any
// of these pins, so READY being high is not enough.  The bridge arms only
// after the firmware has enabled it and the Pi program has then announced
// itself with at least eight pulses on READY, once READY has stayed high for
// 144 us (the pulses are much shorter); READY must stay high after that.
reg  [4:0] pulses = 0;
reg [12:0] high_t = 0;
reg        armed = 0, pages = 0, pg_ops = 0;
always @(posedge clk) begin
	if (!enable) begin pulses <= 0; high_t <= 0; armed <= 0; end
	else begin
		if (ready_s[1] & ~ready_s[2] & ~&pulses) pulses <= pulses + 1'd1;
		if (!ready_s[2]) high_t <= 0;
		else if (!high_t[12]) high_t <= high_t + 1'd1;
		if (!armed && pulses[4:3] != 2'b00 && high_t[12]) begin armed <= 1; pages <= (pulses >= 5'd14); pg_ops <= (pulses >= 5'd18); end
	end
end
wire on   = enable & armed & ready_s[2] & ready_s[1] & ~dead;
assign present = on;
assign big     = pages;

// ------------------------------------------------------------------ outputs
reg [15:0] ad_o  = 0;
reg        ad_oe = 0;
reg  [4:0] ah_o  = 0;
reg  [1:0] cmd_o = 0;
reg        req_o = 0;

assign pi_out = {ad_o[15:14], 2'b00, req_o, cmd_o, ah_o, 2'b00, ad_o[13:0]};
assign pi_oe  = on ? {{2{ad_oe}}, 2'b00, 8'hFF, 2'b00, {14{ad_oe}}} : 28'd0;

// ------------------------------------------------------------------ the pager's pool
// A set (A17:A12 of the address in the board) has two ways, each {valid,
// dirty, page[13:0]}, and a bit that says which way was used least lately.
reg        pg_want_d = 0;
reg        clr = 0;                  // the tags are being cleared
reg  [5:0] clr_a = 0;
wire       pg_want = on & pg_ops & pg_en;
assign     pg_on   = pg_want & ~clr;
wire [13:0] vpage = addr[25:12];
wire  [5:0] t_a   = clr ? clr_a : addr[17:12];
(* ram_style = "distributed" *) reg [15:0] tg0 [0:63];
(* ram_style = "distributed" *) reg [15:0] tg1 [0:63];
(* ram_style = "distributed" *) reg        lrw [0:63];
wire [15:0] q0 = tg0[t_a], q1 = tg1[t_a];
wire        hit0 = q0[15] && q0[13:0] == vpage;
wire        hit1 = q1[15] && q1[13:0] == vpage;
wire        vict = ~q0[15] ? 1'b0 : ~q1[15] ? 1'b1 : lrw[t_a];   // an empty way, else the one used least lately
wire [15:0] vtag = vict ? q1 : q0;

reg  [1:0] tw_en = 0;                // tag writes (a clock after they are decided), one way each
reg  [5:0] tw_a = 0;
reg [15:0] tw_d = 0;
reg        rw_en = 0, rw_d = 0;
always @(posedge clk) begin
	if (tw_en[0]) tg0[tw_a] <= tw_d;
	if (tw_en[1]) tg1[tw_a] <= tw_d;
	if (rw_en)    lrw[tw_a] <= rw_d;
end

reg  [1:0] op = 0;                   // the page step in hand: 1 in, 2 out
reg [13:0] op_pg = 0;
reg        way = 0;                  // its place in the set
reg [11:0] wi = 0;                   // page in: the words that came (2048: the checksum)
reg [11:0] wc = 0;                   // the word in the page of the pool access in hand (counts the pool's answers)
reg [15:0] sum = 0;
reg  [3:0] tries = 0;
reg        bad = 0;
reg        hitting = 0;              // the pool access in hand is the CPU's
assign s_addr = {1'b1, 4'd0, addr[17:12], way, hitting ? addr[11:1] : wc[10:0]};   // with ram_fast: SRAM $100000 + (set, way, word)

// page in: the words wait for the SRAM here
(* ram_style = "distributed" *) reg [15:0] fq [0:15];
reg  [4:0] fq_w = 0, fq_r = 0;
wire       fq_e = (fq_w == fq_r);

// ------------------------------------------------------------------ steps
localparam S_IDLE = 5'd0, S_SETUP = 5'd1, S_WAIT = 5'd2, S_LAT = 5'd3,
           S_PG1 = 5'd4, S_PG2 = 5'd5, S_ADDR = 5'd6, S_WDONE = 5'd7, S_RD = 5'd8, S_RD2 = 5'd9,
           S_DONE = 5'd10, S_HIT = 5'd11, S_OP0 = 5'd12, S_OP1 = 5'd13, S_OP2 = 5'd14, S_PUSH = 5'd15,
           S_PEND = 5'd16, S_DRAIN = 5'd17, S_ORD = 5'd18, S_OW = 5'd19, S_OREP = 5'd20,
           S_OREP2 = 5'd21, S_CHK = 5'd22, S_AGAIN = 5'd23;

reg  [4:0] st = S_IDLE, st_next = S_IDLE;
reg  [3:0] cnt = 0;
reg [25:0] tmo = 0;                  // 2^26 / 28.375 MHz = 2.4 s
reg        busy = 0;                 // an access is in hand (the CPU waits for it)
reg  [3:0] page_q = 0;               // the page the Pi program has (0 when it starts)
wire       acked = (ack_s[2] == req_o) && (ack_s[1] == req_o);
wire       pend  = (req_t != ack_t);
wire [15:0] sum_n = sum + ((st == S_PUSH) ? ad_s2 : ad_o);

// a step: the pins settle, REQ moves, the Pi answers; then st_next
task step(input [4:0] nxt);
	begin cnt <= setup_n; st <= S_SETUP; st_next <= nxt; end
endtask

// the same for a step in which only REQ moves
task step_now(input [4:0] nxt);
	begin cnt <= 4'd0; st <= S_SETUP; st_next <= nxt; end
endtask

task page_op(input [1:0] o, input [13:0] p, input [3:0] t);
	begin op <= o; op_pg <= p; tries <= t; st <= S_OP0; end
endtask

task answer(input [15:0] d);
	begin rdata <= d; ack_t <= req_t; busy <= 0; end
endtask

task stop;
	begin
		ad_oe  <= 0;
		page_q <= 0;
		st     <= S_IDLE;
		busy   <= 0;
		s_req  <= 0;
		if (pend) answer(16'hFFFF);
	end
endtask

always @(posedge clk) begin
	tw_en <= 0;
	rw_en <= 0;
	if (s_ack) begin s_req <= 0; wc <= wc + 1'd1; end

	// the pool is emptied when the pager comes on
	pg_want_d <= pg_want;
	if (pg_want & ~pg_want_d) begin clr <= 1; clr_a <= 0; end
	if (clr) begin
		tw_en <= 2'b11; tw_a <= clr_a; tw_d <= 16'd0; rw_en <= 1; rw_d <= 1'b0;
		clr_a <= clr_a + 1'd1;
		if (&clr_a) clr <= 0;
	end

	if (reset) dead <= 0;

	if (!on) begin
		// absent or stopped: answer every access at once with $FFFF
		stop;
		req_o <= pi_in[24];              // keep REQ equal to what the Pi will copy
	end
	else begin
		if (st == S_IDLE || st == S_SETUP || st == S_LAT) tmo <= 0; else tmo <= tmo + 1'd1;

		if (&tmo) begin
			dead <= 1;
			stop;
		end
		else case (st)
		S_IDLE: if (pend && !busy && !clr) begin
			busy <= 1;
			if (pg_want) begin
				// the pager: from the pool, or its page first
				if (hit0 | hit1) begin
					way <= hit1; hitting <= 1;
					s_we <= we; s_u_n <= u_n; s_l_n <= l_n; s_wdata <= wdata; s_req <= 1;
					tw_a <= t_a; rw_en <= 1; rw_d <= ~hit1;
					if (we && !(hit1 ? q1[14] : q0[14])) begin tw_en <= {hit1, hit0}; tw_d <= {2'b11, vpage}; end
					st <= S_HIT;
				end
				else begin
					way <= vict; hitting <= 0;
					if (vtag[15] && vtag[14]) page_op(2'd2, vtag[13:0], 4'd0);   // written to: back to the Pi first
					else page_op(2'd1, vpage, 4'd0);
				end
			end
			else if (pages && addr[25:22] != page_q) begin
				// the Pi program's 4 MB page first
				ad_oe <= 1; ad_o <= {12'd0, addr[25:22]}; ah_o <= 5'd0; cmd_o <= 2'b00;
				step(S_PG1);
			end
			else begin
				ad_oe <= 1; ad_o <= addr[16:1]; ah_o <= addr[21:17]; cmd_o <= we ? {~u_n, ~l_n} : 2'b00;
				step(S_ADDR);
			end
		end

		// ---- a step: pins settle, REQ, wait for ACK (or, for a push, the words)
		S_SETUP: if (cnt != 0) cnt <= cnt - 1'd1; else begin req_o <= ~req_o; st <= (st_next == S_PUSH) ? S_PUSH : S_WAIT; end
		S_WAIT:  if (acked) st <= st_next;
		S_LAT:   if (cnt != 0) cnt <= cnt - 1'd1; else st <= st_next;

		// ---- a word, without the pager
		S_PG1: begin cmd_o <= 2'b11; step(S_PG2); end        // this address is the page (AD stays the FPGA's)
		S_PG2: begin
			page_q <= addr[25:22];
			ad_o <= addr[16:1]; ah_o <= addr[21:17]; cmd_o <= we ? {~u_n, ~l_n} : 2'b00;
			step(S_ADDR);
		end
		S_ADDR: begin
			if (we) begin ad_o <= wdata; step(S_WDONE); end
			else begin ad_oe <= 0; cmd_o <= 2'b00; step(S_RD); end   // command 0: a single read; the Pi drives AD
		end
		S_WDONE: begin answer(16'hFFFF); st <= S_IDLE; end
		S_RD:  begin cnt <= latch_n; st <= S_LAT; st_next <= S_RD2; end   // the Pi's pins settle
		S_RD2: begin answer(ad_s2); step_now(S_DONE); end                // the Pi lets go of AD
		S_DONE: st <= S_IDLE;

		// ---- the pager
		S_HIT: if (s_ack) begin answer(s_rdata); st <= S_IDLE; end
		S_OP0: begin
			ad_oe <= 1; ad_o <= {op, op_pg}; ah_o <= {1'b1, gap}; cmd_o <= 2'b00;
			step(S_OP1);
		end
		S_OP1: begin cmd_o <= 2'b11; step(S_OP2); end
		S_OP2: begin
			cmd_o <= 2'b00;
			wi <= 0; wc <= 0; sum <= {2'b01, op_pg}; bad <= 0;
			if (op == 2'd1) begin
				ad_oe <= 0; fq_w <= 0; fq_r <= 0;          // the FPGA lets go of AD, one more REQ: the Pi pushes
				step(S_PUSH);
			end
			else begin
				s_we <= 0; s_req <= 1;                     // page out: its first word from the pool
				st <= S_ORD;
			end
		end
		S_PUSH: if (ack_s[1] ^ ack_s[2]) begin
			// a word: AD as it was when its ACK edge came
			wi <= wi + 1'd1;
			if (wi[11]) begin
				if (ad_s2 != sum) bad <= 1;
				st <= S_PEND;
			end
			else begin
				sum <= sum_n;
				fq[fq_w[3:0]] <= ad_s2;
				fq_w <= fq_w + 1'd1;
				if (fq_w - fq_r == 5'd16) bad <= 1;
			end
		end
		S_PEND:  if (acked) step_now(S_DRAIN);       // (ACK = REQ after the last word) the Pi lets go of AD
		S_DRAIN: if (fq_e && !s_req) st <= S_AGAIN;
		S_ORD: if (s_ack) begin ad_o <= s_rdata; step(S_OW); end
		S_OW: begin
			if (wc[11]) begin ad_o <= sum_n; step(S_OREP); end     // the last word went: the checksum
			else begin sum <= sum_n; s_req <= 1; st <= S_ORD; end
		end
		S_OREP:  begin ad_oe <= 0; step(S_OREP2); end              // the report: the Pi drives it
		S_OREP2: begin cnt <= latch_n; st <= S_LAT; st_next <= S_CHK; end
		S_CHK: begin
			if (ad_s2 != 16'd0) bad <= 1;                        // the Pi did not keep the page
			step_now(S_AGAIN);                                   // the last step: the Pi lets go of AD
		end
		S_AGAIN: begin
			if (bad && tries != 4'd8) page_op(op, op_pg, tries + 1'd1);
			else if (bad) begin dead <= 1; stop; end
			else if (op == 2'd2) begin
				tw_en <= {way, ~way}; tw_a <= t_a; tw_d <= {2'b10, op_pg};   // clean now: the page wanted next
				page_op(2'd1, vpage, 4'd0);
			end
			else begin
				tw_en <= {way, ~way}; tw_a <= t_a; tw_d <= {2'b10, vpage};
				busy <= 0;
				st <= S_DONE;                // (the tag is written): looked up again, a hit now
			end
		end
		default: st <= S_IDLE;
		endcase

		// page in: the queue's words into the SRAM as they come
		if (op == 2'd1 && !fq_e && !s_req && (st == S_PUSH || st == S_PEND || st == S_SETUP || st == S_WAIT || st == S_DRAIN)) begin
			s_wdata <= fq[fq_r[3:0]]; s_we <= 1; s_u_n <= 0; s_l_n <= 0; s_req <= 1;
			fq_r <= fq_r + 1'd1;
		end
	end
end

endmodule
