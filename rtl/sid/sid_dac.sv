// ----------------------------------------------------------------------------
// This file is part of reDIP SID, a MOS 6581/8580 SID FPGA emulation platform.
// Copyright (C) 2022  Dag Lem <resid@nimrod.no>
//
// This source describes Open Hardware and is licensed under the CERN-OHL-S v2.
//
// You may redistribute and modify this source and make products using it under
// the terms of the CERN-OHL-S v2 (https://ohwr.org/cern_ohl_s_v2.txt).
//
// This source is distributed WITHOUT ANY EXPRESS OR IMPLIED WARRANTY,
// INCLUDING OF MERCHANTABILITY, SATISFACTORY QUALITY AND FITNESS FOR A
// PARTICULAR PURPOSE. Please see the CERN-OHL-S v2 for applicable conditions.
//
// Source location: https://github.com/daglem/reDIP-SID
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// This file is based on documentation and code from reSID, see
// https://github.com/daglem/reSID
//
// The SID DACs are built up as follows:
//
//          n  n-1      2   1   0    VGND
//          |   |       |   |   |      |   Termination
//         2R  2R      2R  2R  2R     2R   only for
//          |   |       |   |   |      |   MOS 8580
//      Vo  --R---R--...--R---R--    ---
//
//
// All MOS 6581 DACs are missing a termination resistor at bit 0. This causes
// pronounced errors for the lower 4 - 5 bits (e.g. the output for bit 0 is
// actually equal to the output for bit 1), resulting in DAC discontinuities
// for the lower bits.
// In addition to this, the 6581 DACs exhibit further severe discontinuities
// for higher bits, which may be explained by a less than perfect match between
// the R and 2R resistors, or by output impedance in the NMOS transistors
// providing the bit voltages. A good approximation of the actual DAC output is
// achieved for 2R/R ~ 2.20.
//
// The MOS 8580 DACs, on the other hand, do not exhibit any discontinuities.
// These DACs include the correct termination resistor, and also seem to have
// very accurately matched R and 2R resistors (2R/R = 2.00).
// ----------------------------------------------------------------------------


module sid_dac #(
    parameter  BITS       = 12,
    parameter  _2R_DIV_R  = 2.20,
    parameter  TERM       = 0
)(
    input  logic [BITS-1:0] vin,
    output logic [BITS-1:0] vout
);
    localparam SCALEBITS  = 4;
    localparam MSB        = BITS+SCALEBITS-1;

    // NEXTC64: each bit's weight as a constant (MiSTer's file sets them in an
    // initial block, which Vivado need not keep for something never written)
    function automatic [15:0] weight(input integer b);
        weight = 16'd0;
        case (BITS)
            8: case (b)
                0: weight = 16'h1d;
                1: weight = 16'h2a;
                2: weight = 16'h4b;
                3: weight = 16'h8d;
                4: weight = 16'h110;
                5: weight = 16'h20e;
                6: weight = 16'h3fb;
                7: weight = 16'h7b8;
                default: weight = 16'd0;
            endcase
            11: case (b)
                0: weight = 16'h20;
                1: weight = 16'h2f;
                2: weight = 16'h52;
                3: weight = 16'h9c;
                4: weight = 16'h12b;
                5: weight = 16'h243;
                6: weight = 16'h463;
                7: weight = 16'h880;
                8: weight = 16'h107b;
                9: weight = 16'h1ff4;
                10: weight = 16'h3df3;
                default: weight = 16'd0;
            endcase
            12: case (b)
                0: weight = 16'h21;
                1: weight = 16'h30;
                2: weight = 16'h55;
                3: weight = 16'ha0;
                4: weight = 16'h135;
                5: weight = 16'h256;
                6: weight = 16'h486;
                7: weight = 16'h8c6;
                8: weight = 16'h1102;
                9: weight = 16'h20f8;
                10: weight = 16'h3fec;
                11: weight = 16'h7bed;
                default: weight = 16'd0;
            endcase
            default: weight = 16'd0;
        endcase
    endfunction

    // the sum for all set bits, with 0.5 added for rounding by truncation
    wire [MSB:0] bitsum [0:BITS];
    assign bitsum[0] = 1 << (SCALEBITS - 1);
    genvar i;
    generate
        for (i = 0; i < BITS; i = i + 1) begin : sums
            localparam [15:0] W = weight(i);
            assign bitsum[i+1] = bitsum[i] + (vin[i] ? W[MSB:0] : {(MSB+1){1'b0}});
        end
    endgenerate
    assign vout = bitsum[BITS][MSB -: BITS];
endmodule
