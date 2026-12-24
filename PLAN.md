# NEXTC64: plan and state (24 Dec 2026)

A Commodore 64 for the ZX Spectrum Next KS3. By Tyke (Retro Port Lab). **0.1 is the machine only, in simulation. There is no shell, menu or build_all yet, and nothing to put on a Next.** The Next already has an official C64 core; this one is from MiSTer's (MiSTer-devel/C64_MiSTer ba3d793, 18 Dec 2026).

## Tyke's choices (24 Dec 2026): everything offered
- Loading: disks D64 and G64 (a 1541, written back), cartridges (CRT) and PRG, tapes (TAP, with a counter), a second drive and D81.
- Sound: 6581 or 8580, SID filter settings, a second SID with a choice of address, OPL2 and DigiMax.
- Machine: PAL and NTSC, VIC-II type and palettes, turbo, REU and GeoRAM, C64GS and Japanese modes.
- Extras: fast loading (his own JiffyDOS or DolphinDOS ROMs, parallel cable), mouse and paddles, save states (new work), drive activity on screen.
- The standard set, as in the shared rules.

## It doesn't all fit in one core
Yosys LUTs for the XC7A35T (20,800); Vivado has come out about 10 % lower on past cores.

| Part | LUTs | |
|---|---|---|
| The machine: 6510, VIC-II, two SIDs, two CIAs, keyboard, SRAM | 7,160 | measured whole |
| (of which the second SID) | 1,500 | measured |
| Cartridges, every type MiSTer has | 2,370 | measured; its bank tables in LUT RAM should save about 1,000 |
| REU | 340 | measured |
| OPL2 (jtopl2) | 1,090 | measured |
| Tape, mouse, DigiMax | 300 | estimate |
| A 1541 | 2,300 | 6502 855, two VIAs 456, head 589 measured; the rest estimated |
| A 1581 | 2,800 | 6502 855, CIA 539, controller 1,192 measured; the rest estimated |
| Shell: control CPU, SD, pads, video, menu, HDMI | 6,000 | from NEXTMSX's 12,400 less its MSX |

- Everything, with two drives that are each a 1541 or a 1581: about 27,500. **132 %.**
- Everything except the second drive and D81: about 19,600 (94 %), 18,600 with the cartridge saving. Around 80-85 % in Vivado.
- Save states are not in any of these figures and are not measured.

Proposed (Tyke to decide): two cores from one source, as NEXTSNES and NEXTSNESFX. NEXTC64 with everything but the second drive and D81; a second core with two 1541s, one of which can be a 1581 (D81) instead, without cartridges, OPL2 and the second SID: about 19,700 (95 %) by the same figures, so tight.

## Clocks: exact for both PAL and NTSC (next/clocks_c64.v, not yet built)
- PAL 27 x 7 / 6 = 31.5 MHz: a line is 2,016 clocks = two 864-clock 576p lines = three 1,584-clock 720p lines.
- NTSC 27 x 40 / 33 = 32.727 MHz: a line is 2,080 clocks = two 858-clock 480p lines = three 1,573-clock 720p lines.
- So no HDMI line is ever short (the shared rule from NEXTMSX 0.7).

## Memory
- BASIC, the KERNAL and the character ROM are in SRAM: each is read in place of a RAM access, so they cost no time. MiSTer's four ROM sets in block RAM are gone. The map is at the top of rtl/c64_machine.sv.
- No clk_mem and no two-slot sequencer, which differs from the shared rule: there are 32 clk_sys clocks to each 6510 clock, so the SRAM does 16 accesses a microsecond on clk_sys alone: eight places for the C64 (it uses two, or five with turbo) and eight for the control CPU, the drives and the REU.
- MiSTer's G64 / D64 tracks sit in DDR3; here they go in SRAM. MiSTer's own Linux side turns D64 into GCR; here the firmware must.

## Checked, in simulation only (sim/build.sh, sim/tb.cpp)
- PAL and NTSC start to BASIC with 38,911 bytes free; 312 and 263 lines; every line 2,016 or 2,080 clocks.
- Typing on a PS/2 keyboard: five POKEs run; the SID's output moves (not listened to), the border changes colour (docs/first_boot.png, PAL left, NTSC right).
- The SRAM's rules (address and data steady while WE is low, no OE with it): none broken. 58 million host port reads made while the C64 ran, all right.

## Not checked
Games, the joystick, the mouse, turbo, the second SID, the 8580, timing in Vivado. Drives, cartridges, tape and REU are not connected yet (cartridge.v, reu.v and c1351.v are here, unused).

## Changes to MiSTer's files
- fpga64_buslogic.vhd, fpga64_sid_iec.vhd: the ROMs taken out, rom_sel and cyc added.
- cpu_6510, fpga64_rgbcolor, spram, T65 and the SID files: written so that ghdl, Verilator and Yosys take them; no change in what they do is intended.

## Next steps
1. Tyke's decision on one core or two.
2. The shell from NEXTMSX: video for 63 / 65-cycle lines, 576p for PAL, firmware menu, ROM files from /c64/system, PRG loading, build_all. The first version to try on a Next.
3. The 1541 with D64, then G64; then cartridges, tape, REU, sound add-ons.
4. Save states, last, if there is room.

## No ROMs
No Commodore ROMs in the repository or a release (as NEXTMSX: taken from there, for Tyke to confirm). The user puts BASIC, KERNAL, character and 1541 ROM dumps in /c64/system.

## Cores-screen picture
Not made yet. Meant to be Evan-Amos's public-domain photo, Commodore-64-Computer-FL.jpg on Wikimedia Commons; Wikimedia refused the download (too many requests) on 24 Dec.
