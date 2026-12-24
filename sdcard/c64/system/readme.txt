The Commodore 64's ROMs go here.  None come with the core.  You need:

  BASIC          8 KB   (often called basic or 901226-01)
  KERNAL         8 KB   (kernal or 901227-03)
  character ROM  4 KB   (chargen or 901225-01)

or, for the first two, one 16 KB file with both.  The files are recognised by
what is in them, so their names don't matter.  The VICE emulator's "basic",
"kernal" and "chargen" files work as they are.

For disks, the 1541 drive's ROM goes here too:

  1541 ROM      16 KB   (dos1541, or 325302-01 and 901229-05 joined)

The one that comes with VICE works as it is.  Without it the core has no
disk drive.

Other ROMs (JiffyDOS's KERNAL and its 1541 ROM, a C64GS's, a Japanese
C64's) go in a folder of their own in here, which then appears on the menu's Machine page under ROMs.
What such a folder hasn't got is taken from this one.
