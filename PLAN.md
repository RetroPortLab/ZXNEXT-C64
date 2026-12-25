# NEXTC64: plan and state (24 Dec 2026)

A Commodore 64 for the ZX Spectrum Next KS3. By Tyke (Retro Port Lab). **0.3 was built in Vivado 2026.2 on 24 Dec 2026: timing met (worst slack +0.197 ns), 11,237 LUTs (54 %), 24.5 block RAM tiles, 24 DSPs, DRC with no errors; corever reads 0.03.00. It is on the Next's SD card (E:\\machines\\nextc64). Not yet tried on a Next.** (0.2 stopped in Vivado at once: a `default_nettype none in sid_dac.sv.) The Next already has an official C64 core; this one is from MiSTer's (MiSTer-devel/C64_MiSTer ba3d793, 18 Dec 2026), and is installed in \machines\nextc64 so as not to touch another's folder.

## 0.15 (25 Dec 2026, not yet built): find a file by typing its first letters
- Firmware only. In a file list the characters typed are gathered (find[], up to 23) while they come within 1.5 s of each other, and the list goes to the first file from those letters on (win_start, which now says whether anything was found). A letter that leaves nothing from there on is not taken. Any other key or a pause starts again. The footer shows "Find: co".
- sim/menu/host.c: lower-case letters and digits in the key string press that key of the Next's keyboard.

Checked (sim/menu, the 300-file card image, its files now in /c64/PRG):
- "ch" goes to the first Charlie, "br" bravo, "ju" juliet, "ya" Yankee, "mik" Mike; "zz" stays at the first zulu with "Find: z"; scrolling up from a found place shows the right lines. The scrolling test (lines, pages, random) passes again.
- Not checked: the whole core (the change is in the menu only; sim/system not run again), a PS/2 keyboard's letters (the harness presses the Next's keys).
- **0.15 built in Vivado 2026.2 on 25 Dec 2026** (Tyke asked for the build): timing met (WNS +0.217 ns), 17,407 LUTs (84 %), 33 block RAM tiles; none of Synth 8-605, 8-85, 8-9926; release\ZXNEXT-C64 v0.15.zip.

## 0.14 (25 Dec 2026, not yet built): the file list reads the folder far less often
- The list kept only the 13 lines on the screen, and read the whole folder again for every line scrolled past the screen's edge. It now keeps 39 entries (WIN) and shows 13 of them (VIS, view_top); win_show() reads the folder again only when the lines wanted are not all held, keeping a screen's worth each side: once every 26 lines.
- scratch 2,560 to 5,376 bytes. That did not fit: the firmware's memory was down to about 2.5 KB of stack in 0.13 (text 67.8 KB + bss 11.4 KB of 80 KB). Firmware memory 80 KB to 88 KB (22 block RAMs, fw_a to fw_v): now 82.2 KB used, 7.9 KB for the stack.
- sim/system/build.sh removes its old binary first.
- Folders renamed to the ones Tyke made on his card: /c64/PRG, D64, CRT, TAP (firmware, sdcard readmes, build_all). The firmware no longer makes the old four.

Checked:
- sim/menu with a card image of 300 long-named programs: 310 lines down past the end, down then up, pages both ways, and two sets of 400 random moves all show the right 13 lines and the right selection at every look (/tmp/listtest.py, not kept in the repository).
- sim/system (the firmware in its 88 KB, before the folders were renamed): the disk run passes, 0 SRAM rule breaks. sim/menu: the lists open in /c64/PRG and /c64/D64.
- Card reads for 300 lines down: 54,046 before, 3,743 now (14 times fewer).
- Not checked: the jump by letter followed by scrolling (the harness has no letter keys); a real card's speed.
- **0.14 built in Vivado 2026.2 on 25 Dec 2026** (Tyke asked for the build): timing met (WNS +0.217 ns, WHS +0.036 ns), 17,407 LUTs (84 %), 33 block RAM tiles, 31 DSPs; none of Synth 8-605, 8-85, 8-9926; release\ZXNEXT-C64 v0.14.zip; copied by build_all to the Next SD card in E: (core3.bit there has the build's size and time).

## 0.13 (25 Dec 2026, not yet built): OPL2, the clock, a tape counter on screen
- Sound Expander: jotego's jtopl2 (rtl/jtopl, NEXTDOSVAULT's copy, GPL-3; it is an OPL2, which is what the C64's Sound Expander had) in c64_machine at DF40 (register), DF50 (data), DF60 (status). 3.58 MHz as a clock enable (7447 or 7168 / 65536 of clk_sys). core_cfg5 [16]; mixed into both sides with the SIDs. With it on, the REU does not answer at DF40-DF7F.
- Clock: fw/rtc.c (NEXTAtariSTE's) reads the Next's DS1307 before each C64 start and writes host_soc 0x36 RTC_TIME; mos6526.v takes it as its time of day at reset and lets it run (new `rtc` port, through fpga64_sid_iec.vhd and c64_ports.vhd). Setting "clock", on by default.
- Tape counter: the firmware works out 000-999 through the file four times a second and puts it in core_cfg5 [31:20] (BCD, the hundreds one more than it is, 0 none); the core draws it left of the drive's box. Shown while PLAY is down, under the drive light's setting (now "Light and counter").
- sim/system/build.sh did not name next/pi_bridge.v, so 0.11's "whole core" run was the binary built for 0.10: the build's failure went unseen. Fixed; the old binary is now removed before a build.

Checked:
- sim/cart opl: AdLib's own test from a routine in the C64 (status 06 with the timers reset, C6 after timer 1 ran out: bits 7-5 as wanted, 06 below as a YM3812 gives), then a note: output between -4085 and 4084.
- sim/cart rtc: with 3:45:10 PM given at reset the C64 reads 83:45:11.8 from CIA 1, and 83:45:13.6 about two seconds later.
- sim/system, rebuilt for real this time (so this is also the first whole-core run of 0.11's and 0.12's changes): the tape run reaches FOUND TAPETEST with the counter on the screen (329 at frame 220); the disk run loads and runs its program (HELLO FROM THE DISK, END OF TEST); 0 SRAM rule breaks in both.
- tools/loop_check.ys: 0 loops. tools/elab_check.py (top level): no errors. sim/menu: the new lines.
- Estimate: the OPL2 about 1,220 LUTs (Yosys, with its shift registers), 1 DSP: about 17,900 LUTs (86 %) by Vivado's count of 0.12. Timing had 0.08 ns to spare before it: the build may not meet timing.
- Not checked: the clock chip itself (the bench has none), an OPL2 program, NTSC.
- **0.13 built in Vivado 2026.2 on 25 Dec 2026** (Tyke asked for the build): bitstream made, timing met (WNS +0.212 ns, WHS +0.036 ns: better than 0.12's), 17,326 LUTs (83 %), 31 block RAM tiles, 31 DSPs; none of Synth 8-605, 8-85, 8-9926; release\ZXNEXT-C64 v0.13.zip. Not yet tried on a Next.

## 0.12 (25 Dec 2026): the first build since 0.3 found a loop of logic
- 0.11 in Vivado (Tyke asked for the build, 25 Dec): synthesis, placing and routing passed, timing met (+0.266 ns), 16,639 LUTs (80 %; the estimate said 75 to 78 %), 30 block RAM tiles, 30 DSPs, none of Synth 8-605, 8-85, 8-9926. Then write_bitstream stopped: DRC LUTLP-1, seven LUTs in a combinational loop.
- The loop, in since 0.7: MiSTer's cartridge.v, type 54, tests the address (addr_in[15:13]) to force Ultimax mode, and fpga64_buslogic's address for the VIC depends on Ultimax mode. Quartus only warns of such a loop; Vivado refuses.
- Fix: that one test goes through a register (kbb_top). Nothing else changed.
- Found again with Yosys (tools/loop_check.ys: `scc` on the flattened machine): 1 loop before, 0 after. To run before every build from now on; it covers c64_machine, not the shell or the drive.
- The first try at the build stopped in seconds: fw/hex still said 0.10 (copied before VERSION was changed). build.tcl's check caught it. The firmware is to be rebuilt after VERSION changes, not before.
- Checked: sim/cart (8 KB, Magic Desk, EasyFlash) as before; elab check.
- **0.12 built in Vivado 2026.2 on 25 Dec 2026** (Tyke asked for the build): bitstream made, timing met (WNS +0.080 ns, WHS +0.048 ns), 16,644 LUTs (80 %), 30 block RAM tiles, 30 DSPs; none of Synth 8-605, 8-85, 8-9926; release\ZXNEXT-C64 v0.12.zip made. Not yet tried on a Next. Timing is close: the next additions may need care.

## 0.11 (25 Dec 2026, not yet built): a 16 MB REU with its memory on the Pi
- next/pi_bridge.v and pi/piram.c are NEXTAmiga's Pi memory link, both unchanged (the bridge's pager is tied off). The Pi header's pins are in the top level and the constraints (as NEXTAtariTT's: pull-downs on GPIO 14, 24, 25).
- rtl/c64/reu.v: one line more, `ram_go` (an access of its RAM starts). With reu_cfg 3 c64_machine sends each byte to the bridge and gives the REU its "cycle" when the answer is back; the C64's processor is stopped for the transfer anyway. A REU byte is half of a Pi word (even address the high byte).
- host_soc: 0x34 PI_CTRL and 0x35 PI_RX (NEXTAtariTT's console receiver); the UART goes to GPIO 15 while the firmware types.
- Firmware: fw/pi_con.h (NEXTAtariTT's) and fw/pi_prog.h (pi/build.sh: the program, 3,240 bytes, as base64). Expansion has a fifth value, "REU 16 MB (Pi)". The program is started in c64_start when it is chosen and not yet running, and then left running. Firmware 66,496 bytes of 81,920.
- Speed: a write is two steps on the header and a read three, each at least nine clocks plus the Pi's answer: about 1.5 to 3 microseconds a byte against a real REU's one (estimate; Ludicrous gives about 1 microsecond a word for its own link).
- A faster way, not done: the bridge's pager, with a pool of 4 KB pages in the SRAM's 2 MB that the smaller REUs use.

Checked:
- sim/reupi: the C64, the bridge and the real piram.c (run in a thread against a model of the Pi's GPIO): the program announces itself (64 MB), 16 bytes are stashed at the REU's F12345, found there in the Pi's memory, cleared in the C64 and fetched back right; status 50. With no Pi program: no hang, the fetch gives FF.
- sim/cart reu2 and sim/system (the disk test) again; sim/menu: the Expansion line's five values. tools/elab_check.py (core and top level): no errors.
- Not checked: a real Pi, the firmware's talk with the Pi's console in this core (it is NEXTAtariTT's code), transfers longer than 16 bytes, NTSC.
- Estimate: the bridge about 210 LUTs, no block RAM; with the console receiver about 300 more than 0.10 (about 15,700 to 16,200, 75 to 78 %).

## 0.10 (24 Dec 2026, not yet built): parallel cable, DigiMax, paddles, SID filter settings
- 1541: MiSTer's parallel port and its 8 KB of RAM at 8000 are back in c1541_logic (`ext_en`), joined to the C64's user port (PB, PC2, FLAG2) in the core. On when the drive's ROM is a 32 KB one (firmware HAVE_PAR, core_cfg5 [19]).
- DigiMax in c64_machine (four DACs at DE00 or DF00; one, two or four channels by which have been written), mixed into the sound with the SIDs.
- Paddles from the PS/2 mouse (core_cfg5 [18:17]); the Mouse setting has five values.
- The reDIP SID's filter settings: core_cfg5 [9:8] curve, [10] adjustable by [13:11].
- Any 4 KB file is the character ROM (the Japanese one does not begin 3C 66).
- Firmware RAM 72 KB to 80 KB (20 block RAMs): the stack had 3.8 KB left. Firmware 59,464 bytes.
- **Not done:** OPL2 (MiSTer's is a soft Z80 design wanting a faster clock and several block RAMs; NEXTDoom's OPL3 may suit better), save states (MiSTer's C64 has none), 1581/D81, RS232, real-time clock, 4 joysticks.

Checked:
- sim/drive with DolphinDOS's KERNAL and drive ROM and the cable on: LOAD"$",8 and LIST, load "*" and RUN pass (the bench stopped before its SAVE step: SAVE with DolphinDOS not checked). 0 SRAM rule breaks.
- sim/cart: DigiMax from BASIC: one channel on both sides, then two channels left and right (a first version counted the channels wrongly; fixed). Cartridges (8K, Magic Desk, EasyFlash) as before.
- sim (machine): the C64GS ROM shows its "COMMODORE 64 GAMES SYSTEM" screen; the Japanese KERNAL and character ROM start BASIC (white screen; it says 36863 BASIC BYTES FREE, not checked against a real one).
- sim/system: the whole core with the real firmware puts the disk in, loads and runs it as before; 0 SRAM rule breaks.
- sim/menu: the Sound page's new lines and the Mouse line's five values. tools/elab_check.py: no errors.
- Not checked: paddles and the filter settings (wired, never exercised), the cable in NTSC.
- Estimate: a few dozen LUTs more than 0.9 (about 15,400 to 15,900, 74 to 76 %); block RAM about 31 of 50 tiles (2 more for the firmware, 2 for the drive's RAM).

## 0.9 (24 Dec 2026, not yet built): the REU
- rtl/c64/reu.v (MiSTer's, Alexey Melnikov's, unchanged) in c64_machine beside the cartridge: its registers at DF00 (io_ext), its DMA through the C64's dma_* ports, its interrupt on irq_ext_n. Its memory is the SRAM's 2 MB at 0x200000 (the GeoRAM's place: only one of them is in the port), read and written at clock 4 of the 32 while it has the bus. core_cfg5[7:6]: 1 512 KB, 2 2 MB (with MiSTer's default wrap at 512 KB). Set by the firmware only when no cartridge is in.
- Machine page: "Expansion" (none, GeoRAM 2 MB, REU 512 KB, REU 2 MB) in place of 0.7's GeoRAM line; the setting is "expansion".
- No REU image files (loading or saving its contents) yet.
Checked (simulation):
- sim/cart with reu1 and reu2: a routine run from BASIC stashes 16 bytes in the REU, clears them and fetches them back; they are right in the C64 and at the right place in the SRAM (0x212345, and 0x3F2345 with 2 MB); status 50, the address's top byte F9 and FF as a 1764's and a 2 MB one's.
- sim/system: 0.5's disk test again with the REU in the machine: the disk is put in, loaded and run as before, 0 SRAM rule breaks. sim/menu: the Expansion line.
- tools/elab_check.py: no errors. Yosys: the REU 341 LUTs; in all about 15,300 to 15,800 (74 to 76 %).
Not checked: swap and verify; real REU software (GEOS, demos); the REU's interrupt; anything in Vivado or on a Next.

## 0.8 (24 Dec 2026, not built on its own): tapes
- rtl/c64/c1530.sv: MiSTer's tape player (Dar's, Slingshot's), with its FIFO made 4096 bytes of block RAM (it was Altera's scfifo, 64) and the room left brought out. .tap versions 0, 1 and 2. Nothing of the tape is in the SRAM: the firmware keeps the file open and hands bytes over as there is room (the size register with a byte, the mount register written with 3; core_status[28:16] is the room), up to 256 each millisecond, so a tape can be any length. 4096 bytes are at least 0.8 s of the fastest loaders, for when the firmware is busy.
- core_cfg5: [2] PLAY, [4:3] the .tap's version, [5] a new tape. core_status: [29] the C64's motor, [30] the player ran dry.
- Menu: Tape (the list opens in /c64/tapes; right PLAY or STOP, left rewind; the footer shows the percentage) and "Load and run the tape" (reset, LOAD and RUN typed into the keyboard buffer as SHIFT and RUN/STOP do, PLAY pressed). PLAY comes up when the tape has run out. The tape is put back at each start (at its beginning); Start last game runs it if it was last. Starting a tape takes a cartridge out.
- Firmware RAM: 69.9 KB of 72 used, 3.8 KB left for the stack; the deepest path measured with -fstack-usage is about 1.3 KB. The next feature that needs RAM should give the firmware another block RAM or share d64.c's and crt.c's buffers.
Checked (simulation; the tape is a small program written as the C64's SAVE writes it, by sim/tape/mktap.py):
- sim/tape (the C64 and the player, fed as the firmware feeds it): LOAD finds TAPETEST, loads it and RUN prints its lines (also with the 1541 on the bus, and with the real SID); the player never short of a byte; SRAM rules broken 0.
- sim/system: the whole core with the real firmware puts the tape named in the settings in, types LOAD and RUN and presses PLAY; the C64 shows FOUND TAPETEST (the run stops there: the C64's own wait at FOUND makes it long). The pulses the player made were compared with the .tap's bytes: all the same. 0 SRAM rule breaks.
- sim/menu: the Tape lines, play, stop, rewind, a file that isn't a tape.
- tools/elab_check.py: no errors. Yosys: the player 180 LUTs and one block RAM.
Not checked: any real tape; turbo loaders; versions 0 and 2; a tape longer than the FIFO's refill can follow while the SD card is slow; anything in Vivado or on a Next.

## 0.7 (24 Dec 2026, not built on its own): cartridges and a GeoRAM
- rtl/c64/cartridge.v and am29f040.sv (MiSTer's, L.C. Ashmore's and Sorgelig's) in c64_machine's cartridge port, between the C64 and its memory as on MiSTer. Its addresses are turned into the SRAM's: ROM banks at 0x100000 (1 MB), a cartridge's own RAM at 0x0F0000 (64 KB), a GeoRAM at 0x200000 (2 MB). Its own accesses (I/O 1 and 2 at clock 16 of the 32, an EasyFlash's flash at clock 4) fall on the C64's SRAM clocks, so nothing else changed there. Types: 0, 1, 3, 4, 5, 7, 8, 9, 10, 13, 15, 17, 18, 19, 20, 21, 22, 28, 32, 33, 36, 43, 54, 57, 60, 83, 85, and 99 (GeoRAM).
- Changes to MiSTer's files: declarations before use; the block-local registers that start with a value moved to the module (Verilator refuses them, Vivado may); the address block an always @* with blocking assignments (it was "always begin"); bank_no's one blocking assignment made non-blocking.
- fw/crt.c reads the .crt (header, CHIP packets), puts each ROM in the SRAM on an 8 KB boundary and tells the core each bank through the size and mount registers (mount written with 1: the cartridge's type and lines; 2: a CHIP packet). The firmware refuses types the core hasn't got and files over 1 MB.
- Menu: Cartridge (the list opens in /c64/carts; left takes it out; right is its freeze button, core_cfg5[1], held 200 ms). A cartridge stays in the port over resets and the next start (it is not read again while it is in the SRAM). Starting a program or the disk from the menu takes it out. Machine page: GeoRAM 2 MB (type 99 when no cartridge is in).
- Not done: an EasyFlash's writes are kept in the SRAM only (not written back to the .crt); no REU yet.
Checked (simulation; the cartridges are small test ones made by sim/cart/mkcrt.py):
- sim/cart (the C64 alone, set up by fw/crt.c itself): a plain 8 KB cartridge starts and writes its message; a 16 KB one reads both halves; a Magic Desk reads the right byte from each of 4 banks; an EasyFlash starts in Ultimax, changes banks and uses its RAM at DF00; the GeoRAM keeps different bytes in two blocks from BASIC, at the right place in the SRAM. SRAM rules broken: 0 in each.
- sim/system: the whole core with the real firmware starts a cartridge named in the settings (its message is on the screen, the menu stays shut); the disk test of 0.5 again with the cartridge port in the path: the disk is put in, loaded and run as before. 0 SRAM rule breaks in both.
- sim/menu: the Cartridge line, the list, taking out, an unknown type's message, starting with a cartridge in.
- tools/elab_check.py: no errors. Yosys: cartridge.v 2,260 LUTs; in all about 14,700 to 15,300 (71 to 74 %).
Not checked: any real cartridge; the freeze button and the freezer cartridges; an EasyFlash's flash writes; the other types; anything in Vivado or on a Next.

## 0.6 (24 Dec 2026, not built on its own): the drive's light and track on the screen
- next/c64next_core.sv: a 14 x 7 box in the bottom right corner of the C64's 320 x 200 (inside the border, so it shows with the border hidden), drawn into the C64's pixels before the scaler while the drive's light or motor is on: the light (green, red when the track under the head has been written) and the track number in 3 x 5 digits. core_cfg[31]; Machine page "Drive light" (on by default, drive_light in the settings).
Checked: sim/system (the whole core loading from the test disk: the box sits one pixel inside the screen's corner with a green light and "17", the file's track); sim/menu (the Machine page's line); tools/elab_check.py, no errors. The red (written) light and NTSC's position were not looked at.

## 0.5 (24 Dec 2026, not built on its own): the 1541, with D64 and G64 disks
- rtl/c1541: MiSTer's drive (c1541_logic, c1541_direct_gcr, its 6522), one drive, device 8. Nothing of it is in block RAM but its 2 KB of RAM and a table (1.5 tiles): its ROM is read from the SRAM (0x018000, each 1 MHz cycle) and so is the disk, which lies there whole as the bits are on the surface, 8 KB for each of 84 half tracks from 0x020000 (a G64's track: two bytes of length, then the GCR bytes). The head reads a byte from the SRAM as it comes round and writes a changed byte back. The drive has the first call on the SRAM's free half (c64_machine's drv_*), the control CPU the second. No parallel cable yet (ext_en and its 8 KB of RAM are out).
- fw/d64.c: a D64's sectors written out as GCR tracks when the disk is put in (about 250,000 bytes; 2.1 s in the whole-core simulation), a G64's tracks copied as they are. When the drive has written a track and gone back to reading for half a second (or the head or motor moves on), core_status3's count goes up and the firmware puts that track back: a D64's sectors are read out of the bits (sync, header, data, checksums) and written to the file, a G64's bytes go back where they came from. The file stays open; f_sync after each track.
- The drive's ROM is found in /c64/system by its contents like the others (16 KB that isn't BASIC and KERNAL, or 32 KB; its reset vector in its own ROM). No ROM, no drive (core_cfg[30]).
- Menu: Disk (the list opens in /c64/disks; left takes the disk out) and "Load and run the disk" (reset, LOAD"*",8,1 typed as LO"*",8,1 with a shifted O to fit the keyboard buffer, then RUN when LOADING and READY. are on the screen). Choosing a disk only puts it in, so a change of disk in a game is the same thing. The disk is put back in the drive at each start; Start last game runs the disk if that was started last.
- Found by the bench: at power-on the head stepped half a track by itself (the stepper's lines before the drive's reset), so every read needed the DOS's retries. The head now moves only after the drive has been through a reset.
Checked (all in simulation, with MiSTer's 1541 ROM for the test only):
- sim/drive (the C64 and the drive, the disk put in the SRAM by fw/d64.c itself): LOAD"$",8 and LIST show the disk; LO"*",8,1 and RUN run its program; SAVE"NEW",8 writes it back: 7 sectors changed in the D64, NEW the same 1,174 bytes as the original, the directory lists both with 654 blocks free. The head stays on tracks 17 and 18. SRAM rules broken: 0. NTSC (the drive's 16 MHz from 32.727): the list, the load and the run the same, the drive's light on for the same 1.44 s.
- fw/d64.c by itself: every sector of a D64 with all byte values comes back the same out of its tracks; the same disk as a G64 gives the same tracks; a changed G64 track goes back to its place in the file.
- sim/system (the whole core, the real firmware, an SD card image): the disk named in the settings is put in the drive at the start, LOAD and RUN are typed, the program runs; 0 SRAM rule breaks.
- sim/menu: the Disk lines, the list, taking a disk out, the settings.
- tools/elab_check.py: no errors. The drive's three SystemVerilog files also pass with use-before-declaration as an error.
- Yosys: the drive 1,724 LUTs, 6 DSPs. With 0.3's 11,237 from Vivado that is about 12,700 to 13,000 (62 %).
Not checked: a G64 in the drive itself (only its loading and saving code); fast loaders, copy protection, JiffyDOS; a real 1541 ROM dump other than MiSTer's; anything in Vivado or on a Next.

## 0.4 (24 Dec 2026, not built on its own: 0.5 follows it)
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
| A 1541 | 1,724 | measured whole (0.5), with its ROM and disk in the SRAM |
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
- (0.5) rtl/c1541: c1541_logic.sv (the 6502 through c1541_cpu.vhd, plain RAM, no parallel cable), c1541_direct_gcr.sv (the track asked for bit by bit from outside, fixed 300 RPM, the reciprocal table read a clock ahead as a block RAM, declarations before use); c1541_next.sv is new and replaces c1541_multi, c1541_drv and c1541_track. iecdrv_via6522.vhd and lfsr.v are unchanged.
- cpu_6510, fpga64_rgbcolor, spram, T65 and the SID files: written so that ghdl, Verilator, Yosys and Vivado take them; no change in what they do is intended.  (0.3) The SID's DAC weights and tables are constants (they were variables set only by an initial block, which Vivado may leave undriven); the new sid_dac was compared with the old one for every input.

## Next steps
1. Tyke builds 0.9 (build_all_0.9.bat) and tries it on the Next (with a 1541 ROM in \c64\system for the drive).
2. The parallel cable for DolphinDOS; OPL2 and DigiMax; paddles; SID filter settings; save states last for DolphinDOS and SpeedDOS (32 KB ROMs load already).
3. Cartridges, REU and GeoRAM; tape; fast loading; OPL2 and DigiMax; paddles; the SID filter's settings.
4. Save states, last, if there is room.

## No ROMs
No Commodore ROMs in the repository or a release (as NEXTMSX: taken from there, for Tyke to confirm). The user puts them in /c64/system; they are told apart by their contents (fw/main.c).

## Cores-screen picture
sdcard/machines/nextc64/core.nxi: from Evan-Amos's public-domain photo, Commodore-64-Computer-FL.jpg (Wikimedia Commons), through tools/photo_nxi.py and mknxi.py. Waiting for Tyke's review (assets/core_nxi_preview.png).
