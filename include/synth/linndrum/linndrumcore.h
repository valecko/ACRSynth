//
// linndrumcore.h
//
// ACRSynth: engine LinnDrum – MIDI vrstva nad zvukovou částí CLinnDrumAudio
// (místo firmwaru Z80: nota → zápis do latche hlasu).
//
//   - Noty na kanálu bicích (výchozí 10, 0 = všechny kanály) spouštějí 23 zvuků
//     LinnDrumu (tlačítka panelu: BASS 1/2, SNARE 1–3, SIDESTICK, HIHAT 1/2/O,
//     tomy, RIDE 1/2, CRASH, CABASA 1/2, TAMB 1/2, konga, COWBELL, CLAPS).
//     Číslo 1 = plná hlasitost, 2 (3) = tišší varianta děličem nebo proudem DAC.
//   - Preset = kit (mapování not a panorama), viz Kits v .cpp:
//       0 GM kit        GM mapa, velocity < 64 volí tišší variantu, vše uprostřed
//       1 GM stereo kit GM mapa, panorama nástrojů jako sada z pohledu hráče
//       2 LinnDrum keys tlačítka panelu po sobě od noty 36 (C2), bez velocity
//   - Hlasy jsou jednohlasá jádra jako v originále: nový úder stejného jádra
//     přeruší předchozí (hi-hat zavřený utne otevřený, tom utne kongo).
//     Note off se ignoruje (vzorky dohrají).
//   - CC (na kterémkoli kanálu, MIDI CC 102–118 nejsou v GM obsazené):
//       102–107 ladění SNARE, HI TOM, MID TOM, LO TOM, HI CONGAS, LO CONGAS
//       108 HIHAT DECAY, 109 trimr taktu mux hlasů (ladí všechny ostatní)
//       110–117 hlasitost skupin: bas, virbl, sidestick, hi-hat, tomy,
//               činely (ride + crash), konga, perkuse (cabasa, tamb., zvon, tlesk.)
//       118 MASTER VOLUME (také CC 7 na kanálu bicích)
//     Hodnota 0–127 = poloha potenciometru 0–100 %.
//   - Program change na kanálu bicích = kit, CC 120 (All sound off) a reset
//     zastaví hlasy (All notes off ne, vzorky dohrají).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _linndrumcore_h
#define _linndrumcore_h

#include <cstddef>
#include <cstdint>

#include "synth/linndrum/linndrumaudio.h"

class CLinnDrumCore
{
public:
	// Zvuky tlačítek panelu LinnDrumu
	enum TSound
	{
		SoundNone = -1,
		SoundBass1 = 0,
		SoundBass2,
		SoundSnare1,
		SoundSnare2,
		SoundSnare3,
		SoundSidestick,
		SoundHihat1,
		SoundHihat2,
		SoundHihatOpen,
		SoundHiTom,
		SoundMidTom,
		SoundLoTom,
		SoundRide1,
		SoundRide2,
		SoundCrash,
		SoundCabasa1,
		SoundCabasa2,
		SoundTamb1,
		SoundTamb2,
		SoundHiConga,
		SoundLoConga,
		SoundCowbell,
		SoundClaps,
		NumSounds
	};

	// Soubor vzorkové EPROM (ROM_START v MAME): oblast, posun, CRC32;
	// nCRC32 = 0 je NO_DUMP v MAME (volitelný soubor, bez něj hlas mlčí)
	struct TRomFile
	{
		const char* pName;
		CLinnDrumAudio::TRom Region;
		uint32_t nOffset;
		uint32_t nCRC32;
	};
	static constexpr size_t RomFileSize = 0x1000; // 2732
	static constexpr size_t NumRomFiles = 31;
	static const TRomFile RomFiles[NumRomFiles];
	static uint32_t CRC32(const uint8_t* pData, size_t nSize);

	static constexpr unsigned NumKits = 3;
	static constexpr uint8_t KnobBaseCC = 102;
	static constexpr uint8_t FaderBaseCC = 110;
	static constexpr uint8_t MasterVolumeCC = 118;
	static constexpr uint8_t AccentVelocity = 64;

	explicit CLinnDrumCore(unsigned nSampleRate);

	CLinnDrumAudio& GetAudio() { return m_Audio; }
	const CLinnDrumAudio& GetAudio() const { return m_Audio; }

	// Kanál not 1–16, 0 = všechny
	void SetChannel(unsigned nChannel) { m_nChannel = nChannel; }

	void SetKit(unsigned nKit);
	unsigned GetKit() const { return m_nKit; }
	static const char* GetKitName(unsigned nKit);
	static const char* GetSoundName(TSound Sound);

	// Zvuk noty v kitu (nVelocity volí variantu u GM kitů)
	TSound NoteToSound(unsigned nKit, uint8_t nNote, uint8_t nVelocity) const;

	void Trigger(TSound Sound);
	void ShortMessage(uint32_t nMessage);
	void AllSoundOff() { m_Audio.Reset(); }
	// Výchozí stav potenciometrů a kitu (System reset)
	void ResetControls();

	void Render(float* pOut, size_t nFrames) { m_Audio.Render(pOut, nFrames); }

	// Poslední spuštěný zvuk (pro displej)
	TSound GetLastSound() const { return m_LastSound; }

private:
	void ApplyKitPan();

	CLinnDrumAudio m_Audio;
	unsigned m_nChannel;
	unsigned m_nKit;
	TSound m_LastSound;
};

#endif
