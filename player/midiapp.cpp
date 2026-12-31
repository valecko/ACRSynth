//
// midiapp.cpp
//
// ACRMidiPlayer: aplikace přehrávače (viz midiapp.h). Rozvržení a ovládání podle
// src/vgm/VgmApp.cpp z ACRComp.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "midiapp.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "core/FileSys.h"
#include "synth/synthbase.h"

using namespace acr;

namespace
{
	// Barvy palety (16 barev CGA, v textovém režimu atribut popředí / pozadí)
	enum : uint8_t
	{
		ColBlack = 0,
		ColBlue = 1,
		ColCyan = 3,
		ColGray = 7,
		ColDark = 8,
		ColLightGreen = 10,
		ColLightCyan = 11,
		ColLightRed = 12,
		ColYellow = 14,
		ColWhite = 15,
	};
	const uint8_t Back = ColBlue;

	// Rozvržení (textový režim 80x25): kanály vlevo, seznam skladeb vpravo od ListCol
	enum
	{
		RowHeader = 0,
		RowTitle = 2,
		RowEngine = 3,
		RowBank = 4,
		RowTime = 5,
		RowTimeline = 6,
		RowStatus = 7,
		RowChannels = 8,
		ListCol = 41,
		RowListTitle = 8,
		RowList = 9,
		ListRows = 15,
		RowHelp = 24,
		ValueCol = 9,
		ProgramCells = 16, // název programu kanálu
		BarCol = 21,
		BarCells = 14,
		NoteCol = 36,
	};

	const long long SeekStepMicros = 5000000;
	const int VolumeStep = 5;
	const size_t MaxFileBytes = 8 * 1024 * 1024; // jako CMIDIPlayer

	const char Extensions[] = "MID;MIDI;RMI;KAR";

	const char HelpText[] =
		"# Files\n"
		"Enter plays the selected MIDI file (.mid, .midi, .rmi, .kar); the other files of its folder become the track list. "
		"Tab shows all files, Backspace or Esc goes one level up. A file can also be dropped onto the window.\n"
		"\n"
		"# Player keys\n"
		"Space      pause / continue\n"
		"S          stop\n"
		"Left Right seek 5 seconds, Home = start\n"
		"N P        next / previous track (PgDn / PgUp)\n"
		"Up Down    select in the list, Enter = play\n"
		"E          next engine (Shift+E previous)\n"
		"B          next bank / SoundFont (Shift+B previous)\n"
		"L          loop: off / track / list\n"
		"+ -        volume\n"
		"Esc        back to the files\n"
		"F10 or M   menu: engine list, quit\n"
		"\n"
		"# Engines\n"
		"Only one engine is loaded at a time. General MIDI / GS / XG: SoundFont, OPL3, OPL4, SC-55, SC-88, XG, TG100, AWE32, GUS, "
		"AudioPCI, GZ-70SP, SoundScape, SNES. Extra: MT-32 (its own instrument layout), AMY (General MIDI drums only), JV-880.\n"
		"An engine without its ROMs or banks stays in the list; the Engine line says what is missing and where to copy it. "
		"The folders are next to the program, the same as for ACRSynth (sc55/, soundfonts/, opl4/ ...).\n"
		"Switching the engine or the bank can take a few seconds; the music continues with the new engine.\n"
		"\n"
		"# CPU\n"
		"The header shows the load of sound rendering and drawing. Engines that emulate a whole device (SC-55, SC-88, XG, TG100) "
		"need a fast computer; above 100 % the sound breaks up.";

	// Názvy programů General MIDI (nejvýš ProgramCells znaků)
	const char* const ProgramNames[128] = {
		"Grand Piano", "Bright Piano", "El. Grand Piano", "Honky-tonk", "El. Piano 1", "El. Piano 2", "Harpsichord", "Clavinet",
		"Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
		"Drawbar Organ", "Perc. Organ", "Rock Organ", "Church Organ", "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
		"Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar", "Muted Guitar", "Overdrive Guitar", "Distortion Gtr", "Gtr Harmonics",
		"Acoustic Bass", "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
		"Violin", "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Str.", "Harp", "Timpani",
		"Strings 1", "Strings 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
		"Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
		"Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon", "Clarinet",
		"Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
		"Square Lead", "Saw Lead", "Calliope Lead", "Chiff Lead", "Charang Lead", "Voice Lead", "Fifths Lead", "Bass + Lead",
		"New Age Pad", "Warm Pad", "Polysynth Pad", "Choir Pad", "Bowed Pad", "Metallic Pad", "Halo Pad", "Sweep Pad",
		"FX Rain", "FX Soundtrack", "FX Crystal", "FX Atmosphere", "FX Brightness", "FX Goblins", "FX Echoes", "FX Sci-fi",
		"Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai",
		"Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
		"Gtr Fret Noise", "Breath Noise", "Seashore", "Bird Tweet", "Telephone", "Helicopter", "Applause", "Gunshot",
	};

	Video& PrepareVideo(Video& Video)
	{
		Video.setMode(6); // textový VGA 80x25 (720x400, font 9x16)
		Video.setCursor(0, 0, false);
		return Video;
	}

	// UTF-8 → ASCII (jiné znaky = '?'), pro font CP437
	std::string ToAscii(const std::string& s)
	{
		std::string Out;
		for (size_t i = 0; i < s.size(); ++i)
		{
			const unsigned char c = static_cast<unsigned char>(s[i]);
			if (c < 0x80)
				Out += c >= 32 ? static_cast<char>(c) : ' ';
			else if ((c & 0xC0) != 0x80)
				Out += '?'; // začátek vícebajtového znaku
		}
		return Out;
	}

	std::string Lower(std::string s)
	{
		for (char& c : s)
			c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
		return s;
	}

	bool IsTrack(const std::string& Name)
	{
		return fs::matchesExtensions(Name, Extensions);
	}

	std::string StripExt(const std::string& Name)
	{
		const size_t nDot = Name.find_last_of('.');
		return nDot == std::string::npos ? Name : Name.substr(0, nDot);
	}

	std::string FormatTime(u64 nMicros)
	{
		const unsigned nSeconds = static_cast<unsigned>(nMicros / 1000000);
		char Buffer[16];
		snprintf(Buffer, sizeof(Buffer), "%02u:%02u", nSeconds / 60, nSeconds % 60);
		return Buffer;
	}

	std::string NoteName(int nNote)
	{
		if (nNote < 0 || nNote > 127)
			return "";
		static const char* const Names[12] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
		char Buffer[8];
		snprintf(Buffer, sizeof(Buffer), "%s%d", Names[nNote % 12], nNote / 12 - 1);
		return Buffer;
	}

	enum : uint16_t
	{
		MenuMain = 1,
		MenuEngines = 2,
	};
	enum : uint16_t
	{
		CmdHelp = 1,
		CmdEngines,
		CmdBank,
		CmdLoop,
		CmdFiles,
		CmdClose,
		CmdQuit,
		CmdEngineBase = 100, // + index enginu
	};
}

CMidiApp::CMidiApp(Video& Video, const TConfig& Config)
	: m_Video(PrepareVideo(Video)),
	  m_Canvas(m_Video),
	  m_nTrack(-1),
	  m_nSelected(0),
	  m_nListTop(0),
	  m_Screen(TScreen::Browser),
	  m_bQuit(false),
	  m_bTrackEnded(false),
	  m_bStaticDirty(true),
	  m_Loop(TLoop::Off),
	  m_nCPU(-1),
	  m_nPendingEngine(-1),
	  m_nPendingVariant(0),
	  m_bPendingFallback(false),
	  m_bPendingDrawn(false),
	  m_LoadState(TLoadState::Idle)
{
	m_Core.Initialize();

	// První engine se vytvoří v prvním Render() (po prvním Draw)
	m_nPendingEngine = static_cast<int>(Config.nStartEngine < CEngineHost::GetCount() ? Config.nStartEngine : 0);
	m_bPendingFallback = true;

	m_LastDir = Config.StartDir.empty() ? fs::currentDir() : Config.StartDir;
	OpenBrowser(m_LastDir);
	m_Status = std::string("Loading ") + CEngineHost::GetName(m_nPendingEngine) + " ...";
}

CMidiApp::~CMidiApp()
{
	WaitLoad();
}

void CMidiApp::WaitLoad()
{
	if (m_Loader.joinable())
		m_Loader.join();
}

// --- soubory a seznam skladeb -----------------------------------------------------

void CMidiApp::Open(const std::string& Path)
{
	if (Path.empty())
		return;
	if (IsLoading())
	{
		m_PendingOpen = Path;
		return;
	}
	if (IsTrack(Path))
	{
		m_LastDir = fs::parent(Path);
		OpenFile(Path);
	}
	else
		OpenBrowser(Path);
}

void CMidiApp::OpenBrowser(const std::string& Dir, const std::string& Select)
{
	m_Status.clear();
	m_BrowserStatus = "\x01"; // překreslit stavový řádek
	m_pBrowser.reset(new osd::FileBrowser("MIDI player", Dir, Extensions, Select));
	m_Screen = TScreen::Browser;
	m_Canvas.fillCells(0, 0, m_Canvas.columns(), m_Canvas.rows(), m_Canvas.colors().back);
}

void CMidiApp::OpenFile(const std::string& Path)
{
	m_Status.clear();
	m_pBrowser.reset();
	m_pHelp.reset();
	m_pMenu.reset();
	m_Screen = TScreen::Player;
	m_bStaticDirty = true;
	if (BuildPlaylist(fs::parent(Path), fs::fileName(Path)))
		LoadTrack(m_nSelected);
}

bool CMidiApp::BuildPlaylist(const std::string& Dir, const std::string& Selected)
{
	m_Tracks.clear();
	m_Source = Dir;
	std::vector<std::string> Names;
	fs::listDir(Dir, [&](const fs::DirEntry& Entry)
	{
		if (!Entry.isDir && IsTrack(Entry.name))
			Names.push_back(Entry.name);
		return Names.size() < 1000;
	});
	std::sort(Names.begin(), Names.end(), [](const std::string& a, const std::string& b) { return Lower(a) < Lower(b); });

	m_nSelected = 0;
	for (size_t i = 0; i < Names.size(); ++i)
	{
		if (Names[i] == Selected)
			m_nSelected = static_cast<int>(i);
		m_Tracks.push_back(TTrack{StripExt(Names[i]), fs::join(Dir, Names[i])});
	}
	if (m_Tracks.empty())
	{
		// Adresář nejde vypsat, aspoň soubor sám
		if (Selected.empty())
		{
			m_Status = "No MIDI files here";
			return false;
		}
		m_Tracks.push_back(TTrack{StripExt(Selected), fs::join(Dir, Selected)});
	}
	m_nTrack = -1;
	m_nListTop = 0;
	return true;
}

bool CMidiApp::LoadTrack(int nIndex)
{
	if (nIndex < 0 || nIndex >= static_cast<int>(m_Tracks.size()))
		return false;

	const TTrack& Track = m_Tracks[nIndex];
	m_nTrack = nIndex;
	m_nSelected = nIndex;
	m_bStaticDirty = true;
	m_bTrackEnded = false;

	std::vector<uint8_t> Data;
	if (!fs::readFile(Track.Path, Data, MaxFileBytes))
	{
		m_Core.GetPlayer().Stop();
		m_Status = "Cannot read file (too large?)";
		return false;
	}
	if (!m_Core.Play(Data.data(), Data.size(), Track.Name.c_str()))
	{
		const char* const pError = m_Core.GetPlayer().GetError();
		m_Status = pError ? pError : "Not a MIDI file";
		return false;
	}
	m_Core.GetPlayer().SetLoop(m_Loop == TLoop::Track);
	if (!IsBusy())
		m_Status.clear();
	return true;
}

void CMidiApp::NextTrack(int nDelta)
{
	if (m_Tracks.empty())
		return;
	const int nCount = static_cast<int>(m_Tracks.size());
	int nIndex = (m_nTrack < 0 ? m_nSelected : m_nTrack) + nDelta;
	if (nIndex < 0 || nIndex >= nCount)
	{
		if (m_Loop != TLoop::List)
		{
			m_Core.GetPlayer().Stop();
			return;
		}
		nIndex = (nIndex + nCount) % nCount;
	}
	LoadTrack(nIndex);
}

// --- ovládání -----------------------------------------------------------------------

void CMidiApp::TogglePause()
{
	CMIDIPlayer& Player = m_Core.GetPlayer();
	if (Player.GetState() == CMIDIPlayer::TState::Playing)
		Player.Pause();
	else if (Player.IsLoaded())
		Player.Resume();
	else if (!m_Tracks.empty())
		LoadTrack(m_nSelected);
}

void CMidiApp::SeekBy(long long nMicros)
{
	CMIDIPlayer& Player = m_Core.GetPlayer();
	if (!Player.IsLoaded())
		return;
	const long long nPosition = static_cast<long long>(Player.GetPositionMicros()) + nMicros;
	Player.Seek(nPosition < 0 ? 0 : static_cast<u64>(nPosition));
}

void CMidiApp::CycleLoop()
{
	m_Loop = m_Loop == TLoop::Off ? TLoop::Track : m_Loop == TLoop::Track ? TLoop::List : TLoop::Off;
	m_Core.GetPlayer().SetLoop(m_Loop == TLoop::Track);
}

void CMidiApp::ChangeVolume(int nDelta)
{
	CEngineHost& Engines = m_Core.GetEngines();
	Engines.SetMasterVolume(Engines.GetMasterVolume() + nDelta);
}

void CMidiApp::RequestEngine(int nIndex)
{
	const int nCount = static_cast<int>(CEngineHost::GetCount());
	m_nPendingEngine = ((nIndex % nCount) + nCount) % nCount;
	m_nPendingVariant = 0;
	m_bPendingFallback = false;
	m_bPendingDrawn = false;
	m_Status = std::string("Loading ") + CEngineHost::GetName(m_nPendingEngine) + " ...";
}

// Objednaná výměna enginu / banky, až když je hláška na obrazovce: spustí vlákno
// načítání a po jeho konci převezme výsledek
void CMidiApp::DoPending()
{
	if (m_LoadState == TLoadState::Running)
		return;

	if (m_LoadState == TLoadState::Done)
	{
		WaitLoad();
		m_LoadState = TLoadState::Idle;
		m_nPendingEngine = -1;
		m_nPendingVariant = 0;
		m_bPendingFallback = false;
		m_Status.clear();
		m_bStaticDirty = true;
		if (!m_PendingOpen.empty())
		{
			const std::string Path = m_PendingOpen;
			m_PendingOpen.clear();
			Open(Path);
		}
		return;
	}

	if (!IsBusy() || !m_bPendingDrawn)
		return;

	// Okno helpu / menu čte stav enginu: během načítání ho nenechávat otevřené
	if (m_pHelp || m_pMenu)
		CloseOverlay();

	const int nEngine = m_nPendingEngine;
	const int nVariant = m_nPendingVariant;
	const bool bFallback = m_bPendingFallback;
	m_LoadState = TLoadState::Running;
	m_Loader = std::thread([this, nEngine, nVariant, bFallback]()
	{
		if (nEngine >= 0)
		{
			const unsigned nIndex = static_cast<unsigned>(nEngine);
			bool bOK = m_Core.SelectEngine(nIndex);
			// První výběr: místo nedostupného enginu první další dostupný
			for (unsigned i = 1; !bOK && bFallback && i < CEngineHost::GetCount(); ++i)
				bOK = m_Core.SelectEngine((nIndex + i) % CEngineHost::GetCount());
			if (!bOK && bFallback)
				m_Core.SelectEngine(nIndex);
		}
		else
			m_Core.StepVariant(nVariant);
		m_LoadState = TLoadState::Done;
	});
}

// --- help a menu --------------------------------------------------------------------

void CMidiApp::OpenHelp()
{
	m_pHelp.reset(new osd::TextViewer("MIDI player - Help", HelpText));
}

void CMidiApp::OpenMenu()
{
	m_pMenu.reset(new osd::OsdMenu(*this));
	m_pMenu->openMenu(MenuMain);
}

void CMidiApp::buildMenu(uint16_t nMenuID, osd::OsdMenu& Menu)
{
	const CEngineHost& Engines = m_Core.GetEngines();
	if (nMenuID == MenuEngines)
	{
		Menu.setTitle("Engine");
		for (unsigned i = 0; i < CEngineHost::GetCount(); ++i)
			Menu.addItem(CEngineHost::GetName(i), static_cast<uint16_t>(CmdEngineBase + i), true, nullptr, i == Engines.GetIndex() ? 1 : 0);
		return;
	}

	Menu.setTitle("MIDI player");
	Menu.addItem("Help", CmdHelp, true, "F1");
	Menu.addSeparator();
	Menu.addItem("Engine", CmdEngines, true, "E", -1, true);
	Menu.addItem("Next bank / SoundFont", CmdBank, Engines.GetSynth() && Engines.GetSynth()->GetVariantCount() > 0, "B");
	Menu.addItem("Loop: off / track / list", CmdLoop, true, "L");
	Menu.addItem("Files", CmdFiles, m_Screen == TScreen::Player, "Esc");
	Menu.addSeparator();
	Menu.addItem("Close menu", CmdClose, true, "Esc");
	Menu.addItem("Quit player", CmdQuit); // jediný způsob ukončení (Esc jen zpět)
}

void CMidiApp::MenuCommand(uint16_t nCommand)
{
	if (nCommand >= CmdEngineBase)
	{
		CloseOverlay();
		RequestEngine(nCommand - CmdEngineBase);
		return;
	}
	switch (nCommand)
	{
		case CmdHelp:
			CloseOverlay();
			OpenHelp();
			break;
		case CmdEngines:
			m_pMenu->openMenu(MenuEngines);
			break;
		case CmdBank:
			CloseOverlay();
			m_nPendingVariant = 1;
			m_bPendingDrawn = false;
			m_Status = "Loading bank ...";
			break;
		case CmdLoop:
			CycleLoop();
			CloseOverlay();
			break;
		case CmdFiles:
			CloseOverlay();
			m_Core.GetPlayer().Stop();
			OpenBrowser(m_LastDir);
			break;
		case CmdClose:
			CloseOverlay();
			break;
		case CmdQuit:
			CloseOverlay();
			m_bQuit = true;
			break;
	}
}

void CMidiApp::CloseOverlay()
{
	m_pHelp.reset();
	m_pMenu.reset();
	// Obrazovku pod oknem celou znovu
	if (m_Screen == TScreen::Browser)
	{
		m_Canvas.fillCells(0, 0, m_Canvas.columns(), m_Canvas.rows(), m_Canvas.colors().back);
		if (m_pBrowser)
			m_pBrowser->invalidate();
		m_BrowserStatus = "\x01";
	}
	else
		m_bStaticDirty = true;
}

bool CMidiApp::OverlayKey(const KeyEvent& Event)
{
	if (m_pHelp)
	{
		if (m_pHelp->key(Event) == osd::TextViewer::Close)
			CloseOverlay();
		return true;
	}
	if (m_pMenu)
	{
		const osd::OsdMenu::Event MenuEvent = m_pMenu->key(Event);
		if (MenuEvent.type == osd::OsdMenu::Event::Command)
			MenuCommand(MenuEvent.cmd);
		else if (MenuEvent.type == osd::OsdMenu::Event::Close || m_pMenu->empty())
			CloseOverlay();
		return true;
	}
	if (!Event.pressed)
		return false;
	switch (Event.code)
	{
		case KeyF1 + 9: // F10
		case 'm':
		case 'M':
			OpenMenu();
			return true;
		case KeyF1:
		case 'h':
		case 'H':
			OpenHelp();
			return true;
	}
	return false;
}

// --- klávesy ------------------------------------------------------------------------

void CMidiApp::Key(const KeyEvent& Event)
{
	// Během načítání jen prohlížeč souborů (jádro patří vláknu načítání)
	if (IsLoading() && (m_Screen != TScreen::Browser || m_pHelp || m_pMenu))
		return;
	if (!IsLoading() && OverlayKey(Event))
		return;

	if (m_Screen == TScreen::Browser)
	{
		if (!m_pBrowser)
			return;
		// Esc = jen o úroveň výš (jako Backspace); ukončení jen z menu (F10)
		KeyEvent Copy = Event;
		if (Copy.code == KeyEscape)
			Copy.code = KeyBackspace;
		if (m_pBrowser->key(Copy) == osd::FileBrowser::Selected)
		{
			m_LastDir = m_pBrowser->dir();
			const std::string Path = m_pBrowser->path(); // kopie: OpenFile prohlížeč zruší
			if (IsLoading())
				m_PendingOpen = Path; // otevře se po načtení enginu
			else
				OpenFile(Path);
		}
		return;
	}

	if (!Event.pressed)
		return;
	const int nCount = static_cast<int>(m_Tracks.size());
	const int nEngine = m_nPendingEngine >= 0 ? m_nPendingEngine : static_cast<int>(m_Core.GetEngines().GetIndex());
	switch (Event.code)
	{
		case ' ': TogglePause(); break;
		case 's':
		case 'S': m_Core.GetPlayer().Stop(); break;
		case KeyLeft: SeekBy(-SeekStepMicros); break;
		case KeyRight: SeekBy(SeekStepMicros); break;
		case KeyHome: SeekBy(-static_cast<long long>(m_Core.GetPlayer().GetPositionMicros())); break;
		case 'n':
		case 'N':
		case KeyPageDown: NextTrack(1); break;
		case 'p':
		case 'P':
		case KeyPageUp: NextTrack(-1); break;
		case KeyUp:
			if (m_nSelected > 0)
				--m_nSelected;
			break;
		case KeyDown:
			if (m_nSelected + 1 < nCount)
				++m_nSelected;
			break;
		case KeyEnter: LoadTrack(m_nSelected); break;
		case 'l':
		case 'L': CycleLoop(); break;
		case 'e': RequestEngine(nEngine + 1); break;
		case 'E': RequestEngine(nEngine - 1); break;
		case 'b':
		case 'B':
			if (m_nPendingEngine < 0 && m_Core.GetEngines().GetSynth() && m_Core.GetEngines().GetSynth()->GetVariantCount() > 0)
			{
				m_nPendingVariant = Event.code == 'b' ? 1 : -1;
				m_bPendingDrawn = false;
				m_Status = "Loading bank ...";
			}
			break;
		case '+':
		case '=': ChangeVolume(VolumeStep); break;
		case '-': ChangeVolume(-VolumeStep); break;
		case KeyEscape:
		case KeyBackspace:
			m_Core.GetPlayer().Stop();
			OpenBrowser(m_LastDir);
			break;
	}
}

// --- zvuk ---------------------------------------------------------------------------

void CMidiApp::Render(s16* pStereo, int nFrames)
{
	DoPending();
	if (IsLoading())
	{
		memset(pStereo, 0, static_cast<size_t>(nFrames) * 2 * sizeof(s16));
		return;
	}

	CMIDIPlayer& Player = m_Core.GetPlayer();
	const bool bPlaying = Player.GetState() == CMIDIPlayer::TState::Playing;
	m_Core.Render(pStereo, static_cast<size_t>(nFrames));
	if (bPlaying && Player.GetState() == CMIDIPlayer::TState::Stopped)
		m_bTrackEnded = true;
}

// --- obraz --------------------------------------------------------------------------

void CMidiApp::DrawText(int nCol, int nRow, const std::string& Text, uint8_t nFg, uint8_t nBg, int nWidth)
{
	std::string s = Text;
	if (nWidth >= 0)
	{
		if (static_cast<int>(s.size()) > nWidth)
			s.resize(nWidth);
		else
			s.append(nWidth - s.size(), ' ');
	}
	m_Canvas.drawText(nCol, nRow, s.c_str(), nFg, nBg);
}

void CMidiApp::ClearRow(int nRow, uint8_t nBg)
{
	m_Canvas.fillCells(0, nRow, m_Canvas.columns(), 1, nBg);
}

void CMidiApp::Draw()
{
	// Dávka: do paměti obrazu jen změněné buňky
	osd::UiCanvas::Batch Batch(m_Canvas);
	if (m_bTrackEnded && !IsLoading())
	{
		m_bTrackEnded = false;
		NextTrack(1);
	}
	if (IsBusy())
		m_bPendingDrawn = true;

	// Okno helpu / menu nad obrazovkou (hudba hraje dál)
	if (m_pHelp)
	{
		if (m_pHelp->dirty())
			m_pHelp->draw(m_Canvas);
		return;
	}
	if (m_pMenu)
	{
		if (m_pMenu->dirty())
			m_pMenu->draw(m_Canvas);
		return;
	}
	if (m_Screen == TScreen::Browser)
	{
		if (m_pBrowser && (m_pBrowser->dirty() || m_BrowserStatus != m_Status))
		{
			if (m_pBrowser->dirty())
				m_pBrowser->draw(m_Canvas);
			const osd::UiColors& Colors = m_Canvas.colors();
			// Stavový řádek (pod rámem prohlížeče) a nápověda kláves
			ClearRow(m_Canvas.rows() - 2, Colors.back);
			DrawText(1, m_Canvas.rows() - 2, m_Status, ColYellow, Colors.back, m_Canvas.columns() - 2);
			m_BrowserStatus = m_Status;
			ClearRow(m_Canvas.rows() - 1, Colors.back);
			DrawText(1, m_Canvas.rows() - 1, "Enter play  Tab all files  F1 help  F10 menu  Esc back", Colors.text, Colors.back);
		}
		return;
	}
	if (m_bStaticDirty)
	{
		m_bStaticDirty = false;
		DrawPlayerStatic();
	}
	if (IsLoading())
	{
		// Jádro patří vláknu načítání: jen stavový řádek
		DrawText(1, RowStatus, m_Status, ColYellow, Back, m_Canvas.columns() - 2);
		return;
	}
	DrawPlayerDynamic();
}

void CMidiApp::DrawPlayerStatic()
{
	const int nWidth = m_Canvas.columns();
	m_Canvas.fillCells(0, 0, nWidth, m_Canvas.rows(), Back);

	DrawText(1, RowTitle, "Title", ColLightCyan, Back);
	DrawText(ValueCol, RowTitle, m_nTrack >= 0 ? ToAscii(m_Tracks[m_nTrack].Name) : std::string("-"), ColWhite, Back, nWidth - ValueCol - 1);
	DrawText(1, RowEngine, "Engine", ColLightCyan, Back);
	DrawText(1, RowBank, "Bank", ColLightCyan, Back);
	DrawText(ListCol, RowListTitle, "List: " + ToAscii(m_Source), ColLightCyan, Back, nWidth - ListCol - 1);
	DrawText(1, RowHelp, "Space pause  S stop  \x1B\x1A seek  N/P track  E engine  B bank  L loop  +/- vol  F1", ColGray, Back, nWidth - 1);
}

void CMidiApp::DrawPlayerDynamic()
{
	const int nWidth = m_Canvas.columns();
	const CMIDIPlayer& Player = m_Core.GetPlayer();
	const CEngineHost& Engines = m_Core.GetEngines();
	CSynthBase* const pSynth = Engines.GetSynth();
	const CMIDIPlayer::TState State = Player.GetState();

	// Hlavička: název aplikace, zátěž, stav, číslo skladby
	{
		char Right[64], Load[24] = "";
		const char* const pState = State == CMIDIPlayer::TState::Playing ? "PLAY" : State == CMIDIPlayer::TState::Paused ? "PAUSE" : "STOP";
		if (m_nCPU >= 0)
			snprintf(Load, sizeof(Load), "CPU %d%%  ", m_nCPU);
		snprintf(Right, sizeof(Right), "%s%s %d/%d", Load, pState, m_nTrack + 1, static_cast<int>(m_Tracks.size()));
		std::string Line = " ACR MIDI Player";
		const int nRight = static_cast<int>(strlen(Right));
		if (static_cast<int>(Line.size()) < nWidth - 1 - nRight)
			Line.append(nWidth - 1 - nRight - Line.size(), ' ');
		Line += Right;
		DrawText(0, RowHeader, Line, ColBlack, ColCyan, nWidth);
	}

	// Engine: název a pořadí, u nedostupného důvod a co nahrát
	{
		char Buffer[40];
		snprintf(Buffer, sizeof(Buffer), "%s (%u/%u)", Engines.GetName(), Engines.GetIndex() + 1, CEngineHost::GetCount());
		const int nName = static_cast<int>(strlen(Buffer));
		DrawText(ValueCol, RowEngine, Buffer, ColWhite, Back, nName + 2);
		std::string Problem;
		if (Engines.GetError())
		{
			// Červeně: důvod a co nahrát (celé se musí vejít na řádek)
			Problem = Engines.GetError();
			if (Engines.GetNeed())
				Problem += std::string(" - ") + Engines.GetNeed();
		}
		DrawText(ValueCol + nName + 2, RowEngine, Problem, ColLightRed, Back, nWidth - ValueCol - nName - 3);
	}

	// Banka = varianta enginu; chybějící volitelná ROM
	{
		std::string Bank = "-", Note;
		if (pSynth && pSynth->GetVariantCount() > 0)
		{
			char Name[64] = "", Buffer[96];
			pSynth->GetVariantName(Name, sizeof(Name));
			snprintf(Buffer, sizeof(Buffer), "%s (%u/%u)", Name, static_cast<unsigned>(pSynth->GetVariantIndex() + 1),
			         static_cast<unsigned>(pSynth->GetVariantCount()));
			Bank = ToAscii(Buffer);
		}
		if (pSynth)
		{
			const char* pNeed = nullptr;
			if (const char* const pNote = pSynth->GetOptionalRomNote(pNeed))
				Note = std::string(pNote) + (pNeed ? std::string(" - ") + pNeed : std::string());
		}
		const int nBank = std::min(static_cast<int>(Bank.size()), nWidth - ValueCol - 1);
		DrawText(ValueCol, RowBank, Bank, ColWhite, Back, nBank + 2);
		DrawText(ValueCol + nBank + 2, RowBank, Note, ColLightRed, Back, std::max(0, nWidth - ValueCol - nBank - 3));
	}

	// Čas, smyčka, hlasitost a časová osa
	const u64 nPosition = Player.GetPositionMicros();
	const u64 nLength = Player.GetLengthMicros();
	{
		char Buffer[80];
		snprintf(Buffer, sizeof(Buffer), "%s / %s  Loop %s  Vol %d%%", FormatTime(nPosition).c_str(), FormatTime(nLength).c_str(),
		         m_Loop == TLoop::Off ? "off" : m_Loop == TLoop::Track ? "track" : "list", Engines.GetMasterVolume());
		DrawText(1, RowTime, Buffer, ColYellow, Back, nWidth - 2);
		const int nCells = nWidth - 2;
		const int nFilled = nLength ? static_cast<int>(std::min<u64>(nCells, nPosition * nCells / nLength)) : 0;
		for (int i = 0; i < nCells; ++i)
			m_Canvas.drawChar(1 + i, RowTimeline, i < nFilled ? 0xDB : 0xB0, i < nFilled ? ColLightCyan : ColDark, Back);
	}

	// Kanály: program, úroveň a nota
	float Levels[CPlayerCore::ChannelCount], Peaks[CPlayerCore::ChannelCount];
	m_Core.GetLevels(Levels, Peaks);
	const bool bGMNames = CEngineHost::GetID(Engines.GetIndex()) != TSynth::MT32;
	for (unsigned nChannel = 0; nChannel < CPlayerCore::ChannelCount; ++nChannel)
	{
		const int nRow = RowChannels + static_cast<int>(nChannel);
		const int nProgram = m_Core.GetProgram(nChannel);
		char Label[8], Program[24] = "";
		snprintf(Label, sizeof(Label), "%02u", nChannel + 1);
		if (nChannel == 9 && nProgram >= 0)
			snprintf(Program, sizeof(Program), "Drums");
		else if (nProgram >= 0 && bGMNames)
			snprintf(Program, sizeof(Program), "%s", ProgramNames[nProgram]);
		else if (nProgram >= 0)
			snprintf(Program, sizeof(Program), "Program %d", nProgram + 1);
		DrawText(1, nRow, Label, nProgram >= 0 ? ColLightCyan : ColDark, Back, 3);
		DrawText(4, nRow, Program, ColWhite, Back, ProgramCells + 1);

		const float nLevel = State == CMIDIPlayer::TState::Stopped ? 0.0f : Levels[nChannel];
		const int nShown = std::min<int>(BarCells, static_cast<int>(nLevel * BarCells + 0.5f));
		for (int i = 0; i < BarCells; ++i)
		{
			const uint8_t nColor = i < BarCells * 3 / 5 ? ColLightGreen : i < BarCells * 4 / 5 ? ColYellow : ColLightRed;
			m_Canvas.drawChar(BarCol + i, nRow, i < nShown ? 0xDB : 0xFA, i < nShown ? nColor : static_cast<uint8_t>(ColDark), Back);
		}
		DrawText(NoteCol, nRow, NoteName(m_Core.GetNote(nChannel)), ColWhite, Back, 4);
	}

	// Seznam skladeb
	const int nCount = static_cast<int>(m_Tracks.size());
	if (m_nSelected < m_nListTop)
		m_nListTop = m_nSelected;
	if (m_nSelected >= m_nListTop + ListRows)
		m_nListTop = m_nSelected - ListRows + 1;
	for (int i = 0; i < ListRows; ++i)
	{
		const int nIndex = m_nListTop + i;
		const int nRow = RowList + i;
		if (nIndex >= nCount)
		{
			m_Canvas.fillCells(ListCol, nRow, nWidth - ListCol, 1, Back);
			continue;
		}
		const bool bSelected = nIndex == m_nSelected;
		const uint8_t nBg = bSelected ? static_cast<uint8_t>(ColCyan) : Back;
		const uint8_t nFg = bSelected ? ColBlack : nIndex == m_nTrack ? ColYellow : ColGray;
		char Number[12];
		snprintf(Number, sizeof(Number), "%c%3d ", nIndex == m_nTrack ? '>' : ' ', nIndex + 1);
		DrawText(ListCol, nRow, std::string(Number) + ToAscii(m_Tracks[nIndex].Name), nFg, nBg, nWidth - ListCol - 1);
	}

	// Stav / chyba
	DrawText(1, RowStatus, m_Status, IsBusy() ? ColYellow : ColLightRed, Back, nWidth - 2);
}
