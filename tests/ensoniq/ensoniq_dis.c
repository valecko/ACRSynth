/*
 * ensoniq_dis.c – diagnostika: disassembler firmwaru VFX/SD-1 (Musashi m68kdasm.c).
 * ROM high = sudé bajty, low = liché, od adresy 0xc00000.
 *   ensoniq_dis <high.bin> <low.bin> <hex adresa> <počet instrukcí>
 * Spuštění: tests/ensoniq/run_ensoniq_dis.sh
 */
#include <stdio.h>
#include <stdlib.h>
#include "m68k.h"

static unsigned char rom[0x40000];
static unsigned rom_size;

static unsigned rd8(unsigned a)
{
	a -= 0xc00000;
	return a < rom_size ? rom[a] : 0;
}
unsigned int m68k_read_disassembler_8(unsigned int a) { return rd8(a); }
unsigned int m68k_read_disassembler_16(unsigned int a) { return rd8(a) << 8 | rd8(a + 1); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return m68k_read_disassembler_16(a) << 16 | m68k_read_disassembler_16(a + 2); }
/* m68kdasm.c references these through m68kcpu.h in some builds */
unsigned int m68k_read_memory_8(unsigned int a) { return rd8(a); }
unsigned int m68k_read_memory_16(unsigned int a) { return m68k_read_disassembler_16(a); }
unsigned int m68k_read_memory_32(unsigned int a) { return m68k_read_disassembler_32(a); }

int main(int argc, char **argv)
{
	if (argc < 5)
		return 1;
	FILE *h = fopen(argv[1], "rb"), *l = fopen(argv[2], "rb");
	if (!h || !l)
		return 1;
	unsigned n = 0;
	int ch, cl;
	while ((ch = fgetc(h)) != EOF && (cl = fgetc(l)) != EOF && n + 1 < sizeof(rom)) {
		rom[n++] = (unsigned char)ch;
		rom[n++] = (unsigned char)cl;
	}
	rom_size = n;
	unsigned pc = (unsigned)strtoul(argv[3], 0, 16);
	int count = atoi(argv[4]);
	char buf[256];
	for (int i = 0; i < count; i++) {
		unsigned len = m68k_disassemble(buf, pc, M68K_CPU_TYPE_68000);
		printf("%06x  %s\n", pc, buf);
		pc += len;
	}
	return 0;
}
