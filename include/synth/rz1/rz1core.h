//
// rz1core.h
//
// ACRSynth: engine RZ1 – MIDI vrstva nad CRZ1Audio (místo firmwaru uPD7811:
// nota → příkaz „hraj“ uPD934G se zvukem, kanálem a efektem).
//
//   - Noty na kanálu bicích (výchozí 10, 0 = všechny kanály) spouštějí 12 zvuků
//     RZ-1 z ROM a 4 vlastní vzorky (sampling, WAV ze SD).
//   - Velocity >= AccentVelocity = akcent (efekt 3, plná hlasitost), jinak
//     normál (efekt 2, × 0,4) – jako tlačítko ACCENT originálu.
//   - Preset = kit, viz Kits v .cpp:
//       0 GM kit        GM mapa, vše uprostřed (originál je mono)
//       1 GM stereo kit GM mapa, panorama jako sada z pohledu hráče
//       2 RZ-1 pads     tlačítka zvuků po sobě od noty 36 (C2), vzorky 1–4 na konci
//     V GM kitech jsou vzorky 1–4 na notách 60–63.
//   - Zvuky jednoho kanálu čipu se přerušují (tom 1 / tom 2, tom 3 / basový
//     buben, rimshot / virbl, hi-hat, tleskání / ride, zvon / crash, vzorky
//     1 / 2, vzorky 3 / 4). Note off se ignoruje.
//   - CC (na kterémkoli kanálu):
//       102–109 ladění (±12 půltónů, 64 = originál): basový buben, virbl,
//               rimshot, tomy, hi-hat, tleskání, zvon, činely
//       110–117 hlasitost: basový buben, virbl, rimshot, tomy, hi-hat,
//               tleskání + zvon, činely, vzorky 1–4
//       118 hlavní hlasitost (také CC 7 na kanálu bicích)
//   - Program change na kanálu bicích = kit, CC 120 a reset zastaví zvuky.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _rz1core_h
#define _rz1core_h

#include <cstddef>
#include <cstdint>

#include "synth/rz1/rz1audio.h"

class CRZ1Core
{
public:
	// Soubory ROM podle ROM_START(rz1) v MAME (CPU a program se nepoužívají)
	struct TRomFile
	{
		const char* pName;
		CRZ1Audio::TRom Rom;
		uint32_t nCRC32;
	};
	static constexpr size_t NumRomFiles = 2;
	static const TRomFile RomFiles[NumRomFiles];
	// Soubory vlastních vzorků 1–4 (volitelné)
	static const char* const SampleFiles[CRZ1Audio::NumUserSamples];
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

	// WAV (PCM 8/16 bitů, mono nebo stereo, libovolný takt) → PCM 8 bitů se
	// znaménkem 20 kHz, nejvýš nMax bajtů; vrací délku, 0 = chyba formátu
	static size_t DecodeWav(const uint8_t* pData, size_t nSize, int8_t* pOut, size_t nMax);

	static constexpr unsigned NumKits = 3;
	static constexpr uint8_t PadBaseNote = 36;
	static constexpr uint8_t SampleBaseNote = 60;
	static constexpr uint8_t AccentVelocity = 100;
	static constexpr uint8_t KnobBaseCC = 102;
	static constexpr uint8_t FaderBaseCC = 110;
	static constexpr uint8_t MasterVolumeCC = 118;

	explicit CRZ1Core(unsigned nSampleRate);

	CRZ1Audio& GetAudio() { return m_Audio; }
	const CRZ1Audio& GetAudio() const { return m_Audio; }

	void SetChannel(unsigned nChannel) { m_nChannel = nChannel; }

	void SetKit(unsigned nKit);
	unsigned GetKit() const { return m_nKit; }
	static const char* GetKitName(unsigned nKit);
	static const char* GetSoundName(int nSound);

	// Zvuk noty v kitu, −1 = žádný
	int NoteToSound(unsigned nKit, uint8_t nNote) const;

	void Trigger(int nSound, uint8_t nVelocity);
	void ShortMessage(uint32_t nMessage);
	void AllSoundOff() { m_Audio.Reset(); }
	void ResetControls();

	void Render(float* pOut, size_t nFrames) { m_Audio.Render(pOut, nFrames); }

	int GetLastSound() const { return m_nLastSound; }

private:
	void ApplyKitPan();

	CRZ1Audio m_Audio;
	unsigned m_nChannel;
	unsigned m_nKit;
	int m_nLastSound;
};

#endif
