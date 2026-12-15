//
// yamaha_synth_test.cpp
//
// Host test strojů Yamaha (PSR-11, PSS-170 s HD6301Y0, PSR-150 s GEW7) bez ROM
// z MAME: syntetická ROM (ručně napsaný strojový kód 6301 / 65C02) čte klávesu
// C6 z klávesové matice a podle ní zapíná / vypíná tón na čipu FM nebo PCM.
// Ověřuje jádra (porty z MAME), mapu paměti, porty, zapojení YM3812 / YM2413 z
// ymfm, PCM a časovač GEW7 (tón zazní jen po přerušení časovače) a převod
// MIDI -> matice (CKeyMatrixMachine), tedy celou cestu kromě firmwaru.
// Překlad a spuštění: tests/homekeys/build_homekeys_test.sh (spouští i tento test).
//

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <chrono>

#include <vector>

#include "synth/homekeys/homekeyscore.h"

namespace
{
	using TModel = CHomeKeysCore::TModel;

	int nFailed = 0;

	void Check(bool bOk, const char* pText)
	{
		printf("  [%s] %s\n", bOk ? "OK" : "FAIL", pText);
		if (!bOk)
			++nFailed;
	}

	// Sestavení programu od 0xC000
	struct TAsm
	{
		std::vector<uint8_t> Code;
		void Op(std::initializer_list<uint8_t> Bytes) { Code.insert(Code.end(), Bytes); }
		uint16_t Here() const { return static_cast<uint16_t>(0xC000 + Code.size()); }
		// relativní skok (BRA/BEQ) na adresu nTarget
		void Branch(uint8_t nOp, uint16_t nTarget)
		{
			const int nOffset = nTarget - (Here() + 2);
			Op({nOp, static_cast<uint8_t>(nOffset)});
		}
	};

	std::vector<uint8_t> MakeRom(const TAsm& A)
	{
		std::vector<uint8_t> Rom(0x4000, 0x01); // NOP
		memcpy(Rom.data(), A.Code.data(), A.Code.size());
		// RTI na konci ROM pro všechny vektory kromě resetu
		Rom[0x3F00] = 0x3B;
		for (unsigned v = 0x3FE0; v < 0x3FFE; v += 2)
		{
			Rom[v] = 0xFF;
			Rom[v + 1] = 0x00;
		}
		Rom[0x3FFE] = 0xC0; // reset -> 0xC000
		Rom[0x3FFF] = 0x00;
		return Rom;
	}

	// PSR-11: OPL2 na 0x1ffe/0x1fff, C6 = řádek P0 (P5 = 0x01, P6 = 0), bit 0 portu 2
	std::vector<uint8_t> PSR11Rom()
	{
		TAsm A;
		A.Op({0x8E, 0x01, 0x3F});                         // LDS #$013F
		A.Op({0x86, 0xFF, 0x97, 0x20, 0x97, 0x16});       // P5, P6 DDR = výstup
		A.Op({0x86, 0x01, 0x97, 0x15, 0x4F, 0x97, 0x17}); // P5 = 1, P6 = 0
		const uint8_t Init[][2] = {
			{0x20, 0x01}, {0x23, 0x01}, {0x40, 0x10}, {0x43, 0x00}, {0x60, 0xF0},
			{0x63, 0xF0}, {0x80, 0x77}, {0x83, 0x77}, {0xA0, 0x41}, {0xC0, 0x00},
		};
		auto Write = [&A](uint8_t nReg, uint8_t nValue) {
			A.Op({0x86, nReg, 0xB7, 0x1F, 0xFE, 0x86, nValue, 0xB7, 0x1F, 0xFF});
		};
		for (const auto& R : Init)
			Write(R[0], R[1]);
		const uint16_t nLoop = A.Here();
		A.Op({0x96, 0x03, 0x84, 0x01}); // LDAA port 2; ANDA #1
		A.Op({0x27, 0x00});             // BEQ off (doplní se)
		const size_t nBeq = A.Code.size() - 1;
		Write(0xB0, 0x32);              // key on, blok 4
		A.Branch(0x20, nLoop);
		A.Code[nBeq] = static_cast<uint8_t>(A.Here() - (0xC000 + nBeq + 1));
		Write(0xB0, 0x12);              // key off
		A.Branch(0x20, nLoop);
		return MakeRom(A);
	}

	// PSS-170: YM2413 přes port 3 (data) a port 7 (bit 1 = zápis, bit 0 = A0),
	// C6 = řádek P0 (P5 bit 0 v 0), bit 0 portu 4 v 0
	std::vector<uint8_t> PSS170Rom()
	{
		TAsm A;
		A.Op({0x8E, 0x01, 0x3F});                         // LDS #$013F
		A.Op({0x86, 0xFF, 0x97, 0x20, 0x97, 0x16});       // P5, P6 DDR = výstup
		A.Op({0x97, 0x04});                               // P3 DDR = výstup
		A.Op({0x86, 0xFE, 0x97, 0x15, 0x86, 0xFF, 0x97, 0x17}); // P5 = FE, P6 = FF
		A.Op({0x86, 0x1F, 0x97, 0x18});                   // P7 klid
		auto Write = [&A](uint8_t nReg, uint8_t nValue) {
			A.Op({0x86, nReg, 0x97, 0x06, 0x86, 0x1C, 0x97, 0x18, 0x86, 0x1F, 0x97, 0x18});
			A.Op({0x86, nValue, 0x97, 0x06, 0x86, 0x1D, 0x97, 0x18, 0x86, 0x1F, 0x97, 0x18});
		};
		Write(0x30, 0x10); // kanál 0: nástroj 1, plná hlasitost
		Write(0x10, 0xAC);
		const uint16_t nLoop = A.Here();
		A.Op({0x96, 0x07, 0x84, 0x01}); // LDAA port 4; ANDA #1
		A.Op({0x26, 0x00});             // BNE off (klávesa uvolněná = 1)
		const size_t nBne = A.Code.size() - 1;
		Write(0x20, 0x19);              // key on, blok 4
		A.Branch(0x20, nLoop);
		A.Code[nBne] = static_cast<uint8_t>(A.Here() - (0xC000 + nBne + 1));
		Write(0x20, 0x09);              // key off
		A.Branch(0x20, nLoop);
		return MakeRom(A);
	}

	// PSR-150 (GEW7, 65C02): matice řádek 0 (PB = FE), C6 = bit 0 portu A v 0;
	// tón (vzorek 0: čtverec 256 bajtů v 0x10000) jen po IRQ časovače 0
	std::vector<uint8_t> PSR150Rom()
	{
		std::vector<uint8_t> Rom(0x80000, 0xEA); // NOP
		std::vector<uint8_t> C = {
			0xA2, 0xFF, 0x9A,                         // LDX #$FF; TXS
			0x64, 0x80, 0x64, 0x81,                   // STZ $80; STZ $81
			0xA9, 0xFF, 0x8D, 0x11, 0x04,             // PB DDR = FF
			0xA9, 0xFE, 0x8D, 0x0B, 0x04,             // PB = FE (řádek 0)
			0xA9, 0xC0, 0x8D, 0x10, 0x04, 0x8D, 0x0A, 0x04, // PA DDR = C0, PA = C0
			0xA9, 0x2F, 0x8D, 0x15, 0x04, 0xA9, 0xFF, 0x8D, 0x0F, 0x04, // PF DDR = 2F, PF = FF
			0x64, 0x04, 0x64, 0x01,                   // TL = 0; pitch low = 0
			0xA9, 0x10, 0x85, 0x02,                   // oktáva 1
			0x64, 0x00,                               // vzorek 0
			0xA9, 0x64, 0x8D, 0x02, 0x04, 0x9C, 0x03, 0x04, // timer 0 = 100 tiků
			0xA9, 0x01, 0x8D, 0x01, 0x04, 0x58,       // timer 0 zapnout; CLI
			// loop (offset 0x3B):
			0xAD, 0x0A, 0x04, 0x29, 0x01, 0xD0, 0x10, // LDA PA; AND #1; BNE off
			0xA5, 0x81, 0xF0, 0xF5,                   // LDA $81; BEQ loop (bez IRQ nic)
			0xA5, 0x80, 0xD0, 0xF1,                   // LDA $80; BNE loop
			0xA9, 0x80, 0x85, 0x03, 0x85, 0x80,       // key on; $80 = 80
			0x80, 0xE9,                               // BRA loop
			// off:
			0xA5, 0x80, 0xF0, 0xE5,                   // LDA $80; BEQ loop
			0x64, 0x80, 0x64, 0x03,                   // STZ $80; key off
			0x80, 0xDF,                               // BRA loop
		};
		memcpy(Rom.data(), C.data(), C.size());
		// IRQ: INC $81; LDA #1; STA $0400 (smazat příznak); RTI
		const uint8_t Irq[] = {0x48, 0xE6, 0x81, 0xA9, 0x01, 0x8D, 0x00, 0x04, 0x68, 0x40};
		memcpy(&Rom[0x3E00], Irq, sizeof(Irq));
		Rom[0x3FFA] = 0x00; Rom[0x3FFB] = 0xFE; // NMI
		Rom[0x3FFC] = 0x00; Rom[0x3FFD] = 0xC0; // reset -> 0xC000
		Rom[0x3FFE] = 0x00; Rom[0x3FFF] = 0xFE; // IRQ -> 0xFE00
		// tabulka vzorků (0x4000): start 0x010000 (8 bitů), smyčka 0, konec 256,
		// attack 15, release 15, bez škálování podle výšky
		const uint8_t Entry[12] = {0x01, 0x00, 0x00, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0xF0, 0x0F, 0xF0};
		memcpy(&Rom[0x4000], Entry, sizeof(Entry));
		for (unsigned i = 0; i < 256; ++i)
			Rom[0x10000 + i] = i < 128 ? 0x60 : 0xA0;
		return Rom;
	}

	float Peak(CHomeKeysCore& Core, unsigned nMillis)
	{
		std::vector<float> Buffer(48 * nMillis * 2);
		Core.Render(Buffer.data(), 48 * nMillis);
		float nPeak = 0;
		for (float f : Buffer)
			nPeak = fmaxf(nPeak, fabsf(f));
		return nPeak;
	}

	// nC6, nB5: MIDI noty kláves C6 a B5 podle MAME (nejnižší klávesa = MIDI 36)
	void TestModel(TModel Model, const std::vector<uint8_t>& Rom, uint8_t nC6, uint8_t nB5)
	{
		printf("%s (synthetic ROM)\n", CHomeKeysCore::GetModelName(Model));
		CHomeKeysCore Core(48000);
		Check(Core.Start(Model, Rom.data(), Rom.size()), "boot");
		Check(!Core.HasCrashed(), "no illegal instruction");
		char Text[96];

		float nPeak = Peak(Core, 100);
		snprintf(Text, sizeof(Text), "silence before key (peak %.6f)", nPeak);
		Check(nPeak == 0.0f, Text);

		Core.ShortMessage(0x7F0090 | nC6 << 8); // C6, note on
		nPeak = Peak(Core, 200);
		snprintf(Text, sizeof(Text), "C6 pressed: tone (peak %.3f), %u voice(s)", nPeak, Core.GetActiveVoices());
		Check(nPeak > 0.01f && Core.GetActiveVoices() == 1, Text);

		Core.ShortMessage(0x000080 | nC6 << 8); // note off
		Peak(Core, 200);
		snprintf(Text, sizeof(Text), "C6 released: %u voices", Core.GetActiveVoices());
		Check(Core.GetActiveVoices() == 0, Text);

		Core.ShortMessage(0x7F0090 | nB5 << 8); // B5 – jiná klávesa, program ji nečte
		Peak(Core, 100);
		Check(Core.GetActiveVoices() == 0, "B5 does not trigger the C6 row bit");
		Check(!Core.HasCrashed(), "no illegal instruction after play");

		// Zátěž: CPU syntetické ROM stále čte klávesnici (jako firmware v klidu)
		const auto Begin = std::chrono::steady_clock::now();
		Peak(Core, 1000);
		const auto nMs = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - Begin).count();
		printf("  [MEASURE] load per 1 s of 48 kHz output: %ld ms\n", static_cast<long>(nMs));
	}
}

int main()
{
	TestModel(TModel::PSR11, PSR11Rom(), 84, 83);
	TestModel(TModel::PSS170, PSS170Rom(), 84, 83);
	TestModel(TModel::PSR150, PSR150Rom(), 96, 95);
	printf(nFailed ? "%d FAILED\n" : "ALL OK\n", nFailed);
	return nFailed ? 1 : 0;
}
