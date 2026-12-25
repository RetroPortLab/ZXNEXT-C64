// NEXTC64: the PC's (and the Next's) keys to the C64 keyboard's matrix.
//
// The matrix is 8 PA lines of 8 keys (PB), a bit each in core_cfg3 and 4;
// RESTORE is core_cfg5 [0].  Letters, digits and the named keys go by place.
// The symbol keys go by place too, or (kb_chars) by character: the character
// the PC key types, shifted or not, is looked up on the C64's keyboard, and
// SHIFT is pressed or let go for it as the C64 needs.  Cursor up and left,
// F2, F4, F6, F8 and Insert are SHIFT with another key on a C64.
//
// GPL-3.0 (Tyke / Retro Port Lab)
#include "lib.h"
#include "hw.h"
#include "c64keys.h"

uint8_t kb_chars = 1, kb_pc_us, kb_from_next;

#define P(a, b) ((a) * 8 + (b))
#define SH 0x40                                // (with SHIFT)
#define K_LSHIFT  P(1,7)
#define K_RSHIFT  P(6,4)
#define K_RESTORE 0xFF

// the keys that go by place: PS/2 code (| 0x100 for E0), matrix place
static const struct { uint16_t k; uint8_t p; } place[] = {
	{ 0x1C, P(1,2) }, { 0x32, P(3,4) }, { 0x21, P(2,4) }, { 0x23, P(2,2) }, { 0x24, P(1,6) }, { 0x2B, P(2,5) },   // A-F
	{ 0x34, P(3,2) }, { 0x33, P(3,5) }, { 0x43, P(4,1) }, { 0x3B, P(4,2) }, { 0x42, P(4,5) }, { 0x4B, P(5,2) },   // G-L
	{ 0x3A, P(4,4) }, { 0x31, P(4,7) }, { 0x44, P(4,6) }, { 0x4D, P(5,1) }, { 0x15, P(7,6) }, { 0x2D, P(2,1) },   // M-R
	{ 0x1B, P(1,5) }, { 0x2C, P(2,6) }, { 0x3C, P(3,6) }, { 0x2A, P(3,7) }, { 0x1D, P(1,1) }, { 0x22, P(2,7) },   // S-X
	{ 0x35, P(3,1) }, { 0x1A, P(1,4) },                                                                          // Y Z
	{ 0x14, P(7,2) }, { 0x114, P(7,2) }, { 0x0D, P(7,2) },   // Ctrl, Tab: CTRL
	{ 0x11, P(7,5) }, { 0x111, P(7,5) },                     // Alt: the Commodore key
	{ 0x76, P(7,7) },                                        // Esc: RUN/STOP
	{ 0x17D, K_RESTORE }, { 0x78, K_RESTORE },               // Page Up, F11: RESTORE
	{ 0x05, P(0,4) }, { 0x06, P(0,4)|SH }, { 0x04, P(0,5) }, { 0x0C, P(0,5)|SH },   // F1-F4
	{ 0x03, P(0,6) }, { 0x0B, P(0,6)|SH }, { 0x83, P(0,3) }, { 0x0A, P(0,3)|SH },   // F5-F8
	{ 0x66, P(0,0) }, { 0x171, P(0,0) }, { 0x170, P(0,0)|SH },      // Backspace, Delete: DEL; Insert: INST
	{ 0x5A, P(0,1) }, { 0x15A, P(0,1) }, { 0x29, P(7,4) }, { 0x16C, P(6,3) },       // Enter, Space, Home
	{ 0x174, P(0,2) }, { 0x16B, P(0,2)|SH }, { 0x172, P(0,7) }, { 0x175, P(0,7)|SH },   // right, left, down, up
	{ 0x169, P(6,0) }, { 0x17A, P(6,6) },                    // End: the pound sign; Page Down: up arrow
	{ 0x70, P(4,3) }, { 0x69, P(7,0) }, { 0x72, P(7,3) }, { 0x7A, P(1,0) }, { 0x6B, P(1,3) }, { 0x73, P(2,0) },   // the number pad
	{ 0x74, P(2,3) }, { 0x6C, P(3,0) }, { 0x75, P(3,3) }, { 0x7D, P(4,0) },
	{ 0x79, P(5,0) }, { 0x7B, P(5,3) }, { 0x7C, P(6,1) }, { 0x71, P(5,4) }, { 0x14A, P(6,7) },
};
// the symbol keys: the PC key, the C64 key in its place, and what it types
// on a US PC keyboard (plain, shifted)
static const struct { uint8_t k, p; char un, sh; } sym[] = {
	{ 0x45, P(4,3), '0', ')' }, { 0x16, P(7,0), '1', '!' }, { 0x1E, P(7,3), '2', '@' }, { 0x26, P(1,0), '3', '#' },
	{ 0x25, P(1,3), '4', '$' }, { 0x2E, P(2,0), '5', '%' }, { 0x36, P(2,3), '6', '^' }, { 0x3D, P(3,0), '7', '&' },
	{ 0x3E, P(3,3), '8', '*' }, { 0x46, P(4,0), '9', '(' }, { 0x4E, P(5,0), '-', '_' }, { 0x55, P(5,3), '=', '+' },
	{ 0x5D, P(6,5), '\\', '|' }, { 0x54, P(5,6), '[', '{' }, { 0x5B, P(6,1), ']', '}' }, { 0x4C, P(5,5), ';', ':' },
	{ 0x52, P(6,2), '\'', '"' }, { 0x0E, P(7,1), '`', '~' }, { 0x41, P(5,7), ',', '<' }, { 0x49, P(5,4), '.', '>' },
	{ 0x4A, P(6,7), '/', '?' }, { 0x61, P(6,0), '\\', '|' },
};
#define SYMS (sizeof(sym) / sizeof(sym[0]))
// a UK PC keyboard's differences: 2 ", 3 the pound sign (here \), ' @, # ~
static void uk_fix(uint8_t k, char *un, char *sh)
{
	switch (k) {
	case 0x1E: *sh = '"'; break;
	case 0x26: *sh = '\\'; break;
	case 0x52: *sh = '@'; break;
	case 0x5D: *un = '#'; *sh = '~'; break;
	}
}
// the C64 key for a character ( \ is the pound sign, ^ the up arrow, _ and `
// the left arrow)
static const struct { char c; uint8_t p; } chr[] = {
	{ '0', P(4,3) }, { '1', P(7,0) }, { '2', P(7,3) }, { '3', P(1,0) }, { '4', P(1,3) }, { '5', P(2,0) }, { '6', P(2,3) },
	{ '7', P(3,0) }, { '8', P(3,3) }, { '9', P(4,0) },
	{ '!', P(7,0)|SH }, { '"', P(7,3)|SH }, { '#', P(1,0)|SH }, { '$', P(1,3)|SH }, { '%', P(2,0)|SH }, { '&', P(2,3)|SH },
	{ '\'', P(3,0)|SH }, { '(', P(3,3)|SH }, { ')', P(4,0)|SH },
	{ '+', P(5,0) }, { '-', P(5,3) }, { '.', P(5,4) }, { ':', P(5,5) }, { '@', P(5,6) }, { ',', P(5,7) },
	{ '\\', P(6,0) }, { '*', P(6,1) }, { ';', P(6,2) }, { '=', P(6,5) }, { '^', P(6,6) }, { '/', P(6,7) }, { '_', P(7,1) }, { '`', P(7,1) },
	{ '<', P(5,7)|SH }, { '>', P(5,4)|SH }, { '?', P(6,7)|SH }, { '[', P(5,5)|SH }, { ']', P(6,2)|SH },
};

static uint8_t shifts;                 // the PC's Shift keys held (bit 0 left, 1 right)
static uint8_t locked;                 // SHIFT LOCK (Caps Lock turns it over)
static uint8_t restore;
uint32_t c64_cfg5;               // core_cfg5's other bits: [1] the cartridge's button, [5:2] the tape (fw/main.c)
// the keys held: the PC key, the C64 key, what it does with SHIFT (0 leaves
// it as the PC's, 1 needs it, 2 needs it let go)
static struct { uint16_t k; uint8_t p, sh; } held[8];
static uint8_t nheld;

static void put(void)
{
	uint32_t m[2] = { 0, 0 };
	uint8_t want = nheld ? held[nheld - 1].sh : 0;     // (the last one pressed has the say)
	for (int i = 0; i < nheld; i++) m[held[i].p >> 5] |= 1u << (held[i].p & 31);
	if (want == 1) m[0] |= 1u << K_LSHIFT;
	else if (!want) {
		if ((shifts & 1) || locked) m[0] |= 1u << K_LSHIFT;
		if (shifts & 2) m[1] |= 1u << (K_RSHIFT & 31);
	}
	CORE_CFG3 = m[0];
	CORE_CFG4 = m[1];
	CORE_CFG5 = restore | c64_cfg5;
}

// core_cfg5 written with RESTORE as it is held (0.10: for a change of c64_cfg5 that can come at any time)
void c64_cfg5_write(void) { CORE_CFG5 = restore | c64_cfg5; }

void c64_keys_clear(void)
{
	shifts = 0; nheld = 0; restore = 0;
	put();
}

void c64_key(uint16_t k, int down)
{
	if (k == 0x12 || k == 0x59) {
		uint8_t b = k == 0x12 ? 1 : 2;
		if (down) shifts |= b; else shifts &= ~b;
		put();
		return;
	}
	if (k == 0x58) { if (down) { locked ^= 1; put(); } return; }
	for (int j = 0; j < nheld; j++)                    // (let go, or pressed again: out of the list first)
		if (held[j].k == k) { memmove(&held[j], &held[j + 1], (nheld - 1 - j) * sizeof(held[0])); nheld--; break; }
	int p = -1, sh = 0;
	if (k < 0x100)
		for (unsigned i = 0; i < SYMS; i++) if (sym[i].k == k) {
			p = sym[i].p;
			if (!kb_chars) break;
			char un = sym[i].un, s = sym[i].sh;
			if (!kb_pc_us && !kb_from_next) uk_fix((uint8_t)k, &un, &s);
			char c = shifts ? s : un;
			p = -2;                                    // (a character the C64 hasn't got: nothing)
			for (unsigned q = 0; q < sizeof(chr) / sizeof(chr[0]); q++) if (chr[q].c == c) {
				p = chr[q].p & 0x3F; sh = (chr[q].p & SH) ? 1 : shifts ? 2 : 0;
				break;
			}
			break;
		}
	if (p == -1)
		for (unsigned i = 0; i < sizeof(place) / sizeof(place[0]); i++) if (place[i].k == k) {
			if (place[i].p == K_RESTORE) { restore = down != 0; put(); return; }
			p = place[i].p & 0x3F; sh = (place[i].p & SH) ? 1 : 0;
			break;
		}
	if (down && p >= 0 && nheld < 8) { held[nheld].k = k; held[nheld].p = p; held[nheld].sh = sh; nheld++; }
	put();
}
