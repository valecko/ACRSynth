//
// main_win.cpp
//
// ACRMidiPlayer pro Windows: okno (acr::Win32Display zkopírovaný z ACRComp), zvuk
// 16 bitů stereo přes waveOut, klávesy a přetažení souboru do okna. Aplikace
// sama je v midiapp.cpp (bez závislosti na platformě); podle
// src/platform/win32/main_vgm.cpp z ACRComp.
//
// Použití: ACRMidiPlayer.exe [soubor.mid | složka] [--engine=NAME]
//   --engine=NAME   první engine (OPL3, SC-55, SoundFont ...; výchozí SoundFont,
//                   bez jeho dat první další dostupný)
// ROM, banky a SoundFonty enginů se hledají ve složkách vedle exe, stejných jako
// u ACRSynth.exe (soundfonts\, sc55\, opl4\ ...), nastavení v mt32-pi.cfg tamtéž.
// Bez parametru prohlížeč začne ve složce midi\ vedle exe (když existuje).
// Log: ACRMidiPlayer.log vedle exe.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "platform/win32/Win32Display.h"

#include <mmsystem.h>
#include <shellapi.h>

#include <fatfs/ff.h>

#include "core/FileSys.h"
#include "core/Video.h"
#include "midiapp.h"

namespace
{
	const double FrameRate = 50.0;

	// -----------------------------------------------------------------------
	// Zvuk: fronta bloků waveOut. Tempo udávají snímky okna, ne zvuková karta:
	// delší fronta než MaxLatency = blok se zahodí, prázdná fronta (podtečení) =
	// před další vzorky ticho TargetLatency.
	// -----------------------------------------------------------------------
	class CWaveOut
	{
	public:
		~CWaveOut() { Close(); }

		bool Open(unsigned nSampleRate)
		{
			WAVEFORMATEX Format = {};
			Format.wFormatTag = WAVE_FORMAT_PCM;
			Format.nChannels = 2;
			Format.nSamplesPerSec = nSampleRate;
			Format.wBitsPerSample = 16;
			Format.nBlockAlign = 4;
			Format.nAvgBytesPerSec = nSampleRate * 4;
			if (waveOutOpen(&m_hWave, WAVE_MAPPER, &Format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
			{
				m_hWave = nullptr;
				return false;
			}
			m_nTargetFrames = nSampleRate * TargetLatencyMillis / 1000;
			m_nMaxFrames = nSampleRate * MaxLatencyMillis / 1000;
			return true;
		}

		void Close()
		{
			if (!m_hWave)
				return;
			waveOutReset(m_hWave); // vrátí všechny bloky jako dohrané
			for (TBlock& Block : m_Blocks)
				if (Block.bQueued)
					waveOutUnprepareHeader(m_hWave, &Block.Header, sizeof(Block.Header));
			waveOutClose(m_hWave);
			m_hWave = nullptr;
		}

		// Přidá nFrames stereo vzorků na konec fronty
		void Write(const int16_t* pStereo, size_t nFrames)
		{
			if (!m_hWave || nFrames == 0)
				return;
			Reclaim();

			const size_t nQueued = QueuedFrames();
			if (nQueued > m_nMaxFrames)
			{
				++m_nDrops;
				return;
			}
			if (nQueued == 0)
			{
				if (m_bStarted)
					++m_nUnderruns;
				m_bStarted = true;
				m_Silence.assign(m_nTargetFrames * 2, 0);
				Submit(m_Silence.data(), m_nTargetFrames);
			}
			Submit(pStereo, nFrames);
		}

		unsigned GetUnderruns() const { return m_nUnderruns; }
		unsigned GetDrops() const { return m_nDrops; }

	private:
		static constexpr unsigned BlockCount = 64;
		static constexpr unsigned TargetLatencyMillis = 100;
		static constexpr unsigned MaxLatencyMillis = 300;

		struct TBlock
		{
			WAVEHDR Header;
			std::vector<int16_t> Data;
			bool bQueued = false;
		};

		size_t QueuedFrames()
		{
			MMTIME Time;
			Time.wType = TIME_SAMPLES;
			if (waveOutGetPosition(m_hWave, &Time, sizeof(Time)) != MMSYSERR_NOERROR || Time.wType != TIME_SAMPLES)
				return 0;
			// Pozice je 32bitová (přeteče po 24 hodinách při 48 kHz): rozdíl modulo 2^32
			const uint32_t nPending = static_cast<uint32_t>(m_nWritten) - static_cast<uint32_t>(Time.u.sample);
			return nPending > 0x7FFFFFFF ? 0 : nPending;
		}

		void Reclaim()
		{
			for (TBlock& Block : m_Blocks)
				if (Block.bQueued && (Block.Header.dwFlags & WHDR_DONE))
				{
					waveOutUnprepareHeader(m_hWave, &Block.Header, sizeof(Block.Header));
					Block.bQueued = false;
				}
		}

		void Submit(const int16_t* pStereo, size_t nFrames)
		{
			for (TBlock& Block : m_Blocks)
			{
				if (Block.bQueued)
					continue;
				Block.Data.assign(pStereo, pStereo + nFrames * 2);
				memset(&Block.Header, 0, sizeof(Block.Header));
				Block.Header.lpData = reinterpret_cast<LPSTR>(Block.Data.data());
				Block.Header.dwBufferLength = static_cast<DWORD>(nFrames * 4);
				if (waveOutPrepareHeader(m_hWave, &Block.Header, sizeof(Block.Header)) != MMSYSERR_NOERROR)
					return;
				if (waveOutWrite(m_hWave, &Block.Header, sizeof(Block.Header)) != MMSYSERR_NOERROR)
				{
					waveOutUnprepareHeader(m_hWave, &Block.Header, sizeof(Block.Header));
					return;
				}
				Block.bQueued = true;
				m_nWritten += nFrames;
				return;
			}
			++m_nDrops; // všechny bloky ve frontě
		}

		HWAVEOUT m_hWave = nullptr;
		TBlock m_Blocks[BlockCount];
		std::vector<int16_t> m_Silence;
		size_t m_nTargetFrames = 0;
		size_t m_nMaxFrames = 0;
		uint64_t m_nWritten = 0; // snímků předaných waveOut
		unsigned m_nUnderruns = 0;
		unsigned m_nDrops = 0;
		bool m_bStarted = false;
	};

	std::string ToUTF8(const std::wstring& Wide)
	{
		if (Wide.empty())
			return std::string();
		const int nSize = WideCharToMultiByte(CP_UTF8, 0, Wide.c_str(), static_cast<int>(Wide.size()), nullptr, 0, nullptr, nullptr);
		std::string Result(static_cast<size_t>(nSize), '\0');
		WideCharToMultiByte(CP_UTF8, 0, Wide.c_str(), static_cast<int>(Wide.size()), &Result[0], nSize, nullptr, nullptr);
		return Result;
	}

	// Složka exe: v kódové stránce systému pro FatFs shim (win/shim/winshim.cpp)
	std::string ExeDirectoryANSI()
	{
		char Buffer[MAX_PATH];
		const DWORD nLength = GetModuleFileNameA(nullptr, Buffer, MAX_PATH);
		std::string Path = nLength > 0 && nLength < MAX_PATH ? std::string(Buffer, nLength) : std::string(".");
		const size_t nSlash = Path.find_last_of("\\/");
		return nSlash == std::string::npos ? std::string(".") : Path.substr(0, nSlash);
	}

	int FindEngine(const std::string& Name)
	{
		for (unsigned i = 0; i < CEngineHost::GetCount(); ++i)
			if (!_stricmp(CEngineHost::GetName(i), Name.c_str()))
				return static_cast<int>(i);
		return -1;
	}
}

int main()
{
	// Parametry v UTF-8 (argv z main je v kódové stránce systému)
	std::string OpenPath;
	int nEngine = 0;
	{
		int nArgs = 0;
		LPWSTR* const pArgs = CommandLineToArgvW(GetCommandLineW(), &nArgs);
		for (int i = 1; pArgs && i < nArgs; ++i)
		{
			const std::string Arg = ToUTF8(pArgs[i]);
			if (Arg.compare(0, 9, "--engine=") == 0)
			{
				const int nFound = FindEngine(Arg.substr(9));
				if (nFound >= 0)
					nEngine = nFound;
			}
			else
				OpenPath = Arg;
		}
		if (pArgs)
			LocalFree(pArgs);
	}

	ACR_SetRootDirectory(ExeDirectoryANSI().c_str());
	ACR_SetLogName("ACRMidiPlayer.log");

	acr::Video Video;
	CMidiApp::TConfig Config;
	Config.nStartEngine = static_cast<unsigned>(nEngine);
	// Skladby: midi\ vedle exe (stejná složka jako u ACRSynth), jinak složka exe
	const std::string ProgramDir = acr::fs::programDir();
	const std::string MIDIDir = acr::fs::join(ProgramDir, "midi");
	Config.StartDir = acr::fs::listDir(MIDIDir, [](const acr::fs::DirEntry&) { return false; }) ? MIDIDir : ProgramDir;
	CMidiApp App(Video, Config); // nastaví textový režim 6 (80x25)

	acr::Win32Display Display(Video);
	if (!Display.create(L"ACRMidiPlayer", FrameRate))
		return 1;
	Display.enableFileDrop();
	if (!OpenPath.empty())
		App.Open(OpenPath);

	const unsigned nSampleRate = App.GetSampleRate();
	CWaveOut Audio;
	const bool bAudio = Audio.Open(nSampleRate);

	std::vector<int16_t> Stereo;
	double nSampleRemainder = 0.0;
	// Vytížení CPU pro hlavičku: čas zvuku a kreslení za sekundu
	double nLoadMillis = 0.0;
	int nLoadFrames = 0;
	while (!App.QuitRequested() && Display.processEvents())
	{
		std::wstring Dropped;
		while (Display.pollDroppedFile(Dropped))
			App.Open(ToUTF8(Dropped));

		acr::KeyEvent Key;
		while (Display.pollKey(Key))
			App.Key(Key);

		// Zvuk snímku: nSampleRate / FrameRate vzorků (zlomek se přenáší)
		const auto Start = std::chrono::steady_clock::now();
		nSampleRemainder += nSampleRate / FrameRate;
		const int nFrames = static_cast<int>(nSampleRemainder);
		nSampleRemainder -= nFrames;
		Stereo.resize(static_cast<size_t>(nFrames) * 2);
		App.Render(Stereo.data(), nFrames);
		Audio.Write(Stereo.data(), static_cast<size_t>(nFrames));

		App.Draw();
		nLoadMillis += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
		if (++nLoadFrames >= static_cast<int>(FrameRate))
		{
			App.SetLoad(static_cast<int>(nLoadMillis * 100.0 / (nLoadFrames * 1000.0 / FrameRate)));
			nLoadMillis = 0.0;
			nLoadFrames = 0;
		}

		std::wstring Status;
		if (!bAudio)
			Status = L"NO SOUND DEVICE";
		else if (Audio.GetUnderruns() || Audio.GetDrops())
			Status = L"AUDIO underruns " + std::to_wstring(Audio.GetUnderruns()) + L" drops " + std::to_wstring(Audio.GetDrops());
		Display.setStatus(Status);
		Display.present(); // vykreslí a počká na další snímek (50 Hz)
	}
	return 0;
}
