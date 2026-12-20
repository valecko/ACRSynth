//
// paulacore.h
//
// ACRSynth: engine Paula – MIDI přehrávač vzorků z modulů MOD na čipu Paula.
//
// Hraje jako přehrávač ProTrackeru: pro notu zapíše čipu LC/LEN vzorku,
// periodu a hlasitost, zapne DMA kanálu a hned přepíše LC/LEN na smyčku
// vzorku (nebo na ticho), takže smyčka hraje stejně jako na Amize.
//   - Hlasy: 4 kanály jedné Pauly (věrně), nebo 2–4 čipy = 8–16 hlasů.
//     Volný hlas, jinak se krade nejstarší. Kanály 0+3 hrají vlevo, 1+2
//     vpravo; CC 10 (pan) vybere stranu, pokud je výrazně mimo střed.
//   - Ladění: perioda 428 (C-2 ProTrackeru, 8287 Hz) zní na notě nBaseNote
//     (výchozí 60 = C4), finetune vzorku posune o osminy půltónu, perioda je
//     celé číslo jako v registru (vysoké noty mírně rozladěné, jako na Amize);
//     pod periodou 124 (DMA nestíhá) výška už neroste.
//   - Kanál = vzorek podle bank select (CC 0) × 128 + program. Kanál 10 je
//     bicí sada: nota 36 = vzorek podle banky a programu kanálu 10, každá
//     další klávesa další vzorek, vše v nativní výšce; vzorky bez smyčky
//     dohrají celé (note off je nezastaví).
//   - Hlasitost = hlasitost vzorku × velocity × CC 7 × CC 11 → VOL 0–64.
//   - Note off vypne DMA hned (Paula nemá obálku), CC 64 drží noty.
//   - Výstup: dolní propust Amigy 500 (RC, 4,42 kHz, 6 dB/okt., vždy)
//     a filtr LED (Butterworth 3,28 kHz, 12 dB/okt.) přepínaný CC 80.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _paulacore_h
#define _paulacore_h

#include <cstddef>
#include <cstdint>

#include "synth/paula/modbank.h"
#include "synth/paula/paulachip.h"

class CPaulaCore
{
public:
	static constexpr unsigned MaxChips = 4;
	static constexpr unsigned MaxVoices = MaxChips * CPaulaChip::Channels;
	static constexpr unsigned MIDIChannels = 16;
	static constexpr unsigned DrumChannel = 9;
	static constexpr unsigned DrumBaseNote = 36;
	static constexpr uint32_t BasePeriod = 428; // C-2 ProTrackeru
	static constexpr uint8_t LedFilterCC = 80;

	explicit CPaulaCore(unsigned nSampleRate);

	CPaulaCore(const CPaulaCore&) = delete;
	CPaulaCore& operator=(const CPaulaCore&) = delete;

	// Počet čipů 1..4 (hlasy = 4 × čipy)
	void SetChips(unsigned nChips);
	unsigned GetVoices() const { return m_nChips * CPaulaChip::Channels; }
	// MIDI nota, na které perioda 428 hraje nativní výšku vzorku
	void SetBaseNote(int nNote) { m_nBaseNote = nNote; }

	// Nová banka (patří volajícímu, musí žít, dokud se nenastaví jiná);
	// hlasy se zastaví. Volat pod zámkem.
	void SetBank(const CModBank* pBank);

	// Kanálové zprávy (3 bajty v u32 jako v mt32-pi); 0xFF = reset kanálů
	void ShortMessage(uint32_t nMessage);
	// Celá zpráva F0 ... F7: GM / GS reset
	void SysEx(const uint8_t* pData, size_t nSize);
	void AllSoundOff();

	void SetLedFilter(bool bOn) { m_bLedFilter = bOn; }
	bool GetLedFilter() const { return m_bLedFilter; }

	// Prokládané stereo, přepíše buffer; 1,0 = dva kanály jedné strany naplno
	void Render(float* pOutBuffer, size_t nFrames);

	unsigned GetActiveVoices() const;
	// Vzorek kanálu (bank × 128 + program)
	size_t GetChannelSample(uint8_t nChannel) const;
	// Perioda posledního spuštěného hlasu (test ladění)
	uint16_t GetVoicePeriod(unsigned nVoice) const;

private:
	struct TChannel
	{
		uint8_t nProgram;
		uint8_t nBank;
		uint8_t nVolume;
		uint8_t nExpression;
		uint8_t nPan;
		bool bSustain;
		int16_t nBend;         // -8192..8191
		uint8_t nBendRange;    // půltóny
		uint8_t nRpnMsb, nRpnLsb;
	};

	struct TVoice
	{
		bool bActive;
		bool bReleased;   // note off při držení CC 64
		bool bOneShot;    // vzorek bez smyčky
		uint8_t nChannel;
		uint8_t nNote;
		uint8_t nVelocity;
		uint32_t nSample;
		uint32_t nAge;
	};

	void ResetChannels();
	void NoteOn(uint8_t nChannel, uint8_t nNote, uint8_t nVelocity);
	void NoteOff(uint8_t nChannel, uint8_t nNote);
	void ControlChange(uint8_t nChannel, uint8_t nController, uint8_t nValue);
	void StopVoice(unsigned nVoice);
	unsigned AllocateVoice(uint8_t nChannel, uint8_t nNote);
	void UpdatePeriod(unsigned nVoice);
	void UpdateVolume(unsigned nVoice);
	void WriteVoice(unsigned nVoice, uint32_t nOffset, uint16_t nValue);

	unsigned m_nSampleRate;
	unsigned m_nChips;
	int m_nBaseNote;
	const CModBank* m_pBank;
	CPaulaChip m_Chips[MaxChips];
	TChannel m_Channels[MIDIChannels];
	TVoice m_Voices[MaxVoices];
	uint32_t m_nAgeCounter;

	// Filtry výstupu
	bool m_bLedFilter;
	float m_nRcCoeff;
	float m_RcState[2];
	float m_LedB0, m_LedB1, m_LedB2, m_LedA1, m_LedA2;
	float m_LedState[2][2];
};

#endif
