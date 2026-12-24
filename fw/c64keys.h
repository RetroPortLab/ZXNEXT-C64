// NEXTC64: the PC's (and the Next's) keys to the C64 keyboard's matrix
#ifndef C64KEYS_H
#define C64KEYS_H
#include <stdint.h>
// how the symbol keys are read: 1 by the character on the PC key (the C64
// key, with or without SHIFT, that types it), 0 by the key's place
extern uint8_t kb_chars;
extern uint8_t kb_pc_us;       // the PC keyboard is a US one (else UK)
extern uint8_t kb_from_next;   // the key comes from the Next's own keyboard (its symbols are sent as a US PC's)
void c64_key(uint16_t k, int down);   // k: PS/2 set 2 code | 0x100 for E0
void c64_keys_clear(void);
extern uint8_t c64_cfg5;         // core_cfg5 [1] the cartridge's button, [2] tape PLAY, [4:3] .tap version, [5] new tape, [7:6] a REU; write CORE_CFG5 after a change
#endif
