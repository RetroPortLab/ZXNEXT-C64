// AmigaNext Pi memory: the program on the Next's Raspberry Pi Zero.
//
// Keeps 64 MB of the Pi's RAM and serves it to the AmigaNext AGA core as a
// memory board (Zorro III, or 4 MB of it as Zorro II) over the accelerator header's GPIO pins (see
// next/pi_bridge.v for the protocol):
//
//   GPIO 0-13 AD13:0, GPIO 26-27 AD15:14 (address bits 16:1, then data)
//   GPIO 16-20 A21:A17   GPIO 21-22 command (0 read, 1 low byte, 2 high
//   byte, 3 word)   GPIO 23 REQ in   GPIO 24 ACK out   GPIO 25 READY out
//   (GPIO 14/15 stay the Pi's serial console)
//
// The FPGA moves REQ once per step; this program does the step and copies
// REQ to ACK.  The pins carry 21 address bits (4 MB); the bits above them
// are a page, set by a read's address step followed by a step with command 3.
// A read's second step otherwise carries a stream number in the command
// pins (1 or 2): the address becomes that stream's, and this program keeps
// the AD pins and sends the stream's next word at each further step with
// command 1 or 2, until a step with command 0.  (Command 0 in the second
// step is a single read, as the first version of the link had.)
//
// Page steps (0.12.84, next/pi_bridge.v: the core keeps the pages it uses in
// its SRAM and asks for whole 4 KB pages): an address step with A21 (GPIO
// 20) set, then a step with command 3.  The address step's AD13:0 is the
// page (2048 words), AD15:14 the operation, A20:A17 (GPIO 16-19) how long to
// wait between pushed words:
//   1 page in:  the FPGA lets go of AD and moves REQ once; this program
//               drives AD and toggles ACK once per word without waiting:
//               2048 words, then the checksum; then a step in which it lets
//               go of AD.
//   2 page out: 2048 words and the checksum, a step each; then a report step
//               (this program drives 0: kept, 1: the checksum was wrong, not
//               kept), and a step in which it lets go of AD.
//   checksum = $4000 + page + the sum of the words, 16 bits.
//
// Three builds of the same loop:
//   PI_LINUX  a Linux program for NextPi.  The core's firmware types it into
//             NextPi's serial console (base64) and starts it; it maps the
//             GPIO block through /dev/gpiomem, puts itself in the
//             background and runs until the Pi is switched off.
//   (none)    bare metal for a Pi SD card of its own (kernel=piram.img).
//   HOSTTEST  inside the Verilator testbench, with the GPIO block modelled
//             in sim/main.cpp.
//
// GPL-3.0

#include <stdint.h>

#define PIN_REQ    23
#define PIN_ACK    24
#define PIN_READY  25
#ifndef PI_RAM_MB
#define PI_RAM_MB  64                          // a power of two; the pins carry 4 MB, the rest is pages
#endif
#define RAM_WORDS  (PI_RAM_MB * 512u * 1024)
#ifndef PI_PULSES
#define PI_PULSES  18                          // 18: page steps too (0.12.84, pi_bridge.v); 15: read streams and pages; 12: streams (4 MB used); 8: neither (for tests)
#endif

// AD bits 13:0 on GPIO 13:0, bits 15:14 on GPIO 27:26
#define AD_PINS    (0x00003FFFu | (3u << 26))
static inline uint32_t ad_from_pins(uint32_t l) { return (l & 0x3FFF) | ((l >> 12) & 0xC000); }
static inline uint32_t ad_to_pins(uint32_t d)   { return (d & 0x3FFF) | ((d & 0xC000) << 12); }

#if defined(HOSTTEST)
// sim/main.cpp: the model of the GPIO block (C linkage even when the
// testbench build compiles this file as C++)
#ifdef __cplusplus
extern "C" {
int piram_main(void);
#endif
extern uint32_t pi_gpio_lev(void);
extern void     pi_gpio_set(uint32_t mask);
extern void     pi_gpio_clr(uint32_t mask);
extern void     pi_gpio_fsel(int reg, uint32_t val);
extern uint32_t pi_gpio_fsel_get(int reg);
extern void     pi_sim_wait(int clocks);
extern uint16_t pi_ram[RAM_WORDS];
#ifdef __cplusplus
}
#endif
#define ram pi_ram
static inline uint32_t gpio_lev(void)               { return pi_gpio_lev(); }
static inline void     gpio_set(uint32_t m)         { pi_gpio_set(m); }
static inline void     gpio_clr(uint32_t m)         { pi_gpio_clr(m); }
static inline void     gpio_fsel(int r, uint32_t v) { pi_gpio_fsel(r, v); }
static inline uint32_t gpio_fsel_get(int r)         { return pi_gpio_fsel_get(r); }
static int  platform_init(void) { return 1; }
#define ENTRY piram_main

#else
// BCM2835 GPIO registers
#define GPFSEL(n)  gpio[(n)]
#define GPSET0     gpio[0x1C / 4]
#define GPCLR0     gpio[0x28 / 4]
#define GPLEV0     gpio[0x34 / 4]

#if defined(PI_LINUX)
// ---- Linux (NextPi) with raw system calls: no C library needed
static volatile uint32_t *gpio;
static uint16_t ram[RAM_WORDS];

static long sys6(long n, long a, long b, long c, long d, long e, long f)
{
	register long r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c;
	register long r3 __asm__("r3") = d, r4 __asm__("r4") = e, r5 __asm__("r5") = f;
	register long r7 __asm__("r7") = n;
	__asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r5), "r"(r7) : "memory");
	return r0;
}
#define SYS_exit_group   248
#define SYS_write        4
#define SYS_open         5
#define SYS_fork         2
#define SYS_setsid       66
#define SYS_setpriority  97
#define SYS_mlockall      152
#define SYS_sched_setscheduler 156
#define SCHED_FIFO       1
#define SYS_mmap2        192
#define O_RDWR_SYNC      (02 | 04010000)
#define PROT_RW          3
#define MAP_SHARED       1

static void say(const char *s)
{
	long n = 0;
	while (s[n]) n++;
	sys6(SYS_write, 1, (long)s, n, 0, 0, 0);
}

static int platform_init(void)
{
	long fd = sys6(SYS_open, (long)"/dev/gpiomem", O_RDWR_SYNC, 0, 0, 0, 0);
	long pg = 0;
	if (fd < 0) {   // older kernels: the whole of physical memory
		fd = sys6(SYS_open, (long)"/dev/mem", O_RDWR_SYNC, 0, 0, 0, 0);
		pg = 0x20200000 >> 12;
	}
	if (fd < 0) { say("anpiram: cannot open /dev/gpiomem\n"); return 0; }
	long p = sys6(SYS_mmap2, 0, 4096, PROT_RW, MAP_SHARED, fd, pg);
	if ((unsigned long)p >= (unsigned long)-4096) { say("anpiram: cannot map the GPIO\n"); return 0; }
	gpio = (volatile uint32_t *)p;
	// into the background: the console gets its prompt back
	long pid = sys6(SYS_fork, 0, 0, 0, 0, 0, 0);
	if (pid != 0) {
		if (pid > 0) say("anpiram: AmigaNext Pi memory running (64 MB)\n");
		return 0;
	}
	sys6(SYS_setsid, 0, 0, 0, 0, 0, 0);
	sys6(SYS_setpriority, 0 /* PRIO_PROCESS */, 0, -20, 0, 0, 0);
	sys6(SYS_mlockall, 3 /* MCL_CURRENT | MCL_FUTURE */, 0, 0, 0, 0, 0);   // never wait for a page
	// real-time: the system's own services (AlpineNext runs a web panel, a
	// tape player, file shares...) no longer take turns with this program;
	// Linux still keeps a small share of each second for itself
	static int prio = 50;
	sys6(SYS_sched_setscheduler, 0, SCHED_FIFO, (long)&prio, 0, 0, 0);
	return 1;
}

__attribute__((naked, noreturn)) void _start(void)
{
	__asm__ volatile(
		"bl  main\n"
		"mov r7, #248\n"          // exit_group(r0)
		"svc #0\n");
}
#define ENTRY main

#else
// ---- bare metal (BCM2835, MMU off: every access strongly ordered)
#define gpio ((volatile uint32_t *)0x20200000u)
#define ram  ((volatile uint16_t *)0x01000000u)   // 16 MB up: clear of this program and its stack
static int platform_init(void) { return 1; }
#define ENTRY main
#endif

static inline uint32_t gpio_lev(void)               { return GPLEV0; }
static inline void     gpio_set(uint32_t m)         { GPSET0 = m; }
static inline void     gpio_clr(uint32_t m)         { GPCLR0 = m; }
static inline void     gpio_fsel(int r, uint32_t v) { GPFSEL(r) = v; }
static inline uint32_t gpio_fsel_get(int r)         { return GPFSEL(r); }
#endif

// about 20 us or more between READY edges (one GPIO read is 50 ns or more)
static void pulse_delay(void)
{
#ifdef HOSTTEST
	pi_sim_wait(16);
#else
	for (int i = 0; i < 400; i++) (void)gpio_lev();
#endif
}

// function-select fields: 3 bits per pin, 000 input, 001 output
static uint32_t field_mask(uint32_t pins, int reg, uint32_t val)
{
	uint32_t v = 0;
	for (int p = reg * 10; p < reg * 10 + 10; p++)
		if (pins & (1u << p)) v |= val << (3 * (p % 10));
	return v;
}

static inline void ack(uint32_t level)
{
	if (level) gpio_set(1u << PIN_ACK); else gpio_clr(1u << PIN_ACK);
}

// wait for a new access (AD inputs): as wait_req, and while waiting long,
// put this program's pins back as they should be now and then, in case
// something else on the Pi changed them
static uint32_t idle_w[3];
static uint32_t wait_req_idle(uint32_t req)
{
	uint32_t l, n = 0;
	for (;;) {
		l = gpio_lev();
		if (((l >> PIN_REQ) & 1) == req) {
			if (++n == (1u << 20)) {
				n = 0;
				for (int r = 0; r < 3; r++) if (gpio_fsel_get(r) != idle_w[r]) gpio_fsel(r, idle_w[r]);
				gpio_set(1u << PIN_READY);
			}
			continue;
		}
		l = gpio_lev();
		if (((l >> PIN_REQ) & 1) != req) return l;
	}
}

// wait until REQ differs from req; return the pin levels then
static inline uint32_t wait_req(uint32_t req)
{
	// REQ must read changed twice running: a spike on the line while the
	// sixteen AD lines switch is not a step
	uint32_t l;
	for (;;) {
		l = gpio_lev();
		if (((l >> PIN_REQ) & 1) == req) continue;
		l = gpio_lev();
		if (((l >> PIN_REQ) & 1) != req) return l;
	}
}

// put a word on the AD pins (they are outputs, or about to be)
static inline void ad_put(uint32_t word)
{
	uint32_t d = ad_to_pins(word);
	gpio_clr(~d & AD_PINS);
	gpio_set(d);
}

// the words pushed are this far apart
static inline void push_gap(uint32_t n)
{
#ifdef HOSTTEST
	pi_sim_wait(2 + 2 * n);
#else
	for (uint32_t i = 0; i < n; i++) (void)gpio_lev();
#endif
}

static uint32_t in_w[3], ad_w[3];          // AD inputs, AD outputs

// a page step: the address step has been done (*req is REQ now); the
// command 3 step is to be acknowledged here
static void page_step(uint32_t a21, uint32_t *req)
{
	uint32_t op  = (a21 >> 14) & 3, pg = a21 & 0x3FFF, gap = (a21 >> 16) & 15;
	uint32_t sum = 0x4000 + pg;
	volatile uint16_t *pw = (volatile uint16_t *)&ram[(pg * 2048u) & (RAM_WORDS - 1)];
	uint32_t r = *req;
	ack(r);
	if (op == 1) {
		// page in: the FPGA lets go of AD and moves REQ; push
		wait_req(r); r ^= 1;
		for (int k = 0; k < 3; k++) gpio_fsel(k, ad_w[k]);
		uint32_t a = r ^ 1;                        // ACK as it is
		for (uint32_t i = 0; i < 2049; i++) {
			uint32_t v = i < 2048 ? pw[i] : (sum & 0xFFFF);
			sum += v;
			ad_put(v);
			push_gap(gap);
			a ^= 1; ack(a);                        // (2049 toggles: ACK = REQ at the end)
			push_gap(gap);
		}
		// the last step: let go of AD
		wait_req(r); r ^= 1;
		for (int k = 0; k < 3; k++) gpio_fsel(k, in_w[k]);
		ack(r);
	}
	else if (op == 2) {
		// page out: the words, a step each; kept only if the checksum is right
		static uint16_t buf[2048];
		uint32_t bad = 0;
		for (uint32_t i = 0; i < 2049; i++) {
			wait_req(r); r ^= 1;
			uint32_t v = ad_from_pins(gpio_lev());
			if (i < 2048) { buf[i] = v; sum += v; }
			else bad = ((sum & 0xFFFF) != v);
			ack(r);
		}
		if (!bad) for (uint32_t i = 0; i < 2048; i++) pw[i] = buf[i];
		// the report, then let go of AD
		wait_req(r); r ^= 1;
		ad_put(bad);
		for (int k = 0; k < 3; k++) gpio_fsel(k, ad_w[k]);
		(void)gpio_lev(); (void)gpio_lev();
		ack(r);
		wait_req(r); r ^= 1;
		for (int k = 0; k < 3; k++) gpio_fsel(k, in_w[k]);
		ack(r);
	}
	*req = r;
}

int ENTRY(void)
{
	if (!platform_init()) return 0;

	// The pins this program uses: AD, A, command, REQ as inputs; ACK and
	// READY as outputs.  Every other pin (the serial console on 14/15)
	// keeps its function.
	const uint32_t used = AD_PINS | (0x7Fu << 16) | (1u << PIN_REQ) | (1u << PIN_ACK) | (1u << PIN_READY);
	const uint32_t ctl  = (1u << PIN_ACK) | (1u << PIN_READY);
	for (int r = 0; r < 3; r++) {
		uint32_t keep = gpio_fsel_get(r) & ~field_mask(used, r, 7);
		in_w[r] = keep | field_mask(ctl, r, 1);              // AD inputs
		ad_w[r] = in_w[r] | field_mask(AD_PINS, r, 1);       // AD outputs (a read)
	}

	gpio_clr(ctl);
	for (int r = 0; r < 3; r++) { gpio_fsel(r, in_w[r]); idle_w[r] = in_w[r]; }

	for (uint32_t i = 0; i < RAM_WORDS; i++) ram[i] = 0;

	// start with ACK = REQ: nothing pending
	uint32_t req = (gpio_lev() >> PIN_REQ) & 1;
	ack(req);
	// announce: eighteen pulses on READY, then high (the FPGA arms on these,
	// not on the level, which the Pi's own system might drive; eighteen, not
	// eight, twelve or fifteen, says that this program knows read streams,
	// pages and page steps)
	for (int i = 0; i < PI_PULSES; i++) {
		gpio_set(1u << PIN_READY); pulse_delay();
		gpio_clr(1u << PIN_READY); pulse_delay();
	}
	gpio_set(1u << PIN_READY);

	uint32_t next[2] = { 0, 0 };                   // the two read streams' next addresses
	uint32_t page = 0;                             // the address bits above the pins' 21

	for (;;) {
		// step 1: address and command
		wait_req_idle(req); req ^= 1;
		uint32_t l   = gpio_lev();                 // read again: all pins settled
		uint32_t a21 = ad_from_pins(l) | (((l >> 16) & 0x1F) << 16);
		uint32_t a   = ((page << 21) | a21) & (RAM_WORDS - 1);
		uint32_t cmd = (l >> 21) & 3;
		ack(req);

		// step 2: the data (write), or the FPGA has let go of AD (read)
		wait_req(req); req ^= 1;
		if (cmd == 0) {
			uint32_t c = (gpio_lev() >> 21) & 3;   // 0 single read, 1 or 2 the stream this address is for, 3 it is the page
			if (c == 3 && (a21 & (1u << 20))) { page_step(a21, &req); continue; }
			if (c == 3) { page = a21; ack(req); continue; }
			if (c != 1 && c != 2) c = 0;
			ad_put(ram[a]);
			for (int r = 0; r < 3; r++) gpio_fsel(r, ad_w[r]);
			(void)gpio_lev(); (void)gpio_lev();    // the pins rise before ACK says so
			if (c) next[c - 1] = (a + 1) & (RAM_WORDS - 1);
			ack(req);
			// further steps: the next word of a stream, until command 0
			// (a single read: the one step that follows is the last)
			for (;;) {
				wait_req(req); req ^= 1;
				uint32_t n = (gpio_lev() >> 21) & 3;
				if (!c || (n != 1 && n != 2)) break;
				uint32_t *p = &next[n - 1];
				ad_put(ram[*p]);
				*p = (*p + 1) & (RAM_WORDS - 1);
				(void)gpio_lev(); (void)gpio_lev();
				ack(req);
			}
			// the FPGA has what it wants; let go of AD
			for (int r = 0; r < 3; r++) gpio_fsel(r, in_w[r]);
			ack(req);
		}
		else {
			uint32_t d = ad_from_pins(gpio_lev());
			if (cmd == 3)      ram[a] = d;
			else if (cmd == 1) ram[a] = (ram[a] & 0xFF00) | (d & 0x00FF);   // LDS: low byte
			else               ram[a] = (ram[a] & 0x00FF) | (d & 0xFF00);   // UDS: high byte
			ack(req);
		}
	}
	return 0;
}
