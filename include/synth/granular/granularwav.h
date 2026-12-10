//
// granularwav.h
//
// ACRSynth: načtení zdroje enginu Granular ze souboru WAV (bez Circle, čtení přes
// rozhraní CGranularReader – na Pi a ve Windows FatFs, v host testu soubor).
//
// Podporuje PCM 8/16/24/32 bitů a float 32 (i WAVE_FORMAT_EXTENSIBLE), 1–N kanálů
// (mono se zdvojí, z více kanálů první dva), libovolný vzorkovací kmitočet
// (převzorkování Hermitovou interpolací na 48 kHz), kořenovou notu z bloku smpl
// (jinak 60) a normalizaci špičky na -1 dB.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _granularwav_h
#define _granularwav_h

#include <cstddef>
#include <cstdint>
#include <vector>

class CGranularReader
{
public:
	virtual ~CGranularReader() = default;
	virtual uint64_t GetSize() const = 0;
	virtual bool Read(uint64_t nOffset, void* pBuffer, size_t nSize) = 0;
};

struct TGranularWavInfo
{
	unsigned nSampleRate;
	unsigned nChannels;
	unsigned nBits;
	unsigned nRootNote;
	bool bTruncated; // delší než nMaxFrames (při 48 kHz) – načten jen začátek
};

// Frames = prokládané stereo int16 při 48 kHz, nejvýše nMaxFrames vzorků.
// Při chybě vrací false a krátký anglický důvod v pError.
// bNormalize = false (engine Tape): bez normalizace špičky, úrovně sady vzorků zůstanou.
bool GranularLoadWav(CGranularReader& Reader, size_t nMaxFrames, std::vector<int16_t>& Frames, TGranularWavInfo& Info,
                     const char*& pError, bool bNormalize = true);

#endif
