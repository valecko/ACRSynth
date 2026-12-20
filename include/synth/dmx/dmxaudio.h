//
// dmxaudio.h
//
// ACRSynth: engine DMX – zvuková část bicího automatu Oberheim DMX (1981),
// ruční port `dmx_voice_card_device` a mixu `dmx_state` z MAME
// (src/mame/oberheim/dmx.cpp, BSD-3-Clause, copyright-holders: m1macrophage;
// commit 148ff819) bez frameworku MAME a bez CPU Z80 / firmwaru. Spouštění
// hlasů má stejnou sémantiku jako zápisy firmwaru na porty GEN0* / GEN1*
// (trigger TR0 / TR1 karty → režim 1–3).
//
// Hardware (podle MAME):
//   - 8 hlasových karet (bas, virbl, hi-hat, malé tomy, velké tomy, perkuse 1,
//     perkuse 2, činel). Každá má vlastní takt (555 U5 v neobvyklém zapojení,
//     trimr PITCH ADJ.), čítač 4040 adresuje vzorkovou EPROM 2732 (činel 8×),
//     DAC AM6070 (companding DAC-76) s převodem proud → napětí 2,4k.
//   - Tři režimy spouštění (TR0, TR1, oba) volí podle propojek karty výšku
//     (tomy: napětí CV 555), hlasitost (referenční proud DAC), délku doznění
//     (RC obálka C3 jako VCA na Iref) nebo polovinu EPROM (perkuse, činel).
//   - Za DAC kaskáda tří Sallen-Key dolních propustí (~10 kHz nebo ~16 kHz),
//     oddělovací kondenzátor 33 µF (RC horní propust), táhlo hlasitosti a
//     pevné panorama odpory do sčítacích zesilovačů L / P, MASTER VOLUME.
//
// Odchylky od MAME (zjednodušení):
//   - Vzorky se převzorkují na výstupní frekvenci lineární interpolací mezi
//     hodnotami DAC (MAME drží hodnotu DAC do dalšího taktu, DAC běží na 8×
//     výstupní frekvenci); filtry Sallen-Key počítají na výstupní frekvenci.
//   - Metronom (click) se nepřenáší (není bicí zvuk).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _dmxaudio_h
#define _dmxaudio_h

#include <cstddef>
#include <cstdint>

class CDmxAudio
{
public:
	// Hlasové karty (enum voice_card_indices v MAME)
	enum TVoice
	{
		VoiceBass = 0,
		VoiceSnare,
		VoiceHihat,
		VoiceSmallToms,
		VoiceLargeToms,
		VoicePerc1,
		VoicePerc2,
		VoiceCymbal,
		NumVoices
	};

	// Táhla a trimry v pořadí panelu (fader_p1–p8, pitch_adj_1–8 v MAME)
	enum TFader
	{
		FaderBass = 0,
		FaderSnare,
		FaderHihat,
		FaderTom1,
		FaderTom2,
		FaderCymbal,
		FaderPerc1,
		FaderPerc2,
		NumFaders
	};

	// Velikost vzorkové paměti karty v bajtech (= počet vzorků)
	static constexpr size_t RomSize[NumVoices] = {0x1000, 0x1000, 0x1000, 0x1000, 0x1000, 0x1000, 0x1000, 0x8000};

	// Výchozí polohy (PORT_ADJUSTER v MAME)
	static constexpr float DefaultPitch = 50.0f;
	static constexpr float DefaultVolume = 100.0f;
	static constexpr float DefaultMasterVolume = 100.0f;

	explicit CDmxAudio(unsigned nSampleRate);

	CDmxAudio(const CDmxAudio&) = delete;
	CDmxAudio& operator=(const CDmxAudio&) = delete;

	// Data karty (RomSize[Voice] bajtů, patří volajícímu a musí žít); nullptr = ticho
	void SetRom(TVoice Voice, const uint8_t* pData) { m_pRom[Voice] = pData; }

	// Zastaví hlasy a vynuluje filtry (potenciometry zůstanou)
	void Reset();

	// Spuštění karty (dmx_voice_card_device::trigger): TR0 = režim 1, TR1 = režim 2,
	// oba = režim 3
	void Trigger(unsigned nVoice, bool bTr0, bool bTr1);

	// Potenciometry 0–100 % podle táhla panelu (pitch: větší = výš, jako MAME)
	void SetPitch(TFader Fader, float nPercent);
	float GetPitch(TFader Fader) const { return m_nPitch[Fader]; }
	void SetVolume(TFader Fader, float nPercent);
	void SetMasterVolume(float nPercent);
	// Výstup stereo (pevné panorama karet) nebo mono (MAME "Output" Mono / Stereo)
	void SetStereo(bool bStereo) { m_bStereo = bStereo; }
	bool GetStereo() const { return m_bStereo; }

	// Výstup: prokládané stereo, nFrames rámců (přepisuje buffer)
	void Render(float* pOut, size_t nFrames);

	// Počet hrajících karet (0–8)
	unsigned GetActiveVoices() const;

	// Pro testy: takt vzorků karty v Hz pro režim 1–3, referenční proud DAC (A)
	// a časová konstanta doznění (s, 0 = bez doznění) pro režim 1–3
	float GetSampleRate(unsigned nVoice, unsigned nMode) const;
	float GetIref(unsigned nVoice, unsigned nMode) const;
	float GetDecayTau(unsigned nVoice, unsigned nMode) const;
	// Pro testy: modul přenosu kaskády Sallen-Key karty na kmitočtu nFreq (Hz)
	float GetFilterResponse(unsigned nVoice, float nFreq) const;

private:
	// Biquad (filter_biquad_device, typ LOWPASS, transponovaná přímá forma II)
	struct TBiquad
	{
		float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
		float z1 = 0, z2 = 0;
	};

	struct TCard
	{
		// Stav (dmx_voice_card_device)
		bool bCounting = false;
		uint16_t nCounter = 0;
		uint8_t nMode = 0;
		bool bDecaying = false;

		// Takt a interpolace hodnot DAC
		float nPhase = 0.0f;
		float nPrev = 0.0f;
		float nCur = 0.0f;
		float nRate[4] = {0, 0, 0, 0}; // podle režimu (index 0 = bez variací)

		// Zisk: obálka va_rc_eg na Iref, nebo pevný Iref
		float nIref[4] = {0, 0, 0, 0};
		float nDecayR[4] = {0, 0, 0, 0};
		float nEgV = 0.0f;
		float nEgTarget = 0.0f;
		float nEgCoef = 0.0f;
		float nFixedIref = 0.0f;

		TBiquad Filter[3];
		float nFilterGain = 1.0f;
		float nLastIn = 0.0f;
		float nLastOut = 0.0f;

		// Oddělovací kondenzátor a mix
		float nHpfState = 0.0f;
		float nHpfCoef = 0.0f;
		float nGainLeft = 0.0f;
		float nGainRight = 0.0f;
	};

	float RcCoef(float nR, float nC) const;
	void InitCard(unsigned nVoice);
	void ComputePitch(unsigned nVoice);
	void UpdateMix(unsigned nVoice);
	void UpdateMaster();
	void Tick(unsigned nVoice);
	bool IsDecayEnabled(unsigned nVoice) const;
	bool IsEarlyDecayEnabled(unsigned nVoice) const;

	const float m_nSampleRate;
	const uint8_t* m_pRom[NumVoices];

	float m_nPitch[NumFaders];
	float m_nVolume[NumFaders];
	float m_nMasterVolume;
	float m_nMasterGain;
	bool m_bStereo;

	TCard m_Card[NumVoices];
};

#endif
