//
// midiapp.h
//
// ACRMidiPlayer: aplikace přehrávače MIDI souborů podle přehrávače VGM z ACRComp
// (src/vgm/VgmApp). Bez závislosti na platformě: obraz do acr::Video (textový
// režim 6, 80x25, font 9x16; přes acr::osd::UiCanvas), klávesy acr::KeyEvent, zvuk
// jako stereo s16. Okno, zvukový výstup a tempo snímků dodává platforma
// (Windows: player/main_win.cpp; Linux / SDL2 zatím není).
//
// Smyčka platformy (každý snímek):
//     while (key) App.Key(Event);
//     App.Render(Stereo, nFramesPerVideoFrame);   // zvuk snímku
//     App.Draw();                                 // obraz (jen změny)
//     if (App.QuitRequested()) ...
//
// Obrazovky:
//   - soubory (acr::osd::FileBrowser, filtr MID;MIDI;RMI;KAR): Enter = hrát,
//     Esc = o úroveň výš;
//   - přehrávač: název skladby, engine a banka, čas a časová osa, 16 kanálů
//     (program, úroveň, nota), seznam skladeb složky.
// Klávesy přehrávače:
//     mezera  pauza / pokračovat (po stop hrát od začátku)
//     S       stop (zpět na začátek, ticho)
//     ← →     posun o 5 s (Home = začátek)
//     N P     další / předchozí skladba (také PgDn / PgUp)
//     ↑ ↓     výběr v seznamu, Enter = hrát vybranou
//     E       další engine (Shift+E předchozí)
//     B       další banka / SoundFont = varianta enginu (Shift+B předchozí)
//     L       smyčka: vypnuto / skladba / seznam
//     + -     hlasitost
//     Esc     zpět na soubory (Backspace také)
//     F1, H   help; F10, M menu (engine ze seznamu, ukončení)
// Esc aplikaci nikdy neukončí; konec jen položkou menu Quit player.
// Na konci skladby se hraje další ze seznamu.
//
// Výměna enginu a banky může trvat sekundy (SoundFont, start emulace přístroje):
// klávesa ji jen objedná, Render() ji po Draw() (text „Loading ...“ na obrazovce)
// spustí ve vlastním vlákně, aby smyčka okna běžela dál. Dokud vlákno běží
// (IsLoading), patří jádro (m_Core) jen jemu: Render() dává ticho, Draw() kreslí
// jen stav, klávesy fungují jen v prohlížeči souborů a vybraný soubor se otevře
// až po načtení.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _player_midiapp_h
#define _player_midiapp_h

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "core/Keyboard.h"
#include "core/Video.h"
#include "core/osd/FileBrowser.h"
#include "core/osd/OsdMenu.h"
#include "core/osd/TextViewer.h"
#include "core/osd/UiCanvas.h"

#include "playercore.h"

class CMidiApp : private acr::osd::MenuBuilder
{
public:
	struct TConfig
	{
		std::string StartDir;      // prohlížeč začne tady (prázdné = aktuální adresář)
		unsigned nStartEngine = 0; // index v CEngineHost; nedostupný = první další dostupný
	};

	enum class TLoop
	{
		Off,   // na konci seznamu stop
		Track, // skladba dokola
		List,  // seznam dokola
	};

	// Kořenová složka dat enginů (ACR_SetRootDirectory) musí být nastavená předem
	CMidiApp(acr::Video& Video, const TConfig& Config);
	~CMidiApp();

	// Otevře soubor (hned hraje) nebo adresář (prohlížeč)
	void Open(const std::string& Path);

	void Key(const acr::KeyEvent& Event);
	// Vyrobí nFrames stereo vzorků (L, R prokládaně); provede objednanou výměnu enginu
	void Render(s16* pStereo, int nFrames);
	// Překreslí obrazovku (prohlížeč jen po změně, přehrávač dynamické části)
	void Draw();
	// Vytížení CPU (zvuk + kreslení, % času snímku; < 0 = neznámé), plní platforma
	void SetLoad(int nPercent) { m_nCPU = nPercent; }

	bool QuitRequested() const { return m_bQuit; }
	unsigned GetSampleRate() const { return m_Core.GetSampleRate(); }

	// Pro testy a výpis stavu
	CPlayerCore& GetCore() { return m_Core; }
	bool IsPlayerScreen() const { return m_Screen == TScreen::Player; }
	bool IsHelpOpen() const { return m_pHelp != nullptr; }
	bool IsMenuOpen() const { return m_pMenu != nullptr; }
	bool IsBusy() const { return m_nPendingEngine >= 0 || m_nPendingVariant != 0; }
	// Vlákno načítání běží nebo jeho výsledek ještě nepřevzal Render()
	bool IsLoading() const { return m_LoadState != TLoadState::Idle; }
	// Počká na konec vlákna načítání (testy, konec aplikace)
	void WaitLoad();
	const std::string& GetStatus() const { return m_Status; }
	int GetTrackIndex() const { return m_nTrack; }
	int GetTrackCount() const { return static_cast<int>(m_Tracks.size()); }
	TLoop GetLoop() const { return m_Loop; }

private:
	enum class TScreen
	{
		Browser,
		Player,
	};

	enum class TLoadState
	{
		Idle,
		Running, // vlákno pracuje s m_Core
		Done,    // vlákno skončilo, Render() převezme výsledek
	};

	struct TTrack
	{
		std::string Name; // zobrazený název
		std::string Path;
	};

	void OpenBrowser(const std::string& Dir, const std::string& Select = std::string());
	void OpenFile(const std::string& Path);
	bool BuildPlaylist(const std::string& Dir, const std::string& Selected);
	bool LoadTrack(int nIndex);
	void NextTrack(int nDelta);
	void TogglePause();
	void SeekBy(long long nMicros);
	void CycleLoop();
	void ChangeVolume(int nDelta);
	void RequestEngine(int nIndex);
	void DoPending();
	void OpenHelp();
	void OpenMenu();
	virtual void buildMenu(uint16_t nMenuID, acr::osd::OsdMenu& Menu) override;
	void MenuCommand(uint16_t nCommand);
	bool OverlayKey(const acr::KeyEvent& Event);
	void CloseOverlay();

	void DrawPlayerStatic();
	void DrawPlayerDynamic();
	void DrawText(int nCol, int nRow, const std::string& Text, uint8_t nFg, uint8_t nBg, int nWidth = -1);
	void ClearRow(int nRow, uint8_t nBg);

	acr::Video& m_Video;
	acr::osd::UiCanvas m_Canvas;
	std::unique_ptr<acr::osd::FileBrowser> m_pBrowser;
	std::unique_ptr<acr::osd::TextViewer> m_pHelp; // F1 / H
	std::unique_ptr<acr::osd::OsdMenu> m_pMenu;    // F10 / M
	std::string m_BrowserStatus; // m_Status naposledy nakreslený v prohlížeči
	std::string m_LastDir;

	CPlayerCore m_Core;
	std::vector<TTrack> m_Tracks;
	int m_nTrack;    // hraná skladba, -1 = žádná
	int m_nSelected; // výběr v seznamu
	int m_nListTop;
	std::string m_Source; // adresář seznamu

	TScreen m_Screen;
	bool m_bQuit;
	bool m_bTrackEnded;
	bool m_bStaticDirty;
	TLoop m_Loop;
	int m_nCPU;
	std::string m_Status; // chyba / zpráva

	// Objednaná výměna enginu / banky (provede Render po Draw)
	int m_nPendingEngine;  // -1 = nic
	int m_nPendingVariant; // 0 = nic, jinak směr
	bool m_bPendingFallback; // první výběr: nedostupný engine nahradit dalším dostupným
	bool m_bPendingDrawn;
	std::thread m_Loader;
	std::atomic<TLoadState> m_LoadState;
	std::string m_PendingOpen; // soubor / složka k otevření po načtení
};

#endif
