//
// sc55core.cpp
//
// ACRSynth: Roland SC-55 family engine core around the Nuked-SC55 emulator.
// See sc55core.h.
//
// This file is part of ACRSynth (mt32-pi fork).
//

#include "synth/sc55/sc55core.h"

#include <cstring>

#include "synth/sc55/sc55emu.h"

namespace
{
	// ROM files per model, upstream README (Install) / roms[] in mcu.cpp
	const char* const RomFiles[static_cast<size_t>(CNukedSC55Core::TModel::Count)][CNukedSC55Core::RomFileCount] = {
		{"rom1.bin", "rom2.bin", "waverom1.bin", "waverom2.bin", "rom_sm.bin", ""},
		{"rom1.bin", "rom2_st.bin", "waverom1.bin", "waverom2.bin", "rom_sm.bin", ""},
		{"sc55_rom1.bin", "sc55_rom2.bin", "sc55_waverom1.bin", "sc55_waverom2.bin", "sc55_waverom3.bin", ""},
		{"cm300_rom1.bin", "cm300_rom2.bin", "cm300_waverom1.bin", "cm300_waverom2.bin", "cm300_waverom3.bin", ""},
		{"jv880_rom1.bin", "jv880_rom2.bin", "jv880_waverom1.bin", "jv880_waverom2.bin", "jv880_waverom_expansion.bin",
		 "jv880_waverom_pcmcard.bin"},
		{"scb55_rom1.bin", "scb55_rom2.bin", "scb55_waverom1.bin", "scb55_waverom2.bin", "", ""},
		{"rlp3237_rom1.bin", "rlp3237_rom2.bin", "rlp3237_waverom1.bin", "", "", ""},
		{"sc155_rom1.bin", "sc155_rom2.bin", "sc155_waverom1.bin", "sc155_waverom2.bin", "sc155_waverom3.bin", ""},
		{"rom1.bin", "rom2.bin", "waverom1.bin", "waverom2.bin", "rom_sm.bin", ""},
	};

	const char* const ModelNames[static_cast<size_t>(CNukedSC55Core::TModel::Count)] = {
		"SC-55mk2", "SC-55st", "SC-55", "CM-300/SCC-1", "JV-880", "SCB-55", "RLP-3237", "SC-155", "SC-155mk2",
	};

	// SC-55 capital tone names (GS map, program change 1-128 on a normal part)
	const char* const ProgramNames[CNukedSC55Core::ProgramCount] = {
		"Piano 1",      "Piano 2",      "Piano 3",      "Honky-tonk",   "E.Piano 1",    "E.Piano 2",    "Harpsichord",
		"Clav.",        "Celesta",      "Glockenspiel", "Music Box",    "Vibraphone",   "Marimba",      "Xylophone",
		"Tubular-bell", "Santur",       "Organ 1",      "Organ 2",      "Organ 3",      "Church Org.1", "Reed Organ",
		"Accordion Fr", "Harmonica",    "Bandoneon",    "Nylon-str.Gt", "Steel-str.Gt", "Jazz Gt.",     "Clean Gt.",
		"Muted Gt.",    "Overdrive Gt", "DistortionGt", "Gt.Harmonics", "Acoustic Bs.", "Fingered Bs.", "Picked Bs.",
		"Fretless Bs.", "Slap Bass 1",  "Slap Bass 2",  "Synth Bass 1", "Synth Bass 2", "Violin",       "Viola",
		"Cello",        "Contrabass",   "Tremolo Str",  "PizzicatoStr", "Harp",         "Timpani",      "Strings",
		"Slow Strings", "Syn.Strings1", "Syn.Strings2", "Choir Aahs",   "Voice Oohs",   "SynVox",       "OrchestraHit",
		"Trumpet",      "Trombone",     "Tuba",         "MutedTrumpet", "French Horn",  "Brass 1",      "Synth Brass1",
		"Synth Brass2", "Soprano Sax",  "Alto Sax",     "Tenor Sax",    "Baritone Sax", "Oboe",         "English Horn",
		"Bassoon",      "Clarinet",     "Piccolo",      "Flute",        "Recorder",     "Pan Flute",    "Bottle Blow",
		"Shakuhachi",   "Whistle",      "Ocarina",      "Square Wave",  "Saw Wave",     "Syn.Calliope", "Chiffer Lead",
		"Charang",      "Solo Vox",     "5th Saw Wave", "Bass & Lead",  "Fantasia",     "Warm Pad",     "Polysynth",
		"Space Voice",  "Bowed Glass",  "Metal Pad",    "Halo Pad",     "Sweep Pad",    "Ice Rain",     "Soundtrack",
		"Crystal",      "Atmosphere",   "Brightness",   "Goblin",       "Echo Drops",   "Star Theme",   "Sitar",
		"Banjo",        "Shamisen",     "Koto",         "Kalimba",      "Bagpipe",      "Fiddle",       "Shanai",
		"Tinkle Bell",  "Agogo",        "Steel Drums",  "Woodblock",    "Taiko",        "Melo. Tom 1",  "Synth Drum",
		"Reverse Cym.", "Gt.FretNoise", "Breath Noise", "Seashore",     "Bird",         "Telephone 1",  "Helicopter",
		"Applause",     "Gun Shot",
	};

	// JV-880 front panel buttons (upstream MCU_BUTTON_*, JV880 part)
	constexpr unsigned ButtonEnter = 7;
	constexpr unsigned ButtonUtility = 8;
	constexpr unsigned ButtonPatchPerform = 10;

	constexpr double MCUClock = 24000000.0;
}

bool CNukedSC55Core::s_bInstanceRunning = false;

const char* CNukedSC55Core::GetModelName(TModel Model)
{
	return Model < TModel::Count ? ModelNames[static_cast<size_t>(Model)] : "";
}

const char* CNukedSC55Core::GetRomFileName(TModel Model, size_t nFile, bool* pRequired)
{
	if (Model >= TModel::Count || nFile >= RomFileCount)
		return "";
	if (pRequired)
		*pRequired = !(Model == TModel::JV880 && nFile >= 4);
	return RomFiles[static_cast<size_t>(Model)][nFile];
}

const char* CNukedSC55Core::GetProgramName(unsigned nProgram)
{
	return nProgram < ProgramCount ? ProgramNames[nProgram] : "";
}

CNukedSC55Core::CNukedSC55Core(unsigned nOutputSampleRate)
	: m_bRunning(false),
	  m_Model(TModel::SC55mk2),
	  m_bFactoryPreset(false),
	  m_nOutputSampleRate(nOutputSampleRate),
	  m_nStep(1.0),
	  m_nPhase(1.0),
	  m_Prev{0.0f, 0.0f},
	  m_Next{0.0f, 0.0f},
	  m_nDCCoeff(1.0f - 2.0f * 3.14159265f * 5.0f / nOutputSampleRate),
	  m_DCIn{0.0f, 0.0f},
	  m_DCOut{0.0f, 0.0f},
	  m_bDCPrimed(false),
	  m_Chunk{},
	  m_nChunkPos(ChunkFrames),
	  m_LCDLines{}
{
}

CNukedSC55Core::~CNukedSC55Core()
{
	Stop();
}

bool CNukedSC55Core::Start(TModel Model, const uint8_t* const pRoms[RomFileCount], const size_t nSizes[RomFileCount],
                           const uint8_t* pNVRam)
{
	Stop();
	if (s_bInstanceRunning || Model >= TModel::Count)
		return false;

	NukedSC55::THostRoms Roms;
	for (size_t i = 0; i < RomFileCount; ++i)
	{
		Roms.pData[i] = pRoms[i];
		Roms.nSize[i] = pRoms[i] ? nSizes[i] : 0;
	}

	if (!NukedSC55::Host_Start(static_cast<int>(Model), Roms))
		return false;

	s_bInstanceRunning = true;
	m_bRunning = true;
	m_Model = Model;
	m_bFactoryPreset = false;
	m_nStep = static_cast<double>(NukedSC55::Host_GetSampleRate()) / m_nOutputSampleRate;
	m_nPhase = 1.0;
	m_Prev[0] = m_Prev[1] = m_Next[0] = m_Next[1] = 0.0f;
	m_nChunkPos = ChunkFrames;
	m_bDCPrimed = false;

	if (Model == TModel::JV880 && pNVRam)
		memcpy(NukedSC55::Host_GetNVRAM(), pNVRam, NVRamSize);

	// Let the firmware boot (RAM check, display, default mode). The SC-55mk2 family
	// ignores MIDI sent during the first ~3.5 s of emulated time (power-up
	// animation; tests/sc55: lost at 3.0 s, played at 3.5 s) – 4 s with a margin.
	const bool bMK1 = Model == TModel::SC55mk1 || Model == TModel::CM300 || Model == TModel::SC155;
	RunSilent(Model == TModel::JV880 ? 3.0f : bMK1 ? 1.5f : 4.0f);

	if (Model == TModel::JV880)
	{
		// The power-up screen ("SYNTHESIZER MODULE / Roland JV-880") stays a few
		// seconds; buttons pressed before it is gone are not handled
		for (int i = 0; i < 20 && LineContains(1, "Roland JV-880"); ++i)
			RunSilent(0.25f);
		// With empty battery RAM the firmware then shows "Internal RAM read error"
		// for ~1.5 s and ignores buttons
		for (int i = 0; i < 20 && LineContains(0, "Internal RAM"); ++i)
			RunSilent(0.25f);

		if (!pNVRam)
		{
			m_bFactoryPreset = true;
			if (!JV880FactoryPreset())
			{
				Stop();
				return false;
			}
		}

		// Patch mode: the preset is a patch on MIDI channel 1
		if (IsPerformMode())
			TogglePatchPerform();
		RunSilent(0.5f);
	}

	return true;
}

void CNukedSC55Core::Stop()
{
	if (!m_bRunning)
		return;
	NukedSC55::Host_Stop();
	m_bRunning = false;
	s_bInstanceRunning = false;
}

unsigned CNukedSC55Core::GetNativeSampleRate() const
{
	return m_bRunning ? NukedSC55::Host_GetSampleRate() : 0;
}

const uint8_t* CNukedSC55Core::GetNVRam() const
{
	return m_bRunning ? NukedSC55::Host_GetNVRAM() : nullptr;
}

double CNukedSC55Core::GetEmulatedSeconds() const
{
	return m_bRunning ? NukedSC55::Host_GetCycles() / MCUClock : 0.0;
}

void CNukedSC55Core::RunSilent(float nSeconds)
{
	// By emulated time, not by samples: until the firmware sets up the PCM chip, it
	// produces samples at a much higher rate
	int16_t Discard[ChunkFrames * 2];
	const uint64_t nEnd = NukedSC55::Host_GetCycles() + static_cast<uint64_t>(nSeconds * MCUClock);
	while (NukedSC55::Host_GetCycles() < nEnd)
		NukedSC55::Host_Render(Discard, ChunkFrames);
	m_nChunkPos = ChunkFrames; // discard what was rendered before
}

void CNukedSC55Core::PressButton(unsigned nButton)
{
	NukedSC55::Host_SetButtons(1u << nButton);
	RunSilent(0.15f);
	NukedSC55::Host_SetButtons(0);
	RunSilent(0.35f);
}

void CNukedSC55Core::TurnEncoder(int nDirection)
{
	NukedSC55::Host_TriggerEncoder(nDirection > 0 ? 1 : 0);
	RunSilent(0.3f);
}

bool CNukedSC55Core::LineContains(unsigned nLine, const char* pText) const
{
	return strstr(GetLCDLine(nLine), pText) != nullptr;
}

bool CNukedSC55Core::JV880FactoryPreset()
{
	// As in the JV-880 engine (jv880core.cpp): Utility -> Factory preset on the
	// emulated front panel. Without it the battery RAM is empty ("Internal RAM read
	// error", no patches, MIDI receive switches off).
	if (IsPerformMode())
		PressButton(ButtonPatchPerform);

	PressButton(ButtonUtility);
	for (int i = 0; i < 20 && !LineContains(0, "Factory preset"); ++i)
		TurnEncoder(1);
	if (!LineContains(0, "Factory preset"))
		return false;

	PressButton(ButtonEnter); // "Are you sure?"
	RunSilent(1.0f);
	PressButton(ButtonEnter);
	bool bComplete = false;
	for (int i = 0; i < 10 && !bComplete; ++i)
	{
		bComplete = LineContains(0, "Complete");
		RunSilent(0.2f);
	}
	RunSilent(3.0f);
	return bComplete;
}

bool CNukedSC55Core::IsPerformMode() const
{
	return m_bRunning && m_Model == TModel::JV880 && LineContains(0, "Perf");
}

void CNukedSC55Core::TogglePatchPerform()
{
	if (!m_bRunning || m_Model != TModel::JV880)
		return;
	NukedSC55::Host_SetButtons(1u << ButtonPatchPerform);
	RunSilent(0.15f);
	NukedSC55::Host_SetButtons(0);
	RunSilent(0.1f);
}

void CNukedSC55Core::ShortMessage(uint32_t nMessage)
{
	if (!m_bRunning)
		return;
	const uint8_t Data[3] = {static_cast<uint8_t>(nMessage), static_cast<uint8_t>(nMessage >> 8),
	                         static_cast<uint8_t>(nMessage >> 16)};
	const uint8_t nType = Data[0] & 0xF0;
	const size_t nLength = (nType == 0xC0 || nType == 0xD0) ? 2 : 3;
	NukedSC55::Host_PostMIDI(Data, nLength);
}

void CNukedSC55Core::SysEx(const uint8_t* pData, size_t nSize)
{
	if (m_bRunning)
		NukedSC55::Host_PostMIDI(pData, nSize);
}

void CNukedSC55Core::AllNotesOff()
{
	if (!m_bRunning)
		return;
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		// All sound off + reset sustain (all notes off alone keeps sustained notes)
		const uint8_t Off[6] = {static_cast<uint8_t>(0xB0 | nChannel), 120, 0, static_cast<uint8_t>(0xB0 | nChannel), 64, 0};
		NukedSC55::Host_PostMIDI(Off, sizeof(Off));
	}
}

void CNukedSC55Core::GSReset()
{
	static const uint8_t Reset[] = {0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7};
	SysEx(Reset, sizeof(Reset));
}

void CNukedSC55Core::NextSample()
{
	if (m_nChunkPos >= ChunkFrames)
	{
		NukedSC55::Host_Render(m_Chunk, ChunkFrames);
		m_nChunkPos = 0;
	}

	m_Prev[0] = m_Next[0];
	m_Prev[1] = m_Next[1];
	m_Next[0] = m_Chunk[m_nChunkPos * 2] / 32768.0f;
	m_Next[1] = m_Chunk[m_nChunkPos * 2 + 1] / 32768.0f;
	++m_nChunkPos;
}

void CNukedSC55Core::Render(float* pOutBuffer, size_t nFrames)
{
	if (!m_bRunning)
	{
		memset(pOutBuffer, 0, nFrames * 2 * sizeof(float));
		return;
	}

	for (size_t i = 0; i < nFrames; ++i)
	{
		// Linear interpolation from the native rate (64 / 66.2 kHz, 2x oversampled
		// by the chip) to the output rate
		while (m_nPhase >= 1.0)
		{
			NextSample();
			m_nPhase -= 1.0;
		}

		const float nFrac = static_cast<float>(m_nPhase);
		const float In[2] = {m_Prev[0] + (m_Next[0] - m_Prev[0]) * nFrac, m_Prev[1] + (m_Next[1] - m_Prev[1]) * nFrac};
		m_nPhase += m_nStep;

		// DC blocker y = x - x[-1] + R * y[-1], started at the first sample (no step)
		if (!m_bDCPrimed)
		{
			m_DCIn[0] = In[0];
			m_DCIn[1] = In[1];
			m_bDCPrimed = true;
		}
		for (unsigned c = 0; c < 2; ++c)
		{
			m_DCOut[c] = In[c] - m_DCIn[c] + m_nDCCoeff * m_DCOut[c];
			m_DCIn[c] = In[c];
			pOutBuffer[i * 2 + c] = m_DCOut[c];
		}
	}
}

bool CNukedSC55Core::HasLCD() const
{
	// As upstream LCD_Update: CM-300/SCC-1, SC-55st and SCB-55/RLP-3237 have no display
	return m_bRunning && m_Model != TModel::CM300 && m_Model != TModel::SC55st && m_Model != TModel::SCB55 &&
	       m_Model != TModel::RLP3237;
}

const char* CNukedSC55Core::GetLCDLine(unsigned nLine) const
{
	const uint8_t* pData = m_bRunning ? NukedSC55::Host_GetLCDData() : nullptr;
	if (!pData || nLine > 1 || !HasLCD())
		return "";

	char* pLine = m_LCDLines[nLine];
	auto Put = [](char* pDest, const uint8_t* pSrc, size_t nCount) {
		for (size_t i = 0; i < nCount; ++i)
			pDest[i] = (pSrc[i] >= 0x20 && pSrc[i] < 0x7F) ? static_cast<char>(pSrc[i]) : ' ';
	};

	if (m_Model == TModel::JV880)
	{
		// HD44780 display RAM: line n starts at n * 40, 24 characters
		Put(pLine, pData + nLine * 40, 24);
		pLine[24] = '\0';
		return pLine;
	}

	// SC-55 display (upstream LCD_Update): line 1 of the RAM = PART (0-2) and
	// INSTRUMENT (3-18); line 2 = LEVEL (40-42), PAN (43-45), CHORUS (46-48),
	// REVERB (49-51), KEY SHIFT (52-54), MIDI CH (55-57)
	if (nLine == 0)
	{
		Put(pLine, pData, 3);
		pLine[3] = ' ';
		Put(pLine + 4, pData + 3, 16);
		pLine[20] = '\0';
	}
	else
	{
		static const unsigned Fields[6] = {40, 43, 49, 46, 52, 55}; // level, pan, reverb, chorus, key, ch
		char* p = pLine;
		for (unsigned i = 0; i < 6; ++i)
		{
			Put(p, pData + Fields[i], 3);
			p[3] = ' ';
			p += 4;
		}
		p[-1] = '\0';
	}
	return pLine;
}
