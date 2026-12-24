// NEXTC64 clock generation for the ZX Spectrum Next (Artix-7)
//
// NEXTMSX's scheme: integer HDMI clocks off the oscillator, and the
// machine's clock made from the 27 MHz pixel clock so that its lines are
// exact numbers of output clocks, with no frame buffer.  A C64 needs two
// machine clocks, and both come out exact:
//
//   PAL   27 x 7 / 6   = 31.500000 MHz (a real PAL C64: 31.52796, 0.09 % faster)
//         a line, 63 x 32 = 2016 clocks = 2 x 864 of 27 MHz (576p's own line)
//                                       = 3 x 1584 of 74.25 MHz
//   NTSC  27 x 40 / 33 = 32.727273 MHz (a real NTSC C64: 32.72727)
//         a line, 65 x 32 = 2080 clocks = 2 x 858 of 27 MHz (480p's own line)
//                                       = 3 x 1573 of 74.25 MHz
//
// clk_sys is the PAL or the NTSC clock (sel_ntsc; the C64 is held in reset
// around a change).  There is no clk_mem: 32 clk_sys clocks to the 6510's one
// leave 16 SRAM accesses a microsecond (rtl/c64_machine.sv).
//
// Not yet built or tried on a Next.   GPL-3.0
module clocks_c64
(
	input  clk_50,
	input  sel720,
	input  sel_ntsc,
	output clk_sys,
	output clk_pix,        // 27 MHz
	output clk_ph,         // 27 MHz, 2.8 ns later: the VGA DAC's data
	output clk_vid,        // the output's pixel clock: 27 or 74.25 MHz
	output clk_vid5,       // five times it
	output locked,
	output locked_sys
);
wire clk_50b;
BUFG b50 (.I(clk_50), .O(clk_50b));

// 27 MHz and 135 MHz: VCO 1350 MHz
wire vfb, vfb_b, v0, v1, v2, lock_v;
PLLE2_BASE #(.CLKIN1_PERIOD(20.0), .DIVCLK_DIVIDE(1), .CLKFBOUT_MULT(27), .CLKOUT0_DIVIDE(50), .CLKOUT1_DIVIDE(10), .CLKOUT2_DIVIDE(50), .CLKOUT2_PHASE(27.0))
pllv (.CLKIN1(clk_50b), .CLKFBIN(vfb_b), .CLKFBOUT(vfb), .CLKOUT0(v0), .CLKOUT1(v1), .CLKOUT2(v2), .CLKOUT3(), .CLKOUT4(), .CLKOUT5(), .LOCKED(lock_v), .PWRDWN(1'b0), .RST(1'b0));
BUFG bvfb (.I(vfb), .O(vfb_b));
BUFG b1   (.I(v0), .O(clk_pix));
BUFG b3   (.I(v2), .O(clk_ph));

// 74.25 MHz and 371.25 MHz: VCO 1485 MHz
wire pfb, pfb_b, p0, p1, lock_p;
PLLE2_BASE #(.CLKIN1_PERIOD(37.037), .DIVCLK_DIVIDE(1), .CLKFBOUT_MULT(55), .CLKOUT0_DIVIDE(20), .CLKOUT1_DIVIDE(4))
pllh (.CLKIN1(clk_pix), .CLKFBIN(pfb_b), .CLKFBOUT(pfb), .CLKOUT0(p0), .CLKOUT1(p1), .CLKOUT2(), .CLKOUT3(), .CLKOUT4(), .CLKOUT5(), .LOCKED(lock_p), .PWRDWN(1'b0), .RST(~lock_v));
BUFG bpfb (.I(pfb), .O(pfb_b));

// PAL: VCO 945 MHz / 30.  NTSC: VCO 1080 MHz / 33
wire afb, afb_b, a0, lock_a, nfb, nfb_b, n0, lock_n;
PLLE2_BASE #(.CLKIN1_PERIOD(37.037), .DIVCLK_DIVIDE(1), .CLKFBOUT_MULT(35), .CLKOUT0_DIVIDE(30))
pll_pal  (.CLKIN1(clk_pix), .CLKFBIN(afb_b), .CLKFBOUT(afb), .CLKOUT0(a0), .CLKOUT1(), .CLKOUT2(), .CLKOUT3(), .CLKOUT4(), .CLKOUT5(), .LOCKED(lock_a), .PWRDWN(1'b0), .RST(~lock_v));
PLLE2_BASE #(.CLKIN1_PERIOD(37.037), .DIVCLK_DIVIDE(1), .CLKFBOUT_MULT(40), .CLKOUT0_DIVIDE(33))
pll_ntsc (.CLKIN1(clk_pix), .CLKFBIN(nfb_b), .CLKFBOUT(nfb), .CLKOUT0(n0), .CLKOUT1(), .CLKOUT2(), .CLKOUT3(), .CLKOUT4(), .CLKOUT5(), .LOCKED(lock_n), .PWRDWN(1'b0), .RST(~lock_v));
BUFG bafb (.I(afb), .O(afb_b));
BUFG bnfb (.I(nfb), .O(nfb_b));

BUFGMUX_CTRL msys  (.I0(a0), .I1(n0), .S(sel_ntsc), .O(clk_sys));
BUFGMUX_CTRL mvid  (.I0(v0), .I1(p0), .S(sel720),   .O(clk_vid));
BUFGMUX_CTRL mvid5 (.I0(v1), .I1(p1), .S(sel720),   .O(clk_vid5));
assign locked     = lock_v & lock_p;
assign locked_sys = lock_a & lock_n;
endmodule
