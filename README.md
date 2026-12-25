# NEXTC64 0.15

A Commodore 64 for the ZX Spectrum Next (KS3, board Issue 5): a core by Tyke (Retro Port Lab).

**An early version.** It loads programs (.prg), disks (.d64 and .g64), cartridges (.crt) and tapes (.tap) from the SD card.

## New in 0.15

- Finding a file by typing: in a file list, type the first letters of a name one after another (C, then O, goes to the first name beginning "Co"). The bottom line shows what you have typed. A pause of a second and a half, or any other key, starts a new search.

## New in 0.14

- The folders are now `\c64\PRG`, `\c64\D64`, `\c64\CRT` and `\c64\TAP` (they were programs, disks, carts and tapes). The old ones can be deleted, or left: files in any folder still work.
- Scrolling a folder with a great many files is much faster: the card is read again only every 26 lines, not at every line.

## New in 0.13

- A Sound Expander: an OPL2 (the AdLib chip) at DF40, for the music programs and games that use one. Sound page, **Sound Expander**.
- The clock: the C64's time of day starts from the Next's clock when the C64 starts (Machine page, **Clock**). A C64 keeps no date, so only the time is set; programs such as GEOS read it.
- A tape counter on the C64's screen while a tape plays, 000 to 999 through the tape, beside the drive's light (Machine page, **Light and counter**).

## New in 0.12

- A fix so that the core can be built (0.4 to 0.11 could not be). Nothing new to use.

## New in 0.11

- A 16 MB REU, with its memory on the Next's Raspberry Pi: Machine page, **Expansion**, **REU 16 MB (Pi)**. It needs the Pi Zero fitted, with NextPi (or AlpineNext) on its card. The core starts a small program on the Pi each time the C64 starts with this chosen (a few seconds; longer while the Pi itself is still starting up, and any key gives up). Without a Pi the REU is there but empty, and the menu says so. Transfers are slower than a real REU's, about two to three times. Experimental: not yet tried on a Next.

## New in 0.10

- DolphinDOS and SpeedDOS with their parallel cable: put the KERNAL and the drive's 32 KB ROM in a folder of their own in `\c64\system` and choose it on the Machine page. The cable is there whenever the drive's ROM is a 32 KB one.
- Paddles: the Machine page's **Mouse** line can make a PS/2 mouse a pair of paddles in port 1 or 2 (left and right turn one, up and down the other; the buttons are theirs).
- A DigiMax sample player (Sound page), at DE00 or DF00.
- The 6581's filter can be set (Sound page, **6581 filter**): three other curves, or one you tune yourself.
- A Japanese C64's character ROM is now taken (in a folder with its KERNAL, as other ROM sets).

## New in 0.9

- A RAM Expansion Unit (REU), 512 KB or 2 MB: Machine page, **Expansion** (where the GeoRAM now is too).

## New in 0.8

- Tapes. Put .tap files in `\c64\TAP`, choose one with **Tape** in the menu, and **Load and run the tape** starts it. Tapes of any length.

## New in 0.7

- Cartridges. Put .crt files in `\c64\CRT` and choose one with **Cartridge** in the menu: the C64 restarts with it plugged in. Game cartridges up to 1 MB (Ocean, Magic Desk, C64 Games System, EasyFlash and others) and utility cartridges (Action Replay, Final Cartridge, Epyx FastLoad and others).
- A GeoRAM (2 MB) can be plugged in instead, on the Machine page (Expansion).

## New in 0.6

- The drive's light and the track it is on show in the bottom right corner of the picture while the drive is working (green; red when it has written). It can be turned off on the Machine page.

## New in 0.5

- A 1541 disk drive. Put .d64 or .g64 disks in `\c64\D64`, choose one with **Disk** in the menu, and **Load and run the disk** starts it. What the C64 saves is written back to the disk file.
- The drive needs its own ROM, which you add to `\c64\system` (see Installing). For JiffyDOS, put its KERNAL and its 1541 ROM together in a folder there.

## Installing

1. Copy the `machines` and `c64` folders to the root of your Next's SD card.
2. Put the C64's ROMs (BASIC, KERNAL and character ROM) in `\c64\system`. None come with the core. The files are recognised by what is in them, so their names don't matter; the ones that come with the VICE emulator work as they are.
3. For disks, put the 1541's ROM (16 KB) in `\c64\system` as well. The one that comes with the VICE emulator works as it is. Without it there is no drive, and programs still load.
4. Put your programs in `\c64\PRG` and your disks in `\c64\D64`. (Cartridges go in `\c64\CRT` and tapes in `\c64\TAP`. Files in other folders still work.)
5. Start the Next, hold **C** for the cores list, and choose **NEXTC64**. (It has its own folder, `machines\nextc64`, so another C64 core on the card stays as it is.)

## Using it

**The menu** opens with **F12**, the Next's **Drive** button, or **Start + Z** on a Mega Drive pad. Move with the cursor keys or a pad; Enter (or the fire button) chooses, Esc goes back.

- **Program**: Enter chooses a .prg file. The C64 restarts, and the program is loaded and run. Right loads it again.
- **Disk**: Enter chooses a .d64 or .g64 disk and puts it in the drive (device 8). Left takes it out. To change disks in the middle of a game, choose the next one and go back to the game with Esc. A disk file marked read-only on the SD card is write-protected.
- **Load and run the disk**: restarts the C64, types `LOAD"*",8,1` for you and then `RUN`. Or type your own commands: `LOAD"$",8` and `LIST` show what is on a disk.
- **Tape**: Enter chooses a .tap tape and puts it in the recorder at its start. Right presses PLAY or STOP, left rewinds. The line at the bottom shows how far the tape is. PLAY comes up by itself at the end of the tape.
- **Load and run the tape**: restarts the C64, types `LOAD` and `RUN` for you and presses PLAY. The C64 waits a few seconds at FOUND, as a real one does; Space or the Commodore key skips the wait. For a game that loads more from the tape later, leave PLAY down, or press it from the menu when the game asks.
- **Cartridge**: Enter chooses a .crt cartridge and restarts the C64 with it. Left takes it out. Right presses the cartridge's button (the freeze button of an Action Replay or Final Cartridge). The cartridge stays in, also the next time the core starts, until you take it out or start a program or a disk from the menu. What an EasyFlash cartridge saves is kept only until the core is left.
- **Reset the C64**. The Next's Reset button does the same; held for two seconds it goes back to the Next.
- **Machine**: the ROM set, PAL or NTSC, the VIC-II and CIA types, turbo, a 1351 mouse or paddles (a PS/2 mouse), the drive light on the screen, an expansion (a 2 MB GeoRAM, or a 512 KB or 2 MB REU, or a 16 MB REU on the Pi, in the port when no cartridge is), pause with the menu, and Start last game (the program, disk or tape you ran last). The disk that was in the drive is put back each time the core starts.
- **Controls**: Mega Drive pads or Atari sticks, which port of the Next is player 1, whether player 1 is the C64's joystick 1 or 2, and which pad button does what (choose a job, then press the button).
- **Keyboard**: keys that work as a joystick, and how the symbol keys are read.
- **Picture**: HDMI at 720p, 576p (PAL) or 480p, the shape, border, colours, scanlines, a CRT mask (stripes or dots) and position, and what the VGA connector gives.
- **Sound**: 6581 or 8580 SID, a second SID, filters and the 6581's filter curve, a DigiMax, a Sound Expander (OPL2), stereo or mono.

**No picture?** Hold the Next's **NMI** button for a second: HDMI changes to the next of 720p, 576p and 480p. Do it again for the one after. The choice is remembered.

**PC keyboard.** Esc is RUN/STOP, Page Up is RESTORE, Ctrl or Tab is CTRL, Alt is the Commodore key, Caps Lock is SHIFT LOCK, End is the pound sign and Page Down the up arrow. F1 to F8, Home, Insert, Delete and the cursor keys are themselves.

**The Next's keyboard.** Symbol Shift gives the symbols printed on the keys. BREAK is RUN/STOP, GRAPH is CTRL, EDIT is the Commodore key, TRUE VIDEO is INST and INV VIDEO is HOME. EXTEND and then 1 to 8 gives F1 to F8, 9 the left arrow and 0 RESTORE; EXTEND and then ENTER opens the menu.

**Other ROMs.** Put JiffyDOS's KERNAL and its 1541 ROM, or a C64GS's or Japanese C64's ROMs, in a folder of their own in `\c64\system`, and choose it on the Machine page. What the folder hasn't got is taken from `\c64\system`.

**Saving to disk.** Wait for the drive to finish before you switch off or leave the core: a saved track reaches the SD card about half a second after the drive stops writing.

Settings are kept in `\c64\nextc64.cfg`.

## Credits

- NEXTC64: Tyke (Retro Port Lab).
- The C64: MiSTer's C64 core, from Peter Wendrich's FPGA64, with work by Sorgelig, Dar and others. Cartridges: L.C. Ashmore and Sorgelig. The REU: Sorgelig. The tape player: Dar and Slingshot. The 1541: Dar, Sorgelig, Mark McDougall and Robin Wünderlich, with Gideon Zweijtzer's 6522. 6510: T65 by Daniel Wallner and others. CIA: Rayne and slingshot. The SID's filter: from Dag Lem's reDIP-SID.
- The Sound Expander's OPL2: JTOPL by Jose Tejada (jotego).
- Control processor: PicoRV32 by Claire Wolf. Files: FatFs by ChaN. HDMI: hdl-util's HDMI by Sameer Puri.
- The picture on the cores screen: from a photo by Evan-Amos (public domain, Wikimedia Commons).

Licence: GPL v3.
