//
// midiplayer.h
//
// ACRSynth: přehrávač MIDI souborů (SMF) ze složky midi/ na SD kartě nebo USB
// (ve Windows vedle ACRSynth.exe). Soubor hraje právě vybraný engine; ovládání
// tlačítky a stránku OLED má CPanel (panel.h). Společné pro Pi i Windows.
//
// Vše kromě Get...() / Is...() se volá z jednoho vlákna (na Pi hlavní jádro, ve
// Windows pod zámkem MIDI); Get...() čte i UI jádro, jména leží v pevných polích.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _midiplayer_h
#define _midiplayer_h

#include <circle/types.h>

class CSynthBase;

class CMIDIPlayer
{
public:
	// Kam jdou události souboru (CMT32Pi, CHat): monitory a aktuální engine,
	// bez převodu knobů klávesnice (CControllerMap) a vlastních SysEx F0 7D
	class IHost
	{
	public:
		virtual ~IHost() = default;
		virtual void PlayerShortMessage(u32 nMessage) = 0;
		virtual void PlayerSysExMessage(const u8* pData, size_t nSize) = 0;
	};

	enum class TState
	{
		Stopped,
		Playing,
		Paused,
	};

	CMIDIPlayer();
	~CMIDIPlayer();
	CMIDIPlayer(const CMIDIPlayer&) = delete;
	CMIDIPlayer& operator=(const CMIDIPlayer&) = delete;

	void SetHost(IHost* pHost) { m_pHost = pHost; }

	// Znovu projde složky; výběr zůstane, pokud složka a soubor stále existují
	void Scan();
	void StepFolder(int nDelta);
	void StepFile(int nDelta);

	// Přehraje vybraný soubor; pozastavený pokračuje, už hrající se nemění
	bool Play();
	// Pozastaví; pozastavený vrátí na začátek
	void Pause();

	// Volat co nejčastěji. bSinglePart = engine s jedním zvukem pro všechny
	// kanály: jen noty, bend, modulace a pedál, bez bicích (kanál 10) a bez
	// program change, aby zůstal preset vybraný uživatelem.
	void Update(unsigned nTicks, CSynthBase* pSynth, bool bSinglePart);

	// Engine změnil variantu: znovu poslat programy a ovladače kanálů
	void RequestChase() { m_bChase = true; }

	TState GetState() const { return m_State; }
	unsigned GetFolderCount() const { return m_nFolders; }
	unsigned GetFolderIndex() const { return m_nFolder; }
	const char* GetFolderName() const;
	unsigned GetFileCount() const { return m_nFiles; }
	unsigned GetFileIndex() const { return m_nFile; }
	const char* GetFileName() const; // bez přípony se kreslí v CPanel
	const char* GetPlayingName() const { return m_LoadedName; }
	bool IsSelectedLoaded() const { return m_bSelectedLoaded; }
	unsigned GetPositionSeconds() const { return m_nPositionSeconds; }
	unsigned GetLengthSeconds() const { return m_nLengthSeconds; }
	const char* GetError() const { return m_pError; } // max. 21 znaků, nullptr = v pořádku

private:
	static constexpr unsigned MaxFolders = 128;
	static constexpr unsigned MaxFiles = 512; // v jedné složce
	static constexpr size_t MaxName = 256;    // FatFs LFN
	static constexpr size_t MaxPath = 2 * MaxName + 16;
	static constexpr unsigned MaxTracks = 128;
	static constexpr size_t MaxFileSize = 8 * 1024 * 1024;
	static constexpr size_t MaxSysEx = 6400; // jako CMIDIParser
	static constexpr u8 Unknown = 0xFF;

	struct TTrack
	{
		size_t nPos;
		size_t nEnd;
		u64 nTick; // čas další události
		u8 nRunning;
		bool bActive;
	};

	struct TChannel
	{
		u8 CC[128];
		u8 nProgram;
		u8 nBendLow, nBendHigh;
		u32 Notes[4]; // znějící noty (po filtru)
	};

	void ScanFiles();
	bool AddName(char (*pNames)[MaxName], unsigned& nCount, unsigned nMax, const char* pName);
	void BuildPath(char* pBuffer, size_t nSize) const;
	void UpdateSelectedLoaded();

	bool Load(const char* pPath);
	void Unload();
	const char* ParseHeader();
	void Rewind();
	int NextTrack() const;
	void AdvanceTo(u64 nTick);
	void ProcessEvent(TTrack& Track, bool bSend);
	u8 ReadByte(TTrack& Track);
	u32 ReadVarLen(TTrack& Track);
	void ReadDelta(TTrack& Track);

	void SendChannelMessage(u8 nStatus, u8 nData1, u8 nData2);
	void SendFiltered(u8 nStatus, u8 nData1, u8 nData2);
	void SendSysEx(TTrack& Track, u8 nStatus, u32 nLength);
	void NotesOff();
	void ResetChannels();
	void Chase();

	IHost* m_pHost;

	// Seznamy na haldě (jen jednou při startu)
	char (*m_pFolders)[MaxName]; // první znak: 'S' = SD, 'U' = USB, pak jméno ("" = kořen midi/)
	char (*m_pFiles)[MaxName];
	volatile unsigned m_nFolders, m_nFolder;
	volatile unsigned m_nFiles, m_nFile;

	char m_LoadedPath[MaxPath];
	char m_LoadedName[MaxName];
	volatile bool m_bSelectedLoaded;
	const char* volatile m_pError;

	u8* m_pData;
	size_t m_nSize;
	TTrack m_Tracks[MaxTracks];
	unsigned m_nTracks;
	unsigned m_nDivision; // tiků na čtvrťovou notu (SMPTE: tiků za sekundu)
	bool m_bSMPTE;

	// Čas v jednotkách µs * m_nDivision, aby byl převod tiků přesný
	u64 m_nTick;     // tik poslední zpracované události
	u64 m_nTickTime; // a její čas
	u32 m_nTempo;    // µs na čtvrťovou notu
	u64 m_nPosition; // µs od začátku

	volatile TState m_State;
	volatile unsigned m_nPositionSeconds, m_nLengthSeconds;
	unsigned m_nLastTicks;
	CSynthBase* m_pLastSynth;
	bool m_bSinglePart;
	bool m_bChase;

	TChannel m_Channels[16];
	u8 m_SysEx[MaxSysEx];
	size_t m_nSysEx; // rozpracovaná (dělená) zpráva, 0 = žádná
};

#endif
