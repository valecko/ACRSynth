//
// sscapecore.cpp
//
// ACRSynth: Ensoniq SoundScape S-2000 engine core (see sscapecore.h).
//
// The board part is adapted from 86Box src/sound/snd_sscape.c:
//
//   86Box    A hypervisor and IBM PC system emulator that specializes in
//            running old operating systems and software designed for IBM
//            PC systems and compatibles from 1981 through fairly recent
//            system designs based on the PCI bus.
//            Ensoniq Soundscape (ODIE-based, S-2000) emulation.
//            GPL-2.0-or-later, 86Box commit 397e850f.
//
// Changes for ACRSynth: no ISA bus, PIC, AD1848 codec, SoundBlaster / OPL-2
// emulation or game port; the host DMA reads from a memory buffer (firmware
// upload); the OBP runs a fixed number of cycles per OTTO sample; the host driver
// sequence (firmware upload, host commands, MPU-401) follows the Linux ALSA driver
// sound/isa/sscape.c (Chris Rankin, GPL-2.0-or-later).
//
// This file is part of ACRSynth (mt32-pi fork). GPL-2.0-or-later.
//

#include <cmath>
#include <cstring>
#include <new>

#include "synth/soundscape/sscapecore.h"

#include "m68k.h"

extern "C" {
#include "86box/snd_es5506.h"
}

namespace
{
	constexpr double ObpClock = 8000000.0; // 32 MHz / 4
	constexpr uint32_t OttoClock = 16000000; // 32 MHz / 2
	constexpr uint32_t DramWords = 0x10000;  // 4x 64K x 4 DRAM = 64K words
	constexpr uint32_t RomBytes = 0x200000;  // 2M x 8, on the high byte lane

	// Host indirect registers (ODIE)
	enum
	{
		GA_INTSTAT = 0,
		GA_INTENA = 1,
		GA_DMAA = 2,
		GA_DMAB = 3,
		GA_INTCFG = 4,
		GA_DMACFG = 5,
		GA_CDCFG = 6,
		GA_SMCFGA = 7,
		GA_SMCFGB = 8,
		GA_HMCTL = 9,
	};

	// Latched interrupt sources
	enum
	{
		LATCH_TIMER = 0x01,
		LATCH_DMAA = 0x02,
		LATCH_DMAB = 0x04,
		LATCH_MIDICLK = 0x08
	};

	// Ovladač ALSA: příkazy hostitelského portu a stavové bity
	constexpr uint8_t RxReady = 0x01;
	constexpr uint8_t TxReady = 0x02;
	constexpr uint8_t CmdAck = 0x80;
	constexpr uint8_t CmdSetMidiVol = 0x84;
	constexpr uint8_t CmdXxxMidiVol = 0x86;
	constexpr uint8_t CmdSetExtMidi = 0x8a;
	constexpr uint8_t Dma8Bit = 0x80;
	constexpr uint8_t HostDmaChannel = 1; // libovolný 8bitový kanál kromě 2 a 4

	// Výsledky čtení „ISA DMA“ (jako dma_channel_read v 86Boxu)
	constexpr int DmaNoData = -1;
	constexpr int DmaOver = 0x10000;

	const char* const GMProgramNames[CSoundScapeCore::ProgramCount] = {
		"Acoustic Grand", "Bright Acoustic", "Electric Grand", "Honky-tonk", "E.Piano 1", "E.Piano 2", "Harpsichord", "Clavi",
		"Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
		"Drawbar Organ", "Perc. Organ", "Rock Organ", "Church Organ", "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
		"Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar", "Muted Guitar", "Overdrive Guitar", "Distortion Gtr", "Gtr Harmonics",
		"Acoustic Bass", "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
		"Violin", "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Str.", "Orchestral Harp", "Timpani",
		"String Ens. 1", "String Ens. 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
		"Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
		"Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon", "Clarinet",
		"Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
		"Square Lead", "Saw Lead", "Calliope Lead", "Chiff Lead", "Charang Lead", "Voice Lead", "Fifths Lead", "Bass + Lead",
		"New Age Pad", "Warm Pad", "Polysynth Pad", "Choir Pad", "Bowed Pad", "Metallic Pad", "Halo Pad", "Sweep Pad",
		"Rain", "Soundtrack", "Crystal", "Atmosphere", "Brightness", "Goblins", "Echoes", "Sci-fi",
		"Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai",
		"Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
		"Gtr Fret Noise", "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause", "Gunshot",
	};
}

// ---------------------------------------------------------------------------
// Board state (sscape_t of 86Box without the ISA, codec and SoundBlaster parts)
// ---------------------------------------------------------------------------

struct CSoundScapeCore::TBoard
{
	// A host <-> OBP byte mailbox (MIDI emulation port or HOST port)
	struct TPort
	{
		uint8_t to_obp;
		uint8_t to_host;
		uint8_t obp_rx;  // host wrote, OBP has not read
		uint8_t host_rx; // OBP wrote, host has not read
		uint8_t is_cmd;  // last host byte went to the command register
		uint8_t host_ctrl;
		uint8_t obp_ctrl;
	};

	struct TDma
	{
		uint8_t ctrl;
		uint32_t addr;    // 23-bit word address in OTTO memory space
		uint8_t host_reg; // host GA_DMAx: channel select and width
		uint8_t active;
		uint8_t done;
		uint8_t stereo_phase;
		uint8_t byte_phase;
		uint16_t partial;
	};

	// host side
	uint8_t index;
	uint8_t regs[16];
	uint8_t his_latch; // HIS bits 4-6
	TPort port[2];

	// OBP side
	uint8_t int_ctrl;
	uint8_t latch;
	TDma dma[2];
	uint16_t midi_clock;
	uint8_t pwm[4];
	uint8_t adctl;
	uint8_t misc;
	uint8_t test;
	uint8_t latch3;

	// SoundBlaster mailbox: firmware vidí jen stav bez hostitele
	uint8_t sb_ctrl;

	// MIDI UART (externí MIDI desky; vstup se nepoužívá, výstup se zahodí)
	uint8_t uart_ctrl;
	uint8_t uart_reset;
	double uart_tx_busy;

	// memory
	uint16_t dram[DramWords];
	uint8_t* rom;

	// OTTO
	es5506_t otto;
	int otto_irq;
	int otto_rate;

	// OBP CPU
	int obp_running;
	int obp_needs_reset;
	double obp_cycles;
	int obp_ipl;

	// scheduling
	double tick_us;
	double timer_us;
	double midiclk_us;

	// Hostitelské DMA: data nahrávaného firmwaru
	const uint8_t* dma_data;
	size_t dma_size;
	size_t dma_pos;
};

bool CSoundScapeCore::s_bInstanceRunning = false;

namespace
{
	using TBoard = CSoundScapeCore::TBoard;
	using TPort = TBoard::TPort;
	using TDma = TBoard::TDma;

	// Deska pro Musashi (globální stav CPU, jen jedna instance)
	TBoard* s_pBoard = nullptr;

	void UpdateObpIrq(TBoard* dev);

	// --- Sound memory ------------------------------------------------------

	// Word address width of one memory device, from HMCA bits 4-6
	inline int DevShift(const TBoard* dev)
	{
		return 23 - ((dev->regs[GA_SMCFGA] >> 4) & 7);
	}

	uint16_t DevRead(TBoard* dev, int device, uint32_t off)
	{
		switch (device)
		{
			case 0:
				return dev->dram[off & (DramWords - 1)];
			case 1:
				// 8-bit ROM on D8-D15
				return dev->rom[off & (RomBytes - 1)] << 8;
			default:
				return 0xffff;
		}
	}

	void DevWrite(TBoard* dev, int device, uint32_t off, uint16_t val, uint16_t mask)
	{
		switch (device)
		{
			case 0:
				off &= (DramWords - 1);
				dev->dram[off] = (dev->dram[off] & ~mask) | (val & mask);
				break;
			case 3:
				// output latch on CAS3
				dev->latch3 = (mask & 0xff00) ? val >> 8 : val & 0xff;
				break;
			default:
				break;
		}
	}

	// OTTO memory space: 23-bit word address
	uint16_t MemRead(TBoard* dev, uint32_t addr)
	{
		const int shift = DevShift(dev);
		const uint32_t device = (addr & 0x7fffff) >> shift;

		if (device > 3)
			return 0xffff;
		return DevRead(dev, device, addr & ((1u << shift) - 1));
	}

	void MemWrite(TBoard* dev, uint32_t addr, uint16_t val, uint16_t mask)
	{
		const int shift = DevShift(dev);
		const uint32_t device = (addr & 0x7fffff) >> shift;

		if (device <= 3)
			DevWrite(dev, device, addr & ((1u << shift) - 1), val, mask);
	}

	uint16_t OttoReadSample(void* priv, int bank, uint32_t addr)
	{
		return MemRead(static_cast<TBoard*>(priv), (static_cast<uint32_t>(bank) << 21) | (addr & 0x1fffff));
	}

	void OttoIrq(void* priv, int state)
	{
		TBoard* dev = static_cast<TBoard*>(priv);
		dev->otto_irq = state;
		UpdateObpIrq(dev);
	}

	void OttoRate(void* priv, int rate)
	{
		TBoard* dev = static_cast<TBoard*>(priv);
		if (rate <= 0)
			return;
		dev->otto_rate = rate;
		dev->tick_us = 1000000.0 / rate;
	}

	// --- Mailbox ports -----------------------------------------------------

	inline int PortIsMpu(const TPort* p)
	{
		return (p->obp_ctrl & 0x18) == 0x10;
	}

	inline int PortHostReset(const TPort* p)
	{
		return !PortIsMpu(p) && ((p->host_ctrl & 3) == 3);
	}

	int PortHostIrq(const TPort* p)
	{
		if (PortIsMpu(p))
			return p->host_rx;
		if (PortHostReset(p))
			return 0;
		return ((p->host_ctrl & 0x80) && p->host_rx) || (((p->host_ctrl >> 5) & 3) == 1 && !p->obp_rx);
	}

	int PortObpIrq(const TPort* p)
	{
		return ((p->obp_ctrl & 0x80) && p->obp_rx) || ((p->obp_ctrl & 0x40) && !p->host_rx);
	}

	// reg is the port offset: 0 = control/status, 1 = data in MC6850 mode;
	// in MPU-401 mode the roles swap (0 = data, 1 = command/status)
	uint8_t PortHostRead(TBoard* dev, TPort* p, int reg)
	{
		const int mpu = PortIsMpu(p);
		const int data = mpu ? !reg : reg;
		uint8_t ret;

		if (data)
		{
			ret = p->to_host;
			p->host_rx = 0;
		}
		else if (mpu)
			ret = 0x3f | (p->obp_rx ? 0x40 : 0x00) | (p->host_rx ? 0x00 : 0x80);
		else
		{
			ret = (p->obp_ctrl & 0x08) ? 0x04 : 0x00;
			if (!PortHostReset(p))
			{
				if (p->host_rx)
					ret |= 0x01;
				if (!p->obp_rx)
					ret |= 0x02;
			}
			if (PortHostIrq(p))
				ret |= 0x80;
		}

		UpdateObpIrq(dev);
		return ret;
	}

	void PortHostWrite(TBoard* dev, TPort* p, int reg, uint8_t val)
	{
		const int mpu = PortIsMpu(p);
		const int data = mpu ? !reg : reg;

		if (data || mpu)
		{
			p->to_obp = val;
			p->obp_rx = 1;
			p->is_cmd = !data;
		}
		else
		{
			p->host_ctrl = val;
			if ((val & 3) == 3)
			{
				p->obp_rx = 0;
				p->host_rx = 0;
			}
		}

		UpdateObpIrq(dev);
	}

	uint8_t PortObpRead(TBoard* dev, TPort* p, int data)
	{
		uint8_t ret;

		if (data)
		{
			ret = p->to_obp;
			p->obp_rx = 0;
			UpdateObpIrq(dev);
			return ret;
		}

		ret = p->obp_ctrl & 0xd8;
		if (!PortHostReset(p))
		{
			ret |= 0x20;
			if (p->obp_rx)
				ret |= 0x01;
			if (!p->host_rx)
				ret |= 0x02;
		}
		if (p->is_cmd)
			ret |= 0x04;
		return ret;
	}

	void PortObpWrite(TBoard* dev, TPort* p, int data, uint8_t val)
	{
		if (data)
		{
			p->to_host = val;
			p->host_rx = 1;
		}
		else
		{
			p->obp_ctrl = val & 0xd8;
			if ((val & 0x18) == 0x18)
			{
				p->obp_rx = 0;
				p->host_rx = 0;
				p->is_cmd = 0;
			}
		}

		UpdateObpIrq(dev);
	}

	// --- Interrupts --------------------------------------------------------

	uint8_t His(const TBoard* dev)
	{
		uint8_t ret = dev->his_latch & 0x70;

		if (PortHostIrq(&dev->port[0]))
			ret |= 0x01;
		if (PortHostIrq(&dev->port[1]))
			ret |= 0x02;
		if (ret)
			ret |= 0x80;
		return ret;
	}

	struct TObpSource
	{
		int level;
		int vector;
	};

	// Highest priority first
	int ObpSources(TBoard* dev, TObpSource* out)
	{
		int n = 0;

		if ((dev->uart_ctrl & 0x40) && (dev->uart_tx_busy <= 0.0))
			out[n++] = {6, 0x47};
		if ((dev->int_ctrl & 0x08) && dev->otto_irq)
			out[n++] = {5, 0x46};
		if (PortObpIrq(&dev->port[1]))
			out[n++] = {4, 0x45};
		if (PortObpIrq(&dev->port[0]))
			out[n++] = {4, 0x44};
		if (dev->latch & LATCH_TIMER)
			out[n++] = {3, 0x43};
		if (dev->latch & (LATCH_DMAA | LATCH_DMAB))
			out[n++] = {2, 0x42};
		if (dev->latch & LATCH_MIDICLK)
			out[n++] = {1, 0x41};
		// SoundBlaster: hostitel nic neposílá, jen „výstup prázdný“
		if (dev->sb_ctrl & 0x40)
			out[n++] = {1, 0x40};

		return n;
	}

	void UpdateObpIrq(TBoard* dev)
	{
		TObpSource src[8];
		const int n = ObpSources(dev, src);
		int ipl = 0;

		for (int i = 0; i < n; i++)
			if (src[i].level > ipl)
				ipl = src[i].level;

		if (ipl != dev->obp_ipl)
		{
			dev->obp_ipl = ipl;
			if (dev == s_pBoard)
				m68k_set_irq(ipl);
		}
	}

	// --- DMA ---------------------------------------------------------------

	inline int DmaHostChannel(const TDma* d)
	{
		const int ch = (d->host_reg >> 4) & 7;
		return ((ch == 2) || (ch == 4)) ? -1 : ch;
	}

	void DmaTrigger(TDma* d)
	{
		const int mode = d->ctrl & 3;

		d->done = 0;
		d->stereo_phase = 0;
		d->byte_phase = 0;
		d->active = ((mode == 1) || (mode == 2)) && !(d->ctrl & 0x80);
	}

	void DmaFinish(TBoard* dev, int n)
	{
		TDma* d = &dev->dma[n];

		d->active = 0;
		d->done = 1;

		if (dev->int_ctrl & (0x20 << n))
			dev->latch |= (n ? LATCH_DMAB : LATCH_DMAA);
		if (dev->regs[GA_INTENA] & (0x10 << n))
			dev->his_latch |= (0x10 << n);

		UpdateObpIrq(dev);
	}

	// Hostitelský kanál DMA: bajty nahrávaného firmwaru, DmaOver u posledního
	int DmaChannelRead(TBoard* dev)
	{
		if (!dev->dma_data || dev->dma_pos >= dev->dma_size)
			return DmaNoData;
		const int r = dev->dma_data[dev->dma_pos++];
		return dev->dma_pos == dev->dma_size ? (r | DmaOver) : r;
	}

	// Move one sample and report whether DMA can continue this tick. Jen směr
	// hostitel -> deska (nahrání firmwaru); čtení do hostitele se zahodí.
	int DmaStep(TBoard* dev, int n)
	{
		TDma* d = &dev->dma[n];
		const int ch = DmaHostChannel(d);
		const int size = (d->ctrl >> 4) & 3;
		const int pcm = (d->ctrl & 3) == 2;
		const int stereo = (d->ctrl & 0x08) && pcm;
		const int out = d->ctrl & 0x04;
		const int bytes = (size >= 2) ? 1 : 2;
		// the right channel goes to the next 4K-word buffer
		const uint32_t addr = (stereo && d->stereo_phase) ? ((d->addr + 0x1000) & 0x7fffff) : d->addr;
		int tc = 0;
		int r;

		if (ch < 0)
			return 0;

		if (!out)
		{
			while (d->byte_phase < bytes)
			{
				r = DmaChannelRead(dev);
				if (r == DmaNoData)
					return 0;
				if (!pcm && (r & DmaOver))
					tc = 1;
				if (bytes == 1)
					d->partial = (r & 0xff) << 8;
				else if (d->byte_phase == 0)
					d->partial = r & 0xff;
				else
					d->partial |= (r & 0xff) << 8;
				d->byte_phase++;
				if (tc)
					break;
			}
			d->byte_phase = 0;
			uint16_t word = d->partial;

			if (size == 1)
				word &= 0xfff0;
			if ((d->ctrl & 0x40) && (size != 3))
				word ^= 0x8000;

			MemWrite(dev, addr, word, 0xffff);
		}
		else
			return 0;

		if (stereo && !d->stereo_phase)
		{
			d->stereo_phase = 1;
			return 1;
		}
		d->stereo_phase = 0;

		if (pcm)
		{
			const uint32_t next = d->addr + 1;

			// 4K-word circular buffer, halting at each 2K-word half
			d->addr = (d->addr & 0x7ff000) | (next & 0xfff);
			if (!(next & 0x7ff))
				tc = 1;
		}
		else
			d->addr = (d->addr + 1) & 0x7fffff;

		if (tc)
		{
			DmaFinish(dev, n);
			return 0;
		}

		// HALT lets the sample (or stereo pair) in progress finish
		if (d->ctrl & 0x80)
			d->active = 0;
		return d->active;
	}

	void DmaReset(TBoard* dev)
	{
		for (int n = 0; n < 2; n++)
		{
			dev->dma[n].ctrl = 0x01; // 16-bit normal in
			dev->dma[n].addr = 0;
			dev->dma[n].active = 0;
			dev->dma[n].done = 0;
			dev->dma[n].stereo_phase = 0;
			dev->dma[n].byte_phase = 0;
		}
	}

	// --- ODIE registers seen by the OBP -----------------------------------

	uint8_t DmaStatus(const TBoard* dev, int n)
	{
		const TDma* d = &dev->dma[n];
		uint8_t ret = d->done ? 0x01 : 0x00;

		if (!n && ((dev->regs[GA_HMCTL] & 0xc0) == 0x80))
			ret |= 0x04;
		if (d->host_reg & 0x80)
			ret |= 0x08;
		if (d->active)
			ret |= 0x10;
		return ret;
	}

	void SetIntCtrl(TBoard* dev, uint8_t val)
	{
		dev->int_ctrl = val & 0xf8;
		if (!(val & 0x10))
			dev->latch &= ~LATCH_TIMER;
		if (!(val & 0x20))
			dev->latch &= ~LATCH_DMAA;
		if (!(val & 0x40))
			dev->latch &= ~LATCH_DMAB;
		if (!(val & 0x80))
			dev->latch &= ~LATCH_MIDICLK;
		UpdateObpIrq(dev);
	}

	uint8_t UartCtrlRead(const TBoard* dev)
	{
		uint8_t ret = dev->uart_ctrl & 0xc0;

		if (!dev->uart_reset)
		{
			ret |= 0x20;
			if (dev->uart_tx_busy <= 0.0)
				ret |= 0x02;
		}
		return ret;
	}

	uint8_t OdieRead(TBoard* dev, uint8_t reg)
	{
		uint8_t ret = 0xff;

		switch (reg & 0x1f)
		{
			case 0x00:
			case 0x01:
				ret = PortObpRead(dev, &dev->port[0], reg & 1);
				break;
			case 0x02:
			case 0x03:
				ret = PortObpRead(dev, &dev->port[1], reg & 1);
				break;
			case 0x04:
				ret = UartCtrlRead(dev);
				break;
			case 0x05:
				ret = 0;
				break;
			case 0x06:
				ret = dev->int_ctrl;
				break;
			case 0x07:
				ret = 0;
				if ((dev->uart_ctrl & 0x40) && (dev->uart_tx_busy <= 0.0))
					ret |= 0x01;
				if (dev->otto_irq)
					ret |= 0x02;
				if (PortObpIrq(&dev->port[1]))
					ret |= 0x04;
				if (PortObpIrq(&dev->port[0]))
					ret |= 0x08;
				if (dev->latch & LATCH_TIMER)
					ret |= 0x10;
				if (dev->latch & LATCH_DMAA)
					ret |= 0x20;
				if (dev->latch & LATCH_DMAB)
					ret |= 0x40;
				if ((dev->latch & LATCH_MIDICLK) || (dev->sb_ctrl & 0x40))
					ret |= 0x80;
				break;
			case 0x08:
				ret = dev->dma[0].ctrl;
				break;
			case 0x09:
				ret = DmaStatus(dev, 0);
				break;
			case 0x0a:
				ret = 0;
				break;
			case 0x0b:
				ret = (dev->dma[0].addr >> 16) & 0x7f;
				break;
			case 0x0c:
				ret = (dev->dma[0].addr >> 8) & 0xff;
				break;
			case 0x0d:
				ret = dev->dma[0].addr & 0xff;
				break;
			case 0x0e:
				ret = dev->dma[1].ctrl;
				break;
			case 0x0f:
				ret = DmaStatus(dev, 1);
				break;
			case 0x10:
				ret = 0;
				break;
			case 0x11:
				ret = (dev->dma[1].addr >> 16) & 0x7f;
				break;
			case 0x12:
				ret = (dev->dma[1].addr >> 8) & 0xff;
				break;
			case 0x13:
				ret = dev->dma[1].addr & 0xff;
				break;
			case 0x14:
				ret = (dev->midi_clock >> 8) & 0x0f;
				break;
			case 0x15:
				ret = dev->midi_clock & 0xff;
				break;
			case 0x16:
			case 0x17:
			case 0x18:
			case 0x19:
				ret = dev->pwm[reg - 0x16];
				break;
			case 0x1a:
				ret = dev->adctl;
				break;
			case 0x1b:
				ret = dev->misc;
				break;
			case 0x1c:
				ret = dev->regs[GA_SMCFGA] & 0x7f;
				break;
			case 0x1d:
				ret = dev->test;
				break;
			case 0x1e:
				// SoundBlaster: nic přijato, výstup prázdný
				ret = (dev->sb_ctrl & 0xc8) | 0x02;
				break;
			case 0x1f:
				ret = 0;
				break;
			default:
				break;
		}

		return ret;
	}

	void OdieWrite(TBoard* dev, uint8_t reg, uint8_t val)
	{
		switch (reg & 0x1f)
		{
			case 0x00:
			case 0x01:
				PortObpWrite(dev, &dev->port[0], reg & 1, val);
				break;
			case 0x02:
			case 0x03:
				PortObpWrite(dev, &dev->port[1], reg & 1, val);
				break;
			case 0x04:
				dev->uart_ctrl = val & 0xc0;
				dev->uart_reset = ((val & 0x18) == 0x18);
				UpdateObpIrq(dev);
				break;
			case 0x05:
				// MIDI OUT desky: bajt se zahodí, jen časování vysílače
				if (!dev->uart_reset)
				{
					dev->uart_tx_busy = 320.0; // 10 bits at 31250 baud
					UpdateObpIrq(dev);
				}
				break;
			case 0x06:
				SetIntCtrl(dev, val);
				break;
			case 0x08:
			case 0x0e:
			{
				TDma* d = &dev->dma[reg == 0x0e];

				d->ctrl = val;
				if (!(val & 3))
				{
					d->active = 0;
					d->done = 0;
				}
				break;
			}
			case 0x09:
			case 0x0f:
			{
				const int n = reg == 0x0f;

				DmaTrigger(&dev->dma[n]);
				// The OBP can write HALT before its current CPU slice ends.
				// Start the first transfer before processing that write.
				if (dev->dma[n].active)
					DmaStep(dev, n);
				break;
			}
			case 0x0b:
				dev->dma[0].addr = (dev->dma[0].addr & 0x00ffff) | ((val & 0x7f) << 16);
				break;
			case 0x0c:
				dev->dma[0].addr = (dev->dma[0].addr & 0x7f00ff) | (val << 8);
				break;
			case 0x0d:
				dev->dma[0].addr = (dev->dma[0].addr & 0x7fff00) | val;
				break;
			case 0x11:
				dev->dma[1].addr = (dev->dma[1].addr & 0x00ffff) | ((val & 0x7f) << 16);
				break;
			case 0x12:
				dev->dma[1].addr = (dev->dma[1].addr & 0x7f00ff) | (val << 8);
				break;
			case 0x13:
				dev->dma[1].addr = (dev->dma[1].addr & 0x7fff00) | val;
				break;
			case 0x14:
				dev->midi_clock = (dev->midi_clock & 0x00ff) | ((val & 0x0f) << 8);
				break;
			case 0x15:
				dev->midi_clock = (dev->midi_clock & 0x0f00) | val;
				break;
			case 0x16:
			case 0x17:
			case 0x18:
			case 0x19:
				dev->pwm[reg - 0x16] = val;
				break;
			case 0x1a:
				dev->adctl = val;
				break;
			case 0x1b:
				dev->misc = val;
				break;
			case 0x1d:
				dev->test = val;
				break;
			case 0x1e:
				dev->sb_ctrl = val & 0xc8;
				UpdateObpIrq(dev);
				break;
			default:
				break;
		}
	}

	// --- OBP bus -----------------------------------------------------------

	uint8_t ObpRead8(TBoard* dev, uint32_t a)
	{
		a &= 0xffffff;

		switch (a >> 22)
		{
			case 0:
			{
				const uint16_t w = DevRead(dev, 0, (a >> 1) & 0x1fffff);
				return (a & 1) ? (w & 0xff) : (w >> 8);
			}
			case 1:
			{
				const uint16_t w = MemRead(dev, ((dev->misc & 3) << 21) | ((a >> 1) & 0x1fffff));
				return (a & 1) ? (w & 0xff) : (w >> 8);
			}
			case 2:
				if (a < 0xa00000)
					return (a & 1) ? es5506_read(&dev->otto, (a >> 1) & 0x3f) : 0xff;
				return OdieRead(dev, a & 0x1f);
			default:
			{
				const uint16_t w = DevRead(dev, (dev->misc >> 2) & 3, (a >> 1) & 0x1fffff);
				return (a & 1) ? (w & 0xff) : (w >> 8);
			}
		}
	}

	uint16_t ObpRead16(TBoard* dev, uint32_t a)
	{
		a &= 0xfffffe;

		switch (a >> 22)
		{
			case 0:
				return DevRead(dev, 0, (a >> 1) & 0x1fffff);
			case 1:
				return MemRead(dev, ((dev->misc & 3) << 21) | ((a >> 1) & 0x1fffff));
			case 2:
				return (ObpRead8(dev, a) << 8) | ObpRead8(dev, a + 1);
			default:
				return DevRead(dev, (dev->misc >> 2) & 3, (a >> 1) & 0x1fffff);
		}
	}

	void ObpWrite16Mask(TBoard* dev, uint32_t a, uint16_t val, uint16_t mask)
	{
		a &= 0xfffffe;

		switch (a >> 22)
		{
			case 0:
				DevWrite(dev, 0, (a >> 1) & 0x1fffff, val, mask);
				break;
			case 1:
				MemWrite(dev, ((dev->misc & 3) << 21) | ((a >> 1) & 0x1fffff), val, mask);
				break;
			case 2:
				if (a < 0xa00000)
				{
					if (mask & 0x00ff)
						es5506_write(&dev->otto, (a >> 1) & 0x3f, val & 0xff);
				}
				else
				{
					if (mask & 0xff00)
						OdieWrite(dev, a & 0x1f, val >> 8);
					if (mask & 0x00ff)
						OdieWrite(dev, (a + 1) & 0x1f, val & 0xff);
				}
				break;
			default:
				DevWrite(dev, (dev->misc >> 2) & 3, (a >> 1) & 0x1fffff, val, mask);
				break;
		}
	}

	// --- Subsystem control -------------------------------------------------

	void SubsystemReset(TBoard* dev)
	{
		for (int i = 0; i < 2; i++)
		{
			dev->port[i].obp_rx = 0;
			dev->port[i].host_rx = 0;
			dev->port[i].is_cmd = 0;
			dev->port[i].obp_ctrl = 0;
		}

		DmaReset(dev);

		dev->int_ctrl = 0;
		dev->latch = 0;
		dev->midi_clock = 0;
		dev->adctl = 0;
		dev->misc = 0;
		dev->test = 0;
		dev->uart_ctrl = 0;
		dev->uart_reset = 0;
		dev->sb_ctrl = 0;
		memset(dev->pwm, 0, sizeof(dev->pwm));

		es5506_reset(&dev->otto);
		dev->otto_irq = 0;

		dev->obp_running = 0;
		dev->obp_needs_reset = 1;
		dev->obp_cycles = 0.0;

		UpdateObpIrq(dev);
	}

	void WriteHmc(TBoard* dev, uint8_t val)
	{
		const uint8_t mode = (val >> 6) & 3;

		dev->regs[GA_HMCTL] = val;
		if (mode == 0)
		{
			SubsystemReset(dev);
			return;
		}

		dev->obp_running = mode & 1;
		if (dev->obp_running && dev->obp_needs_reset)
		{
			dev->obp_needs_reset = 0;
			dev->obp_cycles = 0.0;
			m68k_pulse_reset();
		}
	}

	// --- Host I/O (porty BASE+0..5) ---------------------------------------

	uint8_t IndirectRead(TBoard* dev, uint8_t idx)
	{
		switch (idx)
		{
			case GA_INTSTAT:
				return His(dev);
			case GA_INTENA:
				return dev->regs[GA_INTENA] & 0xf0;
			case GA_DMAA:
			case GA_DMAB:
			{
				const TDma* d = &dev->dma[idx - GA_DMAA];
				uint8_t ret = (d->host_reg & 0xf0) | (d->done ? 0x01 : 0x00);

				if ((idx == GA_DMAA) && ((dev->regs[GA_HMCTL] & 0xc0) == 0x80))
					ret |= 0x04;
				if (d->active)
					ret |= 0x08;
				return ret;
			}
			case GA_DMACFG:
				return dev->regs[GA_DMACFG] & 0xf0;
			default:
				if (idx <= GA_HMCTL)
					return dev->regs[idx];
				return idx;
		}
	}

	void IndirectWrite(TBoard* dev, uint8_t idx, uint8_t val)
	{
		switch (idx)
		{
			case GA_INTENA:
				dev->regs[GA_INTENA] = val & 0xf0;
				dev->his_latch &= val & 0x70;
				break;
			case GA_DMAA:
			case GA_DMAB:
			{
				TDma* d = &dev->dma[idx - GA_DMAA];
				const uint8_t old = dev->regs[idx];

				dev->regs[idx] = val;
				d->host_reg = val & 0xf0;
				if ((val & 1) && !(old & 1))
					DmaTrigger(d);
				break;
			}
			case GA_INTCFG:
			case GA_DMACFG:
			case GA_SMCFGA:
			case GA_SMCFGB:
			case GA_CDCFG:
				dev->regs[idx] = val;
				break;
			case GA_HMCTL:
				WriteHmc(dev, val);
				break;
			default:
				break;
		}
	}
}

// ---------------------------------------------------------------------------
// Musashi callbacks (C linkage, see m68k.h / m68kconf.h of 86Box)
// ---------------------------------------------------------------------------

extern "C" {

int sscape_m68k_int_ack(int level)
{
	TBoard* dev = s_pBoard;
	TObpSource src[8];

	if (!dev)
		return M68K_INT_ACK_SPURIOUS;

	const int n = ObpSources(dev, src);
	for (int i = 0; i < n; i++)
		if (src[i].level == level)
			return src[i].vector;

	return M68K_INT_ACK_SPURIOUS;
}

unsigned int m68k_read_memory_8(unsigned int address)
{
	return s_pBoard ? ObpRead8(s_pBoard, address) : 0xff;
}

unsigned int m68k_read_memory_16(unsigned int address)
{
	return s_pBoard ? ObpRead16(s_pBoard, address) : 0xffff;
}

unsigned int m68k_read_memory_32(unsigned int address)
{
	if (!s_pBoard)
		return 0xffffffff;
	return (static_cast<unsigned>(ObpRead16(s_pBoard, address)) << 16) | ObpRead16(s_pBoard, address + 2);
}

void m68k_write_memory_8(unsigned int address, unsigned int value)
{
	if (s_pBoard)
		ObpWrite16Mask(s_pBoard, address, (value & 0xff) * 0x0101, (address & 1) ? 0x00ff : 0xff00);
}

void m68k_write_memory_16(unsigned int address, unsigned int value)
{
	if (s_pBoard)
		ObpWrite16Mask(s_pBoard, address, value, 0xffff);
}

void m68k_write_memory_32(unsigned int address, unsigned int value)
{
	if (s_pBoard)
	{
		ObpWrite16Mask(s_pBoard, address, value >> 16, 0xffff);
		ObpWrite16Mask(s_pBoard, address + 2, value & 0xffff, 0xffff);
	}
}

unsigned int m68k_read_disassembler_8(unsigned int address)
{
	return m68k_read_memory_8(address);
}

unsigned int m68k_read_disassembler_16(unsigned int address)
{
	return m68k_read_memory_16(address);
}

unsigned int m68k_read_disassembler_32(unsigned int address)
{
	return m68k_read_memory_32(address);
}

}

// ---------------------------------------------------------------------------
// CSoundScapeCore
// ---------------------------------------------------------------------------

const char* CSoundScapeCore::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? GMProgramNames[nProgram] : "";
}

const char* CSoundScapeCore::GetStartError(TStartResult Result)
{
	switch (Result)
	{
		case TStartResult::OK: return "OK";
		case TStartResult::Busy: return "another SoundScape instance is running";
		case TStartResult::BadRom: return "sample ROM missing or not 2 MB";
		case TStartResult::NoCode: return "on-board processor code (sndscape.co?) missing";
		case TStartResult::NoBootAck: return "no response from the on-board processor after upload";
		case TStartResult::NoVersion: return "bootblock did not report a code version";
		case TStartResult::NoMPU: return "MPU-401 port not ready";
	}
	return "?";
}

CSoundScapeCore::CSoundScapeCore(unsigned nOutputSampleRate)
	: m_bRunning(false),
	  m_pBoard(nullptr),
	  m_nOutputSampleRate(nOutputSampleRate),
	  m_nOttoRate(0),
	  m_nTicks(0),
	  m_nCodeVersion(-1),
	  m_nCodeFile(-1),
	  m_bHostCommandsOK(false),
	  m_bMPUAck(false),
	  m_nPhase(0.0),
	  m_Prev{},
	  m_Next{},
	  m_MIDIQueue{},
	  m_nMIDIRead(0),
	  m_nMIDIWrite(0)
{
}

CSoundScapeCore::~CSoundScapeCore()
{
	Stop();
}

unsigned CSoundScapeCore::GetActiveVoices() const
{
	return m_pBoard ? m_pBoard->otto.active_voices + 1u : 0u;
}

unsigned CSoundScapeCore::GetPlayingVoices() const
{
	if (!m_pBoard)
		return 0;
	unsigned nCount = 0;
	for (unsigned i = 0; i <= m_pBoard->otto.active_voices && i < 32; ++i)
	{
		// Firmware nechává běžet všechny hlasy, ticho = nulová hlasitost
		const es5506_voice_t& Voice = m_pBoard->otto.voice[i];
		nCount += (Voice.control & 0x0003) == 0 && (Voice.lvol | Voice.rvol) != 0; // bez CONTROL_STOP1/0
	}
	return nCount;
}

void CSoundScapeCore::Stop()
{
	if (!m_pBoard)
		return;

	if (s_pBoard == m_pBoard)
		s_pBoard = nullptr;
	delete[] m_pBoard->rom;
	delete m_pBoard;
	m_pBoard = nullptr;

	// Deska patří této instanci (Start ji alokuje jen při volném Musashi)
	s_bInstanceRunning = false;
	m_bRunning = false;
}

// Porty desky z pohledu hostitele: 0/1 port MIDI (MPU-401), 2/3 hostitelský port,
// 4/5 adresa / data nepřímých registrů ODIE
uint8_t CSoundScapeCore::HostIn(unsigned nPort)
{
	TBoard* dev = m_pBoard;
	switch (nPort)
	{
		case 0:
		case 1:
			return PortHostRead(dev, &dev->port[0], nPort & 1);
		case 2:
		case 3:
			return PortHostRead(dev, &dev->port[1], nPort & 1);
		case 4:
			return dev->index & 0x0f;
		case 5:
			return IndirectRead(dev, dev->index);
		default:
			return 0xff;
	}
}

void CSoundScapeCore::HostOut(unsigned nPort, uint8_t nValue)
{
	TBoard* dev = m_pBoard;
	switch (nPort)
	{
		case 0:
		case 1:
			PortHostWrite(dev, &dev->port[0], nPort & 1, nValue);
			break;
		case 2:
		case 3:
			PortHostWrite(dev, &dev->port[1], nPort & 1, nValue);
			break;
		case 4:
			dev->index = nValue & 0x0f;
			break;
		case 5:
			IndirectWrite(dev, dev->index, nValue);
			break;
		default:
			break;
	}
}

// host_read_ctrl_unsafe (ALSA): bajt z hostitelského portu, mezi dotazy běží deska
int CSoundScapeCore::HostRead(unsigned nTimeoutTicks)
{
	for (;;)
	{
		if (HostIn(2) & RxReady)
			return HostIn(3);
		if (!nTimeoutTicks)
			return -1;
		Tick();
		--nTimeoutTicks;
	}
}

bool CSoundScapeCore::HostWrite(uint8_t nValue, unsigned nTimeoutTicks)
{
	for (;;)
	{
		if (HostIn(2) & TxReady)
		{
			HostOut(3, nValue);
			return true;
		}
		if (!nTimeoutTicks)
			return false;
		Tick();
		--nTimeoutTicks;
	}
}

// upload_dma_data (ALSA): reset, nahrání přes DMA A, start procesoru a čekání
// na potvrzení 0xFE / 0xFF a 0xFE
bool CSoundScapeCore::UploadDMA(const uint8_t* pData, size_t nSize)
{
	TBoard* dev = m_pBoard;
	const unsigned nTicksPerMs = m_pBoard->otto_rate / 1000 + 1;

	WriteODIE(GA_HMCTL, ReadODIE(GA_HMCTL) & 0x3f);
	WriteODIE(GA_DMAA, (HostDmaChannel << 4) | Dma8Bit);
	WriteODIE(GA_DMAB, 0x20);
	WriteODIE(GA_HMCTL, ReadODIE(GA_HMCTL) | 0x80);

	dev->dma_data = pData;
	dev->dma_size = nSize;
	dev->dma_pos = 0;
	WriteODIE(GA_DMAA, ReadODIE(GA_DMAA) | 0x01);
	WriteODIE(GA_DMAA, ReadODIE(GA_DMAA) & 0xfe);

	// DMA přenese až 16 slov za vzorek; rezerva 0,5 s
	unsigned nTimeout = static_cast<unsigned>(nSize / 32) + 500 * nTicksPerMs;
	while (!(ReadODIE(GA_DMAA) & 0x01) && nTimeout)
	{
		Tick();
		--nTimeout;
	}
	const bool bDone = (ReadODIE(GA_DMAA) & 0x01) != 0;
	dev->dma_data = nullptr;
	if (!bDone)
		return false;

	HostOut(2, 0x00); // host mode
	HostOut(0, 0x00);
	WriteODIE(GA_HMCTL, ReadODIE(GA_HMCTL) | 0x40);

	// obp_startup_ack (0xFE nebo 0xFF) a host_startup_ack (0xFE), každé do 5 s
	bool bAck = false;
	for (unsigned nMs = 0; nMs < 5000 && !bAck; nMs += 10)
	{
		const int x = HostRead(10 * nTicksPerMs);
		bAck = x == 0xfe || x == 0xff;
	}
	if (!bAck)
		return false;

	bAck = false;
	for (unsigned nMs = 0; nMs < 5000 && !bAck; nMs += 10)
		bAck = HostRead(10 * nTicksPerMs) == 0xfe;
	if (!bAck)
		return false;

	WriteODIE(GA_DMAA, 0x70);
	return true;
}

bool CSoundScapeCore::MPUCommand(uint8_t nCommand)
{
	const unsigned nTicksPerMs = m_pBoard->otto_rate / 1000 + 1;

	// Příkaz do portu 1, až je vstup volný; odpověď 0xFE (ACK) na datovém portu 0
	unsigned nTimeout = 50 * nTicksPerMs;
	while ((HostIn(1) & 0x40) && nTimeout--)
		Tick();
	HostOut(1, nCommand);

	for (nTimeout = 50 * nTicksPerMs; nTimeout; --nTimeout)
	{
		if (!(HostIn(1) & 0x80) && HostIn(0) == 0xfe)
			return true;
		Tick();
	}
	return false;
}

CSoundScapeCore::TStartResult CSoundScapeCore::Start(const uint8_t* pRom, size_t nRomSize, const uint8_t* pBoot,
                                                     size_t nBootSize, const uint8_t* const pCodes[CodeFileCount],
                                                     const size_t nCodeSizes[CodeFileCount])
{
	Stop();

	if (s_bInstanceRunning)
		return TStartResult::Busy;
	if (!pRom || nRomSize != RomSize)
		return TStartResult::BadRom;

	bool bAnyCode = false;
	for (size_t i = 0; i < CodeFileCount; ++i)
		bAnyCode |= pCodes[i] && nCodeSizes[i];
	if (!bAnyCode)
		return TStartResult::NoCode;

	m_pBoard = new (std::nothrow) TBoard();
	if (!m_pBoard)
		return TStartResult::BadRom;
	m_pBoard->rom = new (std::nothrow) uint8_t[RomBytes];
	if (!m_pBoard->rom)
	{
		delete m_pBoard;
		m_pBoard = nullptr;
		return TStartResult::BadRom;
	}
	memcpy(m_pBoard->rom, pRom, RomBytes);

	s_bInstanceRunning = true;
	s_pBoard = m_pBoard;
	TBoard* dev = m_pBoard;

	m68k_init();
	m68k_set_cpu_type(M68K_CPU_TYPE_68000);

	dev->otto.read_sample = OttoReadSample;
	dev->otto.irq_cb = OttoIrq;
	dev->otto.rate_cb = OttoRate;
	dev->otto.priv = dev;
	es5506_init(&dev->otto, OttoClock, 1);
	if (dev->otto_rate <= 0)
		OttoRate(dev, dev->otto.sample_rate);

	SubsystemReset(dev);

	m_nTicks = 0;
	m_nPhase = 1.0;
	m_Prev[0] = m_Prev[1] = m_Next[0] = m_Next[1] = 0.0f;
	m_nMIDIRead = m_nMIDIWrite = 0;
	m_nCodeVersion = -1;
	m_nCodeFile = -1;
	m_bHostCommandsOK = false;
	m_bMPUAck = false;

	// sscape_configure_board (ALSA), procesor zatím v resetu
	WriteODIE(GA_SMCFGA, 0x2e);
	WriteODIE(GA_SMCFGB, 0x00);
	WriteODIE(GA_DMACFG, 0x50);
	WriteODIE(GA_DMAA, 0x70);
	WriteODIE(GA_DMAB, 0x20);
	WriteODIE(GA_HMCTL, 0x10);
	WriteODIE(GA_INTCFG, 0xf0);
	WriteODIE(GA_INTENA, 0x80);

	TStartResult Result = TStartResult::OK;
	const unsigned nTicksPerMs = dev->otto_rate / 1000 + 1;

	// Bootblock (scope.cod) zjistí verzi kódu; bez něj sndscape.cod / první co?
	int nCode = -1;
	if (pBoot && nBootSize)
	{
		if (!UploadDMA(pBoot, nBootSize))
			Result = TStartResult::NoBootAck;
		else
		{
			const int nData = HostRead(100 * nTicksPerMs);
			if (nData >= 0 && (nData & 0x10))
				WriteODIE(GA_SMCFGA, 0x2f);
			if (nData < 0 || (nData & 0xf) > 7)
				Result = TStartResult::NoVersion;
			else
			{
				m_nCodeVersion = nData & 0xf;
				if (m_nCodeVersion < static_cast<int>(CodeFileCount) - 1 && pCodes[m_nCodeVersion] && nCodeSizes[m_nCodeVersion])
					nCode = m_nCodeVersion;
			}
		}
	}

	if (Result == TStartResult::OK && nCode < 0)
	{
		if (pCodes[CodeFileCount - 1] && nCodeSizes[CodeFileCount - 1])
			nCode = CodeFileCount - 1;
		else
			for (size_t i = 0; i < CodeFileCount - 1 && nCode < 0; ++i)
				if (pCodes[i] && nCodeSizes[i])
					nCode = static_cast<int>(i);
	}

	if (Result == TStartResult::OK)
	{
		m_nCodeFile = nCode;
		if (!UploadDMA(pCodes[nCode], nCodeSizes[nCode]))
			Result = TStartResult::NoBootAck;
	}

	if (Result == TStartResult::OK)
	{
		// sscape_restore_midi_state (ALSA): hlasitost MIDI naplno, externí MIDI vypnuto
		HostOut(2, 0x00);
		const unsigned nTimeout = 10 * nTicksPerMs;
		m_bHostCommandsOK = HostWrite(CmdSetMidiVol, nTimeout) && HostWrite(127, nTimeout) &&
		                    HostWrite(CmdXxxMidiVol, nTimeout) && HostWrite(127, nTimeout) &&
		                    HostWrite(CmdSetExtMidi, nTimeout) && HostWrite(0, nTimeout) && HostWrite(CmdAck, nTimeout);
		HostOut(2, 0x03); // MIDI mode

		// verify_mpu401: port 0 v režimu MPU-401 a prázdný
		bool bMPU = false;
		for (unsigned i = 0; i < 100 * nTicksPerMs && !bMPU; ++i)
		{
			bMPU = (HostIn(1) & 0xc0) == 0x80;
			if (!bMPU)
				Tick();
		}
		if (!bMPU)
			Result = TStartResult::NoMPU;
		else
		{
			// Reset a režim UART jako snd_mpu401_uart (odpověď ACK není povinná)
			m_bMPUAck = MPUCommand(0xff);
			m_bMPUAck = MPUCommand(0x3f) && m_bMPUAck;
			RunTicks(100 * nTicksPerMs);
		}
	}

	if (Result != TStartResult::OK)
	{
		Stop();
		return Result;
	}

	m_nOttoRate = dev->otto_rate;
	m_bRunning = true;
	return TStartResult::OK;
}

void CSoundScapeCore::Tick()
{
	TBoard* dev = m_pBoard;

	// 68000: polovina cyklů, MIDI bajt, druhá polovina (dva bajty za vzorek)
	dev->obp_cycles += ObpClock / dev->otto_rate;
	if (dev->obp_running)
	{
		FeedMIDI();
		double nHalf = dev->obp_cycles * 0.5;
		if (nHalf >= 1.0)
			dev->obp_cycles -= m68k_execute(static_cast<int>(nHalf));
		FeedMIDI();
		if (dev->obp_cycles >= 1.0)
			dev->obp_cycles -= m68k_execute(static_cast<int>(dev->obp_cycles));
	}
	else
		dev->obp_cycles = 0.0;

	// host DMA
	for (int n = 0; n < 2; n++)
		for (int i = 0; (i < 16) && dev->dma[n].active; i++)
			if (!DmaStep(dev, n))
				break;

	// OTTO
	int32_t out[2 * ES5506_MAX_CHANNELS];
	es5506_generate(&dev->otto, out);
	m_Next[0] = out[0] * (1.0f / 524288.0f);
	m_Next[1] = out[1] * (1.0f / 524288.0f);

	// interval timer
	double period = 1000.0 * (1 << ((dev->misc >> 4) & 3));
	dev->timer_us += dev->tick_us;
	if (dev->timer_us >= period)
	{
		dev->timer_us -= period;
		if (dev->int_ctrl & 0x10)
			dev->latch |= LATCH_TIMER;
	}

	// MIDI clock: 1 MHz 12-bit counter
	if ((dev->int_ctrl & 0x80) || (dev->regs[GA_INTENA] & 0x40))
	{
		period = static_cast<double>((dev->midi_clock & 0xfff) + 1);
		dev->midiclk_us += dev->tick_us;
		if (dev->midiclk_us >= period)
		{
			dev->midiclk_us = std::fmod(dev->midiclk_us, period);
			if (dev->int_ctrl & 0x80)
				dev->latch |= LATCH_MIDICLK;
			if (dev->regs[GA_INTENA] & 0x40)
				dev->his_latch |= 0x40;
		}
	}
	else
		dev->midiclk_us = 0.0;

	if (dev->uart_tx_busy > 0.0)
		dev->uart_tx_busy -= dev->tick_us;

	UpdateObpIrq(dev);
	++m_nTicks;
}

// Fronta MIDI -> datový port MPU-401, jakmile ho firmware přečetl; bajty pro
// hostitele (MIDI vstup, ACK) se zahodí
void CSoundScapeCore::FeedMIDI()
{
	// Během Start() čte odpovědi portu MPU-401 hostitel (MPUCommand)
	TPort* p = &m_pBoard->port[0];
	if (!m_bRunning || !PortIsMpu(p))
		return;

	if (p->host_rx)
		PortHostRead(m_pBoard, p, 0);

	if (!p->obp_rx && m_nMIDIRead != m_nMIDIWrite)
	{
		PortHostWrite(m_pBoard, p, 0, m_MIDIQueue[m_nMIDIRead]);
		m_nMIDIRead = (m_nMIDIRead + 1) % MIDIQueueSize;
	}
}

void CSoundScapeCore::QueueMIDI(uint8_t nByte)
{
	const size_t nNext = (m_nMIDIWrite + 1) % MIDIQueueSize;
	if (nNext == m_nMIDIRead)
		return; // plná fronta: bajt se zahodí
	m_MIDIQueue[m_nMIDIWrite] = nByte;
	m_nMIDIWrite = nNext;
}

void CSoundScapeCore::ShortMessage(uint32_t nMessage)
{
	if (!m_bRunning)
		return;

	const uint8_t nStatus = nMessage & 0xff;
	if (nStatus < 0x80 || nStatus >= 0xf0)
		return;

	QueueMIDI(nStatus);
	QueueMIDI((nMessage >> 8) & 0x7f);
	const uint8_t nType = nStatus & 0xf0;
	if (nType != 0xc0 && nType != 0xd0)
		QueueMIDI((nMessage >> 16) & 0x7f);
}

void CSoundScapeCore::SysEx(const uint8_t* pData, size_t nSize)
{
	if (!m_bRunning)
		return;
	for (size_t i = 0; i < nSize; ++i)
		QueueMIDI(pData[i]);
}

void CSoundScapeCore::AllNotesOff()
{
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		ShortMessage(0xb0 | nChannel | (64u << 8));        // sustain off
		ShortMessage(0xb0 | nChannel | (123u << 8));       // all notes off
		ShortMessage(0xb0 | nChannel | (120u << 8));       // all sound off
	}
}

void CSoundScapeCore::Render(float* pOutBuffer, size_t nFrames)
{
	if (!m_bRunning)
	{
		memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));
		return;
	}

	for (size_t i = 0; i < nFrames; ++i)
	{
		while (m_nPhase >= 1.0)
		{
			m_nPhase -= 1.0;
			m_Prev[0] = m_Next[0];
			m_Prev[1] = m_Next[1];
			Tick();
		}

		const float nFrac = static_cast<float>(m_nPhase);
		pOutBuffer[i * 2] = m_Prev[0] + (m_Next[0] - m_Prev[0]) * nFrac;
		pOutBuffer[i * 2 + 1] = m_Prev[1] + (m_Next[1] - m_Prev[1]) * nFrac;
		m_nPhase += static_cast<double>(m_pBoard->otto_rate) / m_nOutputSampleRate;
	}

	m_nOttoRate = m_pBoard->otto_rate;
}
