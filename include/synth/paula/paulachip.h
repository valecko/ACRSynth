//
// paulachip.h
//
// ACRSynth: engine Paula – zvukové kanály čipu Amiga 8364 (Paula) s DMA.
//
// Převzato z ACRComp (src/sound/ChipPaula, vlastní implementace podle Amiga
// Hardware Reference Manual, kap. Audio) a přizpůsobeno ACRSynth:
//   - 4 kanály, 8bitové vzorky se znaménkem z chip RAM, hlasitost 0–64,
//   - perioda v taktech barvy (PAL 3 546 895 Hz): bajt vzorku trvá PER taktů
//     (PER < 124 se omezí – rychlejší DMA nestíhá),
//   - DMA: zapnutím kanálu (DMACON) se zachytí LC a LEN; po dohrání LEN slov
//     se znovu načtou LC a LEN z registrů – tak hraje smyčka (přehrávač po
//     startu přepíše LC/LEN na smyčku nebo na ticho),
//   - stereo pevně: kanály 0 a 3 vlevo, 1 a 2 vpravo.
// Změny proti ACRComp: chip RAM je sdílená (patří volajícímu, víc čipů pro
// víc hlasů čte stejnou paměť) a může mít až 16 MB (LCH má 8 bitů místo 5),
// render() přičítá surový výstup do float bufferu – dolní propust A500 a filtr
// LED dělá CPaulaCore jednou na součet všech čipů.
// Registry jako na Amize (adresa od $DFF000): 0x96 DMACON (bit 15 SET/CLR,
// bity 0–3 kanály, bit 9 DMAEN), 0xA0 + 16·n: +0 LCH, +2 LCL, +4 LEN (slova),
// +6 PER, +8 VOL.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _paulachip_h
#define _paulachip_h

#include <cstddef>
#include <cstdint>

class CPaulaChip
{
public:
	static constexpr uint32_t PalClock = 3546895;
	static constexpr unsigned Channels = 4;
	static constexpr uint32_t MinPeriod = 124;
	// Adresovatelná chip RAM (LCH 8 bitů + LCL 16 bitů)
	static constexpr uint32_t MaxRam = 16u << 20;

	CPaulaChip();

	// Chip RAM (patří volajícímu); nullptr = ticho
	void SetRam(const int8_t* pRam, uint32_t nSize);
	void SetRate(unsigned nSampleRate);
	// Registry a kanály (DMAEN zapnuto jako po startu systému)
	void Reset();

	void WriteWord(uint32_t nReg, uint16_t nValue);

	// Přičte nFrames prokládaných stereo vzorků; jednotka = bajt vzorku × VOL
	// (jeden kanál naplno = 127 × 64)
	void Render(float* pOut, size_t nFrames);

	bool IsOn(unsigned nChannel) const { return m_Channels[nChannel].bOn; }
	// Kolikrát kanál po startu znovu načetl LC/LEN (0 = hraje první blok)
	uint32_t GetReloads(unsigned nChannel) const { return m_Channels[nChannel].nReloads; }
	uint16_t GetPeriod(unsigned nChannel) const { return m_Channels[nChannel].nPer; }
	uint8_t GetVolume(unsigned nChannel) const { return m_Channels[nChannel].nVol; }
	// Kanál 0 a 3 = vlevo, 1 a 2 = vpravo
	static bool IsRight(unsigned nChannel) { return nChannel == 1 || nChannel == 2; }

private:
	struct TChannel
	{
		uint32_t nLC;       // registr LC (adresa v chip RAM)
		uint16_t nLen;      // registr LEN (slova, 0 = 65 536)
		uint16_t nPer;      // registr PER
		uint8_t nVol;       // registr VOL (0–64)
		bool bOn;           // DMA kanálu běží
		uint32_t nPtr;      // čtená adresa
		uint32_t nLeft;     // zbývá bajtů bloku
		uint32_t nTick;     // zbývá taktů aktuálního bajtu
		int8_t nSample;     // aktuální bajt
		uint32_t nReloads;  // počet načtení LC/LEN po startu
	};

	void StartDma(TChannel& Channel);
	void NextByte(TChannel& Channel);
	int8_t ReadRam(uint32_t nAddress) const { return nAddress < m_nRamSize ? m_pRam[nAddress] : 0; }
	static uint32_t Period(const TChannel& Channel) { return Channel.nPer < MinPeriod ? MinPeriod : Channel.nPer; }

	TChannel m_Channels[Channels];
	uint16_t m_nDmaCon;
	const int8_t* m_pRam;
	uint32_t m_nRamSize;

	// Takty čipu na vzorek výstupu v pevné řádové čárce 16.16 (zlomek se
	// přenáší, průměrně přesně takt/rate); výstup je průměr přes takty vzorku
	uint32_t m_nTickStep;
	uint32_t m_nTickFrac;
};

#endif
