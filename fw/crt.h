// NEXTC64: cartridges (.crt files) (fw/crt.c)
#ifndef CRT_H
#define CRT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {      // (the bench is C++)
#endif

// The .crt file's ROMs into the cartridge's megabyte of the SRAM, and the
// core told what they are.  0: done.  CRT_NOT: not a .crt file; CRT_TYPE: a
// kind of cartridge the core hasn't got (crt_type() says which); CRT_BIG:
// more than 1 MB; CRT_READ: the file can't be read.
enum { CRT_OK, CRT_NOT, CRT_TYPE, CRT_BIG, CRT_READ };
int  crt_load(uint32_t size);
int  crt_type(void);             // the last file's type number
// no cartridge in the port (geo: a GeoRAM in it instead)
void crt_none(int geo);

// what it needs from whoever uses it (fw/main.c; the bench in sim/cart)
int  crt_file_read(uint32_t off, uint8_t *b, unsigned n);   // 1: all n read
void crt_mem_at(uint32_t waddr);    // the SRAM's word address for the words that follow
void crt_mem_put(uint16_t w);
void crt_reg(int which, uint32_t v);   // 1: the cartridge, 2: a CHIP packet (next/c64next_core.sv)

#define CRT_SRAM 0x100000u       // bytes; 1 MB
#define CRT_RAM  0x0F0000u       // a cartridge's own RAM, 64 KB
#ifdef __cplusplus
}
#endif
#endif
