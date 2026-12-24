# NEXTC64 0.4

A Commodore 64 for the ZX Spectrum Next (KS3, board Issue 5): a core by Tyke (Retro Port Lab).

**An early version.** It loads programs (.prg) from the SD card. Disks, cartridges and tapes are still to come.

## Installing

1. Copy the `machines` and `c64` folders to the root of your Next's SD card.
2. Put the C64's ROMs (BASIC, KERNAL and character ROM) in `\c64\system`. None come with the core. The files are recognised by what is in them, so their names don't matter; the ones that come with the VICE emulator work as they are.
3. Put your programs in `\c64\programs`. (There are folders for disks, cartridges and tapes too, for later versions. Files in other folders still work.)
4. Start the Next, hold **C** for the cores list, and choose **NEXTC64**. (It has its own folder, `machines\nextc64`, so another C64 core on the card stays as it is.)

## Using it

**The menu** opens with **F12**, the Next's **Drive** button, or **Start + Z** on a Mega Drive pad. Move with the cursor keys or a pad; Enter (or the fire button) chooses, Esc goes back.

- **Program**: Enter chooses a .prg file. The C64 restarts, and the program is loaded and run. Right loads it again.
- **Reset the C64**. The Next's Reset button does the same; held for two seconds it goes back to the Next.
- **Machine**: the ROM set, PAL or NTSC, the VIC-II and CIA types, turbo, a 1351 mouse (a PS/2 mouse), pause with the menu, and Start last game.
- **Controls**: Mega Drive pads or Atari sticks, which port of the Next is player 1, whether player 1 is the C64's joystick 1 or 2, and which pad button does what (choose a job, then press the button).
- **Keyboard**: keys that work as a joystick, and how the symbol keys are read.
- **Picture**: HDMI at 720p, 576p (PAL) or 480p, the shape, border, colours, scanlines, a CRT mask (stripes or dots) and position, and what the VGA connector gives.
- **Sound**: 6581 or 8580 SID, a second SID, filters, stereo or mono.

**No picture?** Hold the Next's **NMI** button for a second: HDMI changes to the next of 720p, 576p and 480p. Do it again for the one after. The choice is remembered.

**PC keyboard.** Esc is RUN/STOP, Page Up is RESTORE, Ctrl or Tab is CTRL, Alt is the Commodore key, Caps Lock is SHIFT LOCK, End is the pound sign and Page Down the up arrow. F1 to F8, Home, Insert, Delete and the cursor keys are themselves.

**The Next's keyboard.** Symbol Shift gives the symbols printed on the keys. BREAK is RUN/STOP, GRAPH is CTRL, EDIT is the Commodore key, TRUE VIDEO is INST and INV VIDEO is HOME. EXTEND and then 1 to 8 gives F1 to F8, 9 the left arrow and 0 RESTORE; EXTEND and then ENTER opens the menu.

**Other ROMs.** Put JiffyDOS's KERNAL, or a C64GS's or Japanese C64's ROMs, in a folder of their own in `\c64\system`, and choose it on the Machine page.

Settings are kept in `\c64\nextc64.cfg`.

## Credits

- NEXTC64: Tyke (Retro Port Lab).
- The C64: MiSTer's C64 core, from Peter Wendrich's FPGA64, with work by Sorgelig, Dar and others. 6510: T65 by Daniel Wallner and others. CIA: Rayne and slingshot. The SID's filter: from Dag Lem's reDIP-SID.
- Control processor: PicoRV32 by Claire Wolf. Files: FatFs by ChaN. HDMI: hdl-util's HDMI by Sameer Puri.
- The picture on the cores screen: from a photo by Evan-Amos (public domain, Wikimedia Commons).

Licence: GPL v3.
