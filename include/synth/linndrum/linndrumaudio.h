//
// linndrumaudio.h
//
// ACRSynth: engine LinnDrum – zvuková část bicího automatu Linn LM-2 LinnDrum
// (1982), ruční port `linndrum_audio_device` z MAME (src/mame/linn/linndrum.cpp,
// BSD-3-Clause, copyright-holders: m1macrophage; commit 148ff819) bez frameworku
// MAME a bez CPU Z80 / firmwaru. Spouštění hlasů má stejnou sémantiku jako
// zápisy firmwaru do latchí 0x1F85–0x1F8E (MuxDrumWrite, SnareWrite, TomWrite).
//
// Hardware (podle MAME):
//   - 8 „mux“ hlasů (tamburína, cabasa, tleskání, kravský zvon, basový buben,
//     hi-hat, ride, crash) se společným taktem (74LS627, trimr ladění), každý
//     přes DAC AM6070 (companding DAC-76); bit 1 dat = plná hlasitost, jinak
//     dělič R60/R62 (kromě tleskání a zvonu). Basový buben jde přes filtr
//     CEM3320 s pevnou obálkou, hi-hat přes VCA CEM3360 s RC obálkou (otevřený
//     = pomalé doznění, zavřený = doznění podle potenciometru HIHAT DECAY).
//   - Virbl / sidestick: jeden hlas, takt laděný knobem SNARE, hlasitost
//     přes referenční proud DAC (bity 2 a 3), RC dolní propust 23,7 kHz.
//   - Tomy / konga: jeden hlas, 5 výšek (3 tomy, 2 konga) s vlastními knoby,
//     filtr CEM3320 s pevnou obálkou, 5 výstupů do mixu.
//   - Mix 15 kanálů (hlasitost a panorama jako potenciometry pultu, výpočet
//     zátěže děliče jako v MAME), oddělovací kondenzátory, výstupní dolní
//     propust 15,9 kHz, MASTER VOLUME.
//
// Odchylky od MAME (zjednodušení):
//   - Vzorky se převzorkují na výstupní frekvenci lineární interpolací mezi
//     hodnotami DAC (MAME drží hodnotu DAC do dalšího taktu).
//   - Filtr CEM3320 je 4pólový kaskádní filtr (TPT) se saturací tanh na vstupu
//     (MAME va_lpf4 se nepřenášel), obálky jsou RC jako va_rc_eg.
//   - Metronom (click) a pípnutí (beep) se nepřenáší (nejsou bicí zvuky).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _linndrumaudio_h
#define _linndrumaudio_h

#include <cstddef>
#include <cstdint>

class CLinnDrumAudio
{
public:
	// Pořadí jako enum mux_voices v MAME
	enum TMuxVoice
	{
		MuxTambourine = 0,
		MuxCabasa,
		MuxClap,
		MuxCowbell,
		MuxBass,
		MuxHat,
		MuxRide,
		MuxCrash,
		NumMuxVoices
	};

	// Výšky hlasu tom / konga (enum tom_voices v MAME)
	enum TTomVoice
	{
		TomLowConga = 0,
		TomHiConga,
		TomLowToms,
		TomMidToms,
		TomHiToms,
		NumTomVoices
	};

	// Knoby ladění na panelu + vnitřní trimr taktu mux hlasů a HIHAT DECAY
	enum TKnob
	{
		KnobSnare = 0,
		KnobHiToms,
		KnobMidToms,
		KnobLoToms,
		KnobHiCongas,
		KnobLoCongas,
		KnobHatDecay,
		KnobMuxTuning,
		NumKnobs
	};

	// Kanály mixu (MIXER_CHANNEL_NAMES v MAME bez metronomu)
	enum TMix
	{
		MixBass = 0,
		MixSnare,
		MixSidestick,
		MixHihat,
		MixHiToms,
		MixMidToms,
		MixLoToms,
		MixRide,
		MixCrash,
		MixCabasa,
		MixTamb,
		MixHiCongas,
		MixLoCongas,
		MixCowbell,
		MixClaps,
		NumMixChannels
	};

	// Vzorkové paměti (oblasti ROM_REGION v MAME)
	enum TRom
	{
		RomTambourine = 0,
		RomCabasa,
		RomClap,
		RomCowbell,
		RomBass,
		RomHat,
		RomRide,
		RomCrash,
		RomSidestick,
		RomSnare,
		RomConga,
		RomTom,
		NumRoms
	};

	// Velikost oblasti v bajtech (= počet vzorků)
	static constexpr size_t RomSize[NumRoms] = {0x1000, 0x1000, 0x1000, 0x1000, 0x1000, 0x4000,
	                                            0x8000, 0x8000, 0x1000, 0x1000, 0x2000, 0x2000};

	// Výchozí polohy knobů v procentech (PORT_ADJUSTER v MAME)
	static constexpr float DefaultKnob[NumKnobs] = {25, 60, 50, 40, 52, 40, 50, 25};
	static constexpr float DefaultMasterVolume = 90;

	explicit CLinnDrumAudio(unsigned nSampleRate);

	CLinnDrumAudio(const CLinnDrumAudio&) = delete;
	CLinnDrumAudio& operator=(const CLinnDrumAudio&) = delete;

	// Data oblasti (RomSize[Rom] bajtů, patří volajícímu a musí žít); nullptr = ticho
	void SetRom(TRom Rom, const uint8_t* pData) { m_pRom[Rom] = pData; }

	// Zastaví hlasy a vynuluje filtry (potenciometry zůstanou)
	void Reset();

	// Zápisy do latchí hlasů, sémantika jako v MAME:
	//   mux:   bit 0 = hraj (0 = stop a nulování čítače), bit 1 = plná hlasitost,
	//          bit 2 = otevřený hi-hat
	//   snare: bit 0 = hraj, bit 1 = sidestick, bity 2–3 = hlasitost (Iref DAC)
	//   tom:   bit 0 = hraj, bity 1–3 = výška (0 nízké kongo, 1 vysoké kongo,
	//          4/5/6 nízký / střední / vysoký tom po bitswap<3>(d, 1, 3, 2))
	void MuxDrumWrite(unsigned nVoice, uint8_t nData, bool bStrobe = true);
	void SnareWrite(uint8_t nData);
	void TomWrite(uint8_t nData, bool bStrobe = true);

	// Potenciometry 0–100 % (pan: 0 = vlevo, 100 = vpravo)
	void SetKnob(TKnob Knob, float nPercent);
	float GetKnob(TKnob Knob) const { return m_nKnob[Knob]; }
	void SetVolume(TMix Mix, float nPercent);
	void SetPan(TMix Mix, float nPercent);
	void SetMasterVolume(float nPercent);

	// Výstup: prokládané stereo, nFrames rámců (přepisuje buffer)
	void Render(float* pOut, size_t nFrames);

	// Počet hrajících jader (0–10)
	unsigned GetActiveVoices() const;

	// Takt vzorků v Hz (pro testy): mux hlas, virbl, tom/konga podle výšky
	float GetMuxRate() const { return m_nMuxRate; }
	float GetSnareRate() const { return m_nSnareRate; }
	float GetTomRate(unsigned nTomVoice) const;

	// Hodnota DAC-76 pro bajt vzorku (normovaná −1..1, jako dac76_device bez Iref)
	static float DecodeDac(uint8_t nSample);

private:
	// RC obálka (va_rc_eg): napětí se blíží cíli s časovou konstantou R·C
	struct TRcEg
	{
		float nV = 0.0f;
		float nTarget = 0.0f;
		float nCoef = 0.0f; // 1 − exp(−1 / (R·C·fs))
	};

	// Filtr CEM3320 s obálkou (linndrum_vcf_eg_device + cem3320_lpf4_device)
	struct TVcf
	{
		TRcEg Eg;
		float nHoldSamples = 0.0f; // zbývající doba monostabilního 555
		float nOffsetCurrent = 0.0f;
		float nOutputR = 1.0f;
		float nCvScale = 1.0f;
		float nCvToFreq = 1.0f;
		float nState[4] = {0, 0, 0, 0};
	};

	struct TOnePole
	{
		float nState = 0.0f;
		float nCoef = 0.0f;
	};

	// Hlas: čítač adresy, fáze taktu a dvě poslední hodnoty DAC pro interpolaci
	struct TCounter
	{
		bool bCounting = false;
		uint32_t nAddress = 0;
		float nPhase = 0.0f;
		float nPrev = 0.0f;
		float nCur = 0.0f;
	};

	float RcCoef(float nR, float nC) const;
	void InitVcf(TVcf& Vcf, float nCapacitor, float nEgOutputR, float nCvSummerR, float nTrimmer);
	void TriggerVcf(TVcf& Vcf);
	float ProcessVcf(TVcf& Vcf, float nInput);
	void UpdateMuxPitch();
	void UpdateSnarePitch();
	void UpdateTomPitch();
	void UpdateHatDecay();
	void UpdateMix(unsigned nChannel);
	void UpdateMaster();
	void MuxTick(unsigned nVoice);
	void SnareTick();
	void TomTick();
	uint8_t RomByte(TRom Rom, uint32_t nAddress) const;

	const float m_nSampleRate;
	const uint8_t* m_pRom[NumRoms];

	float m_nKnob[NumKnobs];
	float m_nVolume[NumMixChannels];
	float m_nPan[NumMixChannels];
	float m_nMasterVolume;

	// Mux hlasy
	TCounter m_Mux[NumMuxVoices];
	float m_nMuxGain[NumMuxVoices];
	float m_nMuxRate;
	TVcf m_BassVcf;
	TRcEg m_HatEg;
	float m_nHatHoldSamples;
	bool m_bHatOpen;
	bool m_bHatTriggered;

	// Virbl / sidestick
	TCounter m_Snare;
	bool m_bSidestick;
	float m_nSnareIref;
	float m_nSnareRate;
	TOnePole m_SnareLpf;

	// Tom / konga
	TCounter m_Tom;
	bool m_bTomSelected;
	int m_nTomPitch;
	int m_nTomOutput;
	float m_nTomRate;
	TVcf m_TomVcf;

	// Mix
	float m_nGainLeft[NumMixChannels];
	float m_nGainRight[NumMixChannels];
	TOnePole m_Hpf[NumMixChannels];
	TOnePole m_OutLpf[2];
	float m_nMasterGain;
};

#endif
