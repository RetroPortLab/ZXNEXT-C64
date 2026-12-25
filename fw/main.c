// NEXTC64 control firmware: loads the C64's ROMs and programs from the SD
// card and runs the OSD menu.  (NEXTMSX's firmware, which is NEXTGX4000's
// and NEXT7800's, made over for the C64: its menu, settings file and file
// list are the same, with NEXTSNES's Controls, Picture and Sound pages.)
//
// GPL-3.0 (Tyke / Retro Port Lab)
#include "lib.h"
#include "hw.h"
#include "osd.h"
#include "icons.h"
#include "input.h"
#include "c64keys.h"
#include "d64.h"
#include "crt.h"
#include "fatfs/ff.h"
#include "version.h"     // CORE_VERSION, made from ../VERSION by the Makefile or tools/build_fw.ps1

#define VERSION "NEXTC64 " CORE_VERSION
#define SYS_DIR "/c64/system"

// Drives: 0: and 1: are the first FAT32 or exFAT partition of SD0 (the card the
// Next boots from) and SD1; 2: and 3: are SD0's partitions 2 and 3.
PARTITION VolToPart[FF_VOLUMES] = { {0,0}, {1,0}, {0,2}, {0,3} };
static FATFS fs[FF_VOLUMES];
static int sd_mounted;
static int card_ok[FF_VOLUMES];
static int home_card;            // the card with /c64: the default drive


// ------------------------------------------------------------ settings
static char prog[PATH_LEN];      // the program last loaded (a .prg)
static char disk[PATH_LEN];      // the disk in the drive (a .d64 or .g64)
static char cart[PATH_LEN];      // the cartridge in the port (a .crt)
static char tape[PATH_LEN];      // the tape in the recorder (a .tap)
static uint8_t georam;           // in the port when no cartridge is: 0 nothing, 1 a 2 MB GeoRAM, 2 a 512 KB REU, 3 a 2 MB REU, 4 a 16 MB REU whose memory is the Pi's
static const char *const exp_names[5] = { "none", "GeoRAM 2 MB", "REU 512 KB", "REU 2 MB", "REU 16 MB (Pi)" };
static uint8_t opl;              // (0.13) a Sound Expander (an OPL2 at DF40)
static uint8_t sid_curve, sid_tune, digimax;   // the 6581's filter: 0 usual, 1-3 other curves, 4 adjustable by sid_tune (0-7); a DigiMax: 1 at DE00, 2 at DF00
static uint8_t use_clock = 1;    // (0.13) the CIAs' time of day starts from the Next's clock
static uint8_t drive_light = 1;  // the drive's light and track shown on the screen
static uint8_t last_disk;        // the last thing started: 0 a program, 1 the disk, 2 the tape
static char sysname[40];         // a folder of other ROMs in /c64/system (empty: the ones in /c64/system itself)
static uint8_t ntsc;             // 0 PAL, 1 NTSC
static uint8_t vic;              // 0 656x, 1 856x, 2 early 856x
static uint8_t palette;
static uint8_t cia_new;          // 0 6526, 1 8521
static uint8_t turbo;            // 0 off, 1 as a C128's, 2 always
static uint8_t tspeed = 2;       // 0 2x, 1 3x, 2 4x
static uint8_t sid1, sid2;       // 0 6581, 1 8580
static uint8_t sid2_at;          // the second SID: 0 none, 1 DE00, 2 D420, 3 D500, 4 DF00
static uint8_t digifix = 1, sidfilter = 1;
static uint8_t mono;
static uint8_t mouse;            // the PS/2 mouse as: 0 nothing, 1 a 1351 in control port 1, 2 in port 2, 3 paddles in port 1, 4 in port 2
static uint8_t autorun = 1;      // a program is started with RUN when it is loaded
static uint8_t border = 1;       // the border shown round the picture
static uint8_t pause_menu;       // the C64 stands still while the menu is open
static uint8_t mdpad = 1;        // Mega Drive pads
static uint8_t joyswap = 1;      // player 1 on the right-hand port of the Next
static uint8_t p1port1;          // player 1 in the C64's control port 1 (else 2)
// the picture's position, -50..+50 each, kept as 0..100 (50: the middle)
static uint8_t pos[4] = { 50, 50, 50, 50 };   // HDMI left-right, up-down, RGB left-right, up-down

// the keyboard's controls (input.h's KM_ order): player 1 up, down, left,
// right, fire, second fire; player 2's; then (unused), reset, pause, (two
// unused).  None to start with.
static uint16_t keys[KM_COUNT];

// the pad buttons' jobs, in the order B C Z Y X A Start Mode
enum { J_NONE, J_FIRE, J_UP, J_PAUSE, J_SPACE, J_RESET, J_FIRE2, JOBS };
static const uint8_t job_default[8] = { J_UP, J_SPACE, J_NONE, J_NONE, J_NONE, J_FIRE, J_NONE, J_NONE };
static uint8_t job[8] = { J_UP, J_SPACE, J_NONE, J_NONE, J_NONE, J_FIRE, J_NONE, J_NONE };

static uint8_t hdmi720 = 1;      // a new install starts at 720p
static uint8_t pal576;
static uint8_t aspect43 = 1;     // 720p: 4:3 or wide (whole pixels)
static uint8_t scanlines;
static uint8_t crt_mask;         // 0 off, 1 stripes, 2 dots
static uint8_t cblend;           // composite blend (each pixel with the one before)
static uint8_t vga_mode;         // VGA connector: 0 as the Next is set up, 1 31 kHz, 2 15 kHz RGB
static int8_t  next_rgb = -1;    // the Next's config.ini: 1 scandoubler=0 (RGB), 0 VGA, -1 not found
static uint8_t lowpass;          // 0 off, 1 light, 2 strong
static uint8_t hdmi_audio = 1;
static uint8_t autoload = 0;     // (0.8: off on a new install) start with the program that was in

static int running;              // the C64 is started
static char status_msg[36];
static char sys_info[34];        // what was loaded, for the menu

static const char *cfg_name(void) { return "/c64/nextc64.cfg"; }

static int atoi_(const char *v) { int n = 0; while (*v >= '0' && *v <= '9') n = n * 10 + *v++ - '0'; return n; }

static const struct { const char *key; uint8_t *v; uint8_t max; } cfg_num[] = {
	{ "ntsc", &ntsc, 1 }, { "vic_ii", &vic, 2 }, { "palette", &palette, 7 }, { "cia_8521", &cia_new, 1 },
	{ "turbo", &turbo, 2 }, { "turbo_speed", &tspeed, 2 }, { "sid_8580", &sid1, 1 }, { "second_sid_8580", &sid2, 1 },
	{ "second_sid", &sid2_at, 4 }, { "digi_fix", &digifix, 1 }, { "sid_filter", &sidfilter, 1 }, { "mono", &mono, 1 },
	{ "mouse", &mouse, 4 }, { "autorun", &autorun, 1 }, { "border", &border, 1 }, { "pause_with_menu", &pause_menu, 1 },
	{ "player1_port1", &p1port1, 1 },
	{ "megadrive_pads", &mdpad, 1 }, { "swap_ports", &joyswap, 1 },
	{ "hdmi_left_right", &pos[0], 100 }, { "hdmi_up_down", &pos[1], 100 }, { "rgb_left_right", &pos[2], 100 }, { "rgb_up_down", &pos[3], 100 },
	{ "job_b", &job[0], JOBS - 1 }, { "job_c", &job[1], JOBS - 1 }, { "job_z", &job[2], JOBS - 1 }, { "job_y", &job[3], JOBS - 1 },
	{ "job_x", &job[4], JOBS - 1 }, { "job_a", &job[5], JOBS - 1 }, { "job_start", &job[6], JOBS - 1 }, { "job_mode", &job[7], JOBS - 1 },
	{ "aspect43", &aspect43, 1 }, { "scanlines", &scanlines, 3 }, { "crt_mask", &crt_mask, 2 }, { "composite_blend", &cblend, 1 },
	{ "lowpass", &lowpass, 2 }, { "hdmi_audio", &hdmi_audio, 1 }, { "autoload", &autoload, 1 },
	{ "last_was_disk", &last_disk, 2 }, { "drive_light", &drive_light, 1 }, { "clock", &use_clock, 1 }, { "sid_curve", &sid_curve, 4 }, { "sid_tune", &sid_tune, 7 }, { "digimax", &digimax, 2 }, { "opl", &opl, 1 }, { "expansion", &georam, 4 },
	{ "keys_by_character", &kb_chars, 1 }, { "pc_keyboard_us", &kb_pc_us, 1 },
};
#define CFG_NUMS (sizeof(cfg_num) / sizeof(cfg_num[0]))
static const struct { const char *key; char *v; uint16_t len; } cfg_str[] = {
	{ "roms", sysname, sizeof(sysname) }, { "program", prog, PATH_LEN }, { "disk", disk, PATH_LEN }, { "cartridge", cart, PATH_LEN }, { "tape", tape, PATH_LEN },
};
#define CFG_STRS (sizeof(cfg_str) / sizeof(cfg_str[0]))

static const char *hdmi_name(void) { return hdmi720 ? "720p" : pal576 ? "576p" : "480p"; }

static void cfg_save(void)
{
	FIL fl; UINT n; char *line = (char *)scratch;
	if (f_open(&fl, cfg_name(), FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return;
	// (a piece at a time: the paths alone can be 1.4 KB)
	for (unsigned i = 0; i < CFG_STRS; i++) {
		snprintf_(line, 400, "%s=%s\n", cfg_str[i].key, cfg_str[i].v);
		f_write(&fl, line, strlen(line), &n);
	}
	snprintf_(line, 400, "hdmi_video=%s\nvga=%s\n", hdmi_name(), vga_mode == 1 ? "31k" : vga_mode == 2 ? "15k" : "auto");
	for (unsigned i = 0; i < CFG_NUMS; i++) { int l = strlen(line); snprintf_(line + l, 2000 - l, "%s=%u\n", cfg_num[i].key, *cfg_num[i].v); }
	{ int l = strlen(line); snprintf_(line + l, 2000 - l, "keys="); }
	for (int i = 0; i < KM_COUNT; i++) { int l = strlen(line); snprintf_(line + l, 2000 - l, i ? ",%u" : "%u", keys[i]); }
	{ int l = strlen(line); snprintf_(line + l, 2000 - l, "\n"); }
	f_write(&fl, line, strlen(line), &n);
	f_close(&fl);
}

// The Next's own video setting (NextZXOS keeps it): scandoubler=0 is 15 kHz
// RGB for SCART, 1 is 31 kHz VGA (NEXTMegaCD's)
static __attribute__((noinline)) void next_cfg_load(void)
{
	FIL f; UINT n;
	if (f_open(&f, "0:/machines/next/config.ini", FA_READ) != FR_OK &&
	    f_open(&f, "1:/machines/next/config.ini", FA_READ) != FR_OK) return;
	char *data = (char *)scratch;
	f_read(&f, data, sizeof(scratch) - 1, &n);
	data[n] = 0;
	f_close(&f);
	for (char *l = data; *l; ) {
		char *e = strchr(l, '\n'); if (e) *e = 0;
		char *c = strchr(l, ';'); if (c) *c = 0;
		while (*l == ' ' || *l == '\t') l++;
		if (!memcmp(l, "scandoubler", 11)) {
			char *v = strchr(l, '=');
			if (v) { v++; while (*v == ' ') v++; next_rgb = *v == '0'; }
		}
		if (!e) break;
		l = e + 1;
	}
}


static __attribute__((noinline)) void cfg_load(void)
{
	FIL fl; UINT n;
	if (f_open(&fl, cfg_name(), FA_READ) != FR_OK) return;
	char *data = (char *)scratch;
	f_read(&fl, data, sizeof(scratch) - 1, &n);
	data[n] = 0;
	f_close(&fl);
	for (char *l = data; *l; ) {
		char *e = strchr(l, '\n'); if (e) *e = 0;
		char *r = strchr(l, '\r'); if (r) *r = 0;
		char *v = strchr(l, '=');
		if (v) {
			*v++ = 0;
			if (!strcmp(l, "hdmi_video")) { hdmi720 = !strcmp(v, "720p"); pal576 = !strcmp(v, "576p"); }
			else if (!strcmp(l, "keys")) {
				for (int i = 0; i < KM_COUNT && *v; i++) {
					int x = atoi_(v); keys[i] = x < 0x200 ? x : 0;
					while (*v && *v != ',') v++;
					if (*v == ',') v++;
				}
			}
			else if (!strcmp(l, "vga")) vga_mode = !strcmp(v, "31k") ? 1 : !strcmp(v, "15k") ? 2 : 0;
			else {
				for (unsigned i = 0; i < CFG_STRS; i++) if (!strcmp(l, cfg_str[i].key)) strlcpy_(cfg_str[i].v, v, cfg_str[i].len);
				for (unsigned i = 0; i < CFG_NUMS; i++) if (!strcmp(l, cfg_num[i].key)) { int x = atoi_(v); *cfg_num[i].v = x > cfg_num[i].max ? cfg_num[i].max : x; }
			}
		}
		if (!e) break;
		l = e + 1;
	}
}

// ------------------------------------------------------------ core control
static uint32_t cfg_shadow;      // the bit only the loader sets: run

// 15 kHz RGB on the VGA connector (HDMI then 480p, without the menu)
static int vga_rgb(void) { return vga_mode == 2 || (vga_mode == 0 && next_rgb == 1); }

static void set_video(void)
{
	VIDEO = (scanlines & 3) | (aspect43 ? 8u : 0) | (cblend ? 0x40u : 0) | (pal576 ? 0x100u : 0) | ((uint32_t)(crt_mask & 3) << 9) | ((uint32_t)hdmi720 << 14);
	MISC  = (hdmi_audio ? 0 : MISC_DVI) | (vga_rgb() ? MISC_RGB15K : 0);
	uint32_t p = 0;
	for (int i = 0; i < 4; i++) p |= (uint32_t)((pos[i] - 50) & 0x7F) << (i * 7);
	POS_CFG = p;
}

static int joyoff_set;           // the pads kept from the C64, as core_write last wrote it
enum { HAVE_BASIC = 1, HAVE_KERNAL = 2, HAVE_CHAR = 4, HAVE_DRIVE = 8, HAVE_PAR = 16 };
static uint8_t roms;             // what is in the SRAM

static void core_write(void)
{
	uint32_t c = cfg_shadow & CC_RUN;
	c |= CC_VIC(vic) | CC_PALETTE(palette) | CC_TURBO(turbo) | CC_TSPEED(tspeed) | CC_SID(sid1 | sid2 << 1) | CC_SID2(sid2_at)
	   | CC_LOWPASS(lowpass) | CC_MOUSE(mouse < 3 ? mouse : 0);
	if (ntsc)        c |= CC_NTSC;
	if (cia_new)     c |= CC_CIA8521;
	if (digifix)     c |= CC_DIGIFIX;
	if (sidfilter)   c |= CC_SIDFILTER;
	if (mono)        c |= CC_MONO;
	if (mdpad)       c |= CC_MDPAD;
	if (joyswap)     c |= CC_JOYSWAP;
	if (p1port1)     c |= CC_P1PORT1;
	if (border)      c |= CC_BORDER;
	if (roms & HAVE_DRIVE) c |= CC_DRIVE;
	if (drive_light) c |= CC_DRVLIGHT;
	if (pause_menu && osd_visible() && running) c |= CC_PAUSE;
	joyoff_set = osd_visible() || input_pads_held();
	if (joyoff_set) c |= CC_JOYOFF;
	CORE_CFG = c;
	// core_cfg5's settings: [9:8] the 6581's curve, [10] adjustable, [13:11] by this much, [15:14] a DigiMax,
	// [18:17] paddles on the mouse, [19] the drive's parallel cable (it came with a 32 KB drive ROM)
	c64_cfg5 = (c64_cfg5 & 0xFFF000FF) | (uint32_t)(sid_curve < 4 ? sid_curve : 0) << 8 | (uint32_t)(sid_curve == 4) << 10 | (uint32_t)sid_tune << 11
	         | (uint32_t)digimax << 14 | (uint32_t)opl << 16 | (uint32_t)(mouse >= 3 ? mouse - 2 : 0) << 17 | (roms & HAVE_PAR ? 1u << 19 : 0);
	c64_cfg5_write();
	uint32_t m = 0;
	for (int b = 0; b < 8; b++) m |= (uint32_t)(job[b] & 15) << (b * 4);
	CORE_CFG2 = m;
}

// ------------------------------------------------------------ the SRAM
static void sram_wait(void) { while (DL_BUSY & 1) ; }

static uint16_t sram_get(uint32_t waddr)
{
	DL_ADDR = waddr;
	SRAM_RD = 0;
	sram_wait();
	return (uint16_t)SRAM_RD;
}
static void sram_put(uint32_t waddr, uint16_t v) { DL_ADDR = waddr; DL_DATA = v; sram_wait(); }

// a byte of the C64's memory (the SRAM is written a word at a time, so its
// neighbour is written back too: only where the C64 isn't changing it)
static uint8_t c64_peek(uint16_t a) { uint16_t w = sram_get(SRAM_C64 + (a >> 1)); return a & 1 ? w >> 8 : (uint8_t)w; }
static void c64_poke(uint16_t a, uint8_t v)
{
	uint16_t w = sram_get(SRAM_C64 + (a >> 1));
	sram_put(SRAM_C64 + (a >> 1), a & 1 ? (w & 0xFF) | v << 8 : (w & 0xFF00) | v);
}

// ------------------------------------------------------------ files
static const char *basename_(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
static int ext_is(const char *name, const char *ext) { const char *e = strrchr(name, '.'); return e && !strcasecmp(e, ext); }


static void core_stop(void)
{
	cfg_shadow &= ~CC_RUN;
	core_write();
	running = 0;
}

// ------------------------------------------------------------ the C64's ROMs
// The files in /c64/system are told apart by their contents, whatever they
// are called: 16 KB is BASIC and the KERNAL together (either way round), 8
// KB one of them (BASIC begins 94 E3; a KERNAL ends with the 6510's vectors,
// the reset one in E000-FFFF), 4 KB the character ROM (an @ first: 3C 66).
// A folder in there is another set (JiffyDOS, a C64GS, a Japanese C64): what
// it hasn't got is taken from /c64/system.
// The 1541's ROM is in there too: a 16 KB file that isn't BASIC and a KERNAL
// (C000-FFFF: the standard one, JiffyDOS's), or a 32 KB one (8000-FFFF).
static uint8_t sys_loaded;       // the ROMs in the SRAM are sysname's

static void rom_put(uint32_t waddr, const uint8_t *b, unsigned n)
{
	DL_ADDR = waddr;
	for (unsigned i = 0; i < n; i += 2) DL_DATA = b[i] | (uint32_t)b[i + 1] << 8;
	sram_wait();
}

// size bytes of a file from off to the SRAM
static int rom_copy(FIL *f, uint32_t off, uint32_t waddr, uint32_t size)
{
	UINT n;
	if (f_lseek(f, off) != FR_OK) return 0;
	for (uint32_t a = 0; a < size; a += 2048) {
		if (f_read(f, scratch, 2048, &n) != FR_OK || n != 2048) return 0;
		rom_put(waddr + (a >> 1), scratch, 2048);
	}
	return 1;
}

static int rom_kind(FIL *f, uint32_t off)         // 8 KB at off: HAVE_BASIC, HAVE_KERNAL or 0
{
	uint8_t b[6]; UINT n;
	if (f_lseek(f, off) != FR_OK || f_read(f, b, 2, &n) != FR_OK || n != 2) return 0;
	if (b[0] == 0x94 && b[1] == 0xE3) return HAVE_BASIC;
	if (f_lseek(f, off + 0x1FFA) != FR_OK || f_read(f, b, 6, &n) != FR_OK || n != 6) return 0;
	return b[1] >= 0xE0 || b[3] >= 0xE0 ? (b[3] >= 0xE0 && b[5] >= 0xE0 ? HAVE_KERNAL : 0) : 0;
}

static __attribute__((noinline)) void rom_dir(const char *dir)
{
	static char path[128 + 48];
	DIR d; FILINFO fi; FIL f; UINT n;
	if (f_opendir(&d, dir) != FR_OK) return;
	while (f_readdir(&d, &fi) == FR_OK && fi.fname[0]) {
		if (fi.fattrib & (AM_DIR | AM_HID | AM_SYS)) continue;
		uint32_t sz = (uint32_t)fi.fsize;
		if ((sz != 0x1000 && sz != 0x2000 && sz != 0x4000 && sz != 0x8000) || strlen(fi.fname) > 120) continue;
		snprintf_(path, sizeof(path), "%s/%s", dir, fi.fname);
		if (f_open(&f, path, FA_READ) != FR_OK) continue;
		if (sz == 0x1000) {
			uint8_t b[2];
			if (f_read(&f, b, 2, &n) == FR_OK && n == 2 && !(b[0] == 0xFF && b[1] == 0xFF) && rom_copy(&f, 0, SRAM_CHAR, 0x1000)) roms |= HAVE_CHAR;   // (any 4 KB: the usual set begins 3C 66, the Japanese one 00 1C)
		}
		else if (sz >= 0x4000 && rom_kind(&f, 0) != HAVE_BASIC && rom_kind(&f, 0x2000) != HAVE_BASIC) {
			// the drive's: its reset vector is in its own ROM (a 16 KB one is put there twice)
			uint8_t b[2];
			if (f_lseek(&f, sz - 4) == FR_OK && f_read(&f, b, 2, &n) == FR_OK && n == 2 && b[1] >= (sz == 0x8000 ? 0x80 : 0xC0) && b[1] != 0xFF
			    && rom_copy(&f, 0, SRAM_DRIVE + (sz == 0x8000 ? 0 : 0x2000), sz) && (sz == 0x8000 || rom_copy(&f, 0, SRAM_DRIVE, sz))) roms = (roms & ~HAVE_PAR) | HAVE_DRIVE | (sz == 0x8000 ? HAVE_PAR : 0);   // (32 KB: DolphinDOS or SpeedDOS, with the parallel cable)
		}
		else for (uint32_t off = 0; off < sz; off += 0x2000) {
			int k = rom_kind(&f, off);
			if (k && rom_copy(&f, off, k == HAVE_BASIC ? SRAM_BASIC : SRAM_KERNAL, 0x2000)) roms |= k;
		}
		f_close(&f);
	}
	f_closedir(&d);
}

static int sys_load(void)
{
	char dir[64];
	roms = 0;
	rom_dir(SYS_DIR);
	if (sysname[0]) { snprintf_(dir, sizeof(dir), SYS_DIR "/%s", sysname); rom_dir(dir); }
	snprintf_(sys_info, sizeof(sys_info), "ROMs: %s%s", sysname[0] ? sysname : "standard", roms & HAVE_DRIVE ? ", 1541" : "");
	if ((roms & 7) == 7) return 1;
	sys_info[0] = 0;
	strlcpy_(status_msg, !(roms & 7) ? "No ROMs in /c64/system" : !(roms & HAVE_KERNAL) ? "No KERNAL in /c64/system" :
	         !(roms & HAVE_BASIC) ? "No BASIC in /c64/system" : "No character ROM (chargen)", sizeof(status_msg));
	return 0;
}

// the ROM sets: the standard one (sysname empty), then each folder.  0: the
// chosen one if it is still there; else the next (1) or the one before (-1)
static __attribute__((noinline)) void sys_pick(int step)
{
	DIR d; FILINFO fi;
	char prev[40], last[40];
	int seen = !sysname[0], done = 0;       // (the standard one comes first)
	prev[0] = last[0] = 0;
	if (f_opendir(&d, SYS_DIR) != FR_OK) { sysname[0] = 0; return; }
	while (!done && f_readdir(&d, &fi) == FR_OK && fi.fname[0]) {
		if (!(fi.fattrib & AM_DIR) || (fi.fattrib & (AM_HID | AM_SYS)) || strlen(fi.fname) >= sizeof(prev)) continue;
		if (seen && step > 0) { strcpy(sysname, fi.fname); done = 1; }
		else if (!seen && !strcasecmp(fi.fname, sysname)) {
			seen = 1;
			if (step < 0) { strcpy(sysname, prev); done = 1; }
			if (!step) done = 1;
		}
		else if (!seen) strcpy(prev, fi.fname);
		strcpy(last, fi.fname);
	}
	f_closedir(&d);
	if (done) return;
	if (step < 0 && !sysname[0]) strcpy(sysname, last);     // (before the standard one: the last)
	else sysname[0] = 0;
}

// ------------------------------------------------------------ starting the C64
static int files_shown(void);    // the file list is on the screen (it lives in scratch)
static uint8_t pend;             // a program waits for READY.
static uint32_t pend_t;

// The ROMs into the SRAM and the C64 switched on.  0: a ROM is missing
// (status_msg says which).
// ------------------------------------------------------------ the tape
// The .tap file stays open and its bytes are handed to the core's player
// (MiSTer's 1530) a few at a time, as its FIFO of 4096 has room: any length
// of tape, and none of it in the SRAM.
static FIL tfile;
static uint8_t tape_in, tape_end;   // a tape is in the recorder; all of it has been handed over
static uint32_t tape_size, tape_pos;   // (bytes read from the file)
static uint8_t tbuf[256];
static uint16_t tb_n, tb_i;

static void tape_keys(int play) { c64_cfg5 = (c64_cfg5 & ~4) | (play ? 4 : 0); CORE_CFG5 = c64_cfg5; }
static int tape_playing(void) { return (c64_cfg5 & 4) != 0; }
// how far the tape is, in hundredths
static int tape_percent(void)
{
	if (!tape_in || !tape_size) return 0;
	uint32_t waiting = 4096 - ((CORE_STAT >> 16) & 0x1FFF) + (tb_n - tb_i);
	uint32_t at = tape_pos > waiting ? tape_pos - waiting : 0;
	return (int)(at / ((tape_size + 99) / 100));
}

// tape[] into the recorder, at its start, stopped.  0: it can't be (status_msg).
static __attribute__((noinline)) int tape_insert(void)
{
	UINT n;
	if (tape_in) f_close(&tfile);
	tape_in = 0; tape_end = 0; tb_n = tb_i = 0; tape_pos = 0;
	c64_cfg5 = (c64_cfg5 & ~0x3C) | 0x20; CORE_CFG5 = c64_cfg5;      // (the player emptied, PLAY up)
	if (!tape[0]) { c64_cfg5 &= ~0x20; CORE_CFG5 = c64_cfg5; return 0; }
	if (f_open(&tfile, tape, FA_READ) != FR_OK) { strlcpy_(status_msg, "Can't open the tape", sizeof(status_msg)); goto no; }
	if (f_read(&tfile, tbuf, 20, &n) != FR_OK || n != 20 || memcmp(tbuf, "C64-TAPE-RAW", 12) || tbuf[12] > 2 || f_lseek(&tfile, 0) != FR_OK) {
		f_close(&tfile);
		strlcpy_(status_msg, "Not a C64 .tap tape", sizeof(status_msg));
		goto no;
	}
	tape_size = f_size(&tfile);
	c64_cfg5 = (c64_cfg5 & ~0x3C) | (tbuf[12] << 3); CORE_CFG5 = c64_cfg5;
	tape_in = 1;
	return 1;
no:
	c64_cfg5 &= ~0x20; CORE_CFG5 = c64_cfg5;
	return 0;
}

// bytes for the player while it has room (at most 256 a call), and PLAY let
// up when the tape has run out
// (0.13) the counter on the C64's screen: 000 to 999 through the tape, as three
// BCD digits in core_cfg5 [31:20] (the hundreds one more than it is; 0: no counter).  Shown while PLAY
// is down, if the drive light is on in the settings; looked at four times a second.
static void tape_counter(void)
{
	static uint32_t t;
	if (millis() - t < 250) return;
	t = millis();
	uint32_t v = 0;
	if (tape_in && tape_size && tape_playing()) {
		uint32_t waiting = 4096 - ((CORE_STAT >> 16) & 0x1FFF) + (tb_n - tb_i);
		uint32_t at = tape_pos > waiting ? tape_pos - waiting : 0;
		uint32_t n = at / ((tape_size + 999) / 1000);
		if (n > 999) n = 999;
		v = (n / 100 + 1) << 8 | (n / 10 % 10) << 4 | n % 10;
	}
	if ((c64_cfg5 >> 20) != v) { c64_cfg5 = (c64_cfg5 & 0x000FFFFF) | v << 20; c64_cfg5_write(); }
}

static void tape_poll(void)
{
	static uint32_t t;
	tape_counter();
	if (!tape_in || millis() == t) return;
	t = millis();
	uint32_t room = (CORE_STAT >> 16) & 0x1FFF;
	if (tape_end) { if (room == 4096 && tape_playing()) tape_keys(0); return; }
	if (room > 256) room = 256;
	while (room--) {
		if (tb_i == tb_n) {
			UINT n = 0;
			if (tape_pos >= tape_size || f_read(&tfile, tbuf, sizeof(tbuf), &n) != FR_OK || !n) {
				// (two more, so that the last real one is played)
				IMG_SIZE = 0x40; IMG_MOUNT = 3; IMG_SIZE = 0x40; IMG_MOUNT = 3;
				tape_end = 1;
				return;
			}
			tape_pos += n; tb_n = n; tb_i = 0;
		}
		IMG_SIZE = tbuf[tb_i++]; IMG_MOUNT = 3;
	}
}

// ------------------------------------------------------------ the cartridge
// cart[] is put in the SRAM (fw/crt.c) when the C64 is next started, and
// stays there over resets until another is chosen or it is taken out.
static FIL *crt_f;
static uint8_t cart_in;          // cart[] is the one in the SRAM (0: nothing is; 2: nothing, and the core knows)
static uint32_t btn_until;       // the freeze button is held until then

int crt_file_read(uint32_t off, uint8_t *b, unsigned n) { UINT k; return f_lseek(crt_f, off) == FR_OK && f_read(crt_f, b, n, &k) == FR_OK && k == n; }
void crt_mem_at(uint32_t waddr) { sram_wait(); DL_ADDR = waddr; }
void crt_mem_put(uint16_t w) { DL_DATA = w; }
void crt_reg(int which, uint32_t v) { sram_wait(); IMG_SIZE = v; IMG_MOUNT = which; }

// (the core is stopped)  0: cart[] can't be used; it is forgotten and status_msg says why
static __attribute__((noinline)) int cart_apply(void)
{
	static FIL f;
	FILINFO fi;
	// (the REU is the core's own: there with no cartridge, gone with one)
	c64_cfg5 = (c64_cfg5 & ~0xC0) | (!cart[0] && georam >= 2 ? (georam - 1) << 6 : 0); CORE_CFG5 = c64_cfg5;
	if (cart[0] && cart_in == 1) return 1;
	if (!cart[0]) { if (cart_in != 2) crt_none(georam == 1); cart_in = 2; return 1; }
	int r = CRT_READ;
	if (f_stat(cart, &fi) == FR_OK && f_open(&f, cart, FA_READ) == FR_OK) {
		crt_f = &f;
		r = crt_load((uint32_t)fi.fsize);
		f_close(&f);
		sram_wait();
	}
	if (r == CRT_OK) { cart_in = 1; return 1; }
	crt_none(georam == 1); cart_in = 2; cart[0] = 0;
	c64_cfg5 = (c64_cfg5 & ~0xC0) | (georam >= 2 ? (georam - 1) << 6 : 0); CORE_CFG5 = c64_cfg5;
	if (r == CRT_TYPE) snprintf_(status_msg, sizeof(status_msg), "Cartridge type %d isn't known", crt_type());
	else strlcpy_(status_msg, r == CRT_NOT ? "Not a cartridge file" : r == CRT_BIG ? "Cartridge bigger than 1 MB" : "Can't read the cartridge", sizeof(status_msg));
	return 0;
}

// ------------------------------------------------------------ the Pi's memory (0.11)
// "REU 16 MB (Pi)": the REU's memory is on the Next's Pi Zero (next/pi_bridge.v,
// pi/piram.c: NEXTAmiga's).  The program is typed into the Pi's serial console
// as base64 and started; once it runs it is left running (the REU keeps what
// is in it until the Next is switched off).  pi_why: why it did not start.
#include "pi_prog.h"
#define PI_WAITS 0x9900u                       // the bridge's two waits (9 and 9 clocks, as NEXTAmiga's)
static char    pi_why[36];
static uint8_t pc_armed, pc_gave_up;
static void draw_footer(const char *text, int warn);
static void pc_feed(int c);
static int  pc_rx(void) { uint32_t v = PI_RX; return (v & 0x100) ? (int)(v & 0xFF) : -1; }
static void pc_tx(uint8_t c) { while (UART & 1) { int r = pc_rx(); if (r >= 0) pc_feed(r); } UART = c; }
static uint32_t pc_ms(void) { return MS_TIMER; }
// a key gives up, once all keys have been up
static int pc_abort(void)
{
	if (pc_gave_up) return 1;
	if (!(KEYB_LO | KEYB_HI)) { pc_armed = 1; return 0; }
	if (pc_armed) pc_gave_up = 1;
	return pc_gave_up;
}
static void pc_note(const char *t) { if (osd_visible()) { draw_footer(t, 0); osd_update(); } }
#include "pi_con.h"

static int pi_running(void) { return (PI_CTRL & 2) != 0; }

static void pi_start(void)
{
	pi_why[0] = 0;
	if (pi_running()) return;
	PI_CTRL = PI_WAITS;                            // the bridge off while the program is started
	if (!(PI_CTRL & 1)) { strlcpy_(pi_why, "No Pi answers: the REU is empty", sizeof(pi_why)); return; }
	int shown = osd_visible();                     // (at the start the menu is shut: its box says what is going on)
	if (!shown) { osd_clear(); osd_print(0, " NEXTC64: REU 16 MB (Pi)", 0); osd_show(1); }
	pc_armed = pc_gave_up = 0;
	while (UART & 1) ;
	PI_CTRL = PI_WAITS | 1;                        // from here the UART types into the Pi
	if (pc_setup() && (pc_note("Copying the memory program"), pc_upload_prog(pi_prog_b64, PI_PROG_BYTES))) {
		pc_note("Starting the Pi's memory");
		while (UART & 1) ;
		PI_CTRL = PI_WAITS | 3;                    // the bridge may arm when the program announces itself
		pc_puts("chmod 755 $D/anpiram && $D/anpiram\r");
		while (UART & 1) ;
		PI_CTRL = PI_WAITS | 2;
		uint32_t t0 = MS_TIMER;
		while (!pi_running() && MS_TIMER - t0 < 3000) ;
	}
	if (!pi_running()) {
		while (UART & 1) ;
		PI_CTRL = PI_WAITS;
		const char *t = pc_tail; while (*t == ' ') t++;
		if (pc_gave_up) strlcpy_(pi_why, "Pi: given up", sizeof(pi_why));
		else if (!pc_seen) strlcpy_(pi_why, "Pi: its console is silent", sizeof(pi_why));
		else snprintf_(pi_why, sizeof(pi_why), "Pi (%c): %s", pc_step, t);
	}
	if (!shown) osd_show(0);
	printf_("pi: memory program %s\n", pi_running() ? "running" : pi_why);
}

int rtc_send(int on);          // fw/rtc.c

static int c64_start(void)
{
	status_msg[0] = 0;
	pend = 0;
	core_stop();
	if (!sys_loaded) {
		sys_pick(0);
		if (!sys_load()) return 0;
		sys_loaded = 1;
	}
	// (a C64's RAM comes up in stripes of 64 bytes)
	DL_ADDR = SRAM_C64;
	for (uint32_t i = 0; i < 0x8000; i++) DL_DATA = i & 32 ? 0xFFFF : 0;
	sram_wait();
	rtc_send(use_clock);         // (the CIAs take the time at the reset that follows)
	cart_apply();                // (if it can't be used the C64 starts without it, and status_msg says why)
	if (georam == 4 && !cart[0]) { pi_start(); if (pi_why[0] && !status_msg[0]) strlcpy_(status_msg, pi_why, sizeof(status_msg)); }
	cfg_shadow |= CC_RUN; core_write();
	running = 1;
	return 1;
}

static void console_reset(void) { c64_start(); }

// ------------------------------------------------------------ the 1541's disk
// The whole disk is put in the SRAM as the drive reads it (fw/d64.c) and the
// file stays open: when the drive says a track has been written, that track
// goes back into the file.
static FIL dfile;
static uint8_t disk_in, disk_ro; // a disk is in the drive; it can't be written
static uint8_t disk_seen;        // the drive's count of tracks to put back, as last looked at

int disk_file_read(uint32_t off, uint8_t *b, unsigned n) { UINT k; return f_lseek(&dfile, off) == FR_OK && f_read(&dfile, b, n, &k) == FR_OK && k == n; }
int disk_file_write(uint32_t off, const uint8_t *b, unsigned n) { UINT k; return f_lseek(&dfile, off) == FR_OK && f_write(&dfile, b, n, &k) == FR_OK && k == n; }
void disk_mem_at(uint32_t waddr) { sram_wait(); DL_ADDR = waddr; }
void disk_mem_put(uint16_t w) { DL_DATA = w; }
uint16_t disk_mem_get(uint32_t waddr) { return sram_get(waddr); }

// the tracks the drive has written since the last look, back into the file
static void disk_poll(void)
{
	if (!disk_in) return;
	uint32_t st = CORE_STAT3;
	uint8_t n = (st >> 16) & 15, k = (n - disk_seen) & 15;
	if (!k) return;
	disk_seen = n;
	if (disk_ro) return;
	if (k == 1) disk_save_track((st >> 9) & 0x7F); else disk_save_all();
	f_sync(&dfile);
}

// the disk out of the drive (what was written and not yet asked for goes back first)
static void disk_out(void)
{
	if (disk_in) {
		disk_poll();
		if (!disk_ro && (CORE_STAT3 & (1u << 21))) disk_save_track(CORE_STAT3 & 0x7F);
		f_close(&dfile);
	}
	disk_in = 0;
	sram_wait();
	IMG_SIZE = 0; IMG_MOUNT = 0;
}

// disk[] into the drive.  0: it can't be (status_msg says why).
static __attribute__((noinline)) int disk_insert(void)
{
	FILINFO fi;
	disk_out();
	if (!disk[0]) return 0;
	if (!(roms & HAVE_DRIVE)) { strlcpy_(status_msg, "No 1541 ROM in /c64/system", sizeof(status_msg)); return 0; }
	if (f_stat(disk, &fi) != FR_OK) { strlcpy_(status_msg, "Can't open the disk", sizeof(status_msg)); return 0; }
	disk_ro = (fi.fattrib & AM_RDO) != 0;
	if (disk_ro || f_open(&dfile, disk, FA_READ | FA_WRITE) != FR_OK) {
		disk_ro = 1;
		if (f_open(&dfile, disk, FA_READ) != FR_OK) { strlcpy_(status_msg, "Can't open the disk", sizeof(status_msg)); return 0; }
	}
	if (!disk_load((uint32_t)fi.fsize)) { f_close(&dfile); strlcpy_(status_msg, "Not a D64 or G64 disk", sizeof(status_msg)); return 0; }
	sram_wait();
	disk_seen = (CORE_STAT3 >> 16) & 15;
	IMG_SIZE = (uint32_t)fi.fsize; IMG_MOUNT = disk_ro ? 0x100 : 0;
	disk_in = 1;
	return 1;
}

// A .prg: its first two bytes are where it goes.  The C64 is started, and
// when BASIC says READY. the program is put in its memory, BASIC's pointers
// set after it as LOAD does, and RUN typed for it.
static int prog_start(void)
{
	FIL f; FILINFO fi;
	if (!prog[0]) return 0;
	if (f_stat(prog, &fi) != FR_OK || f_open(&f, prog, FA_READ) != FR_OK) { strlcpy_(status_msg, "Can't open the program", sizeof(status_msg)); return 0; }
	f_close(&f);
	if (fi.fsize < 3 || fi.fsize > 0x10002) { strlcpy_(status_msg, "Not a C64 program", sizeof(status_msg)); return 0; }
	cart[0] = 0;                 // (a cartridge would start in its place)
	if (!c64_start()) return 0;
	pend = 1; pend_t = millis();
	last_disk = 0;
	return 1;
}

// The disk's first program: the C64 is started, LOAD"*",8,1 typed for it
// when BASIC says READY., and RUN when that has loaded.
static int disk_run(void)
{
	if (!disk_in) return 0;
	cart[0] = 0;                 // (a cartridge would start in its place)
	if (!c64_start()) return 0;
	pend = 3; pend_t = millis();
	last_disk = 1;
	return 1;
}

// a line of the screen begins with these screen codes
static const uint8_t sc_ready[6] = { 0x12, 0x05, 0x01, 0x04, 0x19, 0x2E };
static const uint8_t sc_loading[7] = { 0x0C, 0x0F, 0x01, 0x04, 0x09, 0x0E, 0x07 };
// The tape from where it is: the C64 is started, LOAD and RUN typed for it
// when BASIC says READY. (as SHIFT and RUN/STOP do), and PLAY pressed.
static int tape_run(void)
{
	if (!tape_in) return 0;
	cart[0] = 0;                 // (a cartridge would start in its place)
	tape_keys(0);
	if (!c64_start()) return 0;
	pend = 5; pend_t = millis();
	last_disk = 2;
	return 1;
}

static int line_is(int row, const uint8_t *t, int len)
{
	int n;
	for (n = 0; n < len && c64_peek(0x400 + row * 40 + n) == t[n]; n++) ;
	return n == len;
}
// READY. on the screen (anywhere in the first 12 lines)
static int ready_seen(void)
{
	for (int r = 0; r < 12; r++) if (line_is(r, sc_ready, 6)) return 1;
	return 0;
}
// typed for the C64: into its keyboard buffer (10 characters at most)
static void c64_type(const char *t, int n)
{
	for (int i = 0; i < n; i++) c64_poke(0x277 + i, t[i]);
	c64_poke(0xC6, n);
}

static __attribute__((noinline)) void prog_put(void)
{
	FIL f; UINT n;
	uint8_t h[2];
	if (f_open(&f, prog, FA_READ) != FR_OK) return;
	if (f_read(&f, h, 2, &n) != FR_OK || n != 2) { f_close(&f); return; }
	uint32_t at = h[0] | h[1] << 8, a = at;
	// (whole words from an even address; an odd first or last byte alone)
	if (a & 1) { f_read(&f, h, 1, &n); if (n) c64_poke(a++, h[0]); }
	while (a < 0x10000) {
		if (f_read(&f, scratch, 2048, &n) != FR_OK || !n) break;
		if (n > 0x10000 - a) n = 0x10000 - a;
		rom_put(SRAM_C64 + (a >> 1), scratch, n & ~1u);
		if (n & 1) c64_poke(a + n - 1, scratch[n - 1]);
		a += n;
	}
	f_close(&f);
	if (at == 0x0801) {
		// BASIC's variables, arrays and strings start after it, and LOAD's end address
		for (uint16_t p = 0x2D; p <= 0x31; p += 2) { c64_poke(p, (uint8_t)a); c64_poke(p + 1, a >> 8); }
		c64_poke(0xAE, (uint8_t)a); c64_poke(0xAF, a >> 8);
		if (autorun) c64_type("RUN\r", 4);
	}
	else { snprintf_(status_msg, sizeof(status_msg), "Loaded: start it with SYS %u", (unsigned)at); }
}

static void prog_poll(void)
{
	static uint32_t t;
	if (!pend || files_shown() || (int32_t)(millis() - t) < 0) return;
	t = millis() + 50;
	if (pend == 5) {
		if (millis() - pend_t > 300 && (ready_seen() || millis() - pend_t > 6000)) {
			c64_type("LOAD\rRUN\r", 9);
			tape_keys(1);
			pend = 0;
		}
		return;
	}
	if (pend == 3) {
		// (the drive takes a second to be ready after a reset; LO"*",8,1 with a shifted O is LOAD)
		if (millis() - pend_t > 1500 && (ready_seen() || millis() - pend_t > 6000)) {
			c64_type("L\xCF\"*\",8,1\r", 10);
			pend = autorun ? 4 : 0; pend_t = millis();
		}
		return;
	}
	if (pend == 4) {
		// LOADING, and after it READY. on the line above the cursor: RUN.  (A
		// program that starts by itself never gets there.)
		if (millis() - pend_t > 300000) { pend = 0; return; }
		int r = c64_peek(0xD6), seen = 0;
		if (r < 2 || r > 24 || c64_peek(0xC6) || !line_is(r - 1, sc_ready, 6)) return;
		for (int i = 0; i < r - 1; i++) seen |= line_is(i, sc_loading, 7);
		if (seen) { c64_type("RUN\r", 4); pend = 0; }
		return;
	}
	if (pend == 1) {
		// (a KERNAL that says something else is given 6 seconds)
		if (millis() - pend_t > 300 && (ready_seen() || millis() - pend_t > 6000)) { pend = 2; t = millis() + 100; }
		return;
	}
	pend = 0;
	prog_put();
}

// ------------------------------------------------------------ file list
// (NEXTMegaCD's: only the lines on the screen are held, a window of WIN
// entries in the scratch buffer, so a folder can hold any number of files)
#define WIN  39                  // (0.14) held in memory: three screens of the list, so the folder is read again only every 26 lines of scrolling
#define VIS  13                  // lines on the screen
#define SLOT 130
#define SLOTP(i) ((char *)scratch + (i) * SLOT)
#define WKEY  SLOTP(WIN)
#define WCAND SLOTP(WIN + 1)
#define FNAME(n) (SLOTP((n) - menu_top) + 1)
#define ISDIR(n) (SLOTP((n) - menu_top)[0] < 2)
static int menu_mode, menu_sel, menu_top;   // menu_top: the place in the folder of the first entry held
static int view_top;                        // (0.14) ... and of the first line on the screen
static int file_count, wn, wrank;
static uint8_t wmode, wkeyed;
static char cur_dir[128] = "/c64/PRG";

static char *mk_entry(char *e, int cls, const char *name) { e[0] = cls; strlcpy_(e + 1, name, SLOT - 1); return e; }
static int ecmp(const char *a, const char *b) { return a[0] != b[0] ? a[0] - b[0] : strcasecmp(a + 1, b + 1); }

static void win_add(int cls, const char *name)
{
	char *c = mk_entry(WCAND, cls, name);
	int i;
	file_count++;
	if (wkeyed) {
		int d = ecmp(c, WKEY);
		if (wmode == 2 ? d >= 0 : wmode ? d < 0 : d <= 0) { if (wmode != 2) wrank++; return; }
	}
	if (wmode != 2) {
		for (i = wn; i > 0 && ecmp(c, SLOTP(i - 1)) < 0; i--) ;
		if (i >= WIN) return;
		if (wn < WIN) wn++;
		memmove(SLOTP(i + 1), SLOTP(i), (wn - 1 - i) * SLOT);
	}
	else {
		for (i = 0; i < wn && ecmp(c, SLOTP(i)) > 0; i++) ;
		if (wn < WIN) { memmove(SLOTP(i + 1), SLOTP(i), (wn - i) * SLOT); wn++; }
		else { if (!i) return; i--; memmove(SLOTP(0), SLOTP(1), i * SLOT); }
	}
	memcpy(SLOTP(i), c, SLOT);
}

static int at_root(const char *p)
{
	if (p[0] && p[1] == ':') p += 2;
	return !p[0] || !strcmp(p, "/");
}
static int is_card_name(const char *n) { return n[0] >= '0' && n[0] < '0' + FF_VOLUMES && n[1] == ':' && !n[2]; }
static const char *drive_name(const char *n)
{
	static char b[16];
	int v = n[0] - '0';
	if (v < 2) snprintf_(b, sizeof(b), "SD card %d", v);
	else snprintf_(b, sizeof(b), "SD%d part %d", VolToPart[v].pd, VolToPart[v].pt);
	return b;
}

static uint8_t list_disks;       // the file list is for: 0 Program, 1 Disk, 2 Cartridge, 3 Tape
static int ext_ok(const char *name) { return list_disks == 3 ? ext_is(name, ".tap") : list_disks == 2 ? ext_is(name, ".crt") : list_disks ? ext_is(name, ".d64") || ext_is(name, ".g64") : ext_is(name, ".prg"); }

static void win_load(const char *key, int mode)
{
	DIR d; FILINFO fi;
	wkeyed = key != 0; wmode = mode;
	if (key) memmove(WKEY, key, SLOT);
	file_count = wn = wrank = 0;
	if (!at_root(cur_dir)) win_add(0, "..");
	else {
		int here = (cur_dir[0] && cur_dir[1] == ':') ? cur_dir[0] - '0' : home_card;
		for (int v = 0; v < FF_VOLUMES; v++)
			if (card_ok[v] && v != here) { char dn[3] = { '0' + v, ':', 0 }; win_add(0, dn); }
	}
	if (f_opendir(&d, cur_dir[0] ? cur_dir : "/") != FR_OK) return;
	while (f_readdir(&d, &fi) == FR_OK && fi.fname[0]) {
		if (fi.fattrib & (AM_HID | AM_SYS)) continue;
		int dir = (fi.fattrib & AM_DIR) != 0;
		if (!dir && !ext_ok(fi.fname)) continue;
		win_add(dir ? 1 : 2, fi.fname);
	}
	f_closedir(&d);
}

static char     find[24];          // (0.15) what has been typed to find a name in the list
static uint8_t  find_n;
static uint32_t find_t;
#define FIND_MS 1500

// the list from `name` on (1), or from its start if there is no name or nothing from it on (0)
static int win_start(const char *name)
{
	if (name) {
		win_load(mk_entry(WKEY, 2, name), 1);
		menu_top = wrank;
		if (wn) { menu_sel = view_top = menu_top; return 1; }
	}
	win_load(0, 0);
	menu_sel = menu_top = view_top = 0;
	return 0;
}

// (0.14) The entries held become ones that have the screen's lines (from
// place `top`) among them, with a screen's worth before and after where the
// folder has them.  The folder is read through only when the lines wanted
// are not all held: each read costs the same however many entries are kept,
// so keeping three screens makes scrolling a long folder some 26 times less
// work for the card than keeping one.
static void win_show(int top)
{
	if (top < 0) top = 0;
	view_top = top;
	if (top >= menu_top && (top + VIS <= menu_top + wn || menu_top + wn >= file_count)) return;
	if (top > menu_top) {                        // further on: from a screen before the first line wanted
		int start = top - VIS, k = start - 1 - menu_top;
		if (start <= 0 || k < 0 || k >= wn) {
			if (start > 0) { win_load(SLOTP(wn - 1), 0); menu_top = wrank; if (top >= menu_top) return; }   // (not held: from the last one held)
			win_load(0, 0); menu_top = 0;
			return;
		}
		win_load(SLOTP(k), 0); menu_top = wrank;
	}
	else {                                       // further back: up to two screens after the first line wanted
		int k = top + 2 * VIS - menu_top;
		if (k >= wn) k = wn - 1;
		if (k < 0) k = 0;
		int e = menu_top + k;
		win_load(SLOTP(k), 2); menu_top = e - wn;
		if (wn < WIN || menu_top < 0) { win_load(0, 0); menu_top = 0; }
	}
}


// ------------------------------------------------------------ menu
enum { M_MAIN, M_FILES, M_MACH, M_CTRL, M_VIDEO, M_SOUND, M_KEYS };
static int files_shown(void) { return osd_visible() && menu_mode == M_FILES; }

// the Keyboard page: whose keys, their jobs, the typing options, Default keys, Back
enum { KI_WHO, KI_A0, KI_TYPE = KI_A0 + 6, KI_PC, KI_DEFAULT, KI_BACK, KEYS_ITEMS };
static uint8_t kwho;             // 0 player 1, 1 player 2, 2 the C64
static uint8_t klearn;           // a job waits for its key
static int kjobs(void) { return kwho == 2 ? 2 : 6; }
static int kidx(int a) { return kwho == 2 ? KM_CON + 1 + a : kwho * 6 + a; }

enum { MI_PROG, MI_DISK, MI_DISKRUN, MI_TAPE, MI_TAPERUN, MI_CART, MI_RESET, MI_MACH, MI_CTRL, MI_KEYS, MI_VIDEO, MI_SOUND, MI_EXIT, MAIN_ITEMS };
enum { HI_SYS, HI_TV, HI_VIC, HI_CIA, HI_TURBO, HI_TSPEED, HI_MOUSE, HI_LIGHT, HI_CLOCK, HI_GEO, HI_RUN, HI_PAUSE, HI_AUTO, HI_BACK, MACH_ITEMS };
enum { CI_MDPAD, CI_SWAP, CI_PORT, CI_JOB0, CI_DEFAULT = CI_JOB0 + 6, CI_BACK, CTRL_ITEMS };
enum { VI_HDMI, VI_SHAPE, VI_BORDER, VI_PALETTE, VI_SCAN, VI_MASK, VI_CBLEND, VI_VGA, VI_HX, VI_HY, VI_RX, VI_RY, VI_BACK, VIDEO_ITEMS };
enum { SI_SID1, SI_SID2AT, SI_SID2, SI_FILTER, SI_CURVE, SI_TUNE, SI_DIGI, SI_DMAX, SI_OPL, SI_MONO, SI_LOWPASS, SI_AUDIO, SI_BACK, SOUND_ITEMS };
static uint8_t mach_dirty;       // the Machine page changed something that needs the C64 started again

static int scroll_t, scroll_on;
static int learning;              // the Controls page waits for a pad button
static const char *scrolled(const char *s, int room)
{
	int max = (int)strlen(s) - room;
	if (max <= 0) return s;
	scroll_on = 1;
	if (scroll_t > max + 10) scroll_t = 0;
	int pos = scroll_t < 5 ? 0 : scroll_t - 5;
	return s + (pos > max ? max : pos);
}

static void draw_title(const char *page)
{
	char line[40];
	snprintf_(line, sizeof(line), " %s", page ? page : VERSION);
	osd_print(0, line, 0);
	osd_style(0, ST_TITLE);
}

static void draw_footer(const char *text, int warn)
{
	char line[40];
	snprintf_(line, sizeof(line), " %s", text);
	osd_print(15, line, 0);
	osd_style(15, warn ? ST_WARN : ST_FOOT);
}


static const char *const scan_names[4] = { "off", "light (25%)", "medium (50%)", "dark (75%)" };
static const char *const mask_names[3] = { "off", "stripes", "dots" };
static const char *const lp_names[3] = { "off", "light", "strong" };
static const char *const vic_names[3] = { "656x (breadbin)", "856x (C64C)", "early 856x" };
static const char *const pal_names[8] = { "Colodore", "Ultimate", "Pepto PAL", "VICE", "VICE 6569R1", "VICE 6569R5", "VICE 8565R2", "Lemon64" };
static const char *const turbo_names[3] = { "off", "as a C128", "always" };
static const char *const tspeed_names[3] = { "2x", "3x", "4x" };
static const char *const sid2_names[5] = { "none", "at DE00", "at D420", "at D500", "at DF00" };
static const char *const mouse_names[5] = { "none", "1351, port 1", "1351, port 2", "paddles, port 1", "paddles, port 2" };
static const char *const btn_names[8] = { "B", "C", "Z", "Y", "X", "A", "Start", "Mode" };
static const char *const job_names[JOBS] = { "none", "Fire", "Up (jump)", "Pause", "Space", "Reset", "Second fire" };
// the Controls page's jobs, in the order shown
static const uint8_t ctrl_job[6] = { J_FIRE, J_UP, J_SPACE, J_FIRE2, J_PAUSE, J_RESET };

// the buttons with a job, as text ("B", "B, A", or "none")
static const char *job_buttons(int j)
{
	static char b[24];
	b[0] = 0;
	for (int i = 0; i < 8; i++)
		if (job[i] == j && (mdpad || i < 2)) { if (b[0]) strlcat_(b, ", ", sizeof(b)); strlcat_(b, btn_names[i], sizeof(b)); }
	return b[0] ? b : "none";
}

static void draw_menu(void)
{
	char v[40];
	osd_clear();
	scroll_on = 0;
	if (menu_mode == M_MAIN) {
		const char *g = prog[0] ? basename_(prog) : "none";
		draw_title(0);
		osd_item(1 + MI_PROG,  IC_FILE, "Program", menu_sel == MI_PROG ? scrolled(g, 18) : g, menu_sel == MI_PROG, 0);
		const char *dk = !(roms & HAVE_DRIVE) && running ? "no 1541 ROM" : disk_in ? basename_(disk) : "none";
		osd_item(1 + MI_DISK,  IC_FLOPPY, "Disk", menu_sel == MI_DISK ? scrolled(dk, 18) : dk, menu_sel == MI_DISK, 0);
		osd_item(1 + MI_DISKRUN, IC_FLOPPY, "Load and run the disk", 0, menu_sel == MI_DISKRUN, 0);
		if (!disk_in && menu_sel != MI_DISKRUN) osd_style(1 + MI_DISKRUN, ST_DIM);
		const char *tp = tape_in ? basename_(tape) : "none";
		osd_item(1 + MI_TAPE,  IC_TRACK, "Tape", menu_sel == MI_TAPE ? scrolled(tp, 18) : tp, menu_sel == MI_TAPE, 0);
		osd_item(1 + MI_TAPERUN, IC_TRACK, "Load and run the tape", 0, menu_sel == MI_TAPERUN, 0);
		if (!tape_in && menu_sel != MI_TAPERUN) osd_style(1 + MI_TAPERUN, ST_DIM);
		const char *ct = cart[0] ? basename_(cart) : exp_names[georam];
		osd_item(1 + MI_CART,  IC_CHIPSET, "Cartridge", menu_sel == MI_CART ? scrolled(ct, 18) : ct, menu_sel == MI_CART, 0);
		osd_item(1 + MI_RESET, IC_RESET, "Reset the C64", 0, menu_sel == MI_RESET, 0);
		osd_item(1 + MI_MACH,  IC_CHIPSET, "Machine", 0, menu_sel == MI_MACH, 0);
		osd_item(1 + MI_CTRL,  IC_JOYSTICK, "Controls", 0, menu_sel == MI_CTRL, 0);
		osd_item(1 + MI_KEYS,  IC_KEYBOARD, "Keyboard", 0, menu_sel == MI_KEYS, 0);
		osd_item(1 + MI_VIDEO, IC_VIDEO, "Picture", 0, menu_sel == MI_VIDEO, 0);
		osd_item(1 + MI_SOUND, IC_AUDIO, "Sound", 0, menu_sel == MI_SOUND, 0);
		osd_item(1 + MI_EXIT,  IC_EXIT, "Exit menu", 0, menu_sel == MI_EXIT, 0);
		if (sys_info[0]) { snprintf_(v, sizeof(v), " %s, %s", ntsc ? "NTSC" : "PAL", sys_info); osd_print(14, v, 0); osd_style(14, ST_DIM); }
		osd_rule(1 + MI_CART); osd_rule(1 + MI_RESET); osd_rule(1 + MI_SOUND);
		if (!sd_mounted) draw_footer("No SD card (FAT32 or exFAT)", 1);
		else if (status_msg[0]) draw_footer(status_msg, 1);
		else if (menu_sel == MI_PROG) draw_footer("Enter choose  \x1f again  \x1e none", 0);
		else if (menu_sel == MI_DISK) draw_footer(disk_in ? disk_ro ? "Enter choose  \x1e take out (read only)" : "Enter choose  \x1e take it out" : "Enter choose a disk", 0);
		else if (menu_sel == MI_TAPE) {
			static char tf[34];
			if (!tape_in) draw_footer("Enter choose a tape", 0);
			else { snprintf_(tf, sizeof(tf), "%s %d%%  \x1f %s  \x1e rewind", tape_playing() ? "Playing" : "Stopped", tape_percent(), tape_playing() ? "stop" : "play"); draw_footer(tf, 0); }
		}
		else if (menu_sel == MI_TAPERUN) draw_footer("Enter: LOAD, RUN and PLAY", 0);
		else if (menu_sel == MI_CART) draw_footer(cart[0] ? "Enter choose \x1f button \x1e out" : "Enter choose a cartridge", 0);
		else if (menu_sel == MI_DISKRUN) draw_footer("Enter: LOAD\"*\",8,1 and RUN", 0);
		else draw_footer("Enter select   Esc close", 0);
	}
	else if (menu_mode == M_MACH) {
		draw_title("Machine");
		osd_item(1 + HI_SYS,    IC_CHIPSET, "ROMs", sysname[0] ? sysname : "standard", menu_sel == HI_SYS, 1);
		osd_item(1 + HI_TV,     IC_VIDEO, "Model", ntsc ? "NTSC, 60 Hz" : "PAL, 50 Hz", menu_sel == HI_TV, 1);
		osd_item(1 + HI_VIC,    IC_CHIPSET, "VIC-II", vic_names[vic], menu_sel == HI_VIC, 1);
		osd_item(1 + HI_CIA,    IC_CHIPSET, "CIA", cia_new ? "8521 (C64C)" : "6526", menu_sel == HI_CIA, 1);
		osd_item(1 + HI_TURBO,  IC_CPU, "Turbo", turbo_names[turbo], menu_sel == HI_TURBO, 1);
		osd_item(1 + HI_TSPEED, IC_CPU, "Turbo speed", tspeed_names[tspeed], menu_sel == HI_TSPEED, 1);
		osd_item(1 + HI_MOUSE,  IC_JOYSTICK, "Mouse", mouse_names[mouse], menu_sel == HI_MOUSE, 1);
		osd_item(1 + HI_LIGHT,  IC_FLOPPY, "Light and counter", drive_light ? "on screen" : "off", menu_sel == HI_LIGHT, 1);
		osd_item(1 + HI_CLOCK,  IC_CHIPSET, "Clock", use_clock ? "the Next's" : "off", menu_sel == HI_CLOCK, 1);
		osd_item(1 + HI_GEO,    IC_CHIPSET, "Expansion", exp_names[georam], menu_sel == HI_GEO, 1);
		osd_item(1 + HI_RUN,    IC_FILE, "Run a program", autorun ? "when loaded" : "by hand", menu_sel == HI_RUN, 1);
		osd_item(1 + HI_PAUSE,  IC_MACHINE, "Pause with the menu", pause_menu ? "on" : "off", menu_sel == HI_PAUSE, 1);
		osd_item(1 + HI_AUTO,   IC_TRACK, "Start last game", autoload ? "on" : "off", menu_sel == HI_AUTO, 1);
		osd_item(1 + HI_BACK,   IC_EXIT, "Back", 0, menu_sel == HI_BACK, 0);
		osd_rule(1 + HI_CIA); osd_rule(1 + HI_TSPEED); osd_rule(1 + HI_AUTO);
		draw_footer(mach_dirty ? "Going back restarts the C64" : menu_sel == HI_BACK ? "Enter select   Esc back" : "\x1e \x1f change   Esc back", mach_dirty);
	}
	else if (menu_mode == M_CTRL) {
		draw_title("Controls");
		osd_item(1 + CI_MDPAD, IC_JOYSTICK, "Mega Drive pads", mdpad ? "on" : "off", menu_sel == CI_MDPAD, 1);
		osd_item(1 + CI_SWAP,  IC_JOYSTICK, "Player 1", joyswap ? "right port" : "left port", menu_sel == CI_SWAP, 1);
		osd_item(1 + CI_PORT,  IC_JOYSTICK, "Player 1 is joystick", p1port1 ? "1" : "2", menu_sel == CI_PORT, 1);
		for (int i = 0; i < 6; i++) {
			int sel = menu_sel == CI_JOB0 + i;
			osd_item(1 + CI_JOB0 + i, IC_KEYBOARD, job_names[ctrl_job[i]], (sel && learning) ? "press a button" : job_buttons(ctrl_job[i]), sel, 0);
		}
		osd_item(1 + CI_DEFAULT, IC_RESET, "Default buttons", 0, menu_sel == CI_DEFAULT, 0);
		osd_item(1 + CI_BACK, IC_EXIT, "Back", 0, menu_sel == CI_BACK, 0);
		osd_rule(1 + CI_PORT); osd_rule(1 + CI_JOB0 + 5);
		{   // the pads' buttons as the core reads them, live: B C Z Y X A Start Mode
			uint32_t raw = JOY_RAW;
			char t[32];
			int n = 0;
			for (int p = 0; p < 2; p++) {
				uint32_t j = p ? (raw >> 11) & 0x3F : raw & 0x3F;
				uint32_t e = p ? (raw >> 17) & 0x1F : (raw >> 6) & 0x1F;
				uint32_t m = p ? (raw >> 23) & 1 : (raw >> 22) & 1;
				uint32_t b = ((j >> 4) & 3) | (e << 2) | (m << 7);
				t[n++] = p ? ' ' : 'P'; if (!p) { t[n++] = 'a'; t[n++] = 'd'; t[n++] = 's'; }
				t[n++] = ' '; t[n++] = '1' + p; t[n++] = ' ';
				for (int i = 0; i < 8; i++) t[n++] = (b >> i) & 1 ? "BCZYXASM"[i] : '.';
			}
			t[n] = 0;
			osd_item(13, 0, t, 0, 0, 0);
			osd_style(13, ST_DIM);
		}
		osd_print(14, " Start + Z opens this menu", 0); osd_style(14, ST_DIM);
		draw_footer(learning ? "Press the pad button for this" :
		            menu_sel >= CI_JOB0 && menu_sel < CI_DEFAULT ? "Enter, press a button  \x1e none" :
		            menu_sel >= CI_DEFAULT ? "Enter select   Esc back" : "\x1e \x1f change   Esc back", 0);
	}
	else if (menu_mode == M_KEYS) {
		static const char *const who_names[3] = { "player 1", "player 2", "the C64" };
		static const char *const pjob[6] = { "Up", "Down", "Left", "Right", "Fire", "Second fire" };
		static const char *const cjob[2] = { "Reset", "Pause" };
		draw_title("Keyboard");
		osd_item(1 + KI_WHO, IC_KEYBOARD, "Joystick keys for", who_names[kwho], menu_sel == KI_WHO, 1);
		for (int a = 0; a < kjobs(); a++) {
			int sel = menu_sel == KI_A0 + a;
			char kn[12];
			input_key_name(keys[kidx(a)], kn);
			osd_item(1 + KI_A0 + a, IC_KEYBOARD, kwho == 2 ? cjob[a] : pjob[a], (sel && klearn) ? "press a key" : kn, sel, 0);
		}
		osd_item(1 + KI_TYPE, IC_KEYBOARD, "Symbol keys", kb_chars ? "as printed" : "by position", menu_sel == KI_TYPE, 1);
		osd_item(1 + KI_PC, IC_KEYBOARD, "PC keyboard", kb_pc_us ? "US" : "UK", menu_sel == KI_PC, 1);
		osd_item(1 + KI_DEFAULT, IC_RESET, "No joystick keys", 0, menu_sel == KI_DEFAULT, 0);
		osd_item(1 + KI_BACK, IC_EXIT, "Back", 0, menu_sel == KI_BACK, 0);
		osd_rule(1 + KI_WHO); osd_rule(1 + KI_A0 + 5); osd_rule(1 + KI_PC);
		osd_print(12, " F12 menu  Esc RUN/STOP  Alt C=", 0); osd_style(12, ST_DIM);
		osd_print(13, " Page Up RESTORE  Tab, Ctrl CTRL", 0); osd_style(13, ST_DIM);
		draw_footer(klearn ? "Press a key  (Esc cancel, Bksp none)" :
		            menu_sel == KI_WHO || menu_sel == KI_TYPE || menu_sel == KI_PC ? "\x1e \x1f change   Esc back" :
		            menu_sel < KI_TYPE ? "Enter, then press the key" : "Enter select   Esc back", 0);
	}
	else if (menu_mode == M_VIDEO) {
		int rgb = vga_rgb(), m720 = hdmi720 && !rgb;
		draw_title("Picture");
		osd_item(1 + VI_HDMI, IC_VIDEO, "HDMI video", rgb ? "480p (VGA is 15 kHz)" : hdmi720 ? "720p (VGA off)" : pal576 ? "576p (PAL)" : "480p",
		         menu_sel == VI_HDMI, !rgb);
		if (rgb) osd_style(1 + VI_HDMI, ST_DIM);
		osd_item(1 + VI_SHAPE, IC_VIDEO, "Shape", m720 ? (aspect43 ? "TV (4:3)" : "wide, whole pixels") : "(720p only)", menu_sel == VI_SHAPE, m720);
		if (!m720) osd_style(1 + VI_SHAPE, ST_DIM);
		osd_item(1 + VI_BORDER, IC_VIDEO, "Border", border ? "shown" : "hidden", menu_sel == VI_BORDER, 1);
		osd_item(1 + VI_PALETTE, IC_VIDEO, "Colours", pal_names[palette], menu_sel == VI_PALETTE, 1);
		osd_item(1 + VI_SCAN, IC_VIDEO, "Scanlines", scan_names[scanlines & 3], menu_sel == VI_SCAN, 1);
		osd_item(1 + VI_MASK, IC_VIDEO, "CRT mask", mask_names[crt_mask], menu_sel == VI_MASK, 1);
		osd_item(1 + VI_CBLEND, IC_VIDEO, "Composite blend", cblend ? "on" : "off", menu_sel == VI_CBLEND, 1);
		osd_item(1 + VI_VGA, IC_VIDEO, "VGA", vga_mode == 1 ? "31 kHz" : vga_mode == 2 ? "15 kHz RGB" : rgb ? "as Next: RGB" : "as Next: 31 kHz", menu_sel == VI_VGA, 1);
		{
			static const char *const pos_lbl[4] = { "HDMI left-right", "HDMI up-down", "RGB left-right", "RGB up-down" };
			for (int i = 0; i < 4; i++) {
				char pv[8];
				int n = pos[i] - 50;
				if (n) snprintf_(pv, sizeof(pv), "%c%d", n > 0 ? '+' : '-', n > 0 ? n : -n); else strlcpy_(pv, "0", sizeof(pv));
				osd_item(1 + VI_HX + i, IC_VIDEO, pos_lbl[i], pv, menu_sel == VI_HX + i, 1);
				if (i >= 2 && !rgb && menu_sel != VI_HX + i) osd_style(1 + VI_HX + i, ST_DIM);   // (RGB's: in use with 15 kHz)
			}
		}
		osd_item(1 + VI_BACK, IC_EXIT, "Back", 0, menu_sel == VI_BACK, 0);
		osd_rule(1 + VI_CBLEND); osd_rule(1 + VI_VGA); osd_rule(1 + VI_RY);
		snprintf_(v, sizeof(v), "%s   (%u lines a frame)", menu_sel == VI_BACK ? "Esc back" : "\x1e \x1f change", (unsigned)(CORE_STAT2 & 0x3FF));
		draw_footer(v, 0);
	}
	else if (menu_mode == M_SOUND) {
		static const char *const sid_names[2] = { "6581", "8580" };
		draw_title("Sound");
		osd_item(1 + SI_SID1,    IC_AUDIO, "SID", sid_names[sid1], menu_sel == SI_SID1, 1);
		osd_item(1 + SI_SID2AT,  IC_AUDIO, "Second SID", sid2_names[sid2_at], menu_sel == SI_SID2AT, 1);
		osd_item(1 + SI_SID2,    IC_AUDIO, "Its type", sid_names[sid2], menu_sel == SI_SID2, 1);
		osd_item(1 + SI_FILTER,  IC_AUDIO, "SID filter", sidfilter ? "on" : "off", menu_sel == SI_FILTER, 1);
		static const char *const cv_names[5] = { "usual", "curve 1", "curve 2", "curve 3", "adjustable" };
		static const char *const dm_names[3] = { "none", "at DE00", "at DF00" };
		char tn[4] = { '+', (char)('0' + sid_tune), 0, 0 };
		osd_item(1 + SI_CURVE,   IC_AUDIO, "6581 filter", cv_names[sid_curve], menu_sel == SI_CURVE, 1);
		osd_item(1 + SI_TUNE,    IC_AUDIO, "6581 filter tune", tn, menu_sel == SI_TUNE, 1);
		if (sid_curve != 4 && menu_sel != SI_TUNE) osd_style(1 + SI_TUNE, ST_DIM);
		osd_item(1 + SI_DMAX,    IC_AUDIO, "DigiMax", dm_names[digimax], menu_sel == SI_DMAX, 1);
		osd_item(1 + SI_OPL,     IC_AUDIO, "Sound Expander", opl ? "OPL2 at DF40" : "none", menu_sel == SI_OPL, 1);
		osd_item(1 + SI_DIGI,    IC_AUDIO, "Loud 8580 samples", digifix ? "on" : "off", menu_sel == SI_DIGI, 1);
		osd_item(1 + SI_MONO,    IC_AUDIO, "Output", mono ? "mono" : "stereo", menu_sel == SI_MONO, 1);
		osd_item(1 + SI_LOWPASS, IC_AUDIO, "Low-pass filter", lp_names[lowpass], menu_sel == SI_LOWPASS, 1);
		osd_item(1 + SI_AUDIO,   IC_AUDIO, "HDMI audio", hdmi_audio ? "on" : "off (DVI)", menu_sel == SI_AUDIO, 1);
		osd_item(1 + SI_BACK,    IC_EXIT, "Back", 0, menu_sel == SI_BACK, 0);
		osd_rule(1 + SI_OPL); osd_rule(1 + SI_AUDIO);
		if (!sid2_at) osd_style(1 + SI_SID2, menu_sel == SI_SID2 ? ST_SEL : ST_DIM);
		draw_footer(menu_sel == SI_BACK ? "Enter select   Esc back" : "\x1e \x1f change   Esc back", 0);
	}
	else {
		draw_title(list_disks == 3 ? "Choose a tape" : list_disks == 2 ? "Choose a cartridge" : list_disks ? "Choose a disk" : "Choose a program");
		for (int i = 0; i < 13; i++) {
			int n = view_top + i;
			if (n >= menu_top + wn) break;
			const char *ic = ISDIR(n) ? (strcmp(FNAME(n), "..") ? IC_FOLDER : IC_PARENT) : IC_FILE;
			const char *nm = !strcmp(FNAME(n), "..") ? "Parent folder" : is_card_name(FNAME(n)) ? drive_name(FNAME(n)) : FNAME(n);
			if (n == menu_sel) { strlcpy_(v, scrolled(nm, 28), 29); nm = v; }
			osd_item(2 + i, ic, nm, 0, n == menu_sel, 0);
		}
		osd_scrollbar(2, 13, view_top, 13, file_count);
		snprintf_(v, sizeof(v), " %s", cur_dir[0] ? cur_dir : "/");
		osd_print(1, v, 0);
		osd_style(1, ST_DIM);
		osd_rule(1);
		if (!file_count) osd_item(3, 0, list_disks == 3 ? "No .tap tapes here" : list_disks == 2 ? "No .crt cartridges here" : list_disks ? "No .d64 or .g64 disks here" : "No .prg files here", 0, 0, 0);
		if (find_n && millis() - find_t <= FIND_MS) { snprintf_(v, sizeof(v), "Find: %s", find); draw_footer(v, 0); }
		else {
			find_n = 0;
			draw_footer(list_disks == 3 ? ".tap tapes" : list_disks == 2 ? ".crt cartridges" : list_disks ? ".d64 and .g64 disks" : ".prg programs", 0);
		}
	}
	osd_update();
}

static void menu_open(void)
{
	input_release_all();
	menu_mode = M_MAIN; menu_sel = 0; learning = 0;
	osd_show(1);
	core_write();               // (the pads held off)
	draw_menu();
}

static void menu_close(void)
{
	learning = 0;
	status_msg[0] = 0;
	input_pad_learn(0);
	klearn = 0; input_learn_key(0);
	osd_show(0);
	input_pads_hold();          // (the pads kept from the C64 until every button is up)
	core_write();
}

static void open_files(int disks)
{
	const char *was = disks == 3 ? tape : disks == 2 ? cart : disks ? disk : prog;
	menu_mode = M_FILES;
	// (0.4) where the last program (0.5: or disk) came from, else where this
	// list was left (/c64/PRG, /c64/D64 to start with); /c64 if that
	// folder has gone
	if (was[0]) {
		strlcpy_(cur_dir, was, sizeof(cur_dir));
		char *s = strrchr(cur_dir, '/'); if (s) *s = 0; else cur_dir[0] = 0;
	}
	else if (disks != list_disks) strcpy(cur_dir, disks == 3 ? "/c64/TAP" : disks == 2 ? "/c64/CRT" : disks ? "/c64/D64" : "/c64/PRG");
	list_disks = disks;
	DIR d; if (f_opendir(&d, cur_dir[0] ? cur_dir : "/") != FR_OK) strcpy(cur_dir, "/c64"); else f_closedir(&d);
	win_start(was[0] ? basename_(was) : 0);
}

static int step3(int v, int k) { return (v + (k == MK_LEFT ? 2 : 1)) % 3; }

// the Machine page is left: what it changed that needs it, the C64 starts again
static void mach_leave(void)
{
	menu_mode = M_MAIN; menu_sel = MI_MACH;
	if (mach_dirty) { mach_dirty = 0; draw_footer("Starting the C64...", 0); osd_update(); c64_start(); }
}

static __attribute__((noinline)) void menu_key(int k)
{
	scroll_t = 0;
	if (menu_mode == M_MAIN) {
		switch (k) {
		case MK_UP:   menu_sel = (menu_sel + MAIN_ITEMS - 1) % MAIN_ITEMS; break;
		case MK_DOWN: menu_sel = (menu_sel + 1) % MAIN_ITEMS; break;
		case MK_ESC: case MK_BACK: menu_close(); return;
		case MK_LEFT: case MK_RIGHT: case MK_ENTER:
			status_msg[0] = 0;
			switch (menu_sel) {
			case MI_PROG:
				if (k == MK_ENTER || (k == MK_RIGHT && !prog[0])) open_files(0);
				else if (k == MK_RIGHT) { if (prog_start()) { menu_close(); return; } }
				else { prog[0] = 0; pend = 0; cfg_save(); }
				break;
			case MI_DISK:
				if (k == MK_LEFT) { disk_out(); disk[0] = 0; cfg_save(); }
				else if (!(roms & HAVE_DRIVE) && running) strlcpy_(status_msg, "No 1541 ROM in /c64/system", sizeof(status_msg));
				else open_files(1);
				break;
			case MI_TAPE:
				if (k == MK_LEFT) { if (tape_in) tape_insert(); }                    // (back to its start, stopped)
				else if (k == MK_RIGHT && tape_in) tape_keys(!tape_playing());
				else open_files(3);
				break;
			case MI_TAPERUN:
				if (k == MK_ENTER && tape_in) { draw_footer("Starting the C64...", 0); osd_update(); if (tape_run()) { cfg_save(); menu_close(); return; } }
				break;
			case MI_CART:
				if (k == MK_LEFT) { if (cart[0]) { cart[0] = 0; c64_start(); cfg_save(); } }
				else if (k == MK_RIGHT && cart[0]) {
					// its freeze button, for a fifth of a second, back in the C64
					c64_cfg5 |= 2; CORE_CFG5 = c64_cfg5; btn_until = millis() + 200;
					menu_close(); return;
				}
				else open_files(2);
				break;
			case MI_DISKRUN:
				if (k == MK_ENTER && disk_in) { draw_footer("Starting the C64...", 0); osd_update(); if (disk_run()) { cfg_save(); menu_close(); return; } }
				break;
			case MI_RESET:  if (k == MK_ENTER) { console_reset(); if (running) { menu_close(); return; } } break;
			case MI_MACH:   if (k != MK_LEFT) { menu_mode = M_MACH; menu_sel = 0; mach_dirty = 0; } break;
			case MI_CTRL:   if (k != MK_LEFT) { menu_mode = M_CTRL; menu_sel = 0; } break;
			case MI_KEYS:   if (k != MK_LEFT) { menu_mode = M_KEYS; menu_sel = 0; } break;
			case MI_VIDEO:  if (k != MK_LEFT) { menu_mode = M_VIDEO; menu_sel = 0; } break;
			case MI_SOUND:  if (k != MK_LEFT) { menu_mode = M_SOUND; menu_sel = 0; } break;
			case MI_EXIT:   if (k == MK_ENTER) { menu_close(); return; } break;
			}
			break;
		}
	}
	else if (menu_mode == M_MACH) {
		int d = k == MK_LEFT ? -1 : 1;
		switch (k) {
		case MK_UP:   menu_sel = (menu_sel + MACH_ITEMS - 1) % MACH_ITEMS; break;
		case MK_DOWN: menu_sel = (menu_sel + 1) % MACH_ITEMS; break;
		case MK_ESC: case MK_BACK: mach_leave(); break;
		case MK_LEFT: case MK_RIGHT: case MK_ENTER:
			switch (menu_sel) {
			case HI_SYS:    sys_pick(d); sys_loaded = 0; mach_dirty = 1; break;
			case HI_TV:     core_stop(); ntsc = !ntsc; mach_dirty = 1; break;   // (held in reset while its clock changes)
			case HI_VIC:    vic = step3(vic, k); break;
			case HI_CIA:    cia_new = !cia_new; break;
			case HI_TURBO:  turbo = step3(turbo, k); break;
			case HI_TSPEED: tspeed = step3(tspeed, k); break;
			case HI_MOUSE:  mouse = (mouse + (k == MK_LEFT ? 4 : 1)) % 5; break;
			case HI_LIGHT:  drive_light = !drive_light; break;
			case HI_CLOCK:  use_clock = !use_clock; mach_dirty = 1; break;
			case HI_GEO:    georam = (georam + (k == MK_LEFT ? 4 : 1)) % 5; cart_in = 0; mach_dirty = 1; break;
			case HI_RUN:    autorun = !autorun; break;
			case HI_PAUSE:  pause_menu = !pause_menu; break;
			case HI_AUTO:   autoload = !autoload; break;
			case HI_BACK:   if (k == MK_ENTER) { cfg_save(); mach_leave(); draw_menu(); return; } break;
			}
			core_write(); cfg_save();
			break;
		}
	}
	else if (menu_mode == M_CTRL) {
		if (learning) {
			if (k == MK_ESC || k == MK_BACK) { learning = 0; input_pad_learn(0); }
			draw_menu();
			return;
		}
		switch (k) {
		case MK_UP:   menu_sel = (menu_sel + CTRL_ITEMS - 1) % CTRL_ITEMS; break;
		case MK_DOWN: menu_sel = (menu_sel + 1) % CTRL_ITEMS; break;
		case MK_ESC: case MK_BACK: menu_mode = M_MAIN; menu_sel = MI_CTRL; break;
		case MK_LEFT: case MK_RIGHT: case MK_ENTER:
			if (menu_sel == CI_MDPAD)      mdpad = !mdpad;
			else if (menu_sel == CI_SWAP)  joyswap = !joyswap;
			else if (menu_sel == CI_PORT)  p1port1 = !p1port1;
			else if (menu_sel >= CI_JOB0 && menu_sel < CI_DEFAULT) {
				int j = ctrl_job[menu_sel - CI_JOB0];
				if (k == MK_ENTER) { learning = 1; input_pad_learn(1); }
				else if (k == MK_LEFT) for (int b = 0; b < 8; b++) if (job[b] == j) job[b] = J_NONE;
			}
			else if (menu_sel == CI_DEFAULT) { if (k == MK_ENTER) memcpy(job, job_default, sizeof(job)); }
			else if (k == MK_ENTER) { menu_mode = M_MAIN; menu_sel = MI_CTRL; }
			core_write(); cfg_save();
			break;
		}
	}
	else if (menu_mode == M_KEYS) {
		if (klearn) return;                          // (the key comes by keys_poll)
		switch (k) {
		case MK_UP:   do menu_sel = (menu_sel + KEYS_ITEMS - 1) % KEYS_ITEMS; while (menu_sel >= KI_A0 + kjobs() && menu_sel < KI_TYPE); break;
		case MK_DOWN: do menu_sel = (menu_sel + 1) % KEYS_ITEMS; while (menu_sel >= KI_A0 + kjobs() && menu_sel < KI_TYPE); break;
		case MK_ESC: case MK_BACK: menu_mode = M_MAIN; menu_sel = MI_KEYS; break;
		case MK_LEFT: case MK_RIGHT: case MK_ENTER:
			if (menu_sel == KI_WHO) kwho = (kwho + (k == MK_LEFT ? 2 : 1)) % 3;
			else if (menu_sel < KI_TYPE) { if (k == MK_ENTER) { klearn = 1; input_learn_key(1); } }
			else if (menu_sel == KI_TYPE) { kb_chars ^= 1; cfg_save(); }
			else if (menu_sel == KI_PC) { kb_pc_us ^= 1; cfg_save(); }
			else if (menu_sel == KI_DEFAULT) {
				if (k == MK_ENTER) { memset(keys, 0, sizeof(keys)); input_keymap(keys); cfg_save(); }
			}
			else if (k == MK_ENTER) { menu_mode = M_MAIN; menu_sel = MI_KEYS; }
			break;
		}
	}
	else if (menu_mode == M_VIDEO) {
		int d = k == MK_LEFT ? -1 : 1, rgb = vga_rgb();
		switch (k) {
		case MK_UP:   do menu_sel = (menu_sel + VIDEO_ITEMS - 1) % VIDEO_ITEMS;
		              while ((menu_sel == VI_HDMI && rgb) || (menu_sel == VI_SHAPE && (rgb || !hdmi720))); break;
		case MK_DOWN: do menu_sel = (menu_sel + 1) % VIDEO_ITEMS;
		              while ((menu_sel == VI_HDMI && rgb) || (menu_sel == VI_SHAPE && (rgb || !hdmi720))); break;
		case MK_ESC: case MK_BACK: menu_mode = M_MAIN; menu_sel = MI_VIDEO; break;
		case MK_LEFT: case MK_RIGHT: case MK_ENTER:
			switch (menu_sel) {
			case VI_HDMI:   // 576p 50 Hz, 720p, 480p
				if (!rgb) {
					int m = hdmi720 ? 1 : pal576 ? 0 : 2;
					m = step3(m, k);
					hdmi720 = m == 1; pal576 = m == 0;
				}
				break;
			case VI_SHAPE:  if (hdmi720 && !rgb) aspect43 = !aspect43; break;
			case VI_BORDER: border = !border; core_write(); break;
			case VI_PALETTE: palette = (palette + d) & 7; core_write(); break;
			case VI_SCAN:   scanlines = (scanlines + d) & 3; break;
			case VI_MASK:   crt_mask = step3(crt_mask, k); break;
			case VI_CBLEND: cblend = !cblend; break;
			case VI_VGA:    vga_mode = step3(vga_mode, k); break;
			case VI_HX: case VI_HY: case VI_RX: case VI_RY: {   // (Enter: back to the middle)
				uint8_t *q = &pos[menu_sel - VI_HX];
				if (k == MK_ENTER) *q = 50; else if (k == MK_LEFT) { if (*q) (*q)--; } else if (*q < 100) (*q)++;
				break; }
			case VI_BACK:   if (k == MK_ENTER) { menu_mode = M_MAIN; menu_sel = MI_VIDEO; } break;
			}
			set_video(); cfg_save();
			break;
		}
	}
	else if (menu_mode == M_SOUND) {
		switch (k) {
		case MK_UP:   menu_sel = (menu_sel + SOUND_ITEMS - 1) % SOUND_ITEMS; break;
		case MK_DOWN: menu_sel = (menu_sel + 1) % SOUND_ITEMS; break;
		case MK_ESC: case MK_BACK: menu_mode = M_MAIN; menu_sel = MI_SOUND; break;
		case MK_LEFT: case MK_RIGHT: case MK_ENTER:
			switch (menu_sel) {
			case SI_SID1:    sid1 = !sid1; break;
			case SI_SID2AT:  sid2_at = (sid2_at + (k == MK_LEFT ? 4 : 1)) % 5; break;
			case SI_SID2:    sid2 = !sid2; break;
			case SI_FILTER:  sidfilter = !sidfilter; break;
			case SI_CURVE:   sid_curve = (sid_curve + (k == MK_LEFT ? 4 : 1)) % 5; break;
			case SI_TUNE:    sid_tune = (sid_tune + (k == MK_LEFT ? 7 : 1)) & 7; break;
			case SI_DMAX:    digimax = step3(digimax, k); break;
			case SI_OPL:     opl = !opl; break;
			case SI_DIGI:    digifix = !digifix; break;
			case SI_MONO:    mono = !mono; break;
			case SI_LOWPASS: lowpass = step3(lowpass, k); break;
			case SI_AUDIO:   hdmi_audio = !hdmi_audio; set_video(); break;
			case SI_BACK:    if (k == MK_ENTER) { menu_mode = M_MAIN; menu_sel = MI_SOUND; } break;
			}
			core_write(); cfg_save();
			break;
		}
	}
	else {
		if (k >= 0x100 || k < ' ') find_n = 0;
		switch (k) {
		case MK_UP:
			if (menu_sel <= 0) break;
			if (--menu_sel < view_top) win_show(view_top - 1);
			break;
		case MK_DOWN:
			if (menu_sel >= file_count - 1) break;
			if (++menu_sel >= view_top + VIS) win_show(view_top + 1);
			break;
		case MK_LEFT:
			win_show(view_top - VIS); menu_sel = view_top;
			break;
		case MK_RIGHT:
			if (view_top + VIS < file_count) { win_show(view_top + VIS); menu_sel = view_top; }
			else if (file_count) menu_sel = file_count - 1;
			break;
		case MK_ESC: case MK_BACK: menu_mode = M_MAIN; menu_sel = list_disks == 3 ? MI_TAPE : list_disks == 2 ? MI_CART : list_disks ? MI_DISK : MI_PROG; break;
		case MK_ENTER:
			if (!file_count) break;
			if (ISDIR(menu_sel)) {
				if (!strcmp(FNAME(menu_sel), "..")) { char *s = strrchr(cur_dir, '/'); if (s) *s = 0; }
				else if (is_card_name(FNAME(menu_sel))) strlcpy_(cur_dir, FNAME(menu_sel), sizeof(cur_dir));
				else { strlcat_(cur_dir, "/", sizeof(cur_dir)); strlcat_(cur_dir, FNAME(menu_sel), sizeof(cur_dir)); }
				win_start(0);
			}
			else {
				static char path[PATH_LEN];
				snprintf_(path, sizeof(path), "%s/%s", cur_dir, FNAME(menu_sel));
				if (list_disks == 3) {
					// into the recorder at its start, and the menu goes to "Load and run the tape"
					menu_mode = M_MAIN;
					strlcpy_(tape, path, PATH_LEN);
					if (tape_insert()) menu_sel = MI_TAPERUN; else { tape[0] = 0; menu_sel = MI_TAPE; }
					cfg_save();
					break;
				}
				if (list_disks == 2) {
					// into the port, and the C64 starts with it
					draw_footer("Loading...", 0); osd_update();
					menu_mode = M_MAIN; menu_sel = MI_CART;
					strlcpy_(cart, path, PATH_LEN);
					cart_in = 0;
					int ok = c64_start() && cart[0];
					cfg_save();
					if (ok) { menu_close(); return; }
					break;
				}
				if (list_disks) {
					// into the drive, and the menu goes to "Load and run the disk":
					// Enter for that, or back to the C64 for a change of disk
					draw_footer("Putting the disk in...", 0); osd_update();
					menu_mode = M_MAIN;
					strlcpy_(disk, path, PATH_LEN);
					if (disk_insert()) menu_sel = MI_DISKRUN; else { disk[0] = 0; menu_sel = MI_DISK; }
					cfg_save();
					break;
				}
				draw_footer("Loading...", 0); osd_update();
				menu_mode = M_MAIN; menu_sel = MI_PROG;
				strlcpy_(prog, path, PATH_LEN);
				int ok = prog_start();
				cfg_save();
				if (ok) { menu_close(); return; }
			}
			break;
		default:
			// (0.15) the letters typed one after another find a name: C, then O
			// within a second and a half, goes to the first "Co..."; a pause, or
			// any other key, starts a new search
			if (k >= ' ' && k < 0x7F) {
				if (millis() - find_t > FIND_MS) find_n = 0;
				if (find_n < sizeof(find) - 1) find[find_n++] = (char)k;
				find[find_n] = 0; find_t = millis();
				if (!win_start(find) && find_n > 1) { find[--find_n] = 0; win_start(find); }   // (nothing that far on: the letter is not taken)
			}
			break;
		}
	}
	draw_menu();
}

// The menu with a joystick: directions move (repeating while held),
// fire 1 = Enter, fire 2 = back.  Either port.
static void joy_menu_poll(void)
{
	static uint32_t prev, t_next;
	uint32_t in = INPUTS, j = (in & 0x3F) | ((in >> 8) & 0x3F);
	uint32_t now = millis(), pressed = j & ~prev;
	prev = j;
	if (learning || input_pads_held()) return;
	if (pressed & 0x08) input_menu_push(MK_UP);
	if (pressed & 0x04) input_menu_push(MK_DOWN);
	if (pressed & 0x02) input_menu_push(MK_LEFT);
	if (pressed & 0x01) input_menu_push(MK_RIGHT);
	if (pressed & 0x10) input_menu_push(MK_ENTER);
	if (pressed & 0x20) input_menu_push(MK_ESC);
	if (pressed & 0x0F) t_next = now + 400;
	else if ((j & 0x0C) && (int32_t)(now - t_next) >= 0) {
		input_menu_push((j & 0x08) ? MK_UP : MK_DOWN);
		t_next = now + 80;
	}
}

// the Keyboard page waits for a key: Esc gives up, Backspace leaves the job
// without one, any other key is the job's (and no other job's)
static void keys_poll(void)
{
	if (!klearn) return;
	int k = input_learnt_key();
	if (!k) return;
	klearn = 0;
	if (k != 0x076) {
		int i = kidx(menu_sel - KI_A0);
		if (k == 0x066 || k == 0x200) keys[i] = 0;
		else {
			for (int j = 0; j < KM_COUNT; j++) if (keys[j] == k) keys[j] = 0;
			keys[i] = k;
		}
		input_keymap(keys);
		cfg_save();
	}
	draw_menu();
}

// the Controls page waits for a pad button: it takes the job
static void learn_poll(void)
{
	if (!learning) return;
	int b = input_pad_learnt();
	if (b < 0) return;
	int j = ctrl_job[menu_sel - CI_JOB0];
	for (int i = 0; i < 8; i++) if (job[i] == j) job[i] = J_NONE;   // (one button a job)
	job[b] = j;
	learning = 0;
	core_write(); cfg_save();
	draw_menu();
}


// ------------------------------------------------------------ main
static __attribute__((noinline)) void pick_home_card(void)
{
	FILINFO fi;
	int has0 = card_ok[0] && f_stat("0:/c64", &fi) == FR_OK;
	int has1 = card_ok[1] && f_stat("1:/c64", &fi) == FR_OK;
	home_card = (!has0 && has1) || (!card_ok[0] && card_ok[1]);
	f_chdrive(home_card ? "1:" : "0:");
}

int main(void)
{
	POST = 0x01;
	printf_("\n" VERSION "\n");
	CORE_CFG = 0;
	set_video();
	osd_show(0);
	input_init();

	for (int tries = 0; tries < 3 && !card_ok[0]; tries++) {
		card_ok[0] = f_mount(&fs[0], "0:", 1) == FR_OK;
		if (!card_ok[0]) delay_ms(200);
	}
	card_ok[1] = f_mount(&fs[1], "1:", 1) == FR_OK;
	for (int v = 2; v < FF_VOLUMES; v++) {
		int c = VolToPart[v].pd;
		if (!card_ok[c] || fs[c].volbase == 0) continue;
		char dn[3] = { '0' + v, ':', 0 };
		card_ok[v] = f_mount(&fs[v], dn, 1) == FR_OK;
		if (card_ok[v] && fs[v].volbase == fs[c].volbase) { f_unmount(dn); card_ok[v] = 0; }
	}
	sd_mounted = card_ok[0] | card_ok[1];
	pick_home_card();
	POST = sd_mounted ? 0x02 : 0x42;
	if (sd_mounted) { next_cfg_load(); cfg_load(); }
	if (sd_mounted) {
		// (0.4) the folders for each kind of file, made if they aren't there
		FILINFO fi;
		if (f_stat("/c64", &fi) == FR_OK) { f_mkdir("/c64/PRG"); f_mkdir("/c64/D64"); f_mkdir("/c64/CRT"); f_mkdir("/c64/TAP"); }
	}
	input_keymap(keys);
	input_spectrum_keys(1);
	c64_keys_clear();
	set_video();
	core_write();
	// the C64 on; the disk that was in the drive back in it; then, with
	// "Start last game", the program or the disk that was started last
	int ok = sd_mounted && c64_start();
	if (ok && disk[0] && !disk_insert()) { disk[0] = 0; status_msg[0] = 0; }
	// (a cartridge left in the port has started by itself)
	if (ok && tape[0] && !tape_insert()) { tape[0] = 0; status_msg[0] = 0; }
	int last = ok && !cart[0] && autoload && (last_disk == 2 ? tape_in : last_disk ? disk_in : prog[0] != 0);
	if (last) last = last_disk == 2 ? tape_run() : last_disk ? disk_run() : prog_start();
	if (!ok || !(last || cart[0])) menu_open();
	input_pads(1);
	for (;;) {
		input_poll();
		prog_poll();
		disk_poll();
		if ((c64_cfg5 & 2) && (int32_t)(millis() - btn_until) >= 0) { c64_cfg5 &= ~2; CORE_CFG5 = c64_cfg5; }
		tape_poll();
		if ((osd_visible() || input_pads_held()) != joyoff_set) core_write();
		POST = 0x80 | ((millis() >> 9) & 0x3F);
		uint32_t mp;
		if (input_mouse_packet(&mp)) CORE_CFG6 = mp;
		if (input_take_menu_toggle()) { if (osd_visible()) { if (menu_mode == M_MACH) mach_leave(); menu_close(); } else menu_open(); }
		if (input_take_reset()) console_reset();
		if (input_take_video() && !vga_rgb()) {
			// (0.4) the next HDMI mode: 720p, 576p (PAL only), 480p
			int m = hdmi720 ? 0 : pal576 ? 1 : 2;
			m = (m + 1) % 3;
			if (m == 1 && ntsc) m = 2;
			hdmi720 = m == 0; pal576 = m == 1;
			set_video(); cfg_save();
			if (osd_visible()) draw_menu();
		}
		if (osd_visible()) {
			joy_menu_poll();
			learn_poll();
			keys_poll();
			{   // the Controls page's live pad line
				static uint32_t jr;
				if (menu_mode == M_CTRL && JOY_RAW != jr) { jr = JOY_RAW; draw_menu(); }
			}
			int k; while ((k = input_menu_key())) menu_key(k);
			static uint32_t scroll_next;
			if (scroll_on && osd_visible() && (int32_t)(millis() - scroll_next) >= 0) {
				scroll_next = millis() + 220;
				scroll_t++;
				draw_menu();
			}
		}
	}
}
