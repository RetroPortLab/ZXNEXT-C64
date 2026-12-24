# NEXTC64: plan and state (24 Dec 2026)

A Commodore 64 for the ZX Spectrum Next KS3. By Tyke (Retro Port Lab). **0.3 was built in Vivado 2026.2 on 24 Dec 2026: timing met (worst slack +0.197 ns), 11,237 LUTs (54 %), 24.5 block RAM tiles, 24 DSPs, DRC with no errors; corever reads 0.03.00. It is on the Next's SD card (E:\\machines\\nextc64). Not yet tried on a Next.** (0.2 stopped in Vivado at once: a `default_nettype none in sid_dac.sv.) The Next already has an official C64 core; this one is from MiSTer's (MiSTer-devel/C64_MiSTer ba3d793, 18 Dec 2026), and is installed in \machines\nextc64 so as not to touch another's folder.

## 0.4 (24 Dec 2026, not yet built)
Tyke's three additions, from a list of what C64 core users ask for:
- Folders: /c64/programs, disks, carts, tapes (made by build_all, and by the firmware at start if missing); the program list opens in /c64/programs.
- The NMI button held a second steps HDMI through 720p, 576p (PAL only), 480p and saves it: for a monitor that shows nothing. To be a shared rule.
- CRT mask on the Picture page (video_cfg[10:9]: stripes or dots; next/video_c64.v, one more register stage after the scanlines; the menu has none). To be a shared rule.
Checked: sim/menu (the key, the folders, the page), sim/video (the mask's pattern; line lengths unchanged), sim/system (boots and runs the program). Yosys: the video 53 LUTs more.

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

- Everything, with two drives that are each a 1541 or a 1581: about 27,500. 132 %.
- **Decided (Tyke, 24 Dec): one core, without the second drive and D81.** About 19,300-19,600 (93-94 %) by these figures, 18,500 with the cartridge saving.
- 0.2 / 0.3 as written: 12,800 LUTs (7,110 the C64, 3,770 the control CPU and I/O, 1,890 video): 61 %; about 24 block RAM tiles of 50.
- Save states are not in any of these figures and are not measured.

## Clocks: exact for both PAL and NTSC (next/clocks_c64.v)
- PAL 27 x 7 / 6 = 31.5 MHz: a line is 2,016 clocks = two 864-clock 576p lines = three 1,584-clock 720p lines.
- NTSC 27 x 40 / 33 = 32.727 MHz: a line is 2,080 clocks = two 858-clock 480p lines = three 1,573-clock 720p lines.
- So no HDMI line is ever short (the shared rule from NEXTMSX 0.7).

## Memory
- BASIC, the KERNAL and the character ROM are in SRAM: each is read in place of a RAM access, so they cost no time. MiSTer's four ROM sets in block RAM are gone. The map is at the top of rtl/c64_machine.sv.
- No clk_mem and no two-slot sequencer, which differs from the shared rule: there are 32 clk_sys clocks to each 6510 clock, so the SRAM does 16 accesses a microsecond on clk_sys alone: eight places for the C64 (it uses two, or five with turbo) and eight for the control CPU, the drives and the REU.
- MiSTer's G64 / D64 tracks sit in DDR3; here they go in SRAM. MiSTer's own Linux side turns D64 into GCR; here the firmware must.

## Checked, in simulation only
- sim/build.sh, the C64 alone: PAL and NTSC start to BASIC; 312 and 263 lines, every line 2,016 or 2,080 clocks; millions of host port reads right while it runs.
- sim/system, the whole core with the real firmware and an SD card image, PAL and NTSC: the ROMs are found by their contents, the C64 starts, a .prg is loaded and RUN (its variables work, so BASIC's pointers are right). On the Next's keyboard ?"A!" and ENTER, with Symbol Shift, gives A!. No SRAM rule broken. (The first run broke them: 0.1 let the data go half a clock before WE rose. Fixed in 0.2.)
- sim/video, the output's timing: 720p, 576p and 480p, PAL and NTSC: every line 1584 / 1573 (720p) or 864 / 858 clocks, the screen in the middle.
- sim/menu, the firmware on a PC: every page.
- tools/elab_check.py: no errors. (The VHDL is checked by ghdl.)

## Not checked
On a Next, nothing. Joysticks, mouse, turbo, the second SID's sound, the 8580, RESTORE, games of any kind. 720p at 50 Hz is 936 lines a frame, not the standard 750: some monitors may refuse it (576p is the standard one).

## Changes to MiSTer's files
- fpga64_buslogic.vhd, fpga64_sid_iec.vhd: the ROMs taken out, rom_sel and cyc added; the PS/2 decoder replaced by the firmware's matrix (c64_matrix.vhd). c64_ports.vhd is a wrapper with std_logic_vector ports only.
- cpu_6510, fpga64_rgbcolor, spram, T65 and the SID files: written so that ghdl, Verilator, Yosys and Vivado take them; no change in what they do is intended.  (0.3) The SID's DAC weights and tables are constants (they were variables set only by an initial block, which Vivado may leave undriven); the new sid_dac was compared with the old one for every input.

## Next steps
1. Tyke builds 0.4 (build_all_0.4.bat) and tries it on the Next.
2. The 1541 with D64, then G64, and the drive's track and light on the screen.
3. Cartridges, REU and GeoRAM; tape; fast loading; OPL2 and DigiMax; paddles; the SID filter's settings.
4. Save states, last, if there is room.

## No ROMs
No Commodore ROMs in the repository or a release (as NEXTMSX: taken from there, for Tyke to confirm). The user puts them in /c64/system; they are told apart by their contents (fw/main.c).

## Cores-screen picture
sdcard/machines/nextc64/core.nxi: from Evan-Amos's public-domain photo, Commodore-64-Computer-FL.jpg (Wikimedia Commons), through tools/photo_nxi.py and mknxi.py. Waiting for Tyke's review (assets/core_nxi_preview.png).
