//
// sampler_images.cpp
//
// ACRSynth: generátor syntetických obrazů Akai / E-mu pro test enginu Sampler
// (viz sampler_images.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "sampler_images.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
	typedef std::vector<uint8_t> TBytes;

	void Put16(TBytes& b, size_t o, unsigned v) { b[o] = v & 0xFF; b[o + 1] = (v >> 8) & 0xFF; }
	void Put32(TBytes& b, size_t o, uint32_t v) { for (int i = 0; i < 4; ++i) b[o + i] = (v >> (8 * i)) & 0xFF; }
	void PutB16(TBytes& b, size_t o, unsigned v) { b[o] = (v >> 8) & 0xFF; b[o + 1] = v & 0xFF; }
	void PutB32(TBytes& b, size_t o, uint32_t v) { for (int i = 0; i < 4; ++i) b[o + i] = (v >> (24 - 8 * i)) & 0xFF; }
	void PutText(TBytes& b, size_t o, const char* p, size_t n, char nPad = ' ')
	{
		for (size_t i = 0; i < n; ++i)
			b[o + i] = static_cast<uint8_t>(*p ? *p++ : nPad);
	}

	bool WriteFile(const std::string& Path, const TBytes& Data)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return false;
		const bool bOk = fwrite(Data.data(), 1, Data.size(), f) == Data.size();
		fclose(f);
		return bOk;
	}

	// Tvary vln (16 bitů, -6 dB)
	std::vector<int16_t> Wave(int nShape, unsigned nPeriod, unsigned nFrames)
	{
		std::vector<int16_t> Data(nFrames);
		for (unsigned i = 0; i < nFrames; ++i)
		{
			const double p = static_cast<double>(i % nPeriod) / nPeriod;
			double v;
			if (nShape == 0)
				v = std::sin(2.0 * M_PI * p);
			else if (nShape == 1)
				v = 2.0 * p - 1.0;
			else
				v = p < 0.25 ? 4.0 * p : p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0;
			Data[i] = static_cast<int16_t>(std::lround(v * 16000.0));
		}
		return Data;
	}

	// --- Akai ---------------------------------------------------------------------

	void PutAkai(TBytes& b, size_t o, const char* p)
	{
		for (int i = 0; i < 12; ++i)
		{
			const char c = *p ? *p++ : ' ';
			uint8_t v = 10;
			if (c >= '0' && c <= '9')
				v = static_cast<uint8_t>(c - '0');
			else if (c >= 'A' && c <= 'Z')
				v = static_cast<uint8_t>(11 + c - 'A');
			else if (c == '#')
				v = 37;
			else if (c == '+')
				v = 38;
			else if (c == '-')
				v = 39;
			else if (c == '.')
				v = 40;
			b[o + i] = v;
		}
	}

	struct TAkaiFile
	{
		std::string Name;
		uint8_t nType;
		TBytes Data;
	};

	TBytes AkaiSample(const char* pName, bool bS3000, const std::vector<int16_t>& Pcm, unsigned nRate, int nRoot, int nCents,
	                  int nLoopMode)
	{
		const size_t nHeader = bS3000 ? 192 : 150;
		TBytes b(nHeader + Pcm.size() * 2, 0);
		const uint32_t n = static_cast<uint32_t>(Pcm.size());
		b[0] = 3;
		b[1] = nRate == 22050 ? 0 : 1;
		b[2] = static_cast<uint8_t>(nRoot);
		PutAkai(b, 3, pName);
		b[15] = 128;
		b[16] = 1; // aktivní smyčky
		b[17] = 0;
		b[19] = static_cast<uint8_t>(nLoopMode);
		b[20] = static_cast<uint8_t>(static_cast<int8_t>(nCents));
		b[21] = 0;
		b[23] = 8;
		b[24] = 2;
		Put32(b, 26, n);
		Put32(b, 30, 0);
		Put32(b, 34, n - 1);
		// smyčka 1: konec = n, délka = n (celý vzorek, celé periody)
		Put32(b, 38, n);
		Put16(b, 42, 0);
		Put32(b, 44, n);
		Put16(b, 48, 9999);
		b[136] = 255;
		b[137] = 255;
		Put16(b, 138, nRate);
		for (size_t i = 0; i < Pcm.size(); ++i)
			Put16(b, nHeader + i * 2, static_cast<uint16_t>(Pcm[i]));
		return b;
	}

	struct TAkaiZone
	{
		const char* pSample;
		int nLowVel, nHighVel;
	};

	struct TAkaiKeygroup
	{
		int nLow, nHigh, nFilter, nResonance;
		TAkaiZone Zones[4];
	};

	TBytes AkaiProgram(const char* pName, bool bS3000, const std::vector<TAkaiKeygroup>& Keygroups)
	{
		const size_t r = bS3000 ? 192 : 150;
		TBytes b(r * (Keygroups.size() + 1), 0);
		b[0] = 1;
		PutAkai(b, 3, pName);
		b[16] = 255;   // omni
		b[17] = 16;    // polyfonie
		b[18] = 1;
		b[19] = 24;
		b[20] = 127;
		b[22] = 255;
		b[23] = 99;    // stereo level
		b[25] = 99;    // loudness
		b[29] = 50;
		b[33] = 50;    // LFO rate
		b[39] = 2;     // bend
		b[42] = static_cast<uint8_t>(Keygroups.size());
		for (size_t k = 0; k < Keygroups.size(); ++k)
		{
			const TAkaiKeygroup& G = Keygroups[k];
			const size_t o = r * (k + 1);
			b[o] = 2;
			b[o + 3] = static_cast<uint8_t>(G.nLow);
			b[o + 4] = static_cast<uint8_t>(G.nHigh);
			b[o + 7] = static_cast<uint8_t>(G.nFilter);
			// ENV1: attack 0, decay 50, sustain 99, release 30; ENV2 stejně
			for (int e = 0; e < 2; ++e)
			{
				b[o + 12 + e * 8 + 0] = 0;
				b[o + 12 + e * 8 + 1] = 50;
				b[o + 12 + e * 8 + 2] = 99;
				b[o + 12 + e * 8 + 3] = 30;
			}
			b[o + 32] = 0xFF;
			b[o + 33] = 0xFF;
			for (int z = 0; z < 4; ++z)
			{
				const size_t zo = o + 34 + z * 24;
				PutAkai(b, zo, G.Zones[z].pSample ? G.Zones[z].pSample : "");
				b[zo + 12] = static_cast<uint8_t>(G.Zones[z].nLowVel);
				b[zo + 13] = static_cast<uint8_t>(G.Zones[z].pSample ? G.Zones[z].nHighVel : 0);
			}
			if (bS3000)
			{
				b[o + 149] = static_cast<uint8_t>(G.nResonance);
				b[o + 150] = 50; // LFO1 -> pitch (hloubka LFO je 0)
			}
		}
		return b;
	}

	TBytes AkaiImage()
	{
		constexpr size_t Block = 0x2000;
		constexpr unsigned PartitionBlocks = 160;
		TBytes Image(PartitionBlocks * Block, 0);
		Put16(Image, 0, PartitionBlocks);

		const std::vector<int16_t> Sine = Wave(0, 100, 8800), Saw = Wave(1, 200, 4400), Tri = Wave(2, 100, 8800),
		                           Short = Wave(0, 100, 4410), Saw3 = Wave(1, 100, 8800);

		std::vector<TAkaiFile> Vol1, Vol2;
		Vol1.push_back({"SINE A4", 's', AkaiSample("SINE A4", false, Sine, 44100, 69, -4, 1)});
		Vol1.push_back({"SAW A2", 's', AkaiSample("SAW A2", false, Saw, 22050, 45, 0, 1)});
		Vol1.push_back({"TRI A4", 's', AkaiSample("TRI A4", false, Tri, 44100, 69, -4, 1)});
		Vol1.push_back({"NOLOOP", 's', AkaiSample("NOLOOP", false, Short, 44100, 69, -4, 2)});
		Vol1.push_back({"TEST PROG", 'p',
		                AkaiProgram("TEST PROG", false,
		                            {{24, 59, 99, 0, {{"SAW A2", 0, 127}, {}, {}, {}}},
		                             {60, 84, 99, 0, {{"SINE A4", 0, 63}, {"TRI A4", 64, 127}, {}, {}}},
		                             {85, 108, 99, 0, {{"NOLOOP", 0, 127}, {}, {}, {}}}})});
		Vol1.push_back({"SAW ONLY", 'p', AkaiProgram("SAW ONLY", false, {{0, 127, 99, 0, {{"SAW A2", 0, 127}, {}, {}, {}}}})});

		// S3000: pila 441 Hz (perioda 100 při 44,1 kHz), kořen A4
		Vol2.push_back({"SAW3", 's' | 0x80, AkaiSample("SAW3", true, Saw3, 44100, 69, -4, 1)});
		Vol2.push_back({"BRIGHT", 'p' | 0x80, AkaiProgram("BRIGHT", true, {{0, 127, 99, 0, {{"SAW3", 0, 127}, {}, {}, {}}}})});
		Vol2.push_back({"DARK", 'p' | 0x80, AkaiProgram("DARK", true, {{0, 127, 45, 0, {{"SAW3", 0, 127}, {}, {}, {}}}})});

		// Kořenový adresář: svazky
		PutAkai(Image, 0xCA, "SYNTH S1000");
		Put16(Image, 0xCA + 12, 1);
		Put16(Image, 0xCA + 14, 2);
		PutAkai(Image, 0xCA + 16, "S3000 VOL");
		Put16(Image, 0xCA + 16 + 12, 3);
		Put16(Image, 0xCA + 16 + 14, 3);
		// prázdné položky: název z mezer
		for (int i = 2; i < 100; ++i)
			PutAkai(Image, 0xCA + i * 16, "");

		unsigned nBlock = 4;
		const std::vector<TAkaiFile>* Volumes[2] = {&Vol1, &Vol2};
		for (int v = 0; v < 2; ++v)
		{
			const size_t nDir = (2 + v) * Block;
			const std::vector<TAkaiFile>& Files = *Volumes[v];
			for (size_t i = 0; i < Files.size(); ++i)
			{
				const size_t e = nDir + i * 24;
				PutAkai(Image, e, Files[i].Name.c_str());
				Image[e + 16] = Files[i].nType;
				const uint32_t nSize = static_cast<uint32_t>(Files[i].Data.size());
				Image[e + 17] = nSize & 0xFF;
				Image[e + 18] = (nSize >> 8) & 0xFF;
				Image[e + 19] = (nSize >> 16) & 0xFF;
				Put16(Image, e + 20, nBlock);
				memcpy(&Image[nBlock * Block], Files[i].Data.data(), nSize);
				nBlock += static_cast<unsigned>((nSize + Block - 1) / Block);
			}
		}
		return Image;
	}

	// --- E-mu -----------------------------------------------------------------------

	// Hlavička vzorku 92 B (EIII / E3S1), data kanálů za ní (L, pak R)
	TBytes EmuSampleHeader(const char* pName, uint32_t nFrames, bool bStereo, bool bE4)
	{
		TBytes h(92, 0);
		PutText(h, 0, pName, 16);
		const uint32_t nStartL = 92, nStartR = bStereo ? 92 + nFrames * 2 : 92;
		Put32(h, 0x14, nStartL);
		Put32(h, 0x18, nStartR);
		Put32(h, 0x1C, nStartL + (nFrames - 1) * 2);
		Put32(h, 0x20, nStartR + (nFrames - 1) * 2);
		Put32(h, 0x24, nStartL);
		Put32(h, 0x28, nStartR);
		Put32(h, 0x2C, nStartL + (nFrames - 1) * 2);
		Put32(h, 0x30, nStartR + (nFrames - 1) * 2);
		Put32(h, 0x34, 44100);
		Put16(h, 0x38, 0); // E3S1: pitch offset 0 = 44,1 kHz
		Put16(h, 0x3A, (bStereo ? 0x60 : 0x20) | 0x01 | (bE4 ? 0x10 : 0));
		Put32(h, 0x3C, nStartL);
		Put32(h, 0x40, nStartR);
		return h;
	}

	void Append(TBytes& b, const TBytes& x) { b.insert(b.end(), x.begin(), x.end()); }
	void AppendPcm(TBytes& b, const std::vector<int16_t>& Pcm)
	{
		for (int16_t v : Pcm)
		{
			b.push_back(static_cast<uint16_t>(v) & 0xFF);
			b.push_back(static_cast<uint16_t>(v) >> 8);
		}
	}

	void AppendChunk(TBytes& Bank, const char* pTag, const TBytes& Body)
	{
		TBytes h(8, 0);
		memcpy(h.data(), pTag, 4);
		PutB32(h, 4, static_cast<uint32_t>(Body.size()));
		Append(Bank, h);
		Append(Bank, Body);
		if (Body.size() & 1)
			Bank.push_back(0);
	}

	struct TE4Zone
	{
		int nKeyLow, nKeyHigh, nSample, nRoot;
	};

	TBytes E4Preset(unsigned nIndex, const char* pName, const std::vector<TE4Zone>& Zones)
	{
		TBytes b(82, 0);
		PutB16(b, 0, nIndex);
		PutText(b, 2, pName, 16);
		b[19] = 0x52;
		PutB16(b, 20, 1); // jeden hlas
		TBytes v(284 + Zones.size() * 22, 0);
		PutB16(v, 2, static_cast<unsigned>(v.size()));
		v[4] = 1;
		v[14] = 0;
		v[17] = 127;
		v[18] = 0;
		v[21] = 127;
		v[58] = 0x01; // LP 2 póly
		v[60] = 255;  // otevřený
		// Obálka hlasitosti: A1 0/127, A2 0/127, D1 0/127, D2 0/127, R1 20/0, R2 0/0
		const uint8_t Amp[12] = {0, 127, 0, 127, 0, 127, 0, 127, 20, 0, 0, 0};
		memcpy(&v[110], Amp, sizeof(Amp));
		for (size_t z = 0; z < Zones.size(); ++z)
		{
			const size_t o = 284 + z * 22;
			v[o + 2] = static_cast<uint8_t>(Zones[z].nKeyLow);
			v[o + 5] = static_cast<uint8_t>(Zones[z].nKeyHigh);
			v[o + 6] = 0;
			v[o + 9] = 127;
			PutB16(v, o + 10, static_cast<unsigned>(Zones[z].nSample));
			v[o + 14] = static_cast<uint8_t>(Zones[z].nRoot);
		}
		Append(b, v);
		b.push_back(0);
		b.push_back(0);
		return b;
	}

	TBytes E4Bank()
	{
		const std::vector<int16_t> Sine = Wave(0, 100, 44100), Saw = Wave(1, 200, 8800), Sine200 = Wave(0, 200, 8800);
		TBytes Bank(12, 0);
		memcpy(Bank.data(), "FORM", 4);
		memcpy(Bank.data() + 8, "E4B0", 4);
		AppendChunk(Bank, "E4P1", E4Preset(0, "EOS SINE", {{0, 127, 1, 69}}));
		AppendChunk(Bank, "E4P1", E4Preset(1, "EOS STEREO", {{0, 127, 2, 57}}));

		TBytes S1(2, 0);
		PutB16(S1, 0, 1);
		Append(S1, EmuSampleHeader("SINE441", static_cast<uint32_t>(Sine.size()), false, true));
		AppendPcm(S1, Sine);
		AppendChunk(Bank, "E3S1", S1);

		// Stereo: vlevo pila, vpravo sinus (220,5 Hz)
		TBytes S2(2, 0);
		PutB16(S2, 0, 2);
		Append(S2, EmuSampleHeader("STEREO", static_cast<uint32_t>(Saw.size()), true, true));
		AppendPcm(S2, Saw);
		AppendPcm(S2, Sine200);
		AppendChunk(Bank, "E3S1", S2);

		PutB32(Bank, 4, static_cast<uint32_t>(Bank.size() - 12));
		return Bank;
	}

	TBytes E3Bank()
	{
		const std::vector<int16_t> Sine = Wave(0, 100, 8800);
		const uint32_t PresetTable = 0x17CA, SampleTable = 0x1BD2, PresetArea = 0x2B72;
		const uint32_t nPresetSize = 0x8E + 4 + 48;
		const uint32_t nSampleArea = PresetArea + 1 + nPresetSize;
		TBytes b(nSampleArea, 0);
		PutText(b, 0, "EMULATOR 3X    ", 15);
		b[15] = 0;
		PutText(b, 0x10, "E3 TEST BANK", 16);
		Put32(b, PresetTable, 0);
		for (unsigned i = 1; i <= 256; ++i)
			Put32(b, PresetTable + i * 4, nPresetSize);
		Put32(b, SampleTable, 0x400000);

		const size_t p = PresetArea;
		PutText(b, p, "E3 PRESET", 16);
		b[p + 0x2C] = 2;
		b[p + 0x35] = 1;
		for (int k = 0; k < 88; ++k)
			b[p + 0x36 + k] = 0;
		b[p + 0x8E + 2] = 0;
		b[p + 0x8E + 3] = 0xFF;
		const size_t z = p + 0x8E + 4;
		b[z + 0] = 69 - 21;
		Put16(b, z + 1, 1);
		const uint8_t Env[5] = {0, 0, 0, 127, 5};
		memcpy(&b[z + 4], Env, 5);
		b[z + 12] = 255;
		b[z + 40] = 127;
		b[z + 44] = 64;

		TBytes Sample = EmuSampleHeader("E3 SINE", static_cast<uint32_t>(Sine.size()), false, false);
		AppendPcm(Sample, Sine);
		Put32(b, SampleTable + 999 * 4, 0x400000 + static_cast<uint32_t>(Sample.size()));
		Append(b, Sample);
		return b;
	}

	// Disk EMU3: bloky 512 B, cluster 64 KB (e = 1), E4B v clusterech 1 a 3, EIIIX v 2
	TBytes EmuDisk(const TBytes& E4, const TBytes& E3)
	{
		constexpr uint32_t Cluster = 65536, BlocksPerCluster = Cluster / 512, DataStart = 5;
		const uint32_t nClusters = 3;
		TBytes Image((DataStart + nClusters * BlocksPerCluster) * 512, 0);
		memcpy(Image.data(), "EMU3", 4);
		Put32(Image, 4, static_cast<uint32_t>(Image.size() / 512 - 1));
		Put32(Image, 8, 3);  // root
		Put32(Image, 12, 1);
		Put32(Image, 16, 4); // dir
		Put32(Image, 20, 1);
		Put32(Image, 24, 2); // FAT
		Put32(Image, 28, 1);
		Put32(Image, 32, DataStart);
		Put32(Image, 36, nClusters);
		Image[40] = 1;
		Image[41] = 1;

		// FAT
		Put16(Image, 2 * 512 + 0, 0x8000);
		Put16(Image, 2 * 512 + 1 * 2, 3);
		Put16(Image, 2 * 512 + 2 * 2, 0x7FFF);
		Put16(Image, 2 * 512 + 3 * 2, 0x7FFF);

		// Kořenová složka -> blok adresáře 4
		PutText(Image, 3 * 512, "TEST FOLDER", 16, '\0');
		Image[3 * 512 + 17] = 0x40;
		Put16(Image, 3 * 512 + 18, 4);

		auto ClusterOffset = [&](uint32_t c) { return static_cast<size_t>(DataStart + (c - 1) * BlocksPerCluster) * 512; };
		auto DirEntry = [&](int nEntry, const char* pName, const TBytes& Data, uint16_t nStart, uint16_t nCount, bool bE4) {
			const size_t e = 4 * 512 + nEntry * 32;
			PutText(Image, e, pName, 16, '\0');
			Image[e + 17] = static_cast<uint8_t>(nEntry + 1);
			Put16(Image, e + 18, nStart);
			Put16(Image, e + 20, nCount);
			const uint32_t nLast = static_cast<uint32_t>(Data.size() - (nCount - 1) * Cluster);
			Put16(Image, e + 22, (nLast + 511) / 512);
			Put16(Image, e + 24, nLast % 512 ? nLast % 512 : 512);
			Image[e + 26] = 0x81;
			if (bE4)
				memcpy(&Image[e + 28], "E4B0", 4);
		};

		// E4B: cluster 1 a 3 (nesouvisle), EIIIX: cluster 2
		const size_t nFirst = E4.size() < Cluster ? E4.size() : Cluster;
		memcpy(&Image[ClusterOffset(1)], E4.data(), nFirst);
		if (E4.size() > Cluster)
			memcpy(&Image[ClusterOffset(3)], E4.data() + Cluster, E4.size() - Cluster);
		memcpy(&Image[ClusterOffset(2)], E3.data(), E3.size());
		DirEntry(0, "EOS DISK BANK", E4, 1, E4.size() > Cluster ? 2 : 1, true);
		DirEntry(1, "E3X BANK", E3, 2, 1, false);
		return Image;
	}
}

bool WriteSamplerTestImages(const std::string& Directory)
{
	const TBytes E4 = E4Bank(), E3 = E3Bank();
	if (E4.size() > 2 * 65536 || E3.size() > 65536)
		return false;
	return WriteFile(Directory + "/akai_test.iso", AkaiImage()) && WriteFile(Directory + "/emu_test.iso", EmuDisk(E4, E3)) &&
	       WriteFile(Directory + "/eos_test.e4b", E4);
}
