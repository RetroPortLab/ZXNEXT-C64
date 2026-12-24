// NEXTC64: disks for the 1541.
//
// The drive (rtl/c1541/c1541_next.sv) reads its disk from the SRAM as the
// bits are on the surface: 8 KB for each of 84 half tracks, two bytes of
// length and then the track's GCR bytes (a G64's track, as it is in the
// file).  A D64 has only the sectors' 256 bytes, so each track is written
// out here the way the drive's own formatting does it (sync, header, gap,
// sync, data, gap for each sector), and when the C64 has written to a track
// the sectors are read back out of its bits and put in the file.
//
// GPL-3.0 (Tyke / Retro Port Lab)
#include "d64.h"

static const uint8_t gcr[16] = { 0x0A, 0x0B, 0x12, 0x13, 0x0E, 0x0F, 0x16, 0x17, 0x09, 0x19, 0x1A, 0x1B, 0x0D, 0x1D, 0x1E, 0x15 };
static uint8_t buf[512];
static uint32_t buf_at = ~0u;    // the file's 512 bytes in buf start here (~0: none of it)
static uint8_t g64, tracks;      // a G64; a D64's tracks (35, 40 or 42)
static uint32_t fsize;

int disk_is_g64(void) { return g64; }

// tracks 1-17 have 21 sectors in 7692 bytes, 18-24 19 in 7142, 25-30 18 in
// 6666, the rest 17 in 6250
static int zone(int t) { return t < 18 ? 0 : t < 25 ? 1 : t < 31 ? 2 : 3; }
static const uint8_t  z_secs[4] = { 21, 19, 18, 17 };
static const uint16_t z_len[4]  = { 7692, 7142, 6666, 6250 };
static uint32_t d64_off(int t, int s)
{
	uint32_t n = 0;
	for (int i = 1; i < t; i++) n += z_secs[zone(i)];
	return (n + s) << 8;
}

// 256 bytes of the file at off (a multiple of 256), read a whole SD card
// block at a time
static const uint8_t *sector(uint32_t off)
{
	uint32_t at = off & ~511u;
	if (at != buf_at) {
		uint32_t n = fsize - at < 512 ? fsize - at : 512;
		buf_at = ~0u;
		if (at >= fsize || n < (off & 511) + 256 || !disk_file_read(at, buf, n)) return 0;
		buf_at = at;
	}
	return buf + (off & 511);
}

// ------------------------------------------------------------ into the SRAM
static uint32_t acc; static int8_t nacc;     // GCR bits on their way to bytes
static uint16_t wlo; static uint8_t whalf;   // bytes on their way to words
static uint16_t count;

static inline void put(uint8_t v)
{
	count++;
	if (!whalf) { wlo = v; whalf = 1; }
	else { disk_mem_put(wlo | (uint16_t)v << 8); whalf = 0; }
}
static void fill(uint8_t v, int n) { while (n-- > 0) put(v); }
static inline void put_gcr(uint8_t v)
{
	acc = acc << 10 | (uint32_t)gcr[v >> 4] << 5 | gcr[v & 15];
	nacc += 10;
	while (nacc >= 8) { nacc -= 8; put((uint8_t)(acc >> nacc)); }
}
static void slot(int half) { disk_mem_at((DISK_SRAM + (uint32_t)half * 0x2000) >> 1); whalf = 0; count = 0; nacc = 0; }

static int d64_track(int t, uint8_t id1, uint8_t id2)
{
	int z = zone(t), n = z_secs[z];
	int gap = (z_len[z] - n * 354) / n;
	uint32_t off = d64_off(t, 0);
	slot((t - 1) * 2);
	put((uint8_t)z_len[z]); put(z_len[z] >> 8);
	for (int s = 0; s < n; s++) {
		const uint8_t *d = sector(off + ((uint32_t)s << 8));
		if (!d) return 0;
		fill(0xFF, 5);
		put_gcr(0x08); put_gcr(s ^ t ^ id1 ^ id2); put_gcr(s); put_gcr(t); put_gcr(id2); put_gcr(id1); put_gcr(0x0F); put_gcr(0x0F);
		fill(0x55, 9);
		fill(0xFF, 5);
		uint8_t x = 0;
		put_gcr(0x07);
		for (int i = 0; i < 256; i++) { put_gcr(d[i]); x ^= d[i]; }
		put_gcr(x); put_gcr(0); put_gcr(0);
		fill(0x55, gap);
	}
	fill(0x55, z_len[z] + 2 - count);
	return 1;
}

static void no_track(int half) { slot(half); put(0); put(0); }

static uint32_t le32(const uint8_t *b) { return b[0] | b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

// a G64's half track: where it is in the file and how long (0: not there)
static uint32_t g64_at(int half, unsigned *len)
{
	uint8_t b[4];
	*len = 0;
	if (!disk_file_read(12 + half * 4, b, 4)) return 0;
	uint32_t at = le32(b);
	if (!at || at + 2 > fsize || !disk_file_read(at, b, 2)) return 0;
	*len = b[0] | b[1] << 8;
	if (*len > 0x1FFE || at + 2 + *len > fsize) *len = 0;
	return at;
}

int disk_load(uint32_t size)
{
	fsize = size;
	g64 = 0; tracks = 0; buf_at = ~0u;
	if (!disk_file_read(0, buf, 12)) return 0;
	if (buf[0] == 'G' && buf[1] == 'C' && buf[2] == 'R' && buf[3] == '-' && buf[4] == '1' && buf[5] == '5' && buf[6] == '4' && buf[7] == '1') {
		int n = buf[9];
		g64 = 1;
		for (int h = 0; h < DISK_HALVES; h++) {
			unsigned len;
			uint32_t at = h < n ? g64_at(h, &len) : 0;
			if (!at || !len) { no_track(h); continue; }
			slot(h);
			for (unsigned i = 0; i < len + 2; ) {
				unsigned k = len + 2 - i; if (k > sizeof(buf)) k = sizeof(buf);
				if (!disk_file_read(at + i, buf, k)) return 0;
				for (unsigned j = 0; j < k; j++) put(buf[j]);
				i += k;
			}
			if (whalf) put(0x55);
		}
		return 1;
	}
	// a D64: 683 sectors of 256 bytes (768 with 40 tracks, 802 with 42),
	// with or without a byte of error for each after them
	if (size == 174848 || size == 175531) tracks = 35;
	else if (size == 196608 || size == 197376) tracks = 40;
	else if (size == 205312 || size == 206114) tracks = 42;
	else return 0;
	const uint8_t *bam = sector(d64_off(18, 0));
	if (!bam) return 0;
	uint8_t id1 = bam[0xA2], id2 = bam[0xA3];
	for (int h = 0; h < DISK_HALVES; h++) {
		if ((h & 1) || (h >> 1) >= tracks) no_track(h);
		else if (!d64_track((h >> 1) + 1, id1, id2)) return 0;
	}
	return 1;
}

// ------------------------------------------------------------ out of the SRAM
static uint32_t rbase, rpos, rwin;          // the track's words, the next byte, bits waiting
static uint16_t rlen, rword;
static int8_t rn;
static uint32_t rcount;                     // bits taken

static uint8_t rbyte(void)
{
	uint32_t a = rpos + 2;
	if (!(a & 1) || rpos == 0) rword = disk_mem_get(rbase + (a >> 1));
	if (++rpos >= rlen) rpos = 0;
	return a & 1 ? rword >> 8 : (uint8_t)rword;
}
static unsigned bits(int n)
{
	while (rn < n) { rwin = rwin << 8 | rbyte(); rn += 8; }
	rn -= n; rcount += n;
	return (rwin >> rn) & ((1u << n) - 1);
}
// the byte in the next ten bits (-1: not GCR)
static int get_gcr(void)
{
	static const int8_t un[32] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, 8, 0, 1, -1, 12, 4, 5, -1, -1, 2, 3, -1, 15, 6, 7, -1, 9, 10, 11, -1, 13, 14, -1 };
	unsigned v = bits(10);
	int h = un[v >> 5], l = un[v & 31];
	return h < 0 || l < 0 ? -1 : h << 4 | l;
}

int disk_save_track(int half)
{
	int done = 0;
	if (half < 0 || half >= DISK_HALVES) return 0;
	buf_at = ~0u;
	rbase = (DISK_SRAM + (uint32_t)half * 0x2000) >> 1;
	rlen = disk_mem_get(rbase) & 0x1FFF;
	if (g64) {
		// the bytes as they are, where the file has this track (its length stays)
		unsigned len;
		uint32_t at = g64_at(half, &len);
		if (!at || !len || len != rlen) return 0;
		for (unsigned i = 0; i < len; ) {
			unsigned k = len - i; if (k > sizeof(buf)) k = sizeof(buf);
			for (unsigned j = 0; j < k; j += 2) { uint16_t w = disk_mem_get(rbase + 1 + ((i + j) >> 1)); buf[j] = (uint8_t)w; buf[j + 1] = w >> 8; }
			if (!disk_file_write(at + 2 + i, buf, k)) return done;
			i += k; done += k;
		}
		return done;
	}
	int t = (half >> 1) + 1;
	if ((half & 1) || t > tracks || rlen < 6000) return 0;
	// Once round, and on until a block begun before the end is finished: a
	// sync (ten 1s or more), then the block from its first 0.  A header (08)
	// names the sector of the data block (07) that follows it.
	uint32_t total = (uint32_t)rlen * 8;
	int ones = 0, sec = -1;
	rpos = 0; rn = 0; rcount = 0;
	while (rcount < total) {
		if (bits(1)) { ones++; continue; }
		if (ones < 10) { ones = 0; continue; }
		ones = 0;
		// (the 0 just taken is the block's first bit)
		rn++; rcount--;
		int id = get_gcr();
		if (id == 0x08) {
			int h[5], bad = 0;
			for (int i = 0; i < 5; i++) { h[i] = get_gcr(); bad |= h[i] < 0; }
			sec = !bad && (h[0] ^ h[1] ^ h[2] ^ h[3] ^ h[4]) == 0 && h[2] == t && h[1] < z_secs[zone(t)] ? h[1] : -1;
		}
		else if (id == 0x07 && sec >= 0) {
			uint8_t x = 0; int bad = 0;
			for (int i = 0; i < 256; i++) { int v = get_gcr(); bad |= v < 0; buf[i] = (uint8_t)v; x ^= (uint8_t)v; }
			int c = get_gcr();
			if (!bad && c == x && disk_file_write(d64_off(t, sec), buf, 256)) done++;
			sec = -1;
		}
		else sec = -1;
	}
	return done;
}

void disk_save_all(void)
{
	for (int h = 0; h < DISK_HALVES; h++) disk_save_track(h);
}
