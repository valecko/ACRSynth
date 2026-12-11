// Diagnostika bootu firmwaru TG100 (jádro tg100_device bez CTG100Core): po 0,25 s
// vypisuje PC, nelegální instrukce, nemapované přístupy, stav přijímače MIDI (SCI2 RE),
// text LCD a počet znějících hlasů; potom zahraje notu a ukáže špičku výstupu.
// Spuštění: tests/tg100/build_boot_probe.sh
#include "synth/tg100/tg100emu.h"

#include <stdio.h>
#include <stdlib.h>
#include <vector>

using namespace TG100Emu;

static std::vector<u8> load(const char *path, size_t size)
{
	std::vector<u8> v(size);
	FILE *f = fopen(path, "rb");
	if (!f || fread(v.data(), 1, size, f) != size) {
		fprintf(stderr, "cannot read %s\n", path);
		exit(1);
	}
	fclose(f);
	return v;
}

int main(int argc, char **argv)
{
	const char *dir = argc > 1 ? argv[1] : "/rom";
	char p[512];
	snprintf(p, sizeof(p), "%s/xk731c0.ic4", dir);
	std::vector<u8> fw = load(p, tg100_device::FW_SIZE);
	snprintf(p, sizeof(p), "%s/xk992a0.ic6", dir);
	std::vector<u8> wave = load(p, tg100_device::WAVE_SIZE);

	static tg100_device dev(fw.data(), wave.data());
	dev.reset();

	const u64 step = tg100_device::CLOCK / 4;
	for (int i = 1; i <= 16; i++) {
		dev.run_until(step * i);
		dev.take_samples();
		printf("t=%5.2f s pc=%05x illegal=%d unmapped=%u last=%05x RE=%d voices=%u lcd='%s'\n",
			i * 0.25, dev.pc(), dev.illegal_hit() ? 1 : 0, dev.unmapped_accesses(), dev.last_unmapped(),
			dev.midi_sci().rx_enabled() ? 1 : 0, dev.gew().playing_voices(), dev.lcd_text());
	}

	const u8 on[] = { 0xC0, 80, 0x90, 69, 100 };
	for (u8 b : on)
		dev.midi_sci().queue_rx(b);
	s32 peak = 0;
	for (int i = 0; i < 20; i++) {
		dev.run_samples(2048);
		for (unsigned k = 0; k < 2 * dev.sample_count(); k++) {
			s32 v = abs(dev.samples()[k]);
			if (v > peak)
				peak = v;
		}
		dev.take_samples();
	}
	printf("note A4: voices=%u peak=%d overruns=%u illegal=%d unmapped=%u\n", dev.gew().playing_voices(), peak,
		dev.midi_sci().overruns(), dev.illegal_hit() ? 1 : 0, dev.unmapped_accesses());

	// ACRSynth diagnostika: kmitočet držené noty po 50 ms, v polovině přijde CC 1 = 127
	// (vibrato z modulačního kolečka)
	const double rate = tg100_device::sample_rate();
	// a po 3 s nová nota se stále zapnutou modulací
	for (int w = 0; w < 100; w++) {
		if (w == 20) {
			const u8 cc[] = { 0xB0, 1, 127 };
			for (u8 b : cc)
				dev.midi_sci().queue_rx(b);
		}
		if (w == 60) {
			const u8 again[] = { 0x80, 69, 64, 0x90, 69, 100 };
			for (u8 b : again)
				dev.midi_sci().queue_rx(b);
		}
		dev.run_samples(unsigned(rate / 20));
		const s32 *x = dev.samples();
		const unsigned n = dev.sample_count();
		double first = -1, last = -1;
		int rising = 0;
		for (unsigned k = 1; k < n; k++)
			if (x[2 * (k - 1)] < 0 && x[2 * k] >= 0) {
				const double a = x[2 * (k - 1)], b = x[2 * k];
				const double t = (k - 1) + a / (a - b);
				if (first < 0)
					first = t;
				last = t;
				rising++;
			}
		printf("%s%.2f", w % 10 ? " " : "\n  ", rising > 2 ? (rising - 1) * rate / (last - first) : 0.0);
		dev.take_samples();
	}
	printf("\n");
	printf("effect send peak %d, LDSP output peak %d, LDSP level %d, commands %u, program bytes %u\n", dev.send_peak(), dev.dsp_peak(), dev.ldsp().level(), dev.ldsp().commands(), dev.ldsp().program_bytes());
	return 0;
}
