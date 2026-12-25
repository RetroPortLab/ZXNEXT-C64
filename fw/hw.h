// NEXTC64 control processor: hardware registers (see next/host_soc.v and
// next/c64next_core.sv)
#ifndef HW_H
#define HW_H

#include <stdint.h>

#define REG(n) (*(volatile uint32_t *)(0x10000000u + ((n) << 2)))

#define HOST_CTRL   REG(0x00)   // bit2 OSD
#define HOST_UIO  1
#define HOST_FPGA 2
#define HOST_OSD  4
#define HOST_DATA   REG(0x01)   // write: an OSD byte/word
#define SPI_DATA    REG(0x02)   // write: send byte; read: [8] busy, [7:0] rx
#define SPI_CTRL    REG(0x03)   // [0] SD CS (1 = deselect), [1] card, [2] flash (CS, clock and MISO), [15:8] divider
#define PS2_KBD     REG(0x04)   // read: [8] valid, [7:0] byte (pops)
#define PS2_MOUSE   REG(0x05)
#define KEYB_LO     REG(0x06)   // Next membrane matrix bits 0..31
#define KEYB_HI     REG(0x07)   // bits 32..55
#define PS2_LINES   REG(0x0A)   // write [3:2] data low, [1:0] clk low; read [3:2] data, [1:0] clk
#define UART        REG(0x0B)   // write byte / read [0] busy
#define MISC        REG(0x0C)   // [1] 15 kHz RGB on VGA, [2] DVI (no HDMI audio), [7] reboot to the Next
#define INPUTS      REG(0x0D)   // [5:0] joy L, [13:8] joy R, [18:16] buttons
#define MS_TIMER    REG(0x0E)   // milliseconds since power-on
#define DL_ADDR     REG(0x0F)   // the SRAM: word address
#define DL_DATA     REG(0x10)   // the SRAM: a word there (the address steps)
#define DL_BUSY     REG(0x11)   // [0] a word written or read is still on its way
#define POST        REG(0x12)   // status code
#define SPI_BURST   REG(0x18)   // write: receive N bytes (0xFF out); read: next 32-bit word, first byte in [7:0]
#define JOY_RAW     REG(0x1A)   // [5:0] joy L, [10:6] L: Z Y X A Start, [16:11] joy R, [21:17] R: Z Y X A Start, [22] L Mode, [23] R Mode
#define VIDEO       REG(0x1B)   // [1:0] scanlines, [3] 4:3, [14] 720p
#define CORE_CFG    REG(0x1C)
#define CORE_STAT   REG(0x1D)   // [15] paused, [28:16] room in the tape's FIFO, [29] the C64's tape motor, [30] the tape ran dry
#define CORE_STAT2  REG(0x1E)   // [9:0] the console's lines a frame, [10] clk_sys locked
#define SPI_CRC     REG(0x1F)   // read: [0] the last burst (data + its 2 CRC bytes) failed CRC16
#define KEY         REG(0x20)   // [9] pressed, [8] E0, [7:0] PS/2 set 2 code
#define SRAM_RD     REG(0x2B)   // write: read the word at DL_ADDR; read: the word (the address steps)
#define CORE_CFG2   REG(0x2D)   // a job for each pad button, 4 bits each: B C Z Y X A Start Mode
#define CORE_CFG6   REG(0x31)   // the mouse's packets (MiSTer's ps2_mouse)
#define KBJOY       REG(0x33)   // the keyboard's controls (0.9): [11:0] player 1, [23:12] player 2, as core_cfg2's joystick bits
#define PI_CTRL     REG(0x34)   // (0.11) write [0] the UART goes to the Pi's serial console, [1] the Pi memory bridge may arm, [11:8] [15:12] its waits (9, 9); read [0] a Pi's serial line is up, [1] its memory program runs, [2] with 64 MB
#define PI_RX       REG(0x35)   // the next byte the Pi's console sent ([8] there was one, [7:0] the byte); 63 wait
#define I2C         REG(0x2A)   // write [1:0] pull {SDA, SCL} low; read [1:0] {SDA, SCL}: the Next's real-time clock
#define RTC_TIME    REG(0x36)   // (0.13) the time for the C64's CIAs at reset: [20] there is one, [19] PM, [18:14] hour (BCD 1-12), [13:7] minutes, [6:0] seconds (BCD)
#define POS_CFG     REG(0x32)   // the picture's position, 7 bits each (two's complement): HDMI x, y, RGB x, y

#define BTN_DRIVE  (1u << 16)   // "Drive" / DivMMC button
#define BTN_NMI    (1u << 17)   // NMI / Multiface button
#define BTN_RESET  (1u << 18)

// core_cfg (next/c64next_core.sv)
#define CC_RUN        (1u << 0)
#define CC_NTSC       (1u << 1)
#define CC_VIC(m)     ((uint32_t)(m) << 2)
#define CC_PALETTE(m) ((uint32_t)(m) << 4)
#define CC_CIA8521    (1u << 7)
#define CC_TURBO(m)   ((uint32_t)(m) << 8)      // 0 off, 1 as a C128's, 2 always
#define CC_TSPEED(m)  ((uint32_t)(m) << 10)
#define CC_SID(m)     ((uint32_t)(m) << 12)     // {right, left} 8580
#define CC_SID2(m)    ((uint32_t)(m) << 14)     // 0 none, 1 DE00, 2 D420, 3 D500, 4 DF00
#define CC_DIGIFIX    (1u << 17)
#define CC_SIDFILTER  (1u << 18)
#define CC_MDPAD      (1u << 19)
#define CC_JOYSWAP    (1u << 20)
#define CC_P1PORT1    (1u << 21)
#define CC_LOWPASS(m) ((uint32_t)(m) << 22)
#define CC_MONO       (1u << 24)
#define CC_MOUSE(m)   ((uint32_t)(m) << 25)
#define CC_JOYOFF     (1u << 27)
#define CC_BORDER     (1u << 28)
#define CC_PAUSE      (1u << 29)
#define CC_DRVLIGHT   (1u << 31)        // the drive's light and track in the picture's corner
#define CC_DRIVE      (1u << 30)        // the 1541 is there (its ROM is in the SRAM)
#define CORE_CFG3   REG(0x2E)   // the C64 keyboard's PA lines 0-3 (fw/c64keys.c)
#define CORE_CFG4   REG(0x2F)   // PA lines 4-7
#define CORE_CFG5   REG(0x30)   // [0] RESTORE
// SRAM (byte addresses / 2: rtl/c64_machine.sv)
#define SRAM_C64    (0x000000u >> 1)
#define SRAM_BASIC  (0x010000u >> 1)
#define SRAM_KERNAL (0x012000u >> 1)
#define SRAM_CHAR   (0x014000u >> 1)
#define SRAM_DRIVE  (0x018000u >> 1)    // the 1541's ROM as its 6502 sees 8000-FFFF
// the 1541 (next/c64next_core.sv)
#define IMG_MOUNT   REG(0x26)   // write: the disk has changed ([8] it can't be written); IMG_SIZE first
#define IMG_SIZE    REG(0x27)   // the disk's size (0: none in the drive)
#define CORE_STAT3  REG(0x28)   // [6:0] the head's half track, [7] light, [8] motor, [15:9] the half track to put back, [19:16] how many asked for, [21] written
static inline uint32_t millis(void) { return MS_TIMER; }
void delay_ms(uint32_t ms);

#endif
