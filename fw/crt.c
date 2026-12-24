// NEXTC64: cartridges.
//
// A .crt file is a 64-byte header (the cartridge's type, its EXROM and GAME
// lines) and then CHIP packets, each a ROM with its bank number and where it
// sits (8000, A000 or E000).  The ROMs go one after another into the SRAM's
// megabyte for cartridges, each starting on an 8 KB boundary, and the core
// (MiSTer's cartridge.v) is told where each bank is.
//
// GPL-3.0 (Tyke / Retro Port Lab)
#include "crt.h"

static uint8_t buf[512];
static uint16_t type;

int crt_type(void) { return type; }

// the kinds cartridge.v knows
static int known(unsigned t)
{
	static const uint8_t k[] = { 0, 1, 3, 4, 5, 7, 8, 9, 10, 13, 15, 17, 18, 19, 20, 21, 22, 28, 32, 33, 36, 43, 54, 57, 60, 83, 85 };
	for (unsigned i = 0; i < sizeof(k); i++) if (k[i] == t) return 1;
	return 0;
}

static uint32_t be32(const uint8_t *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | b[2] << 8 | b[3]; }

void crt_none(int geo)
{
	crt_reg(1, 0x700 | (geo ? 99 : 255));
}

int crt_load(uint32_t size)
{
	static const char sig[16] = { 'C','6','4',' ','C','A','R','T','R','I','D','G','E',' ',' ',' ' };
	if (size < 0x50 || !crt_file_read(0, buf, 0x40)) return CRT_NOT;
	for (int i = 0; i < 16; i++) if (buf[i] != (uint8_t)sig[i]) return CRT_NOT;
	type = buf[0x16] << 8 | buf[0x17];
	if (!known(type)) return CRT_TYPE;
	uint32_t pos = be32(buf + 0x10), at = 0;
	uint32_t lines = (buf[0x18] & 1) << 8 | (buf[0x19] & 1) << 9;
	if (pos < 0x40) pos = 0x40;
	// (no cartridge while its banks are described; the type is given last)
	crt_reg(1, 0x700 | 255);
	// its RAM starts empty
	crt_mem_at(CRT_RAM >> 1);
	for (int i = 0; i < 0x8000; i++) crt_mem_put(0);
	while (pos + 16 <= size) {
		if (!crt_file_read(pos, buf, 16)) return CRT_READ;
		if (buf[0] != 'C' || buf[1] != 'H' || buf[2] != 'I' || buf[3] != 'P') break;
		uint32_t plen = be32(buf + 4), len = buf[14] << 8 | buf[15];
		if (!len || len > 0x4000 || pos + 16 + len > size) return CRT_READ;
		if (at + len > 0x100000) return CRT_BIG;
		crt_reg(2, buf[11] | (at >> 13) << 8 | (uint32_t)(buf[12] > 0x80) << 16 | (uint32_t)(buf[14] > 0x20) << 17);
		crt_mem_at((CRT_SRAM + at) >> 1);
		for (uint32_t i = 0; i < len; ) {
			unsigned k = len - i > sizeof(buf) ? sizeof(buf) : len - i;
			if (!crt_file_read(pos + 16 + i, buf, k)) return CRT_READ;
			if (k & 1) buf[k] = 0xFF;
			for (unsigned j = 0; j < k; j += 2) crt_mem_put(buf[j] | buf[j + 1] << 8);
			i += k;
		}
		at = (at + len + 0x1FFF) & ~0x1FFFu;
		pos += plen > 16 + len ? plen : 16 + len;
	}
	if (!at) return CRT_NOT;
	crt_reg(1, lines | (type & 255));
	return CRT_OK;
}
