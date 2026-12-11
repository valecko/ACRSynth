//
// cz101voice.cpp
//
// ACRSynth: engine CZ-101 – tón Casio CZ, čtení a zápis SysEx a vestavěné tóny
// (popis formátu v cz101voice.h). Převodní tabulky panel 0–99 → hodnota čipu jsou
// z Edisyn (Sean Luke, CasioCZ.java, Apache-2.0, commit d17e89930ece), vytažené
// skriptem tests/cz101/gen_tables.py.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/cz101/cz101voice.h"

#include <string.h>

namespace
{
	// --- Tabulky Edisyn (gen_tables.py) ---------------------------------------
	const uint8_t DCARates[100] = {
		0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x12,
		0x13, 0x14, 0x15, 0x16, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x24, 0x25,
		0x26, 0x27, 0x28, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x30, 0x31, 0x32, 0x33, 0x34, 0x36, 0x37, 0x38,
		0x39, 0x3A, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x42, 0x43, 0x44, 0x45, 0x46, 0x48, 0x49, 0x4A, 0x4B,
		0x4C, 0x4E, 0x4F, 0x50, 0x51, 0x52, 0x54, 0x55, 0x56, 0x57, 0x58, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E,
		0x60, 0x61, 0x62, 0x63, 0x64, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x72,
		0x73, 0x74, 0x75, 0x77,
	};
	const uint8_t DCALevels[100] = {
		0x00, 0x1D, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B,
		0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B,
		0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B,
		0x4C, 0x4D, 0x4E, 0x4F, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B,
		0x5C, 0x5D, 0x5E, 0x5F, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B,
		0x6C, 0x6D, 0x6E, 0x6F, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B,
		0x7C, 0x7D, 0x7E, 0x7F,
	};
	const uint8_t DCWRates[100] = {
		0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1A,
		0x1B, 0x1C, 0x1D, 0x1E, 0x20, 0x21, 0x22, 0x23, 0x24, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2C, 0x2D,
		0x2E, 0x2F, 0x30, 0x32, 0x33, 0x34, 0x35, 0x36, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3E, 0x3F, 0x40,
		0x41, 0x42, 0x44, 0x45, 0x46, 0x47, 0x48, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x50, 0x51, 0x52, 0x53,
		0x54, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5C, 0x5D, 0x5E, 0x5F, 0x60, 0x62, 0x63, 0x64, 0x65, 0x66,
		0x68, 0x69, 0x6A, 0x6B, 0x6C, 0x6E, 0x6F, 0x70, 0x71, 0x72, 0x74, 0x75, 0x76, 0x77, 0x78, 0x7A,
		0x7B, 0x7C, 0x7D, 0x7F,
	};
	const uint8_t DCWLevels[100] = {
		0x00, 0x01, 0x02, 0x03, 0x05, 0x06, 0x07, 0x08, 0x0A, 0x0B, 0x0C, 0x0E, 0x0F, 0x10, 0x11, 0x13,
		0x14, 0x15, 0x17, 0x18, 0x19, 0x1A, 0x1C, 0x1D, 0x1E, 0x20, 0x21, 0x22, 0x23, 0x25, 0x26, 0x27,
		0x29, 0x2A, 0x2B, 0x2C, 0x2E, 0x2F, 0x30, 0x32, 0x33, 0x34, 0x35, 0x37, 0x38, 0x39, 0x3B, 0x3C,
		0x3D, 0x3E, 0x40, 0x41, 0x42, 0x44, 0x45, 0x46, 0x47, 0x49, 0x4A, 0x4B, 0x4C, 0x4E, 0x4F, 0x50,
		0x52, 0x53, 0x54, 0x55, 0x57, 0x58, 0x59, 0x5B, 0x5C, 0x5D, 0x5E, 0x60, 0x61, 0x62, 0x64, 0x65,
		0x66, 0x67, 0x69, 0x6A, 0x6B, 0x6D, 0x6E, 0x6F, 0x70, 0x72, 0x73, 0x74, 0x76, 0x77, 0x78, 0x79,
		0x7B, 0x7C, 0x7D, 0x7F,
	};
	const uint8_t DCORates[100] = {
		0x00, 0x01, 0x02, 0x03, 0x05, 0x06, 0x07, 0x08, 0x0A, 0x0B, 0x0C, 0x0E, 0x0F, 0x10, 0x11, 0x13,
		0x14, 0x15, 0x17, 0x18, 0x19, 0x1A, 0x1C, 0x1D, 0x1E, 0x20, 0x21, 0x22, 0x23, 0x25, 0x26, 0x27,
		0x29, 0x2A, 0x2B, 0x2C, 0x2E, 0x2F, 0x30, 0x32, 0x33, 0x34, 0x35, 0x37, 0x38, 0x39, 0x3B, 0x3C,
		0x3D, 0x3E, 0x40, 0x41, 0x42, 0x44, 0x45, 0x46, 0x47, 0x49, 0x4A, 0x4B, 0x4C, 0x4E, 0x4F, 0x50,
		0x52, 0x53, 0x54, 0x55, 0x57, 0x58, 0x59, 0x5B, 0x5C, 0x5D, 0x5E, 0x60, 0x61, 0x62, 0x64, 0x65,
		0x66, 0x67, 0x69, 0x6A, 0x6B, 0x6D, 0x6E, 0x6F, 0x70, 0x72, 0x73, 0x74, 0x76, 0x77, 0x78, 0x79,
		0x7B, 0x7C, 0x7D, 0x7F,
	};
	const uint8_t DCOLevels[100] = {
		0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
		0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,
		0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F,
		0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,
		0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F, 0x50, 0x51, 0x52, 0x53,
		0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F, 0x60, 0x61, 0x62, 0x63,
		0x64, 0x65, 0x66, 0x67,
	};
	const uint16_t VibDelays[100] = {
		0x0000, 0x0001, 0x0002, 0x0003, 0x0004, 0x0005, 0x0006, 0x0007, 0x0008, 0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F,
		0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018, 0x0019, 0x001A, 0x001B, 0x001C, 0x001D, 0x001E, 0x001F,
		0x0021, 0x0023, 0x0025, 0x0027, 0x0029, 0x002B, 0x002D, 0x002F, 0x0031, 0x0033, 0x0035, 0x0037, 0x0039, 0x003B, 0x003D, 0x003F,
		0x0043, 0x0047, 0x004B, 0x004F, 0x0053, 0x0057, 0x005B, 0x005F, 0x0063, 0x0067, 0x006B, 0x006F, 0x0073, 0x0077, 0x007B, 0x007F,
		0x0087, 0x008F, 0x0097, 0x009F, 0x00A7, 0x00AF, 0x00B7, 0x00BF, 0x00C7, 0x00CF, 0x00D7, 0x00DF, 0x00E7, 0x00EF, 0x00F7, 0x00FF,
		0x010F, 0x011F, 0x012F, 0x013F, 0x014F, 0x015F, 0x016F, 0x017F, 0x018F, 0x019F, 0x01AF, 0x01BF, 0x01CF, 0x01DF, 0x01EF, 0x01FF,
		0x021F, 0x023F, 0x025F, 0x027F,
	};
	const uint16_t VibRates[100] = {
		0x0020, 0x0040, 0x0060, 0x0080, 0x00A0, 0x00C0, 0x00E0, 0x0000, 0x0120, 0x0140, 0x0160, 0x0180, 0x01A0, 0x01C0, 0x01E0, 0x0200,
		0x0220, 0x0240, 0x0260, 0x0280, 0x02A0, 0x02C0, 0x03E0, 0x0300, 0x0320, 0x0340, 0x0360, 0x0380, 0x03A0, 0x03C0, 0x03E0, 0x0400,
		0x0460, 0x04A0, 0x04E0, 0x0520, 0x0560, 0x05A0, 0x05E0, 0x0620, 0x0660, 0x06A0, 0x06E0, 0x0720, 0x0760, 0x07A0, 0x07E0, 0x0820,
		0x08E0, 0x0960, 0x09E0, 0x0A60, 0x0AE0, 0x0B60, 0x0BE0, 0x0C60, 0x0CE0, 0x0D60, 0x0DE0, 0x0E60, 0x0EE0, 0x0F60, 0x0FE0, 0x1060,
		0x11E0, 0x12E0, 0x13E0, 0x14E0, 0x15E0, 0x16E0, 0x17E0, 0x18E0, 0x19E0, 0x1AE0, 0x1BE0, 0x1CE0, 0x1DE0, 0x1EE0, 0x1FE0, 0x20E0,
		0x23E0, 0x25E0, 0x27E0, 0x29E0, 0x2BE0, 0x2DE0, 0x2FE0, 0x31E0, 0x33E0, 0x35E0, 0x37E0, 0x39E0, 0x3BE0, 0x3DE0, 0x3FE0, 0x41E0,
		0x47E0, 0x4BE0, 0x4FE0, 0x53E0,
	};
	const uint16_t VibDepths[100] = {
		0x0001, 0x0002, 0x0003, 0x0004, 0x0005, 0x0006, 0x0007, 0x0008, 0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F, 0x0010,
		0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0018, 0x0019, 0x001A, 0x001B, 0x001C, 0x001D, 0x001E, 0x001F, 0x0020,
		0x0023, 0x0025, 0x0027, 0x0029, 0x002B, 0x002D, 0x002F, 0x0031, 0x0033, 0x0035, 0x0037, 0x0039, 0x003B, 0x003D, 0x003F, 0x0041,
		0x0047, 0x004B, 0x004F, 0x0053, 0x0057, 0x005B, 0x005F, 0x0063, 0x0067, 0x006B, 0x006F, 0x0073, 0x0077, 0x007B, 0x007F, 0x0083,
		0x008F, 0x0097, 0x009F, 0x00A7, 0x00AF, 0x00B7, 0x00BF, 0x00C7, 0x00CF, 0x00D7, 0x00DF, 0x00E7, 0x00EF, 0x00F7, 0x00FF, 0x0107,
		0x011F, 0x012F, 0x013F, 0x014F, 0x015F, 0x016F, 0x017F, 0x018F, 0x019F, 0x01AF, 0x01BF, 0x01CF, 0x01DF, 0x01EF, 0x01FF, 0x020F,
		0x023F, 0x025F, 0x027F, 0x0300,
	};

	// Klávesová odezva (MAMV / MWMV, Edisyn DCA_KEY_FOLLOW / DCW_KEY_FOLLOW)
	const uint8_t DCAKeyFollow[10] = {0x00, 0x08, 0x11, 0x1A, 0x24, 0x2F, 0x3A, 0x45, 0x52, 0x5F};
	const uint8_t DCWKeyFollow[10] = {0x00, 0x1F, 0x2C, 0x39, 0x46, 0x53, 0x60, 0x6E, 0x92, 0xFF};

	inline unsigned Clamp99(unsigned n) { return n > 99 ? 99 : n; }

	// Dvojice nibblů (nižší první) → bajt
	inline uint8_t Nibbles(const uint8_t* p) { return static_cast<uint8_t>((p[0] & 0x0F) | (p[1] & 0x0F) << 4); }

	inline void PutNibbles(uint8_t*& p, uint8_t n)
	{
		*p++ = n & 0x0F;
		*p++ = n >> 4;
	}

	// Hodnota panelu vibrata: první bajt je hodnota panelu 0–99 (Edisyn); u neznámé
	// hodnoty se hledá 16bitová hodnota v tabulce
	uint8_t VibratoValue(uint8_t nPanel, uint16_t nValue, const uint16_t* pTable)
	{
		if (nPanel <= 99)
			return nPanel;
		for (unsigned i = 0; i < 100; ++i)
			if (pTable[i] == nValue)
				return static_cast<uint8_t>(i);
		return 99;
	}

	void ParseEnv(const uint8_t*& p, TCZ101Env& Env, uint8_t* pVelocity)
	{
		const uint8_t nEnd = Nibbles(p);
		p += 2;
		Env.nEnd = nEnd & 7;
		if (pVelocity)
			*pVelocity = nEnd >> 4;
		Env.nSustain = 0xFF;
		for (unsigned i = 0; i < 8; ++i)
		{
			const uint8_t nRate = Nibbles(p);
			const uint8_t nLevel = Nibbles(p + 2);
			p += 4;
			Env.Rate[i] = nRate & 0x7F; // bit 7 = směr (počítá se při hraní)
			Env.Level[i] = nLevel & 0x7F;
			if ((nLevel & 0x80) && Env.nSustain == 0xFF)
				Env.nSustain = static_cast<uint8_t>(i);
		}
	}

	void PutEnv(uint8_t*& p, const TCZ101Env& Env)
	{
		PutNibbles(p, Env.nEnd & 7);
		for (unsigned i = 0; i < 8; ++i)
		{
			uint8_t nRate = Env.Rate[i] & 0x7F;
			if (i > 0 && Env.Level[i] < Env.Level[i - 1])
				nRate |= 0x80; // směr dolů (Edisyn)
			uint8_t nLevel = Env.Level[i] & 0x7F;
			if (i == Env.nSustain)
				nLevel |= 0x80;
			PutNibbles(p, nRate);
			PutNibbles(p, nLevel);
		}
	}

	void PutVibrato(uint8_t*& p, uint8_t nPanel, const uint16_t* pTable)
	{
		const uint16_t nValue = pTable[Clamp99(nPanel)];
		PutNibbles(p, static_cast<uint8_t>(Clamp99(nPanel)));
		PutNibbles(p, static_cast<uint8_t>(nValue & 0xFF));
		PutNibbles(p, static_cast<uint8_t>(nValue >> 8));
	}

	uint8_t FindKeyFollow(uint8_t nLow)
	{
		const uint8_t n = nLow & 0x0F;
		return n > 9 ? 9 : n;
	}

	// --- Vestavěné tóny (hodnoty panelu CZ 0–99) -------------------------------

	constexpr uint8_t S = 0xFF; // bez výdrže

	struct TEnvDef
	{
		uint8_t nEnd, nSustain;
		uint8_t Rate[8], Level[8];
	};

	struct TLineDef
	{
		uint8_t nWave1, nWave2; // vlna panelu 1–8, 0 = bez druhé vlny
		uint8_t nKFDCA, nKFDCW; // klávesová odezva 0–9
		TEnvDef DCA, DCW, DCO;
	};

	struct TToneDef
	{
		const char* pName;
		uint8_t nLineSelect; // 0 = 1, 1 = 2, 2 = 1+1', 3 = 1+2'
		int8_t nOctave, nDetune;
		uint8_t nFine;
		uint8_t nVibWave, nVibDelay, nVibRate, nVibDepth;
		uint8_t nModulation; // pole modulace Edisyn: 0 vyp., 3 šum, 4 ring
		TLineDef Line[2];
	};

	constexpr TEnvDef NoPitch = {0, S, {99}, {0}};

	// Vlastní tóny ACRSynth (nejsou kopií továrních tónů CZ)
	const TToneDef BuiltinTones[] = {
		{"Brass", 2, 0, 0, 6, 0, 40, 30, 5, 0,
		 {{1, 0, 2, 3, {2, 1, {80, 60, 55}, {99, 88, 0}}, {2, 1, {72, 45, 50}, {72, 45, 0}}, NoPitch},
		  {1, 0, 2, 3, {2, 1, {80, 60, 55}, {99, 88, 0}}, {2, 1, {72, 45, 50}, {72, 45, 0}}, NoPitch}}},
		{"Strings", 2, 0, 0, 10, 0, 45, 28, 8, 0,
		 {{1, 0, 1, 2, {1, 0, {58, 42}, {99, 0}}, {1, 0, {50, 40}, {38, 0}}, NoPitch},
		  {1, 0, 1, 2, {1, 0, {58, 42}, {99, 0}}, {1, 0, {50, 40}, {38, 0}}, NoPitch}}},
		{"E.Piano", 3, 0, 12, 2, 0, 0, 0, 0, 0,
		 {{4, 0, 2, 3, {3, 2, {99, 45, 36, 70}, {99, 60, 0, 0}}, {2, 1, {99, 40, 60}, {45, 10, 0}}, NoPitch},
		  {1, 0, 2, 0, {3, 2, {99, 55, 40, 70}, {80, 40, 0, 0}}, {0, S, {99}, {0}}, NoPitch}}},
		{"Synth Bass", 0, -1, 0, 0, 0, 0, 0, 0, 0,
		 {{1, 0, 0, 2, {2, 1, {99, 50, 80}, {99, 85, 0}}, {2, 1, {99, 62, 70}, {82, 25, 0}}, NoPitch},
		  {1, 0, 0, 2, {2, 1, {99, 50, 80}, {99, 85, 0}}, {2, 1, {99, 62, 70}, {82, 25, 0}}, NoPitch}}},
		{"Organ", 3, 0, 12, 0, 0, 0, 0, 0, 0,
		 {{2, 0, 0, 0, {1, 0, {99, 92}, {99, 0}}, {0, 0, {99}, {20}}, NoPitch},
		  {1, 0, 0, 0, {1, 0, {99, 92}, {85, 0}}, {0, 0, {99}, {10}}, NoPitch}}},
		{"Bell", 3, 0, 7, 20, 0, 0, 0, 0, 4,
		 {{1, 0, 1, 0, {3, 2, {99, 40, 28, 60}, {99, 50, 0, 0}}, {0, S, {99}, {0}}, NoPitch},
		  {1, 0, 1, 0, {3, 2, {99, 48, 32, 60}, {99, 40, 0, 0}}, {0, S, {99}, {0}}, NoPitch}}},
		{"Reso Lead", 0, 0, 0, 0, 0, 35, 35, 10, 0,
		 {{6, 0, 0, 2, {2, 1, {95, 70, 70}, {99, 90, 0}}, {2, 1, {75, 40, 60}, {80, 55, 0}}, NoPitch},
		  {6, 0, 0, 2, {2, 1, {95, 70, 70}, {99, 90, 0}}, {2, 1, {75, 40, 60}, {80, 55, 0}}, NoPitch}}},
		{"Clav", 0, 0, 0, 0, 0, 0, 0, 0, 0,
		 {{3, 0, 3, 2, {3, 2, {99, 50, 38, 80}, {99, 60, 0, 0}}, {3, 2, {99, 55, 45, 70}, {70, 25, 0, 0}}, NoPitch},
		  {3, 0, 3, 2, {3, 2, {99, 50, 38, 80}, {99, 60, 0, 0}}, {3, 2, {99, 55, 45, 70}, {70, 25, 0, 0}}, NoPitch}}},
		{"Sweep Pad", 2, 0, 0, 12, 0, 50, 22, 6, 0,
		 {{8, 0, 0, 1, {1, 0, {58, 38}, {99, 0}}, {3, 2, {30, 25, 22, 35}, {70, 20, 45, 0}}, NoPitch},
		  {8, 0, 0, 1, {1, 0, {58, 38}, {99, 0}}, {3, 2, {30, 25, 22, 35}, {70, 20, 45, 0}}, NoPitch}}},
		{"Noise Hit", 3, 0, 0, 0, 0, 0, 0, 0, 3,
		 {{1, 0, 0, 0, {3, 2, {99, 60, 50, 80}, {90, 0, 0, 0}}, {0, S, {99}, {0}}, NoPitch},
		  {1, 0, 0, 0, {3, 2, {99, 52, 45, 80}, {99, 0, 0, 0}}, {0, 0, {99}, {60}}, NoPitch}}},
		{"Harpsichord", 3, 0, 12, 0, 0, 0, 0, 0, 0,
		 {{5, 0, 2, 2, {3, 2, {99, 48, 36, 82}, {99, 50, 0, 0}}, {2, 1, {99, 48, 70}, {75, 30, 0}}, NoPitch},
		  {3, 0, 2, 2, {3, 2, {99, 52, 38, 82}, {75, 35, 0, 0}}, {1, 0, {99, 70}, {55, 0}}, NoPitch}}},
		{"Flute", 0, 0, 0, 0, 0, 40, 30, 12, 0,
		 {{1, 0, 0, 1, {2, 1, {70, 70, 65}, {99, 92, 0}}, {1, 0, {70, 50}, {18, 0}}, NoPitch},
		  {1, 0, 0, 1, {2, 1, {70, 70, 65}, {99, 92, 0}}, {1, 0, {70, 50}, {18, 0}}, NoPitch}}},
		{"Choir", 2, 0, 0, 9, 0, 30, 26, 9, 0,
		 {{7, 0, 0, 1, {1, 0, {42, 40}, {99, 0}}, {1, 0, {45, 40}, {30, 0}}, NoPitch},
		  {7, 0, 0, 1, {1, 0, {42, 40}, {99, 0}}, {1, 0, {45, 40}, {30, 0}}, NoPitch}}},
		{"Sync Lead", 3, 0, 0, 4, 0, 40, 32, 8, 0,
		 {{6, 0, 0, 2, {2, 1, {99, 70, 70}, {99, 90, 0}}, {2, 1, {68, 45, 60}, {90, 35, 0}}, NoPitch},
		  {1, 0, 0, 2, {2, 1, {99, 70, 70}, {70, 60, 0}}, {0, 0, {99}, {60}}, NoPitch}}},
		{"Vibes", 3, 0, 24, 0, 0, 0, 40, 4, 0,
		 {{1, 0, 1, 0, {3, 2, {99, 38, 30, 65}, {99, 55, 0, 0}}, {0, S, {99}, {0}}, NoPitch},
		  {4, 0, 1, 2, {3, 2, {99, 50, 40, 65}, {60, 20, 0, 0}}, {1, 0, {99, 60}, {30, 0}}, NoPitch}}},
		{"Pluck Bass", 0, -1, 0, 0, 0, 0, 0, 0, 0,
		 {{5, 0, 0, 2, {3, 2, {99, 52, 40, 85}, {99, 55, 0, 0}}, {2, 1, {99, 58, 70}, {88, 15, 0}}, NoPitch},
		  {5, 0, 0, 2, {3, 2, {99, 52, 40, 85}, {99, 55, 0, 0}}, {2, 1, {99, 58, 70}, {88, 15, 0}}, NoPitch}}},
	};

	constexpr size_t BuiltinCount = sizeof(BuiltinTones) / sizeof(BuiltinTones[0]);

	const TToneDef InitTone = {"Init", 0, 0, 0, 0, 0, 0, 0, 0, 0,
				   {{1, 0, 0, 0, {1, 0, {99, 85}, {99, 0}}, {0, 0, {99}, {70}}, NoPitch},
				    {1, 0, 0, 0, {1, 0, {99, 85}, {99, 0}}, {0, 0, {99}, {70}}, NoPitch}}};

	void BuildEnv(const TEnvDef& Def, TCZ101Env& Env, const uint8_t* pRates, const uint8_t* pLevels)
	{
		Env.nEnd = Def.nEnd & 7;
		Env.nSustain = Def.nSustain;
		for (unsigned i = 0; i < 8; ++i)
		{
			Env.Rate[i] = pRates[Clamp99(Def.Rate[i])];
			Env.Level[i] = pLevels[Clamp99(Def.Level[i])];
		}
	}

	void BuildTone(const TToneDef& Def, TCZ101Tone& Tone)
	{
		memset(&Tone, 0, sizeof(Tone));
		strncpy(Tone.Name, Def.pName, sizeof(Tone.Name) - 1);
		Tone.nLineSelect = Def.nLineSelect & 3;
		Tone.nOctave = Def.nOctave;
		Tone.nDetune = Def.nDetune;
		Tone.nFine = Def.nFine;
		Tone.nVibWave = Def.nVibWave & 3;
		Tone.nVibDelay = Def.nVibDelay;
		Tone.nVibRate = Def.nVibRate;
		Tone.nVibDepth = Def.nVibDepth;
		for (unsigned l = 0; l < 2; ++l)
		{
			const TLineDef& LineDef = Def.Line[l];
			TCZ101Line& Line = Tone.Line[l];
			Line.nWave = CZ101Tone::WaveBits(LineDef.nWave1, LineDef.nWave2);
			if (l == 0)
				Line.nWave |= static_cast<uint16_t>((Def.nModulation & 7) << 3);
			Line.nKeyFollowDCA = LineDef.nKFDCA;
			Line.nKeyFollowDCW = LineDef.nKFDCW;
			BuildEnv(LineDef.DCA, Line.DCA, DCARates, DCALevels);
			BuildEnv(LineDef.DCW, Line.DCW, DCWRates, DCWLevels);
			BuildEnv(LineDef.DCO, Line.DCO, DCORates, DCOLevels);
		}
	}
}

namespace CZ101Tone
{
	uint16_t WaveBits(unsigned nWave1, unsigned nWave2)
	{
		// panel 1–8 → vlna čipu (MAME upd933: 0 pila, 1 obdélník, 2 puls, 4 dvojitý
		// sinus, 5 pila-puls, 6 rezonance) a okno (1 pila, 2 trojúhelník, 3 lichoběžník)
		static const uint8_t Chip[9] = {0, 0, 1, 2, 4, 5, 6, 6, 6};
		static const uint8_t Window[9] = {0, 0, 0, 0, 0, 0, 1, 2, 3};
		if (nWave1 < 1 || nWave1 > 8)
			nWave1 = 1;
		if (nWave2 > 8)
			nWave2 = 0;
		uint16_t nBits = static_cast<uint16_t>(Chip[nWave1] << 13);
		unsigned nWindow = Window[nWave1];
		if (nWave2)
		{
			nBits |= static_cast<uint16_t>(Chip[nWave2] << 10 | 1 << 9);
			if (!nWindow)
				nWindow = Window[nWave2];
		}
		return static_cast<uint16_t>(nBits | nWindow << 6);
	}

	uint8_t DCARate(unsigned n) { return DCARates[Clamp99(n)]; }
	uint8_t DCALevel(unsigned n) { return DCALevels[Clamp99(n)]; }
	uint8_t DCWRate(unsigned n) { return DCWRates[Clamp99(n)]; }
	uint8_t DCWLevel(unsigned n) { return DCWLevels[Clamp99(n)]; }
	uint8_t DCORate(unsigned n) { return DCORates[Clamp99(n)]; }
	uint8_t DCOLevel(unsigned n) { return DCOLevels[Clamp99(n)]; }

	uint16_t VibratoDelay(unsigned n) { return VibDelays[Clamp99(n)]; }
	uint16_t VibratoRate(unsigned n) { return VibRates[Clamp99(n)]; }
	uint16_t VibratoDepth(unsigned n) { return VibDepths[Clamp99(n)]; }

	bool ParseMessage(const uint8_t* pData, size_t nSize, TCZ101Tone& Tone, uint8_t* pProgram)
	{
		if (nSize < 8 || pData[0] != 0xF0 || pData[1] != 0x44 || pData[2] != 0x00 || pData[3] != 0x00 ||
		    (pData[4] & 0xF0) != 0x70 || pData[nSize - 1] != 0xF7)
			return false;

		const uint8_t nCmd = pData[5];
		size_t nPos;
		bool bCZ1;
		uint8_t nProgram = 0xFF;
		if (nSize == 6 + 256 + 1 && nCmd == 0x30)
			nPos = 6, bCZ1 = false;
		else if (nSize == 7 + 256 + 1 && nCmd == 0x20)
			nPos = 7, bCZ1 = false, nProgram = pData[6];
		else if (nSize == 6 + 288 + 1 && nCmd == 0x30)
			nPos = 6, bCZ1 = true;
		else if (nSize == 7 + 288 + 1 && nCmd == 0x21)
			nPos = 7, bCZ1 = true, nProgram = pData[6];
		else
			return false;

		const uint8_t* p = pData + nPos;
		memset(&Tone, 0, sizeof(Tone));

		const uint8_t nFlag = Nibbles(p);
		Tone.nLineSelect = nFlag & 3;
		const uint8_t nOctave = (nFlag >> 2) & 3;
		Tone.nOctave = static_cast<int8_t>(nOctave == 1 ? 1 : nOctave == 2 ? -1 : 0);
		const uint8_t nSign = Nibbles(p + 2);
		Tone.nFine = Nibbles(p + 4) >> 2;
		uint8_t nDetune = Nibbles(p + 6);
		if (nDetune > 47)
			nDetune = 47;
		Tone.nDetune = static_cast<int8_t>(nSign ? -nDetune : nDetune);
		const uint8_t nVK = Nibbles(p + 8);
		Tone.nVibWave = (nVK & 0x08) ? 0 : (nVK & 0x04) ? 1 : (nVK & 0x20) ? 2 : (nVK & 0x02) ? 3 : 0;
		p += 10;

		const uint16_t* const VibTables[3] = {VibDelays, VibRates, VibDepths};
		uint8_t* const VibValues[3] = {&Tone.nVibDelay, &Tone.nVibRate, &Tone.nVibDepth};
		for (unsigned v = 0; v < 3; ++v)
		{
			const uint8_t nPanel = Nibbles(p);
			const uint16_t nValue = static_cast<uint16_t>(Nibbles(p + 2) | Nibbles(p + 4) << 8);
			*VibValues[v] = VibratoValue(nPanel, nValue, VibTables[v]);
			p += 6;
		}

		for (unsigned l = 0; l < 2; ++l)
		{
			TCZ101Line& Line = Tone.Line[l];
			Line.nWave = static_cast<uint16_t>(Nibbles(p) << 8 | Nibbles(p + 2));
			if (l == 1)
				Line.nWave &= static_cast<uint16_t>(~ModMask); // modulace jen z linky 1
			Line.nKeyFollowDCA = FindKeyFollow(Nibbles(p + 4));
			Line.nKeyFollowDCW = FindKeyFollow(Nibbles(p + 8));
			p += 12;
			uint8_t nVelocity = 0;
			ParseEnv(p, Line.DCA, &nVelocity);
			Line.nVelocityDCA = bCZ1 ? nVelocity : 0;
			ParseEnv(p, Line.DCW, nullptr);
			ParseEnv(p, Line.DCO, nullptr);
		}

		if (bCZ1)
		{
			for (unsigned i = 0; i < 16; ++i, p += 2)
			{
				const char c = static_cast<char>(Nibbles(p));
				Tone.Name[i] = (c >= 0x20 && c < 0x7F) ? c : ' ';
			}
			Tone.Name[16] = '\0';
			for (int i = 15; i >= 0 && Tone.Name[i] == ' '; --i)
				Tone.Name[i] = '\0';
		}

		if (pProgram)
			*pProgram = nProgram;
		return true;
	}

	size_t Parse(const uint8_t* pData, size_t nSize, TCZ101Tone* pTones, size_t nMaxTones)
	{
		size_t nCount = 0;
		size_t i = 0;
		while (i < nSize && nCount < nMaxTones)
		{
			if (pData[i] != 0xF0)
			{
				++i;
				continue;
			}
			size_t j = i + 1;
			while (j < nSize && pData[j] != 0xF7)
				++j;
			if (j >= nSize)
				break;
			if (ParseMessage(pData + i, j - i + 1, pTones[nCount]))
				++nCount;
			i = j + 1;
		}
		return nCount;
	}

	size_t Encode(const TCZ101Tone& Tone, uint8_t nProgram, uint8_t* pOut, size_t nOutSize)
	{
		if (nOutSize < MessageSize)
			return 0;

		uint8_t* p = pOut;
		*p++ = 0xF0;
		*p++ = 0x44;
		*p++ = 0x00;
		*p++ = 0x00;
		*p++ = 0x70;
		*p++ = 0x20;
		*p++ = nProgram & 0x7F;

		const uint8_t nOctave = Tone.nOctave > 0 ? 1 : Tone.nOctave < 0 ? 2 : 0;
		PutNibbles(p, static_cast<uint8_t>((Tone.nLineSelect & 3) | nOctave << 2));
		PutNibbles(p, Tone.nDetune < 0 ? 1 : 0);
		PutNibbles(p, static_cast<uint8_t>((Tone.nFine & 0x3F) << 2));
		PutNibbles(p, static_cast<uint8_t>(Tone.nDetune < 0 ? -Tone.nDetune : Tone.nDetune));
		static const uint8_t VibWaves[4] = {0x08, 0x04, 0x20, 0x02};
		PutNibbles(p, VibWaves[Tone.nVibWave & 3]);
		PutVibrato(p, Tone.nVibDelay, VibDelays);
		PutVibrato(p, Tone.nVibRate, VibRates);
		PutVibrato(p, Tone.nVibDepth, VibDepths);

		for (unsigned l = 0; l < 2; ++l)
		{
			const TCZ101Line& Line = Tone.Line[l];
			uint16_t nWave = Line.nWave;
			if (l == 1)
				nWave &= static_cast<uint16_t>(~ModMask);
			PutNibbles(p, static_cast<uint8_t>(nWave >> 8)); // MFW: horní bajt první
			PutNibbles(p, static_cast<uint8_t>(nWave & 0xFF));
			const unsigned nKFA = Line.nKeyFollowDCA > 9 ? 9 : Line.nKeyFollowDCA;
			const unsigned nKFW = Line.nKeyFollowDCW > 9 ? 9 : Line.nKeyFollowDCW;
			PutNibbles(p, static_cast<uint8_t>(nKFA));
			PutNibbles(p, DCAKeyFollow[nKFA]);
			PutNibbles(p, static_cast<uint8_t>(nKFW));
			PutNibbles(p, DCWKeyFollow[nKFW]);
			PutEnv(p, Line.DCA);
			PutEnv(p, Line.DCW);
			PutEnv(p, Line.DCO);
		}
		*p++ = 0xF7;
		return static_cast<size_t>(p - pOut);
	}

	size_t GetBuiltinCount()
	{
		return BuiltinCount;
	}

	void GetBuiltin(size_t nIndex, TCZ101Tone& Tone)
	{
		BuildTone(BuiltinTones[nIndex < BuiltinCount ? nIndex : 0], Tone);
	}

	void GetInit(TCZ101Tone& Tone)
	{
		BuildTone(InitTone, Tone);
	}
}
