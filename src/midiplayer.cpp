//
// midiplayer.cpp
//
// ACRSynth: přehrávač MIDI souborů (viz midiplayer.h). Formát SMF 0 a 1 (i
// zabalený v RIFF .rmi a karaoke .kar): stopy se slévají za běhu, soubor je celý
// v paměti. Čas běží podle CTimer, události se posílají, jakmile nastane jejich čas.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <circle/logger.h>
#include <circle/timer.h>
#include <fatfs/ff.h>

#include "midiplayer.h"
#include "synth/synthbase.h"

LOGMODULE("midiplayer");

namespace
{
	const char MIDIDirectory[] = "midi";
	constexpr u32 DefaultTempo = 500000; // 120 BPM

	// Delší výpadek Update() (načítání banky enginu) čas skladby zastaví, aby se
	// zameškané události neposlaly najednou
	constexpr unsigned MaxStepMicros = 100000;

	bool HasMIDIExtension(const char* pName)
	{
		const char* const pDot = strrchr(pName, '.');
		return pDot && (!strcasecmp(pDot, ".mid") || !strcasecmp(pDot, ".midi") || !strcasecmp(pDot, ".rmi") || !strcasecmp(pDot, ".kar"));
	}

	u32 ReadBE(const u8* pData, unsigned nBytes)
	{
		u32 nValue = 0;
		while (nBytes--)
			nValue = nValue << 8 | *pData++;
		return nValue;
	}

	// Ovladače, které se po výměně enginu pošlou znovu (bank select zvlášť)
	const u8 ChaseCCs[] = {1, 5, 7, 10, 11, 64, 65, 91, 93};
}

CMIDIPlayer::CMIDIPlayer()
	: m_pHost(nullptr),
	  m_pFolders(new char[MaxFolders][MaxName]),
	  m_pFiles(new char[MaxFiles][MaxName]),
	  m_nFolders(0),
	  m_nFolder(0),
	  m_nFiles(0),
	  m_nFile(0),
	  m_LoadedPath{},
	  m_LoadedName{},
	  m_bSelectedLoaded(false),
	  m_pError(nullptr),
	  m_pData(nullptr),
	  m_nSize(0),
	  m_nTracks(0),
	  m_nDivision(1),
	  m_bSMPTE(false),
	  m_nTick(0),
	  m_nTickTime(0),
	  m_nTempo(DefaultTempo),
	  m_nPosition(0),
	  m_nLength(0),
	  m_bLoop(false),
	  m_nLoops(0),
	  m_State(TState::Stopped),
	  m_nPositionSeconds(0),
	  m_nLengthSeconds(0),
	  m_nLastTicks(0),
	  m_pLastSynth(nullptr),
	  m_bSinglePart(false),
	  m_bChase(false),
	  m_nSysEx(0)
{
	memset(m_pFolders, 0, MaxFolders * MaxName);
	memset(m_pFiles, 0, MaxFiles * MaxName);
	memset(m_Channels, 0xFF, sizeof(m_Channels));
	for (TChannel& Channel : m_Channels)
		memset(Channel.Notes, 0, sizeof(Channel.Notes));
}

CMIDIPlayer::~CMIDIPlayer()
{
	Unload();
	delete[] m_pFolders;
	delete[] m_pFiles;
}

// ---------------------------------------------------------------------------
// Složky a soubory
// ---------------------------------------------------------------------------

bool CMIDIPlayer::AddName(char (*pNames)[MaxName], unsigned& nCount, unsigned nMax, const char* pName)
{
	if (nCount >= nMax || strlen(pName) >= MaxName)
	{
		LOGWARN("Too many entries or name too long; skipping \"%s\"", pName);
		return false;
	}

	// Zařazení podle abecedy
	unsigned nPos = nCount;
	while (nPos > 0 && strcasecmp(pNames[nPos - 1], pName) > 0)
		--nPos;
	memmove(pNames + nPos + 1, pNames + nPos, (nCount - nPos) * MaxName);
	snprintf(pNames[nPos], MaxName, "%s", pName);
	++nCount;
	return true;
}

void CMIDIPlayer::Scan()
{
	char OldFolder[MaxName] = "", OldFile[MaxName] = "";
	const bool bHadFile = m_nFile < m_nFiles;
	if (m_nFolder < m_nFolders)
		snprintf(OldFolder, sizeof(OldFolder), "%s", m_pFolders[m_nFolder]);
	if (bHadFile)
		snprintf(OldFile, sizeof(OldFile), "%s", m_pFiles[m_nFile]);

	unsigned nFolders = 0;
	m_nFolders = 0;
	m_nFolder = 0;

	static const char* const Disks[] = {"SD", "USB"};
	for (const char* pDisk : Disks)
	{
		char Path[MaxName];
		snprintf(Path, sizeof(Path), "%s:%s", pDisk, MIDIDirectory);

		DIR Dir;
		FILINFO FileInfo;
		FRESULT Result = f_findfirst(&Dir, &FileInfo, Path, "*");
		const bool bOpened = Result == FR_OK;
		bool bRootFiles = false;
		while (Result == FR_OK && *FileInfo.fname)
		{
			if (!(FileInfo.fattrib & (AM_HID | AM_SYS)) && FileInfo.fname[0] != '.')
			{
				if (FileInfo.fattrib & AM_DIR)
				{
					char Entry[MaxName + 1];
					snprintf(Entry, sizeof(Entry), "%c%s", pDisk[0], FileInfo.fname);
					AddName(m_pFolders, nFolders, MaxFolders, Entry);
				}
				else if (HasMIDIExtension(FileInfo.fname))
					bRootFiles = true;
			}
			Result = f_findnext(&Dir, &FileInfo);
		}
		if (bOpened)
			f_closedir(&Dir);

		// Soubory přímo v midi/ jsou složka bez jména
		if (bRootFiles)
		{
			const char Entry[] = {pDisk[0], '\0'};
			AddName(m_pFolders, nFolders, MaxFolders, Entry);
		}
	}

	bool bSameFolder = false;
	for (unsigned i = 0; i < nFolders; ++i)
		if (!strcmp(m_pFolders[i], OldFolder))
		{
			m_nFolder = i;
			bSameFolder = true;
		}
	m_nFolders = nFolders;
	LOGNOTE("%u MIDI folders found", nFolders);

	ScanFiles();
	if (bSameFolder && bHadFile)
		for (unsigned i = 0; i < m_nFiles; ++i)
			if (!strcmp(m_pFiles[i], OldFile))
				m_nFile = i;
	UpdateSelectedLoaded();
}

void CMIDIPlayer::ScanFiles()
{
	unsigned nFiles = 0;
	m_nFiles = 0;
	m_nFile = 0;

	if (m_nFolder < m_nFolders)
	{
		char Path[MaxPath];
		BuildPath(Path, sizeof(Path));

		DIR Dir;
		FILINFO FileInfo;
		FRESULT Result = f_findfirst(&Dir, &FileInfo, Path, "*");
		const bool bOpened = Result == FR_OK;
		while (Result == FR_OK && *FileInfo.fname)
		{
			if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)) && FileInfo.fname[0] != '.' && HasMIDIExtension(FileInfo.fname))
				AddName(m_pFiles, nFiles, MaxFiles, FileInfo.fname);
			Result = f_findnext(&Dir, &FileInfo);
		}
		if (bOpened)
			f_closedir(&Dir);
	}

	m_nFiles = nFiles;
	UpdateSelectedLoaded();
}

// Cesta vybraného souboru; bez souborů cesta složky
void CMIDIPlayer::BuildPath(char* pBuffer, size_t nSize) const
{
	const char* const pFolder = m_pFolders[m_nFolder];
	const char* const pName = pFolder + 1;
	const bool bFile = m_nFile < m_nFiles;
	snprintf(pBuffer, nSize, "%s:%s%s%s%s%s", pFolder[0] == 'U' ? "USB" : "SD", MIDIDirectory, *pName ? "/" : "", pName,
	         bFile ? "/" : "", bFile ? m_pFiles[m_nFile] : "");
}

void CMIDIPlayer::UpdateSelectedLoaded()
{
	char Path[MaxPath] = "";
	if (m_nFile < m_nFiles)
		BuildPath(Path, sizeof(Path));
	m_bSelectedLoaded = m_pData && !strcmp(Path, m_LoadedPath);
	m_pError = nullptr;
}

const char* CMIDIPlayer::GetFolderName() const
{
	if (m_nFolder >= m_nFolders)
		return "";
	const char* const pFolder = m_pFolders[m_nFolder];
	return pFolder[0] && pFolder[1] ? pFolder + 1 : "midi/";
}

const char* CMIDIPlayer::GetFileName() const
{
	return m_nFile < m_nFiles ? m_pFiles[m_nFile] : "";
}

void CMIDIPlayer::StepFolder(int nDelta)
{
	const int nCount = static_cast<int>(m_nFolders);
	if (nCount == 0)
		return;
	m_nFolder = static_cast<unsigned>((static_cast<int>(m_nFolder) + nDelta + nCount) % nCount);
	ScanFiles();
}

void CMIDIPlayer::StepFile(int nDelta)
{
	const int nCount = static_cast<int>(m_nFiles);
	if (nCount == 0)
		return;
	m_nFile = static_cast<unsigned>((static_cast<int>(m_nFile) + nDelta + nCount) % nCount);
	UpdateSelectedLoaded();
}

// ---------------------------------------------------------------------------
// Přehrávání
// ---------------------------------------------------------------------------

bool CMIDIPlayer::Play()
{
	if (m_nFile >= m_nFiles)
		return false;

	if (m_bSelectedLoaded && m_State == TState::Playing)
		return true;

	if (m_bSelectedLoaded && m_State == TState::Paused)
	{
		Resume();
		return true;
	}

	NotesOff();
	m_State = TState::Stopped;

	char Path[MaxPath];
	BuildPath(Path, sizeof(Path));
	if (!Load(Path, GetFileName()))
		return false;

	ResetChannels();
	m_bChase = false;
	m_State = TState::Playing;
	return true;
}

bool CMIDIPlayer::PlayFile(const char* pPath)
{
	NotesOff();
	m_State = TState::Stopped;

	// Jméno = část cesty za posledním oddělovačem
	const char* pName = pPath;
	for (const char* p = pPath; *p; ++p)
		if (*p == '/' || *p == '\\' || *p == ':')
			pName = p + 1;
	if (!Load(pPath, pName))
		return false;

	UpdateSelectedLoaded();
	ResetChannels();
	m_bChase = false;
	m_State = TState::Playing;
	return true;
}

bool CMIDIPlayer::PlayData(const u8* pData, size_t nSize, const char* pName)
{
	NotesOff();
	m_State = TState::Stopped;
	Unload();

	const char* pError = nullptr;
	if (nSize > MaxFileSize)
		pError = "File too big";
	else if (nSize == 0)
		pError = "Not a MIDI file";
	else
	{
		m_pData = new u8[nSize];
		m_nSize = nSize;
		memcpy(m_pData, pData, nSize);
	}
	// Cesta, kterou nemůže mít žádný soubor seznamu
	if (!Parse("<memory>", pName, pError))
		return false;

	UpdateSelectedLoaded();
	ResetChannels();
	m_bChase = false;
	m_State = TState::Playing;
	return true;
}

void CMIDIPlayer::Resume()
{
	if (!m_pData || m_State == TState::Playing)
		return;

	// Pauza pustila pedál
	if (m_State == TState::Paused && !m_bChase)
		for (u8 i = 0; i < 16; ++i)
			if (m_Channels[i].CC[64] != Unknown && m_Channels[i].CC[64])
				SendFiltered(0xB0 | i, 64, m_Channels[i].CC[64]);
	m_State = TState::Playing;
}

void CMIDIPlayer::Stop()
{
	NotesOff();
	Rewind();
	m_State = TState::Stopped;
}

void CMIDIPlayer::Seek(u64 nMicros)
{
	if (!m_pData)
		return;
	if (nMicros > m_nLength)
		nMicros = m_nLength;

	NotesOff();
	const bool bForward = nMicros >= m_nPosition;
	if (!bForward)
	{
		// Zpět: stav kanálů se složí znovu od začátku
		ResetChannels();
		Rewind();
	}

	// Události přesně v cílovém čase už zahraje Update()
	const u64 nTarget = nMicros * m_nDivision;
	int nTrack;
	while ((nTrack = NextTrack()) >= 0)
	{
		TTrack& Track = m_Tracks[nTrack];
		if (m_nTickTime + (Track.nTick - m_nTick) * m_nTempo >= nTarget)
			break;
		AdvanceTo(Track.nTick);
		ProcessEvent(Track, bForward ? TMode::SkipSysEx : TMode::Skip);
	}

	m_nPosition = nMicros;
	m_nPositionSeconds = static_cast<unsigned>(nMicros / 1000000);
	m_bChase = true;
}

void CMIDIPlayer::Pause()
{
	if (m_State == TState::Playing)
	{
		NotesOff();
		m_State = TState::Paused;
	}
	else if (m_State == TState::Paused)
	{
		Rewind();
		m_State = TState::Stopped;
	}
}

void CMIDIPlayer::Update(unsigned nTicks, CSynthBase* pSynth, bool bSinglePart)
{
	unsigned nElapsed = nTicks - m_nLastTicks;
	m_nLastTicks = nTicks;

	m_bSinglePart = bSinglePart;
	if (pSynth != m_pLastSynth)
	{
		// Jiný engine: starý utišit, nový dostane programy a ovladače kanálů
		if (m_State == TState::Playing && m_pLastSynth)
			m_pLastSynth->AllSoundOff();
		for (TChannel& Channel : m_Channels)
			memset(Channel.Notes, 0, sizeof(Channel.Notes));
		m_pLastSynth = pSynth;
		m_bChase = true;
	}

	if (m_State != TState::Playing)
		return;

	if (m_bChase)
	{
		Chase();
		m_bChase = false;
	}

	if (nElapsed > MaxStepMicros)
		nElapsed = MaxStepMicros;
	m_nPosition += nElapsed;
	m_nPositionSeconds = static_cast<unsigned>(m_nPosition / 1000000);

	const u64 nNow = m_nPosition * m_nDivision;
	int nTrack;
	while ((nTrack = NextTrack()) >= 0)
	{
		TTrack& Track = m_Tracks[nTrack];
		if (m_nTickTime + (Track.nTick - m_nTick) * m_nTempo > nNow)
			return;
		AdvanceTo(Track.nTick);
		ProcessEvent(Track, TMode::Play);
	}

	// Konec skladby
	NotesOff();
	Rewind();
	if (m_bLoop)
	{
		++m_nLoops;
		return;
	}
	m_State = TState::Stopped;
}

// ---------------------------------------------------------------------------
// Soubor SMF
// ---------------------------------------------------------------------------

bool CMIDIPlayer::Load(const char* pPath, const char* pName)
{
	Unload();

	FIL File;
	if (f_open(&File, pPath, FA_READ) != FR_OK)
	{
		LOGERR("Couldn't open \"%s\"", pPath);
		m_pError = "Can't open file";
		return false;
	}

	const char* pError = nullptr;
	const size_t nSize = static_cast<size_t>(f_size(&File));
	if (nSize > MaxFileSize)
		pError = "File too big";
	else if (nSize == 0)
		pError = "Not a MIDI file";
	else
	{
		m_pData = new u8[nSize];
		m_nSize = nSize;
		UINT nRead = 0;
		if (!m_pData || f_read(&File, m_pData, nSize, &nRead) != FR_OK || nRead != nSize)
			pError = "Read error";
	}
	f_close(&File);
	return Parse(pPath, pName, pError);
}

// Soubor je v m_pData (pError = chyba čtení): hlavička, délka, jméno
bool CMIDIPlayer::Parse(const char* pPath, const char* pName, const char* pError)
{
	if (!pError)
		pError = ParseHeader();
	if (pError)
	{
		LOGERR("\"%s\": %s", pPath, pError);
		Unload();
		m_pError = pError;
		return false;
	}

	// Délka: celý soubor nanečisto
	Rewind();
	int nTrack;
	while ((nTrack = NextTrack()) >= 0)
	{
		AdvanceTo(m_Tracks[nTrack].nTick);
		ProcessEvent(m_Tracks[nTrack], TMode::Scan);
	}
	m_nLength = m_nTickTime / m_nDivision;
	m_nLengthSeconds = static_cast<unsigned>(m_nLength / 1000000);
	m_nLoops = 0;
	Rewind();

	snprintf(m_LoadedPath, sizeof(m_LoadedPath), "%s", pPath);
	snprintf(m_LoadedName, sizeof(m_LoadedName), "%s", pName);
	m_bSelectedLoaded = true;
	m_pError = nullptr;
	LOGNOTE("Loaded \"%s\": %u tracks, %u s", pPath, m_nTracks, static_cast<unsigned>(m_nLengthSeconds));
	return true;
}

void CMIDIPlayer::Unload()
{
	delete[] m_pData;
	m_pData = nullptr;
	m_nSize = 0;
	m_nTracks = 0;
	m_nLength = 0;
	m_nLengthSeconds = 0;
	m_nPositionSeconds = 0;
	m_bSelectedLoaded = false;
	m_LoadedPath[0] = '\0';
}

const char* CMIDIPlayer::ParseHeader()
{
	// Hlavička může být za obalem (RIFF RMID, MacBinary)
	size_t nPos = 0;
	while (nPos + 14 <= m_nSize && nPos < 256 && memcmp(m_pData + nPos, "MThd", 4))
		++nPos;
	if (nPos + 14 > m_nSize || memcmp(m_pData + nPos, "MThd", 4))
		return "Not a MIDI file";

	const u32 nHeaderSize = ReadBE(m_pData + nPos + 4, 4);
	const u32 nFormat = ReadBE(m_pData + nPos + 8, 2);
	const u32 nDivision = ReadBE(m_pData + nPos + 12, 2);
	if (nFormat > 1)
		return "MIDI format 2";

	m_bSMPTE = (nDivision & 0x8000) != 0;
	if (m_bSMPTE)
		// Snímků za sekundu (-24, -25, -29, -30) * tiků na snímek
		m_nDivision = (256 - (nDivision >> 8)) * (nDivision & 0xFF);
	else
		m_nDivision = nDivision;
	if (m_nDivision == 0 || nHeaderSize < 6 || nHeaderSize > m_nSize)
		return "Bad MIDI header";

	m_nTracks = 0;
	nPos += 8 + nHeaderSize;
	while (nPos + 8 <= m_nSize && m_nTracks < MaxTracks)
	{
		const size_t nLength = ReadBE(m_pData + nPos + 4, 4);
		const bool bTrack = !memcmp(m_pData + nPos, "MTrk", 4);
		nPos += 8;
		// Useknutý soubor: hraje se, co v něm je
		const size_t nEnd = nLength > m_nSize - nPos ? m_nSize : nPos + nLength;
		if (bTrack)
			m_Tracks[m_nTracks++] = {nPos, nEnd, 0, 0, false};
		nPos = nEnd;
	}
	return m_nTracks ? nullptr : "No MIDI tracks";
}

void CMIDIPlayer::Rewind()
{
	// Začátky stop se najdou znovu z hlavičky (soubor už prošel kontrolou)
	if (!m_pData || ParseHeader())
		return;

	m_nTick = 0;
	m_nTickTime = 0;
	m_nTempo = m_bSMPTE ? 1000000 : DefaultTempo;
	m_nPosition = 0;
	m_nPositionSeconds = 0;
	m_nSysEx = 0;
	for (unsigned i = 0; i < m_nTracks; ++i)
	{
		m_Tracks[i].bActive = true;
		ReadDelta(m_Tracks[i]);
	}
}

int CMIDIPlayer::NextTrack() const
{
	int nBest = -1;
	for (unsigned i = 0; i < m_nTracks; ++i)
		if (m_Tracks[i].bActive && (nBest < 0 || m_Tracks[i].nTick < m_Tracks[nBest].nTick))
			nBest = static_cast<int>(i);
	return nBest;
}

void CMIDIPlayer::AdvanceTo(u64 nTick)
{
	m_nTickTime += (nTick - m_nTick) * m_nTempo;
	m_nTick = nTick;
}

u8 CMIDIPlayer::ReadByte(TTrack& Track)
{
	if (Track.nPos >= Track.nEnd)
	{
		Track.bActive = false;
		return 0;
	}
	return m_pData[Track.nPos++];
}

u32 CMIDIPlayer::ReadVarLen(TTrack& Track)
{
	u32 nValue = 0;
	for (unsigned i = 0; i < 4; ++i)
	{
		const u8 nByte = ReadByte(Track);
		nValue = nValue << 7 | (nByte & 0x7F);
		if (!(nByte & 0x80))
			break;
	}
	return nValue;
}

void CMIDIPlayer::ReadDelta(TTrack& Track)
{
	if (Track.nPos >= Track.nEnd)
		Track.bActive = false;
	else
		Track.nTick += ReadVarLen(Track);
}

void CMIDIPlayer::ProcessEvent(TTrack& Track, TMode Mode)
{
	u8 nStatus = ReadByte(Track);
	if (!Track.bActive)
		return;

	if (nStatus == 0xFF)
	{
		// Meta událost: jen tempo a konec stopy
		const u8 nType = ReadByte(Track);
		const u32 nLength = ReadVarLen(Track);
		if (!Track.bActive || nType == 0x2F || nLength > Track.nEnd - Track.nPos)
		{
			Track.bActive = false;
			return;
		}
		if (nType == 0x51 && nLength == 3 && !m_bSMPTE)
		{
			const u32 nTempo = ReadBE(m_pData + Track.nPos, 3);
			if (nTempo)
				m_nTempo = nTempo;
		}
		Track.nPos += nLength;
	}
	else if (nStatus == 0xF0 || nStatus == 0xF7)
	{
		const u32 nLength = ReadVarLen(Track);
		if (!Track.bActive || nLength > Track.nEnd - Track.nPos)
		{
			Track.bActive = false;
			return;
		}
		if (Mode >= TMode::SkipSysEx)
			SendSysEx(Track, nStatus, nLength);
		Track.nPos += nLength;
	}
	else
	{
		u8 nData1;
		if (nStatus < 0x80)
		{
			// Running status
			nData1 = nStatus;
			nStatus = Track.nRunning;
		}
		else
			nData1 = ReadByte(Track);

		// Poškozená stopa (data bez statusu, systémová zpráva): konec stopy
		if (nStatus < 0x80 || nStatus >= 0xF0)
		{
			Track.bActive = false;
			return;
		}
		Track.nRunning = nStatus;

		const u8 nType = nStatus & 0xF0;
		const u8 nData2 = nType == 0xC0 || nType == 0xD0 ? 0 : ReadByte(Track);
		if (!Track.bActive)
			return;
		if (Mode == TMode::Play)
			SendChannelMessage(nStatus, nData1 & 0x7F, nData2 & 0x7F);
		else if (Mode != TMode::Scan)
			TrackChannelMessage(nStatus, nData1 & 0x7F, nData2 & 0x7F);
	}

	ReadDelta(Track);
}

// ---------------------------------------------------------------------------
// Zprávy enginu
// ---------------------------------------------------------------------------

// Stav kanálu před filtrem, aby ho dostal i engine vybraný později
void CMIDIPlayer::TrackChannelMessage(u8 nStatus, u8 nData1, u8 nData2)
{
	TChannel& Channel = m_Channels[nStatus & 0x0F];
	switch (nStatus & 0xF0)
	{
		case 0xB0:
			if (nData1 == 121)
			{
				Channel.CC[1] = Channel.CC[11] = Channel.CC[64] = Channel.CC[65] = Unknown;
				Channel.nBendHigh = Unknown;
			}
			else
				Channel.CC[nData1] = nData2;
			break;
		case 0xC0:
			Channel.nProgram = nData1;
			break;
		case 0xE0:
			Channel.nBendLow = nData1;
			Channel.nBendHigh = nData2;
			break;
		default:
			break;
	}
}

void CMIDIPlayer::SendChannelMessage(u8 nStatus, u8 nData1, u8 nData2)
{
	TrackChannelMessage(nStatus, nData1, nData2);
	SendFiltered(nStatus, nData1, nData2);
}

void CMIDIPlayer::SendFiltered(u8 nStatus, u8 nData1, u8 nData2)
{
	const u8 nType = nStatus & 0xF0;
	const u8 nChannel = nStatus & 0x0F;

	// Engine s jedním zvukem: hlasitosti a programy 16 kanálů by se praly o jeden
	// zvuk a ostatní CC jsou u něj parametry (filtr, obálky)
	if (m_bSinglePart && (nChannel == 9 || nType == 0xC0 || (nType == 0xB0 && nData1 != 1 && nData1 != 64 && nData1 < 120)))
		return;

	if (nType == 0x80 || nType == 0x90)
	{
		u32& nNotes = m_Channels[nChannel].Notes[nData1 / 32];
		const u32 nBit = 1u << (nData1 % 32);
		if (nType == 0x90 && nData2)
			nNotes |= nBit;
		else
			nNotes &= ~nBit;
	}

	if (m_pHost)
		m_pHost->PlayerShortMessage(nStatus | nData1 << 8 | static_cast<u32>(nData2) << 16);
}

void CMIDIPlayer::SendSysEx(TTrack& Track, u8 nStatus, u32 nLength)
{
	const u8* const pData = m_pData + Track.nPos;

	// F0 začíná zprávu, F7 pokračuje v dělené; samostatné F7 (escape) se ignoruje
	if (nStatus == 0xF0)
	{
		m_SysEx[0] = 0xF0;
		m_nSysEx = 1;
	}
	else if (m_nSysEx == 0)
		return;

	if (m_nSysEx + nLength > sizeof(m_SysEx))
	{
		LOGWARN("SysEx too long; ignored");
		m_nSysEx = 0;
		return;
	}
	memcpy(m_SysEx + m_nSysEx, pData, nLength);
	m_nSysEx += nLength;

	if (m_nSysEx > 1 && m_SysEx[m_nSysEx - 1] == 0xF7)
	{
		if (m_pHost)
			m_pHost->PlayerSysExMessage(m_SysEx, m_nSysEx);
		m_nSysEx = 0;
	}
}

void CMIDIPlayer::NotesOff()
{
	// Note off jednotlivě (některé enginy neznají CC 123), pak pedál
	for (u8 i = 0; i < 16; ++i)
	{
		TChannel& Channel = m_Channels[i];
		for (u8 nNote = 0; nNote < 128; ++nNote)
			if (Channel.Notes[nNote / 32] & 1u << (nNote % 32))
				SendFiltered(0x80 | i, nNote, 64);
		if (Channel.CC[64] != Unknown && Channel.CC[64])
			SendFiltered(0xB0 | i, 64, 0);
		SendFiltered(0xB0 | i, 123, 0);
	}
}

// Před novým souborem: vrátit jen to, co změnil předchozí
void CMIDIPlayer::ResetChannels()
{
	for (u8 i = 0; i < 16; ++i)
	{
		TChannel& Channel = m_Channels[i];
		SendFiltered(0xB0 | i, 121, 0);
		if (Channel.nBendHigh != Unknown)
			SendFiltered(0xE0 | i, 0, 64);
		if (Channel.CC[7] != Unknown)
			SendFiltered(0xB0 | i, 7, 100);
		if (Channel.CC[10] != Unknown)
			SendFiltered(0xB0 | i, 10, 64);
		if (Channel.CC[0] != Unknown)
			SendFiltered(0xB0 | i, 0, 0);
		if (Channel.CC[32] != Unknown)
			SendFiltered(0xB0 | i, 32, 0);
		memset(&Channel, 0xFF, sizeof(Channel));
		memset(Channel.Notes, 0, sizeof(Channel.Notes));
	}
}

void CMIDIPlayer::Chase()
{
	for (u8 i = 0; i < 16; ++i)
	{
		const TChannel& Channel = m_Channels[i];
		if (Channel.CC[0] != Unknown)
			SendFiltered(0xB0 | i, 0, Channel.CC[0]);
		if (Channel.CC[32] != Unknown)
			SendFiltered(0xB0 | i, 32, Channel.CC[32]);
		if (Channel.nProgram != Unknown)
			SendFiltered(0xC0 | i, Channel.nProgram, 0);
		for (u8 nCC : ChaseCCs)
			if (Channel.CC[nCC] != Unknown)
				SendFiltered(0xB0 | i, nCC, Channel.CC[nCC]);
		if (Channel.nBendHigh != Unknown)
			SendFiltered(0xE0 | i, Channel.nBendLow, Channel.nBendHigh);
	}
}
