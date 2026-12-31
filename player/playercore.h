//
// playercore.h
//
// ACRMidiPlayer: jádro bez okna. Spojuje přehrávač SMF (CMIDIPlayer), jeden engine
// (CEngineHost) a výrobu zvuku. Čas skladby neběží podle hodin, ale podle
// vyrobených vzorků: Render() posouvá skladbu po kouscích ChunkFrames, takže
// stejně funguje přehrávání do zvukové karty i do souboru (host testy).
// Bez závislosti na platformě; vše se volá z jednoho vlákna.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _player_playercore_h
#define _player_playercore_h

#include <circle/types.h>

#include "enginehost.h"
#include "midimonitor.h"
#include "midiplayer.h"

class CPlayerCore : private CMIDIPlayer::IHost
{
public:
	static constexpr unsigned ChannelCount = 16;

	CPlayerCore();

	// mt32-pi.cfg z kořenové složky (ACR_SetRootDirectory)
	void Initialize();

	CEngineHost& GetEngines() { return m_Engines; }
	const CEngineHost& GetEngines() const { return m_Engines; }
	CMIDIPlayer& GetPlayer() { return m_Player; }
	const CMIDIPlayer& GetPlayer() const { return m_Player; }
	unsigned GetSampleRate() const { return m_Engines.GetSampleRate(); }

	// Vymění engine; hrající skladba pokračuje (nový engine dostane programy a
	// ovladače kanálů). false = engine není dostupný, do výběru jiného je ticho.
	bool SelectEngine(unsigned nIndex);
	// Další / předchozí banka (varianta enginu)
	bool StepVariant(int nDelta);

	// Načte skladbu z paměti (obsah souboru SMF) a začne hrát
	bool Play(const u8* pData, size_t nSize, const char* pName);

	// Vyrobí nFrames stereo vzorků (L, R prokládaně) a posune čas skladby
	void Render(s16* pOutBuffer, size_t nFrames);

	// Kanály 0-15 pro obrazovku: program (-1 = kanál ve skladbě ještě nehrál),
	// nejvyšší znějící nota (-1 = žádná), úrovně 0-1 z CMIDIMonitor
	int GetProgram(unsigned nChannel) const;
	int GetNote(unsigned nChannel) const;
	void GetLevels(float* pLevels, float* pPeaks);

private:
	static constexpr size_t ChunkFrames = 128; // 2,7 ms při 48 kHz
	static constexpr u8 Unknown = 0xFF;

	virtual void PlayerShortMessage(u32 nMessage) override;
	virtual void PlayerSysExMessage(const u8* pData, size_t nSize) override;

	CEngineHost m_Engines;
	CMIDIPlayer m_Player;
	CMIDIMonitor m_Monitor;

	unsigned m_nClock;        // µs, čas pro CMIDIPlayer::Update
	u64 m_nClockRemainder;    // zbytek po dělení vzorkovací frekvencí

	u8 m_Programs[ChannelCount];
	bool m_Used[ChannelCount];
	u32 m_Notes[ChannelCount][4];
};

#endif
