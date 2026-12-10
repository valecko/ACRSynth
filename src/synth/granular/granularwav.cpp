//
// granularwav.cpp
//
// ACRSynth: načtení WAV pro engine Granular (viz granularwav.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/granular/granularwav.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
	constexpr unsigned OutputRate = 48000;
	constexpr size_t ReadChunk = 16384; // bajtů na jedno čtení dat

	inline uint16_t Get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
	inline uint32_t Get32(const uint8_t* p)
	{
		return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
		       (static_cast<uint32_t>(p[3]) << 24);
	}

	// Jeden vzorek do float -1..1
	inline float Decode(const uint8_t* p, unsigned nBits, bool bFloat)
	{
		if (bFloat)
		{
			const uint32_t n = Get32(p);
			float f;
			std::memcpy(&f, &n, sizeof(f));
			return (f == f && std::fabs(f) < 1.0e30f) ? f : 0.0f; // NaN a nekonečno -> 0
		}
		switch (nBits)
		{
		case 8:
			return (static_cast<int>(p[0]) - 128) / 128.0f;
		case 16:
			return static_cast<int16_t>(Get16(p)) / 32768.0f;
		case 24:
			return static_cast<int32_t>((p[0] << 8) | (p[1] << 16) | (static_cast<uint32_t>(p[2]) << 24)) / 2147483648.0f;
		default:
			return static_cast<int32_t>(Get32(p)) / 2147483648.0f;
		}
	}

	inline float Hermite(float xm1, float x0, float x1, float x2, float t)
	{
		const float c = (x1 - xm1) * 0.5f;
		const float v = x0 - x1;
		const float w = c + v;
		const float a = w + v + (x2 - x0) * 0.5f;
		const float b = w + a;
		return (((a * t) - b) * t + c) * t + x0;
	}
}

bool GranularLoadWav(CGranularReader& Reader, size_t nMaxFrames, std::vector<int16_t>& Frames, TGranularWavInfo& Info,
                     const char*& pError, bool bNormalize)
{
	Frames.clear();
	Info = TGranularWavInfo{0, 0, 0, 60, false};

	const uint64_t nFileSize = Reader.GetSize();
	uint8_t Header[12];
	if (nFileSize < 12 || !Reader.Read(0, Header, 12) || std::memcmp(Header, "RIFF", 4) || std::memcmp(Header + 8, "WAVE", 4))
	{
		pError = "Not a WAV file";
		return false;
	}

	// Bloky: fmt, smpl (kořenová nota), data
	bool bFormat = false, bFloat = false;
	unsigned nBlockAlign = 0;
	uint64_t nDataOffset = 0, nDataSize = 0;
	uint64_t nOffset = 12;
	while (nOffset + 8 <= nFileSize)
	{
		uint8_t Chunk[8];
		if (!Reader.Read(nOffset, Chunk, 8))
			break;
		const uint32_t nSize = Get32(Chunk + 4);
		const uint64_t nBody = nOffset + 8;

		if (!std::memcmp(Chunk, "fmt ", 4) && nSize >= 16)
		{
			uint8_t Fmt[40] = {};
			if (!Reader.Read(nBody, Fmt, std::min<uint32_t>(nSize, sizeof(Fmt))))
				break;
			unsigned nTag = Get16(Fmt);
			if (nTag == 0xFFFE && nSize >= 26)
				nTag = Get16(Fmt + 24); // WAVE_FORMAT_EXTENSIBLE: podformát
			Info.nChannels = Get16(Fmt + 2);
			Info.nSampleRate = Get32(Fmt + 4);
			nBlockAlign = Get16(Fmt + 12);
			Info.nBits = Get16(Fmt + 14);
			bFloat = nTag == 3;
			if (nTag != 1 && nTag != 3)
			{
				pError = "Unsupported WAV codec";
				return false;
			}
			bFormat = true;
		}
		else if (!std::memcmp(Chunk, "smpl", 4) && nSize >= 16)
		{
			uint8_t Smpl[16];
			if (Reader.Read(nBody, Smpl, sizeof(Smpl)))
			{
				const uint32_t nUnity = Get32(Smpl + 12);
				if (nUnity <= 127)
					Info.nRootNote = nUnity;
			}
		}
		else if (!std::memcmp(Chunk, "data", 4))
		{
			nDataOffset = nBody;
			nDataSize = std::min<uint64_t>(nSize, nFileSize - nBody);
		}
		nOffset = nBody + nSize + (nSize & 1);
	}

	if (!bFormat || !nDataOffset)
	{
		pError = "WAV without fmt/data";
		return false;
	}
	const bool bValidBits = bFloat ? Info.nBits == 32 : (Info.nBits == 8 || Info.nBits == 16 || Info.nBits == 24 || Info.nBits == 32);
	const unsigned nBytes = Info.nBits / 8;
	if (!bValidBits || Info.nChannels == 0 || Info.nSampleRate < 4000 || Info.nSampleRate > 192000 ||
	    nBlockAlign < Info.nChannels * nBytes)
	{
		pError = "Unsupported WAV format";
		return false;
	}

	// Kolik vstupních vzorků je potřeba pro nMaxFrames výstupních (+ okolí interpolace)
	const double nStep = static_cast<double>(Info.nSampleRate) / OutputRate;
	const uint64_t nAvailable = nDataSize / nBlockAlign;
	const uint64_t nNeeded = static_cast<uint64_t>(nMaxFrames * nStep) + 3;
	const size_t nInput = static_cast<size_t>(std::min(nAvailable, nNeeded));
	Info.bTruncated = nAvailable > nNeeded;
	if (nInput < 2)
	{
		pError = "WAV is empty";
		return false;
	}

	// Dekódování do float stereo (mono do obou kanálů)
	std::vector<float> L(nInput), R(nInput);
	std::vector<uint8_t> Buffer(ReadChunk - ReadChunk % nBlockAlign + nBlockAlign);
	const size_t nFramesPerRead = Buffer.size() / nBlockAlign;
	for (size_t nDone = 0; nDone < nInput;)
	{
		const size_t nCount = std::min(nFramesPerRead, nInput - nDone);
		if (!Reader.Read(nDataOffset + static_cast<uint64_t>(nDone) * nBlockAlign, Buffer.data(), nCount * nBlockAlign))
		{
			pError = "WAV read error";
			return false;
		}
		for (size_t i = 0; i < nCount; ++i)
		{
			const uint8_t* p = &Buffer[i * nBlockAlign];
			const float l = Decode(p, Info.nBits, bFloat);
			const float r = Info.nChannels > 1 ? Decode(p + nBytes, Info.nBits, bFloat) : l;
			L[nDone + i] = l;
			R[nDone + i] = r;
		}
		nDone += nCount;
	}

	// Převzorkování na 48 kHz (Hermite, 4 body), pak normalizace špičky na -1 dB
	// (až po převzorkování – interpolace může špičku překmitnout)
	const size_t nOutput = std::min(nMaxFrames, static_cast<size_t>((nInput - 1) / nStep) + 1);
	auto At = [nInput](const std::vector<float>& S, int64_t i) {
		return S[static_cast<size_t>(std::max<int64_t>(0, std::min<int64_t>(i, nInput - 1)))];
	};
	std::vector<float> Out(nOutput * 2);
	float nPeak = 0.0f;
	for (size_t i = 0; i < nOutput; ++i)
	{
		const double nPos = i * nStep;
		const int64_t n = static_cast<int64_t>(nPos);
		const float t = static_cast<float>(nPos - n);
		Out[i * 2] = Hermite(At(L, n - 1), At(L, n), At(L, n + 1), At(L, n + 2), t);
		Out[i * 2 + 1] = Hermite(At(R, n - 1), At(R, n), At(R, n + 1), At(R, n + 2), t);
		nPeak = std::max(nPeak, std::max(std::fabs(Out[i * 2]), std::fabs(Out[i * 2 + 1])));
	}
	const float nScale = bNormalize && nPeak > 1.0e-5f ? 0.89f / nPeak : 1.0f;
	Frames.resize(nOutput * 2);
	for (size_t i = 0; i < Out.size(); ++i)
		Frames[i] = static_cast<int16_t>(std::floor(std::max(-1.0f, std::min(Out[i] * nScale, 1.0f)) * 32767.0f + 0.5f));
	return true;
}
