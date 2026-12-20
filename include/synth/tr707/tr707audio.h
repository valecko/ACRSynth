//
// tr707audio.h
//
// ACRSynth: engine TR707 – zvuková část bicího automatu Roland TR-707 (1985),
// ruční port `tr707_audio_device` z MAME (src/mame/roland/roland_tr707.cpp,
// BSD-3-Clause, copyright-holders: AJR, m1macrophage; commit 148ff819) bez
// frameworku MAME a bez CPU HD6303 / firmwaru. Spouštění hlasů má stejnou
// sémantiku jako zápisy firmwaru: accent_level_w (0x5000), voice_select_w
// (0x7000) a voice_trigger_w (adresa 0x6000–0x6FFF, bity 0–9 aktivní v nule).
//
// Hardware (podle MAME):
//   - „Multiplex“ sekce: 8 hlasů (bas, virbl, 3 tomy, hi-hat, rimshot/zvon,
//     tleskání/tamburína) z ROM IC34 + IC35 (64 KB, 8 × 8 KB), adresy generuje
//     MB63H114 z 1,6 MHz. Bas, virbl, rim/zvon a tleskání/tamburína mají dvě
//     varianty prokládané v ROM (bit 0 adresy = výběr varianty), 25 kHz;
//     tomy 12,5 kHz, hi-hat 25 kHz. DAC08 s referencí z RC obálky (EG) hlasu
//     = VCA. Hi-hat má navíc horní propust, vlastní EG a VCA (otevřený =
//     pomalé, zavřený = rychlé vybíjení).
//   - „Single“ sekce: crash a ride, každý vlastní ROM 32 KB (IC19, IC22),
//     6bitový DAC 25 kHz, horní propust, EG a jednotranzistorové VCA.
//   - Obálky: kondenzátor se při spuštění nabíjí přes R79 (100 Ω) k napětí
//     akcentu (6bitový DAC, D0–D5), pak se vybíjí přes odpor hlasu.
//   - Mix: pásmová propust hlasu, táhlo hlasitosti (invertující zesilovač),
//     dolní propust 15,9 kHz, pevná panorama odpory do L/P, oddělovací
//     kondenzátor, MASTER VOLUME, výstupní pásmová propust.
//
// Odchylky od MAME (zjednodušení):
//   - Vzorky se převzorkují na výstupní frekvenci lineární interpolací mezi
//     hodnotami DAC (MAME drží hodnotu DAC do dalšího taktu). Takt každého
//     hlasu jde naladit (MIDI vrstva, originál ladění nemá).
//   - Spouštěcí impuls trvá TriggerSeconds (firmware se neemuluje). Každý hlas
//     se nabíjí sám (MAME počítá společné nabíjení více hlasů spuštěných
//     najednou přes R79 – při MIDI notách po jedné se to neuplatní).
//   - Výstupní pásmová propust (0,35 Hz – 12,4 kHz) je oddělovací horní
//     propust + jednopólová dolní propust 12,4 kHz se ziskem z MAME.
//   - Úroveň akcentu se pamatuje u hlasu při spuštění (latch je v originále
//     společný; při notách po jedné je to totéž).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _tr707audio_h
#define _tr707audio_h

#include <cstddef>
#include <cstdint>

class CTR707Audio
{
public:
	// Mux hlasy (enum mux_voice v MAME, pořadí = čítač MB63H114 a bit spouštění)
	enum TMuxVoice
	{
		MuxBass = 0,
		MuxSnare,
		MuxLowTom,
		MuxMidTom,
		MuxHiTom,
		MuxHiHat,
		MuxRimshot, // varianta 1 = kravský zvon
		MuxHandclap, // varianta 1 = tamburína
		NumMuxVoices
	};

	// Činely (bit spouštění 8 + index)
	enum TCymbalVoice
	{
		CymbalCrash = 0,
		CymbalRide,
		NumCymbalVoices
	};

	static constexpr unsigned NumVoices = NumMuxVoices + NumCymbalVoices; // 10 bitů spouštění

	// Kanály mixu (enum mix_channel v MAME = táhla VR202–VR211)
	enum TMix
	{
		MixBass = 0,
		MixSnare,
		MixLowTom,
		MixMidTom,
		MixHiTom,
		MixRimshot,
		MixHandclap,
		MixHiHat,
		MixCrash,
		MixRide,
		NumMixChannels
	};

	// Vzorkové ROM (oblasti ROM_REGION v MAME)
	enum TRom
	{
		RomVoices = 0, // IC34 + IC35, 64 KB
		RomCrash,      // IC19
		RomRide,       // IC22
		NumRoms
	};
	static constexpr size_t RomSize[NumRoms] = {0x10000, 0x8000, 0x8000};

	// Výchozí polohy (PORT_ADJUSTER v MAME): táhla hlasů 100 %, MASTER 50 %
	static constexpr float DefaultLevel = 100.0f;
	static constexpr float DefaultMasterVolume = 50.0f;
	// Délka spouštěcího impulsu firmwaru (odhad, firmware se neemuluje)
	static constexpr float TriggerSeconds = 0.001f;

	explicit CTR707Audio(unsigned nSampleRate);

	CTR707Audio(const CTR707Audio&) = delete;
	CTR707Audio& operator=(const CTR707Audio&) = delete;

	// Data oblasti (RomSize[Rom] bajtů, patří volajícímu a musí žít); nullptr = ticho
	void SetRom(TRom Rom, const uint8_t* pData) { m_pRom[Rom] = pData; }

	// Zastaví hlasy a vynuluje filtry (táhla a ladění zůstanou)
	void Reset();

	// Zápisy firmwaru (sémantika MAME):
	//   AccentLevelWrite: D0–D5 = úroveň akcentu (6bitový DAC)
	//   VoiceSelectWrite: bit 0 bas 2, bit 1 virbl 2, bit 5 zavřený hi-hat,
	//                     bit 6 kravský zvon (místo rimshotu), bit 7 tamburína
	//   Trigger: spustí hlas (bit spouštění 0–9) na TriggerSeconds
	void AccentLevelWrite(uint8_t nData);
	void VoiceSelectWrite(uint8_t nData);
	uint8_t GetVoiceSelect() const { return m_nVoiceSelect; }
	void Trigger(unsigned nVoice);

	// Ladění hlasu v půltónech (−24..24), takt čítače × 2^(n/12)
	void SetTune(unsigned nVoice, float nSemitones);
	float GetTune(unsigned nVoice) const { return nVoice < NumVoices ? m_nTune[nVoice] : 0.0f; }

	// Táhla 0–100 %
	void SetLevel(TMix Mix, float nPercent);
	float GetLevel(TMix Mix) const { return Mix < NumMixChannels ? m_nLevel[Mix] : 0.0f; }
	void SetMasterVolume(float nPercent);
	// Panorama kanálu: true = odpory z MAME, false = do středu (oba odpory průměrem)
	void SetOriginalPan(bool bOriginal);

	// Výstup: prokládané stereo, nFrames rámců (přepisuje buffer)
	void Render(float* pOut, size_t nFrames);

	// Počet hrajících hlasů (čítač běží nebo obálka ještě nedozněla), 0–10
	unsigned GetActiveVoices() const;

	// Takt vzorků hlasu v Hz (efektivní, po výběru varianty; pro testy)
	float GetVoiceRate(unsigned nVoice) const;
	// Délka vzorku hlasu v bajtech ROM (pro testy)
	static unsigned GetVoiceLength(unsigned nVoice);

private:
	// RC obálka (va_rc_eg): napětí se blíží cíli s časovou konstantou R·C
	struct TRcEg
	{
		float nV = 0.0f;
		float nTarget = 0.0f;
		float nCoef = 0.0f; // 1 − exp(−1 / (R·C·fs))
	};

	// Biquad (filter_biquad_device, přímá forma II jako v MAME)
	struct TBiquad
	{
		float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
		float w1 = 0.0f, w2 = 0.0f;
	};

	struct TOnePole
	{
		float nState = 0.0f;
		float nCoef = 0.0f;
	};

	// Hlas: index vzorku, fáze taktu a dvě poslední hodnoty DAC pro interpolaci
	struct TVoice
	{
		bool bRunning = false;   // čítač běží (nedošel na konec)
		uint32_t nIndex = 0;     // index vzorku (efektivní)
		float nPhase = 0.0f;
		float nPrev = 0.0f;
		float nCur = 0.0f;
		float nTriggerSamples = 0.0f; // zbývající délka spouštěcího impulsu
		float nAccentV = 0.0f;        // napětí akcentu při spuštění
		TRcEg Eg;
	};

	float RcCoef(float nR, float nC) const;
	void SetupBandpass(TBiquad& f, float nR1, float nR2, float nC1, float nC2) const;
	static float ProcessBiquad(TBiquad& f, float x);
	void UpdateEg(unsigned nVoice);
	void UpdateHatEg();
	void UpdateMix(unsigned nChannel);
	void UpdateRate(unsigned nVoice);
	void Tick(unsigned nVoice);
	uint8_t RomByte(TRom Rom, uint32_t nAddress) const;
	uint8_t MuxSample(unsigned nVoice, uint32_t nCounter) const;

	const float m_nSampleRate;
	const uint8_t* m_pRom[NumRoms];

	TVoice m_Voice[NumVoices];
	float m_nRate[NumVoices];     // efektivní takt vzorků × ladění
	float m_nTune[NumVoices];
	float m_nAccentLevel;         // napětí akcentu (accent_level_w)
	uint8_t m_nVoiceSelect;
	bool m_bHatClosed;

	// Hi-hat: horní propust a vlastní EG / VCA
	TOnePole m_HatHpf;
	TRcEg m_HatEg;
	// Činely: horní propust
	TOnePole m_CymbalHpf[NumCymbalVoices];

	// Mix
	float m_nLevel[NumMixChannels];
	float m_nMasterVolume;
	bool m_bOriginalPan;
	TBiquad m_Bpf[NumMixChannels];
	float m_nBpfR2[NumMixChannels];
	float m_nChannelGain[NumMixChannels]; // −50k / R2 × táhlo
	TOnePole m_Lpf[NumMixChannels];
	float m_nGainLeft[NumMixChannels];
	float m_nGainRight[NumMixChannels];
	TOnePole m_DcBlock[2];
	TOnePole m_OutLpf[2];
	float m_nOutGain;
};

#endif
