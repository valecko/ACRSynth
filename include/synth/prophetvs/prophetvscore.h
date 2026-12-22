//
// prophetvscore.h
//
// ACRSynth: Prophet VS – jádro nástroje pro společný engine „Pico“
// (PicoVintageSynthCollection). Obsluhuje engine PicoFaceVS (Michi71, GPL-3.0+,
// src/synth/prophetvs/picofacevs/) bez Circle a bez CSynthBase: banky programů
// (vlastní nebo SysEx VS), MIDI, knoby jako posun parametrů programu,
// uživatelské vlny z dumpu VS. Soubory nečte – banky .syx předává obal enginu
// (LoadBank). Rozhraní a profil knobů: docs/README_PICO.md, oddíl Prophet VS.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _prophetvscore_h
#define _prophetvscore_h

#include <cstddef>
#include <cstdint>

namespace provs
{
	class Engine;
}

class CProphetVSCore
{
public:
	// Polyfonie je pevná jako u originálu (provs::kMaxVoices)
	static constexpr unsigned Voices = 8;

	CProphetVSCore();
	~CProphetVSCore();

	// nullptr = OK, jinak krátký důvod (max. 21 znaků, pro m_pInitError).
	// Po inicializaci je načtená vlastní banka (LoadFactory).
	const char* Initialize(unsigned nSampleRate);

	// Banka 0 = vlastní programy ACRSynth (GetFactoryCount() programů)
	void LoadFactory();
	// Obsah souboru .syx s dumpy VS (banka F0 01 0A 64, jednotlivé programy
	// F0 01 0A nn, uživatelské vlny F0 01 0A 7F). nullptr = OK, jinak krátká
	// chyba; při chybě zůstane načtená vlastní banka.
	const char* LoadBank(const uint8_t* pData, size_t nSize);

	// MIDI (omni, kanál se nekontroluje)
	void NoteOn(uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nNote);
	void ControlChange(uint8_t nCC, uint8_t nValue);
	void PitchBend(uint16_t nValue);   // 0..16383, 8192 = střed
	void ChannelPressure(uint8_t nValue);
	void ProgramChange(uint8_t nProgram);
	// Celá krátká zpráva (status | data1 << 8 | data2 << 16), rozdělí se výše
	void ShortMessage(uint32_t nMessage);
	// SysEx VS: program do slotu aktuální banky (RAM), uživatelské vlny
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	// Oddělené kanály L/R, libovolný počet vzorků
	void Render(float* pLeft, float* pRight, size_t nFrames);

	unsigned GetActiveVoices() const;
	unsigned GetPresetCount() const;
	unsigned GetPreset() const { return m_nPreset; }
	void SelectPreset(unsigned nPreset);
	// "NN NAME" (číslo a 8 znaků názvu VS bez mezer na konci)
	void GetPresetName(unsigned nPreset, char* pBuffer, size_t nSize) const;
	// Joystick vektoru -1..+1 (CC 16/17), pro informační displej
	float GetJoystickX() const { return m_nJoyX; }
	float GetJoystickY() const { return m_nJoyY; }

	static unsigned GetFactoryCount();

private:
	enum TKnob
	{
		KnobCutoff,
		KnobResonance,
		KnobFilterEnv,
		KnobAttack,
		KnobRelease,
		KnobMixRate,
		KnobLfoRate,
		KnobChorus,
		KnobGlide,
		KnobCount
	};

	void ApplyEdit();
	void ReceiveWaves(const uint8_t* pData, size_t nSize);

	provs::Engine* m_pEngine;
	unsigned m_nPreset;
	uint8_t m_Knob[KnobCount];   // 64 = parametr jak v programu
	float m_nVolume;             // CC 7
	float m_nJoyX, m_nJoyY;

	static constexpr size_t ChunkFrames = 64;
	float m_Interleaved[ChunkFrames * 2];
};

#endif
