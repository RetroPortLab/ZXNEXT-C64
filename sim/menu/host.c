// NEXTC64: the menu firmware built for this computer, to try its menus.
// The registers are plain memory at their own address; the SD card is an
// image file; the joystick's bits move the menu and each page is printed.
//   ./menu card.img "M ? D D E ? ..."    M the menu button, V the NMI button held, U D L R, E enter, X back, ? print, W wait
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/mman.h>
#include <time.h>
#define REG(n) (*(volatile uint32_t *)(0x10000000u + ((n) << 2)))
static FILE *img;
unsigned char h_status(void) { return img ? 0 : 1; }
int h_read(unsigned char *b, unsigned long long s, unsigned n) { fseeko(img, s * 512, SEEK_SET); return fread(b, 512, n, img) == n; }
int h_write(const unsigned char *b, unsigned long long s, unsigned n) { fseeko(img, s * 512, SEEK_SET); return fwrite(b, 512, n, img) == n; }
int fw_main(void);
void osd_dump(void);
static void *fw_thread(void *a) { fw_main(); return 0; }
static void *clock_thread(void *a)
{
	struct timespec t0, t; clock_gettime(CLOCK_MONOTONIC, &t0);
	for (;;) { clock_gettime(CLOCK_MONOTONIC, &t); REG(0x0E) = (uint32_t)(((t.tv_sec - t0.tv_sec) * 1000000000LL + t.tv_nsec - t0.tv_nsec) / 50000); usleep(20); }   // (20 times as fast)
	return 0;
}
int main(int argc, char **argv)
{
	if (mmap((void *)0x10000000, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) { perror("mmap"); return 1; }
	img = fopen(argv[1], "r+b");
	pthread_t a, b;
	pthread_create(&b, 0, clock_thread, 0);
	pthread_create(&a, 0, fw_thread, 0);
	usleep(1500000);
	for (const char *s = argc > 2 ? argv[2] : "?"; *s; s++) {
		uint32_t bit = 0;
		switch (*s) {
		case 'M': bit = 1u << 16; break;
		case 'U': bit = 0x08; break; case 'D': bit = 0x04; break; case 'L': bit = 0x02; break; case 'R': bit = 0x01; break;
		case 'E': bit = 0x10; break; case 'X': bit = 0x20; break;
		case 'V': REG(0x0D) = 1u << 17; usleep(150000); REG(0x0D) = 0; usleep(60000); continue;   // the NMI button held
		case '?': usleep(60000); osd_dump(); continue;
		case 'W': usleep(1000000); continue;
		default: {
			// a lower-case letter: that key of the Next's keyboard (row * 7 + column, as fw/input.c)
			static const char *rows[8] = { " zxcv", "asdfg", "qwert", "12345", "09876", "poiuy", " lkjh", "  mnb" };
			int at = -1;
			for (int r = 0; r < 8 && at < 0; r++) for (int c = 0; c < 5; c++) if (rows[r][c] == *s && *s != ' ') at = r * 7 + c;
			if (at < 0) continue;
			if (at < 32) REG(0x06) = 1u << at; else REG(0x07) = 1u << (at - 32);
			usleep(8000); REG(0x06) = 0; REG(0x07) = 0; usleep(12000);   // (the clock runs 20 times as fast: 20 ms is 0.4 s to the firmware)
			continue;
		}
		}
		REG(0x0D) = bit; usleep(8000); REG(0x0D) = 0; usleep(*s == 'E' ? 400000 : 60000);
	}
	fflush(stdout);
	if (img) fclose(img);
	_exit(0);
}
