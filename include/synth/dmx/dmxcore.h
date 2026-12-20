//
// dmxcore.h
//
// ACRSynth: engine DMX – MIDI vrstva nad zvukovou částí CDmxAudio (místo
// firmwaru Z80: nota → spuštění hlasové karty v režimu 1–3). Stavba převzatá
// z enginu LinnDrum (linndrumcore.h).
//
//   - Noty na kanálu bicích (výchozí 10, 0 = všechny kanály) spouštějí 24 zvuků
//     DMX (tlačítka panelu: BASS 1–3, SNARE 1–3, HI-HAT CLOSED / ACC / OPEN,
//     TOM 1–6, CYMB 1–3, TAMB 1/2, RIMSHOT, SHAKE 1/2, CLAPS). Číslo tlačítka
//     = režim spouštění karty: 1 = TR0, 2 = TR1, 3 = oba (předpoklad, firmware
//     se neemuluje). Režim 3 má plný referenční proud DAC (nejhlasitější),
//     u tomů nejnižší výšku, u perkusí a činelu první polovinu EPROM.
//   - Preset = kit (mapování not a výstup), viz Kits v .cpp:
//       0 GM kit        GM mapa, velocity volí variantu, mono výstup
//       1 GM stereo kit GM mapa, stereo výstup (pevné panorama karet DMX)
//       2 DMX keys      tlačítka panelu po sobě od noty 36 (C2), stereo
//   - Karty jsou jednohlasé jako v originále: nový úder stejné karty přeruší
//     předchozí (zavřený hi-hat utne otevřený, tom 1 utne tom 2…).
//     Note off se ignoruje (vzorky dohrají).
//   - CC (na kterémkoli kanálu, MIDI CC 102–118 nejsou v GM obsazené):
//       102–109 PITCH ADJ. karet v pořadí táhel: bas, virbl, hi-hat, tom 1,
//               tom 2, činel, perkuse 1, perkuse 2
//       110–117 táhla hlasitosti ve stejném pořadí
//       118 VOLUME (také CC 7 na kanálu bicích)
//     Hodnota 0–127 = poloha potenciometru 0–100 %.
//   - Program change na kanálu bicích = kit, CC 120 (All sound off) a reset
//     zastaví hlasy (All notes off ne, vzorky dohrají).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _dmxcore_h
#define _dmxcore_h

#include <cstddef>
#include <cstdint>

#include "synth/dmx/dmxaudio.h"

class CDmxCore
{
public:
	// Zvuky tlačítek panelu DMX (karta + režim)
	enum TSound
	{
		SoundNone = -1,
		SoundBass1 = 0,
		SoundBass2,
		SoundBass3,
		SoundSnare1,
		SoundSnare2,
		SoundSnare3,
		SoundHihatClosed,
		SoundHihatAccent,
		SoundHihatOpen,
		SoundTom1,
		SoundTom2,
		SoundTom3,
		SoundTom4,
		SoundTom5,
		SoundTom6,
		SoundRide1,
		SoundRide2,
		SoundCrash,
		SoundTamb1,
		SoundTamb2,
		SoundRimshot,
		SoundShake1,
		SoundShake2,
		SoundClaps,
		NumSounds
	};

	// Soubor vzorkové EPROM (ROM_START(obdmx) v MAME): karta, posun, CRC32
	struct TRomFile
	{
		const char* pName;
		CDmxAudio::TVoice Voice;
		uint32_t nOffset;
		uint32_t nCRC32;
	};
	static constexpr size_t RomFileSize = 0x1000; // 2732
	static constexpr size_t NumRomFiles = 15;
	static const TRomFile RomFiles[NumRomFiles];

	static constexpr unsigned NumKits = 3;
	static constexpr uint8_t PitchBaseCC = 102;
	static constexpr uint8_t FaderBaseCC = 110;
	static constexpr uint8_t MasterVolumeCC = 118;

	explicit CDmxCore(unsigned nSampleRate);

	CDmxAudio& GetAudio() { return m_Audio; }
	const CDmxAudio& GetAudio() const { return m_Audio; }

	// Kanál not 1–16, 0 = všechny
	void SetChannel(unsigned nChannel) { m_nChannel = nChannel; }

	void SetKit(unsigned nKit);
	unsigned GetKit() const { return m_nKit; }
	static const char* GetKitName(unsigned nKit);
	static const char* GetSoundName(TSound Sound);
	// Karta a režim zvuku (pro testy)
	static void GetSoundTrigger(TSound Sound, unsigned& nVoice, unsigned& nMode);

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
	CDmxAudio m_Audio;
	unsigned m_nChannel;
	unsigned m_nKit;
	TSound m_LastSound;
};

#endif
