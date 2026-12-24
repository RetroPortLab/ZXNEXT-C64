// NEXTC64: disks for the 1541 (fw/d64.c)
#ifndef D64_H
#define D64_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {      // (the bench is C++)
#endif

// The disk file into the drive's part of the SRAM, as the bits are on the
// surface.  size: the file's.  Returns 0 if it isn't a D64 or a G64.
int  disk_load(uint32_t size);
// A half track of the SRAM (0-83) back into the file.  Returns the sectors
// written (a G64: the bytes).
int  disk_save_track(int half);
// every track that can be (after more than one was asked for at once)
void disk_save_all(void);
int  disk_is_g64(void);

// what it needs from whoever uses it (fw/main.c; the bench in sim/drive)
int      disk_file_read(uint32_t off, uint8_t *b, unsigned n);          // 1: all n read
int      disk_file_write(uint32_t off, const uint8_t *b, unsigned n);   // 1: written
void     disk_mem_at(uint32_t waddr);       // the SRAM's word address for the words that follow
void     disk_mem_put(uint16_t w);
uint16_t disk_mem_get(uint32_t waddr);

#define DISK_SRAM   0x020000u               // bytes; 0x2000 a half track
#define DISK_HALVES 84
#ifdef __cplusplus
}
#endif
#endif
