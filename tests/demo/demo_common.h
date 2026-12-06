//
// demo_common.h
//
// ACRSynth sound demo: shared helpers for the per-engine demo programs
// (tests/demo/demo_*.cpp). Each program plays ~10 sounds of one engine through
// the same engine core as the kernel and writes <engine>.wav (48 kHz stereo,
// with the engine's default gain and the soft limiter of the kernel wrappers)
// plus <engine>.txt with the start time and name of every sound.
//

#ifndef _demo_common_h
#define _demo_common_h

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

static constexpr unsigned DemoSampleRate = 48000;

class IDemoSynth
{
public:
	virtual ~IDemoSynth() = default;
	virtual void Midi(uint32_t nMessage) = 0;
	virtual void Render(float* pStereo, size_t nFrames) = 0;
};

inline uint32_t DemoMsg(uint8_t s, uint8_t d1, uint8_t d2 = 0) { return s | (d1 << 8) | (d2 << 16); }

class CDemo
{
public:
	CDemo(IDemoSynth& Synth, float nGain) : m_Synth(Synth), m_nGain(nGain) {}

	void Track(const std::string& Name)
	{
		Seconds(0.4f); // gap
		m_Tracks.push_back({m_Wav.size() / 2 / (double)DemoSampleRate, Name});
		printf("  %5.1f s  %s\n", m_Tracks.back().Time, Name.c_str());
	}

	void Midi(uint32_t nMessage) { m_Synth.Midi(nMessage); }

	void Seconds(float nSeconds)
	{
		const size_t nFrames = static_cast<size_t>(nSeconds * DemoSampleRate);
		std::vector<float> Buffer(nFrames * 2);
		m_Synth.Render(Buffer.data(), nFrames);
		for (float s : Buffer)
		{
			s = SoftLimit(s * m_nGain);
			m_nPeak = std::fmax(m_nPeak, std::fabs(s));
			m_Wav.push_back(static_cast<int16_t>(s * 32767.0f));
		}
	}

	// Arpeggio C4 E4 G4 C5, then a C major chord over C3, held and released
	void Phrase(uint8_t nChannel = 0, uint8_t nVelocity = 100, int nTranspose = 0)
	{
		const uint8_t On = 0x90 | nChannel, Off = 0x80 | nChannel;
		for (int n : {60, 64, 67, 72})
		{
			Midi(DemoMsg(On, n + nTranspose, nVelocity));
			Seconds(0.2f);
			Midi(DemoMsg(Off, n + nTranspose));
			Seconds(0.02f);
		}
		const int Chord[] = {48, 60, 64, 67, 72};
		for (int n : Chord)
			Midi(DemoMsg(On, n + nTranspose, nVelocity));
		Seconds(1.4f);
		for (int n : Chord)
			Midi(DemoMsg(Off, n + nTranspose));
		Seconds(1.0f);
	}

	// Short 16th-note bass line (125 BPM), accents with velocity 127
	void BassLine(uint8_t nChannel = 0, bool bSlides = false)
	{
		const uint8_t On = 0x90 | nChannel, Off = 0x80 | nChannel;
		const int Line[] = {36, 36, 48, 36, 39, 36, 43, 41, 36, 36, 48, 51, 48, 43, 39, 41};
		for (int nBar = 0; nBar < 2; ++nBar)
			for (unsigned i = 0; i < 16; ++i)
			{
				const bool bAccent = i % 4 == 0;
				Midi(DemoMsg(On, Line[i], bAccent ? 127 : 85));
				if (bSlides && i % 4 == 2)
				{
					// legato into the next note = slide
					Seconds(0.12f);
					continue;
				}
				Seconds(0.07f);
				Midi(DemoMsg(Off, Line[i]));
				Seconds(0.05f);
				if (bSlides && i % 4 == 3)
					Midi(DemoMsg(Off, Line[i - 1]));
			}
		Midi(DemoMsg(0xB0 | nChannel, 123, 0));
		Seconds(0.8f);
	}

	// Two bars of a basic GM drum beat on the given channel
	void Beat(uint8_t nChannel = 9, uint8_t nKick = 36, uint8_t nSnare = 38, uint8_t nHat = 42)
	{
		const uint8_t On = 0x90 | nChannel, Off = 0x80 | nChannel;
		for (int nStep = 0; nStep < 16; ++nStep)
		{
			Midi(DemoMsg(On, nHat, nStep % 2 ? 70 : 100));
			if (nStep % 8 == 0 || nStep == 6 || nStep == 14)
				Midi(DemoMsg(On, nKick, 120));
			if (nStep % 8 == 4)
				Midi(DemoMsg(On, nSnare, 115));
			Seconds(0.12f);
			Midi(DemoMsg(Off, nHat));
			Midi(DemoMsg(Off, nKick));
			Midi(DemoMsg(Off, nSnare));
		}
		Seconds(1.0f);
	}

	bool Write(const std::string& BasePath)
	{
		Seconds(0.5f);
		FILE* f = fopen((BasePath + ".wav").c_str(), "wb");
		if (!f)
			return false;
		const uint32_t nData = static_cast<uint32_t>(m_Wav.size() * 2), nRiff = 36 + nData, nFmt = 16, nRate = DemoSampleRate,
		               nByteRate = DemoSampleRate * 4;
		const uint16_t nPcm = 1, nCh = 2, nAlign = 4, nBits = 16;
		fwrite("RIFF", 1, 4, f); fwrite(&nRiff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
		fwrite(&nFmt, 4, 1, f); fwrite(&nPcm, 2, 1, f); fwrite(&nCh, 2, 1, f); fwrite(&nRate, 4, 1, f);
		fwrite(&nByteRate, 4, 1, f); fwrite(&nAlign, 2, 1, f); fwrite(&nBits, 2, 1, f);
		fwrite("data", 1, 4, f); fwrite(&nData, 4, 1, f);
		fwrite(m_Wav.data(), 2, m_Wav.size(), f);
		fclose(f);

		f = fopen((BasePath + ".txt").c_str(), "w");
		if (!f)
			return false;
		for (const TTrack& t : m_Tracks)
			fprintf(f, "%.2f\t%s\n", t.Time, t.Name.c_str());
		fclose(f);

		printf("  %zu sounds, %.1f s, peak %.3f -> %s.wav\n", m_Tracks.size(), m_Wav.size() / 2.0 / DemoSampleRate, m_nPeak, BasePath.c_str());
		return true;
	}

private:
	struct TTrack
	{
		double Time;
		std::string Name;
	};

	// Same soft knee limiter as the kernel engine wrappers
	static float SoftLimit(float nSample)
	{
		constexpr float Knee = 0.75f;
		const float nAbs = std::fabs(nSample);
		if (nAbs <= Knee)
			return nSample;
		const float nOut = Knee + (1.0f - Knee) * std::tanh((nAbs - Knee) / (1.0f - Knee));
		return nSample < 0.0f ? -nOut : nOut;
	}

	IDemoSynth& m_Synth;
	float m_nGain;
	float m_nPeak = 0.0f;
	std::vector<int16_t> m_Wav;
	std::vector<TTrack> m_Tracks;
};

#endif
