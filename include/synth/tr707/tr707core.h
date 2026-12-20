//
// tr707core.h
//
// ACRSynth: engine TR707 – MIDI vrstva nad zvukovou částí CTR707Audio (místo
// firmwaru HD6303: nota → zápisy accent_level_w, voice_select_w a spuštění).
//
//   - Noty na kanálu bicích (výchozí 10, 0 = všechny kanály) spouštějí 15 zvuků
//     TR-707 (16 padů, oba „Closed Hi Hat“ jsou stejný zvuk).
//   - Velocity = úroveň akcentu (6bitový DAC napětí obálek, D0–D5): 1 → 24,
//     127 → 63 (firmware se neemuluje, originál má jen „normál“ a „akcent“).
//   - Preset = kit, viz Kits v .cpp:
//       0 GM kit       GM mapa, panorama pevnými odpory mixu jako originál
//       1 GM mono kit  GM mapa, vše uprostřed
//       2 TR-707 pads  pady 1–16 po sobě od noty 36 (C2)
//   - Hlasy jsou jako v originále: nový úder stejného hlasu přeruší předchozí,
//     varianty jednoho hlasu (bas 1/2, virbl 1/2, rimshot/zvon, tleskání/
//     tamburína) se navzájem přerušují, zavřený hi-hat utne otevřený.
//     Note off se ignoruje (vzorky dohrají).
//   - CC (na kterémkoli kanálu, MIDI CC 102–118 nejsou v GM obsazené):
//       102–109 ladění (±12 půltónů, 64 = originál): bas, virbl, tomy, rimshot/
//               zvon, tleskání/tamburína, hi-hat, crash, ride
//       110–117 táhla hlasitosti: bas, virbl, tomy, rimshot/zvon, tleskání/
//               tamburína, hi-hat, crash, ride
//       118 MASTER VOLUME (také CC 7 na kanálu bicích)
//   - Program change na kanálu bicích = kit, CC 120 (All sound off) a reset
//     zastaví hlasy.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tr707core_h
#define _tr707core_h

#include <cstddef>
#include <cstdint>

#include "synth/tr707/tr707audio.h"

class CTR707Core
{
public:
	enum TSound
	{
		SoundNone = -1,
		SoundBass1 = 0,
		SoundBass2,
		SoundSnare1,
		SoundSnare2,
		SoundLowTom,
		SoundMidTom,
		SoundHiTom,
		SoundRimshot,
		SoundCowbell,
		SoundHandclap,
		SoundTambourine,
		SoundClosedHat,
		SoundOpenHat,
		SoundCrash,
		SoundRide,
		NumSounds
	};

	// Soubor vzorkové ROM (ROM_START(tr707) v MAME): oblast, posun, CRC32
	struct TRomFile
	{
		const char* pName;
		CTR707Audio::TRom Region;
		uint32_t nOffset;
		uint32_t nCRC32;
	};
	static constexpr size_t RomFileSize = 0x8000; // HN61256P
	static constexpr size_t NumRomFiles = 4;
	static const TRomFile RomFiles[NumRomFiles];
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

	static constexpr unsigned NumKits = 3;
	static constexpr unsigned NumPads = 16;
	static constexpr uint8_t PadBaseNote = 36;
	static constexpr uint8_t KnobBaseCC = 102;
	static constexpr uint8_t FaderBaseCC = 110;
	static constexpr uint8_t MasterVolumeCC = 118;

	explicit CTR707Core(unsigned nSampleRate);

	CTR707Audio& GetAudio() { return m_Audio; }
	const CTR707Audio& GetAudio() const { return m_Audio; }

	// Kanál not 1–16, 0 = všechny
	void SetChannel(unsigned nChannel) { m_nChannel = nChannel; }

	void SetKit(unsigned nKit);
	unsigned GetKit() const { return m_nKit; }
	static const char* GetKitName(unsigned nKit);
	static const char* GetSoundName(TSound Sound);

	TSound NoteToSound(unsigned nKit, uint8_t nNote) const;
	// Úroveň akcentu (D0–D5) pro velocity
	static uint8_t VelocityToAccent(uint8_t nVelocity);

	void Trigger(TSound Sound, uint8_t nVelocity);
	void ShortMessage(uint32_t nMessage);
	void AllSoundOff() { m_Audio.Reset(); }
	// Výchozí táhla, ladění a kit (System reset)
	void ResetControls();

	void Render(float* pOut, size_t nFrames) { m_Audio.Render(pOut, nFrames); }

	TSound GetLastSound() const { return m_LastSound; }

private:
	CTR707Audio m_Audio;
	unsigned m_nChannel;
	unsigned m_nKit;
	TSound m_LastSound;
};

#endif
