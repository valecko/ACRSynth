// Host test enginu DMX (CDmxAudio + CDmxCore, bez Circle).
//
//   dmx_wav_test <výstupní složka> [<složka s ROM DMX>]
//
// Část 1: hodnoty obvodů podle MAME – takty 555 karet (výchozí trimr 50),
//         výšky tomů podle režimu, referenční proudy DAC (hlasitost režimů),
//         časové konstanty doznění, přenos filtrů Sallen-Key (~10 / ~16 kHz).
// Část 2: syntetické EPROM (sinus zakódovaný do bajtů DAC, 1 perioda na 32
//         vzorků) – výška = takt / 32, trimr PITCH ADJ., délka vzorku, poloviny
//         EPROM perkusí a činelu, hlasitost režimů (velocity), doznění basu a
//         hi-hatu, utnutí otevřeného hi-hatu, mono / stereo výstup, táhla,
//         master, kanál, kit DMX keys, NaN a přebuzení, zátěž; ukázka
//         dmx_synthetic.wav.
// Část 3 (jen se složkou ROM): načtení souborů podle MAME (CRC32), všech 24
//         zvuků po sobě do dmx_roms.wav, kontrola, že všechny zní.
//
// Návratový kód: 0 = vše prošlo, 1 = chyba.

#include <chrono>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "synth/dmx/dmxaudio.h"
#include "synth/dmx/dmxcore.h"
#include "synth/linndrum/linndrumaudio.h"
#include "synth/linndrum/linndrumcore.h"

namespace
{
	using A = CDmxAudio;
	using C = CDmxCore;

	constexpr unsigned Rate = 48000;
	int g_nErrors = 0;

	void Check(bool bOk, const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void Check(bool bOk, const char* pFormat, ...)
	{
		char Text[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		va_end(Args);
		printf("  [%s] %s\n", bOk ? "OK" : "FAIL", Text);
		if (!bOk)
			++g_nErrors;
	}

	void WriteWav(const std::string& Path, const std::vector<float>& Stereo)
	{
		FILE* pFile = fopen(Path.c_str(), "wb");
		if (!pFile)
			return;
		const uint32_t nData = static_cast<uint32_t>(Stereo.size() * 2);
		auto Put32 = [&](uint32_t v) { fwrite(&v, 4, 1, pFile); };
		auto Put16 = [&](uint16_t v) { fwrite(&v, 2, 1, pFile); };
		fwrite("RIFF", 1, 4, pFile);
		Put32(36 + nData);
		fwrite("WAVEfmt ", 1, 8, pFile);
		Put32(16);
		Put16(1);
		Put16(2);
		Put32(Rate);
		Put32(Rate * 4);
		Put16(4);
		Put16(16);
		fwrite("data", 1, 4, pFile);
		Put32(nData);
		for (float x : Stereo)
		{
			const float c = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
			Put16(static_cast<uint16_t>(static_cast<int16_t>(lrintf(c * 32767.0f))));
		}
		fclose(pFile);
	}

	// Nejbližší kód DAC-76 k hodnotě −1..1 (tabulka sdílená s LinnDrumem)
	uint8_t EncodeDac(float x)
	{
		uint8_t nBest = 0;
		float nBestErr = 1e9f;
		for (int n = 0; n < 256; ++n)
		{
			const float e = fabsf(CLinnDrumAudio::DecodeDac(static_cast<uint8_t>(n)) - x);
			if (e < nBestErr)
			{
				nBestErr = e;
				nBest = static_cast<uint8_t>(n);
			}
		}
		return nBest;
	}

	// Syntetická EPROM: na adrese 0 nula, pak sinus s periodou nPeriod vzorků;
	// u dělené EPROM (nHalf > 0) má druhá polovina periodu nPeriod2
	std::vector<uint8_t> SineRom(size_t nSize, unsigned nPeriod, float nAmp, size_t nHalf = 0, unsigned nPeriod2 = 0)
	{
		std::vector<uint8_t> Rom(nSize);
		for (size_t i = 0; i < nSize; ++i)
		{
			const unsigned p = (nHalf && i >= nHalf) ? nPeriod2 : nPeriod;
			const size_t j = (nHalf && i >= nHalf) ? i - nHalf : i;
			Rom[i] = j == 0 ? 0x80 : EncodeDac(nAmp * sinf(2.0f * 3.14159265f * static_cast<float>(j) / p));
		}
		return Rom;
	}

	std::vector<float> RenderFrames(C& Core, size_t nFrames)
	{
		std::vector<float> Out(nFrames * 2);
		Core.Render(Out.data(), nFrames);
		return Out;
	}

	// Frekvence z průchodů nulou (kanál nChannel, úsek od nStart)
	float MeasureFreq(const std::vector<float>& Out, unsigned nChannel, size_t nStart, size_t nLength)
	{
		int nCross = 0;
		size_t nFirst = 0, nLast = 0;
		for (size_t i = nStart + 1; i < nStart + nLength && i * 2 + nChannel < Out.size(); ++i)
		{
			const float a = Out[(i - 1) * 2 + nChannel], b = Out[i * 2 + nChannel];
			if (a < 0.0f && b >= 0.0f)
			{
				if (!nCross)
					nFirst = i;
				nLast = i;
				++nCross;
			}
		}
		if (nCross < 2)
			return 0.0f;
		return static_cast<float>(nCross - 1) * Rate / static_cast<float>(nLast - nFirst);
	}

	float Rms(const std::vector<float>& Out, unsigned nChannel, size_t nStart, size_t nLength)
	{
		double s = 0.0;
		size_t n = 0;
		for (size_t i = nStart; i < nStart + nLength && i * 2 + nChannel < Out.size(); ++i, ++n)
			s += Out[i * 2 + nChannel] * Out[i * 2 + nChannel];
		return n ? static_cast<float>(sqrt(s / n)) : 0.0f;
	}

	float Peak(const std::vector<float>& Out)
	{
		float p = 0.0f;
		for (float x : Out)
			p = fmaxf(p, fabsf(x));
		return p;
	}

	bool HasNaN(const std::vector<float>& Out)
	{
		for (float x : Out)
			if (!std::isfinite(x))
				return true;
		return false;
	}

	uint32_t Note(uint8_t nNote, uint8_t nVelocity, uint8_t nChannel = 9)
	{
		return 0x90u | nChannel | (static_cast<uint32_t>(nNote) << 8) | (static_cast<uint32_t>(nVelocity) << 16);
	}
	uint32_t CCMsg(uint8_t nCC, uint8_t nValue, uint8_t nChannel = 9)
	{
		return 0xB0u | nChannel | (static_cast<uint32_t>(nCC) << 8) | (static_cast<uint32_t>(nValue) << 16);
	}

	// Kit 2 (tlačítka panelu): nota zvuku
	uint8_t KeyOf(C::TSound Sound) { return static_cast<uint8_t>(36 + Sound); }

	constexpr unsigned SinePeriod = 32;

	// Syntetické EPROM: perkuse a činel mají v první polovině periodu 32, ve druhé 16
	struct TSyntheticRoms
	{
		std::vector<uint8_t> Data[A::NumVoices];
		TSyntheticRoms()
		{
			for (unsigned v = 0; v < A::NumVoices; ++v)
			{
				const bool bSplit = v == A::VoicePerc1 || v == A::VoicePerc2 || v == A::VoiceCymbal;
				Data[v] = SineRom(A::RomSize[v], SinePeriod, 0.9f, bSplit ? A::RomSize[v] / 2 : 0, SinePeriod / 2);
			}
		}
		void Attach(A& Audio) const
		{
			for (unsigned v = 0; v < A::NumVoices; ++v)
				Audio.SetRom(static_cast<A::TVoice>(v), Data[v].data());
		}
	};

	// Doba do konce vzorku (karta přestane počítat)
	float PlayLength(C& Core, C::TSound Sound)
	{
		Core.Trigger(Sound);
		size_t nFrames = 0;
		while (Core.GetAudio().GetActiveVoices() && nFrames < 4 * Rate)
		{
			RenderFrames(Core, 16);
			nFrames += 16;
		}
		return static_cast<float>(nFrames) / Rate;
	}

	void TestCircuits()
	{
		printf("Part 1: circuit values (MAME)\n");
		A Audio(Rate);
		const char* const Names[A::NumVoices] = {"bass", "snare", "hihat", "small toms", "large toms", "perc 1", "perc 2", "cymbal"};
		for (unsigned v = 0; v < A::NumVoices; ++v)
			printf("    %-10s rate %.0f/%.0f/%.0f Hz, Iref %.1f/%.1f/%.1f uA, decay tau %.1f/%.1f/%.1f ms, |H| 1k %.2f 8k %.2f 16k %.2f\n",
			       Names[v], Audio.GetSampleRate(v, 1), Audio.GetSampleRate(v, 2), Audio.GetSampleRate(v, 3),
			       Audio.GetIref(v, 1) * 1e6f, Audio.GetIref(v, 2) * 1e6f, Audio.GetIref(v, 3) * 1e6f,
			       Audio.GetDecayTau(v, 1) * 1e3f, Audio.GetDecayTau(v, 2) * 1e3f, Audio.GetDecayTau(v, 3) * 1e3f,
			       Audio.GetFilterResponse(v, 1000), Audio.GetFilterResponse(v, 8000), Audio.GetFilterResponse(v, 16000));

		// 555 s C2 = 3,3 nF a trimrem 50 % (R 15k): t_high = RC·ln2, t_low podle R3 = 1k
		const float nRc = 15e3f * 3.3e-9f;
		const float nRcD = (15e3f * 1e3f / 16e3f) * 3.3e-9f;
		const float nVe = 5.0f * 1e3f / 16e3f;
		const float nExpect = 1.0f / (nRc * logf(2.0f) - nRcD * logf((nVe - 5.0f / 3.0f) / (nVe - 10.0f / 3.0f)));
		Check(fabsf(Audio.GetSampleRate(A::VoiceBass, 3) / nExpect - 1.0f) < 1e-3f, "bass 555 %.0f Hz (hand calc %.0f Hz)",
		      Audio.GetSampleRate(A::VoiceBass, 3), nExpect);
		Check(Audio.GetSampleRate(A::VoiceSnare, 3) > Audio.GetSampleRate(A::VoiceBass, 3) * 1.4f &&
		          Audio.GetSampleRate(A::VoicePerc2, 3) < Audio.GetSampleRate(A::VoiceBass, 3),
		      "C2: snare 2.2 nF faster, perc 2 4.7 nF slower than 3.3 nF");
		for (unsigned v : {A::VoiceSmallToms, A::VoiceLargeToms})
			Check(Audio.GetSampleRate(v, 1) > Audio.GetSampleRate(v, 2) && Audio.GetSampleRate(v, 2) > Audio.GetSampleRate(v, 3) &&
			          fabsf(Audio.GetSampleRate(v, 3) / Audio.GetSampleRate(A::VoiceBass, 3) - 1.0f) < 1e-4f,
			      "toms: mode 1 > 2 > 3 (= default CV)");
		Check(Audio.GetSampleRate(A::VoiceBass, 1) == Audio.GetSampleRate(A::VoiceBass, 3), "bass pitch fixed for all modes");

		// Iref: max = 5 V / (2,7k + 5,6k); režim 3 = max, 1 < 2 < 3 u karet s variací hlasitosti
		const float nMaxIref = 5.0f / 8300.0f;
		Check(fabsf(Audio.GetIref(A::VoiceBass, 3) - nMaxIref) < 1e-9f, "Iref max %.1f uA", nMaxIref * 1e6f);
		for (unsigned v : {A::VoiceBass, A::VoiceSnare, A::VoicePerc1, A::VoicePerc2, A::VoiceCymbal})
			Check(Audio.GetIref(v, 1) < Audio.GetIref(v, 2) && Audio.GetIref(v, 2) < Audio.GetIref(v, 3), "%s: Iref mode 1 < 2 < 3",
			      Names[v]);
		Check(fabsf(Audio.GetIref(A::VoiceHihat, 1) / Audio.GetIref(A::VoiceHihat, 2) - 1.0f) < 1e-3f,
		      "hihat: modes 1 and 2 same level (R17 not fitted)");
		Check(Audio.GetIref(A::VoiceSmallToms, 1) == nMaxIref, "toms: constant level");

		// Doznění: bas 3 = 8,3k · 3,3 uF = 27,4 ms, hi-hat otevřený bez doznění
		Check(fabsf(Audio.GetDecayTau(A::VoiceBass, 3) - 8300.0f * 3.3e-6f) < 1e-5f, "bass decay tau %.1f ms (27.4)",
		      Audio.GetDecayTau(A::VoiceBass, 3) * 1e3f);
		Check(Audio.GetDecayTau(A::VoiceBass, 1) < Audio.GetDecayTau(A::VoiceBass, 2), "bass mode 1 decays faster than mode 2");
		Check(Audio.GetDecayTau(A::VoiceHihat, 3) == 0.0f && Audio.GetDecayTau(A::VoiceHihat, 1) > 0.0f,
		      "hihat: decay in modes 1/2, open in mode 3");
		Check(Audio.GetDecayTau(A::VoiceSnare, 1) == 0.0f, "snare: no envelope");

		// Filtry: propust do ~10 kHz (low) / ~16 kHz (high), útlum nad
		Check(fabsf(Audio.GetFilterResponse(A::VoiceBass, 500) - 1.0f) < 0.05f &&
		          fabsf(Audio.GetFilterResponse(A::VoiceSnare, 500) - 1.0f) < 0.05f,
		      "Sallen-Key cascades unity gain at 500 Hz");
		// Bilineární biquady s předzkreslením na fc jako filter_biquad v MAME (při 48 kHz):
		// low 8 kHz 0,64, 16 kHz 0,00; high 8 kHz 0,51, 16 kHz 0,11 (analogový obvod
		// by měl 0,93 / 0,01 a 0,76 / 0,70, viz TODO_DMX)
		Check(fabsf(Audio.GetFilterResponse(A::VoiceBass, 8000) - 0.644f) < 0.01f &&
		          fabsf(Audio.GetFilterResponse(A::VoiceSnare, 8000) - 0.512f) < 0.01f,
		      "8 kHz: low %.3f (0.644), high %.3f (0.512) as MAME biquads", Audio.GetFilterResponse(A::VoiceBass, 8000),
		      Audio.GetFilterResponse(A::VoiceSnare, 8000));
		Check(Audio.GetFilterResponse(A::VoiceBass, 16000) < 0.01f && Audio.GetFilterResponse(A::VoiceSnare, 16000) > 0.08f,
		      "low filter cuts 16 kHz (%.3f), high filter passes more (%.3f)", Audio.GetFilterResponse(A::VoiceBass, 16000),
		      Audio.GetFilterResponse(A::VoiceSnare, 16000));
		Check(Audio.GetFilterResponse(A::VoiceSnare, 22000) < 0.1f, "high filter cuts 22 kHz (%.3f)",
		      Audio.GetFilterResponse(A::VoiceSnare, 22000));
	}

	void TestSynthetic(const std::string& OutDir)
	{
		printf("Part 2: synthetic EPROMs\n");
		TSyntheticRoms Roms;

		// Výška = takt / 32 (bas, virbl, 6 tomů)
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			A& Audio = Core.GetAudio();
			const C::TSound Sounds[] = {C::SoundBass3, C::SoundSnare3, C::SoundTom1, C::SoundTom2, C::SoundTom3,
			                            C::SoundTom4, C::SoundTom5, C::SoundTom6};
			bool bOk = true;
			for (C::TSound s : Sounds)
			{
				unsigned nVoice, nMode;
				C::GetSoundTrigger(s, nVoice, nMode);
				Core.ShortMessage(0xFF);
				Core.Trigger(s);
				auto Out = RenderFrames(Core, Rate / 20);
				const float f = MeasureFreq(Out, 0, 100, 1500);
				const float e = Audio.GetSampleRate(nVoice, nMode) / SinePeriod;
				printf("    %-8s %.1f Hz (rate / 32 = %.1f)\n", C::GetSoundName(s), f, e);
				bOk &= fabsf(f / e - 1.0f) < 0.01f;
			}
			Check(bOk, "pitch = 555 rate / 32 for bass, snare, toms 1-6");

			// PITCH ADJ. virblu na 127: takt nahoru
			const float nBefore = Audio.GetSampleRate(A::VoiceSnare, 3);
			Core.ShortMessage(CCMsg(C::PitchBaseCC + A::FaderSnare, 127));
			Core.Trigger(C::SoundSnare3);
			auto Out = RenderFrames(Core, Rate / 20);
			const float f = MeasureFreq(Out, 0, 100, 1500);
			Check(Audio.GetSampleRate(A::VoiceSnare, 3) > nBefore * 1.2f &&
			          fabsf(f / (Audio.GetSampleRate(A::VoiceSnare, 3) / SinePeriod) - 1.0f) < 0.01f,
			      "snare pitch trimmer 127: %.0f -> %.0f Hz", nBefore, Audio.GetSampleRate(A::VoiceSnare, 3));
			// Trimr táhla 6 (činel) mění jen kartu činelu
			const float nBass = Audio.GetSampleRate(A::VoiceBass, 3);
			Core.ShortMessage(CCMsg(C::PitchBaseCC + A::FaderCymbal, 0));
			Check(Audio.GetSampleRate(A::VoiceCymbal, 3) < nBass && Audio.GetSampleRate(A::VoiceBass, 3) == nBass,
			      "pitch CC 107 tunes only the cymbal card");
		}

		// Délka vzorku a poloviny EPROM
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			A& Audio = Core.GetAudio();
			const float nSnare = PlayLength(Core, C::SoundSnare3);
			Check(fabsf(nSnare - 4096.0f / Audio.GetSampleRate(A::VoiceSnare, 3)) < 0.002f, "snare ends after %.4f s (4096 samples)",
			      nSnare);
			const float nTamb = PlayLength(Core, C::SoundTamb1);
			Check(fabsf(nTamb - 2048.0f / Audio.GetSampleRate(A::VoicePerc1, 1)) < 0.002f, "tambourine ends after %.4f s (half ROM)",
			      nTamb);
			const float nCrash = PlayLength(Core, C::SoundCrash);
			Check(fabsf(nCrash - 16384.0f / Audio.GetSampleRate(A::VoiceCymbal, 3)) < 0.003f,
			      "crash ends after %.3f s (half of 8 ROMs)", nCrash);

			// Režim 3 hraje první polovinu (perioda 32), 1/2 druhou (perioda 16)
			Core.ShortMessage(0xFF);
			Core.Trigger(C::SoundRimshot);
			auto Out = RenderFrames(Core, Rate / 40);
			const float fRim = MeasureFreq(Out, 0, 50, 900);
			Core.ShortMessage(0xFF);
			Core.Trigger(C::SoundTamb2);
			Out = RenderFrames(Core, Rate / 40);
			const float fTamb = MeasureFreq(Out, 0, 50, 900);
			Check(fabsf(fTamb / fRim - 2.0f) < 0.03f, "perc 1: rimshot = first half (%.0f Hz), tamb = second half (%.0f Hz)", fRim,
			      fTamb);
			Core.ShortMessage(0xFF);
			Core.Trigger(C::SoundRide1);
			Out = RenderFrames(Core, Rate / 20);
			const float fRide = MeasureFreq(Out, 0, 100, 2000);
			Core.ShortMessage(0xFF);
			Core.Trigger(C::SoundCrash);
			Out = RenderFrames(Core, Rate / 20);
			const float fCrash = MeasureFreq(Out, 0, 100, 2000);
			Check(fabsf(fRide / fCrash - 2.0f) < 0.03f, "cymbal: crash = first 16 KB, ride = second 16 KB");

			// Opakovaný úder začne znovu
			Core.AllSoundOff();
			Core.Trigger(C::SoundSnare3);
			RenderFrames(Core, Rate / 40);
			const float nAgain = PlayLength(Core, C::SoundSnare3);
			Check(fabsf(nAgain - nSnare) < 0.002f, "retrigger restarts the sample");
		}

		// Hlasitost režimů: virbl 1 < 2 < 3 v poměru Iref, velocity GM
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			A& Audio = Core.GetAudio();
			float nLevel[3];
			const uint8_t Velocities[3] = {30, 70, 120};
			for (int i = 0; i < 3; ++i)
			{
				Core.ShortMessage(0xFF);
				Core.ShortMessage(Note(38, Velocities[i]));
				Check(Core.GetLastSound() == static_cast<C::TSound>(C::SoundSnare1 + i), "snare velocity %u -> %s", Velocities[i],
				      C::GetSoundName(Core.GetLastSound()));
				auto Out = RenderFrames(Core, Rate / 20);
				nLevel[i] = Rms(Out, 0, 500, 1500);
			}
			const float r12 = nLevel[0] / nLevel[2], e12 = Audio.GetIref(A::VoiceSnare, 1) / Audio.GetIref(A::VoiceSnare, 3);
			Check(nLevel[0] < nLevel[1] && nLevel[1] < nLevel[2] && fabsf(r12 / e12 - 1.0f) < 0.02f,
			      "snare levels %.3f < %.3f < %.3f, ratio 1/3 = %.3f (Iref %.3f)", nLevel[0], nLevel[1], nLevel[2], r12, e12);
		}

		// Bas: obálka od 64. taktu (časná) s tau 27,4 ms
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			A& Audio = Core.GetAudio();
			Core.Trigger(C::SoundBass3);
			auto Out = RenderFrames(Core, Rate / 10);
			const float nT0 = 64.0f / Audio.GetSampleRate(A::VoiceBass, 3);
			const size_t a = static_cast<size_t>((nT0 + 0.005f) * Rate), b = static_cast<size_t>((nT0 + 0.040f) * Rate);
			const float r = Rms(Out, 0, b, 480) / Rms(Out, 0, a, 480);
			const float e = expf(-0.035f / Audio.GetDecayTau(A::VoiceBass, 3));
			Check(fabsf(r / e - 1.0f) < 0.1f, "bass 3 decays %.3f over 35 ms (exp %.3f)", r, e);
			Core.ShortMessage(0xFF);
			Core.Trigger(C::SoundBass1);
			auto Out1 = RenderFrames(Core, Rate / 10);
			Check(Rms(Out1, 0, b, 480) < 0.2f * Rms(Out, 0, b, 480), "bass 1 quieter and shorter than bass 3");
		}

		// Hi-hat: zavřený krátký, accent delší, otevřený bez doznění, zavřený utne otevřený
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.Trigger(C::SoundHihatOpen);
			auto Open = RenderFrames(Core, Rate / 10);
			Core.ShortMessage(0xFF);
			Core.Trigger(C::SoundHihatClosed);
			auto Closed = RenderFrames(Core, Rate / 10);
			Core.ShortMessage(0xFF);
			Core.Trigger(C::SoundHihatAccent);
			auto Accent = RenderFrames(Core, Rate / 10);
			const size_t t = Rate / 25; // 40 ms
			const float nOpen = Rms(Open, 1, t, 480), nClosed = Rms(Closed, 1, t, 480), nAccent = Rms(Accent, 1, t, 480);
			Check(nClosed < 0.1f * nOpen && nAccent > nClosed && nAccent < nOpen, "hihat at 40 ms: closed %.4f < accent %.4f < open %.4f",
			      nClosed, nAccent, nOpen);

			Core.ShortMessage(0xFF);
			Core.ShortMessage(Note(46, 127));
			RenderFrames(Core, Rate / 20);
			Core.ShortMessage(Note(42, 80));
			auto Choke = RenderFrames(Core, Rate / 10);
			Check(Rms(Choke, 1, t, 480) < 0.1f * nOpen, "closed hat chokes open hat");
			Core.ShortMessage(Note(42, 110));
			Check(Core.GetLastSound() == C::SoundHihatAccent, "closed hat velocity >= 96 -> accent");
		}

		// Výstup: kit 0 mono, kit 1 stereo (virbl vlevo, hi-hat vpravo), táhla, master
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(42, 127));
			auto Out = RenderFrames(Core, Rate / 20);
			Check(fabsf(Rms(Out, 0, 200, 1000) - Rms(Out, 1, 200, 1000)) < 1e-6f, "GM kit: mono output");

			Core.ShortMessage(0xC9 | (1u << 8));
			Check(Core.GetKit() == 1 && Core.GetAudio().GetStereo(), "program change 1 -> GM stereo kit");
			Core.AllSoundOff();
			Core.ShortMessage(Note(46, 127));
			Out = RenderFrames(Core, Rate / 20);
			const float nHatL = Rms(Out, 0, 200, 1000), nHatR = Rms(Out, 1, 200, 1000);
			Core.AllSoundOff();
			Core.ShortMessage(Note(38, 127));
			Out = RenderFrames(Core, Rate / 20);
			const float nSnL = Rms(Out, 0, 200, 1000), nSnR = Rms(Out, 1, 200, 1000);
			Check(fabsf(nHatR / nHatL - 20.0f / 8.2f) < 0.05f && fabsf(nSnL / nSnR - 20.0f / 8.2f) < 0.05f,
			      "stereo: hihat R/L %.2f (20k/8.2k = 2.44), snare L/R %.2f", nHatR / nHatL, nSnL / nSnR);
			Core.AllSoundOff();
			Core.ShortMessage(Note(50, 127));
			Out = RenderFrames(Core, Rate / 20);
			const float nTomL = Rms(Out, 0, 200, 1000), nTomR = Rms(Out, 1, 200, 1000);
			Check(fabsf(nTomL / nTomR - 100.0f / 6.8f) < 0.3f, "stereo: small toms left (L/R %.1f, 100k/6.8k = 14.7)", nTomL / nTomR);
			// Špička jednoho hlasu (sinus 0,9 plného rozsahu DAC, táhla i master naplno)
			float nSingle = 0.0f;
			for (uint8_t n : {36, 38, 46, 50, 49})
			{
				Core.AllSoundOff();
				Core.ShortMessage(Note(n, 127));
				nSingle = fmaxf(nSingle, Peak(RenderFrames(Core, Rate / 10)));
			}
			Check(nSingle < 1.0f, "single voice peak %.3f < 1 (MAME output scaling 0.04)", nSingle);

			Core.ShortMessage(0xFF);
			Core.ShortMessage(CCMsg(C::FaderBaseCC + A::FaderHihat, 0));
			Core.ShortMessage(Note(42, 127));
			Out = RenderFrames(Core, Rate / 20);
			Check(Rms(Out, 0, 200, 1000) < 1e-6f && Rms(Out, 1, 200, 1000) < 1e-6f, "fader CC 112 = 0 mutes hihat");
			Core.ShortMessage(CCMsg(C::FaderBaseCC + A::FaderHihat, 127));

			Core.ShortMessage(0xFF);
			Core.ShortMessage(Note(38, 127));
			auto Full = RenderFrames(Core, Rate / 20);
			Core.ShortMessage(0xFF);
			Core.ShortMessage(CCMsg(C::MasterVolumeCC, 64));
			Core.ShortMessage(Note(38, 127));
			auto Half = RenderFrames(Core, Rate / 20);
			Check(Rms(Half, 0, 200, 1000) < 0.5f * Rms(Full, 0, 200, 1000), "master volume CC 118 attenuates");
		}

		// Kanál, kit DMX keys
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.ShortMessage(Note(36, 127, 0));
			Check(Core.GetAudio().GetActiveVoices() == 0, "note on channel 1 ignored (channel = 10)");
			Core.SetChannel(0);
			Core.ShortMessage(Note(36, 127, 0));
			Check(Core.GetAudio().GetActiveVoices() == 1, "channel 0 = omni");
			Check(Core.NoteToSound(2, 36, 1) == C::SoundBass1 && Core.NoteToSound(2, 59, 1) == C::SoundClaps &&
			          Core.NoteToSound(2, 60, 1) == C::SoundNone && Core.NoteToSound(2, KeyOf(C::SoundTom6), 1) == C::SoundTom6,
			      "DMX keys: 36 = Bass 1 ... 59 = Claps");
			Check(Core.NoteToSound(0, 41, 100) == C::SoundTom6 && Core.NoteToSound(0, 50, 100) == C::SoundTom1 &&
			          Core.NoteToSound(0, 49, 1) == C::SoundCrash && Core.NoteToSound(0, 51, 100) == C::SoundRide2,
			      "GM map: toms 41-50 = Tom 6..1, crash, ride");
		}

		// Všech 8 karet najednou: NaN, špička, zátěž
		{
			C Core(Rate);
			Roms.Attach(Core.GetAudio());
			Core.SetKit(1);
			const uint8_t All[] = {36, 38, 46, 50, 41, 54, 39, 49};
			std::vector<float> Demo;
			bool bNaN = false;
			float nPeak = 0.0f;
			const auto t0 = std::chrono::steady_clock::now();
			const unsigned nSeconds = 10;
			for (unsigned b = 0; b < nSeconds * 8; ++b)
			{
				for (uint8_t n : All)
					Core.ShortMessage(Note(n, 127));
				auto Out = RenderFrames(Core, Rate / 8);
				bNaN |= HasNaN(Out);
				nPeak = fmaxf(nPeak, Peak(Out));
			}
			const double nSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
			Check(!bNaN, "no NaN / Inf with all 8 voice cards");
			// 8 sinusů naplno ve fázi = nejhorší případ, zbytek řeší měkký limiter v CDmxSynth
			Check(nPeak < 4.0f, "peak with all 8 cards at full volume %.3f < 4 (engine gain 1.0 before soft limiter)", nPeak);
			printf("  load: %.1f ms for %u s of output = %.2f %% of one PC core\n", nSec * 1000.0, nSeconds,
			       100.0 * nSec / nSeconds);

			// Nečinné karty se přeskočí: po doznění ticho a nulový výstup
			Core.ShortMessage(0xFF);
			RenderFrames(Core, 3 * Rate);
			auto Quiet = RenderFrames(Core, Rate / 10);
			Check(Peak(Quiet) < 1e-5f, "silence after all voices end (peak %.2g)", Peak(Quiet));

			// Ukázka: GM noty po sobě
			Core.ShortMessage(0xFF);
			const uint8_t Demo1[] = {36, 38, 42, 46, 50, 48, 47, 45, 43, 41, 49, 51, 54, 37, 70, 39};
			for (uint8_t n : Demo1)
			{
				Core.ShortMessage(Note(n, 127));
				auto Out = RenderFrames(Core, Rate * 2 / 5);
				Demo.insert(Demo.end(), Out.begin(), Out.end());
			}
			WriteWav(OutDir + "/dmx_synthetic.wav", Demo);
		}
	}

	bool ReadFileExact(const std::string& Path, uint8_t* pOut, size_t nSize)
	{
		FILE* pFile = fopen(Path.c_str(), "rb");
		if (!pFile)
			return false;
		const size_t n = fread(pOut, 1, nSize, pFile);
		const bool bEof = fgetc(pFile) == EOF;
		fclose(pFile);
		return n == nSize && bEof;
	}

	void TestRoms(const std::string& RomDir, const std::string& OutDir)
	{
		printf("Part 3: DMX ROMs from %s\n", RomDir.c_str());
		std::vector<uint8_t> Data[A::NumVoices];
		for (unsigned v = 0; v < A::NumVoices; ++v)
			Data[v].assign(A::RomSize[v], 0);

		unsigned nLoaded = 0, nMissing = 0, nBadCrc = 0;
		for (const C::TRomFile& File : C::RomFiles)
		{
			uint8_t* p = Data[File.Voice].data() + File.nOffset;
			if (!ReadFileExact(RomDir + "/" + File.pName, p, C::RomFileSize))
			{
				printf("    missing %s\n", File.pName);
				++nMissing;
				continue;
			}
			++nLoaded;
			const uint32_t nCrc = CLinnDrumCore::CRC32(p, C::RomFileSize);
			if (nCrc != File.nCRC32)
			{
				printf("    %s: CRC32 %08x, expected %08x\n", File.pName, nCrc, File.nCRC32);
				++nBadCrc;
			}
		}
		if (!nLoaded)
		{
			printf("  no ROM files found, part 3 skipped\n");
			return;
		}
		Check(nMissing == 0, "all 15 sample EPROMs present (%u files loaded)", nLoaded);
		Check(nBadCrc == 0, "CRC32 match MAME ROM_START");

		C Core(Rate);
		for (unsigned v = 0; v < A::NumVoices; ++v)
			Core.GetAudio().SetRom(static_cast<A::TVoice>(v), Data[v].data());
		Core.SetKit(2); // tlačítka panelu
		std::vector<float> Demo;
		bool bAllSound = true, bNaN = false;
		for (unsigned s = 0; s < C::NumSounds; ++s)
		{
			Core.ShortMessage(Note(static_cast<uint8_t>(36 + s), 127));
			auto Out = RenderFrames(Core, Rate * 3 / 5);
			const float r = Rms(Out, 0, 0, Rate / 5) + Rms(Out, 1, 0, Rate / 5);
			printf("    %-12s rms %.4f\n", C::GetSoundName(static_cast<C::TSound>(s)), r);
			bAllSound &= r > 1e-3f;
			bNaN |= HasNaN(Out);
			Demo.insert(Demo.end(), Out.begin(), Out.end());
		}
		Check(bAllSound, "all 24 sounds audible");
		Check(!bNaN, "no NaN with ROM samples");
		printf("  peak %.3f\n", Peak(Demo));
		WriteWav(OutDir + "/dmx_roms.wav", Demo);
	}
}

int main(int argc, char** argv)
{
	const std::string OutDir = argc > 1 ? argv[1] : ".";
	TestCircuits();
	TestSynthetic(OutDir);
	if (argc > 2)
		TestRoms(argv[2], OutDir);

	printf(g_nErrors ? "FAILED: %d error(s)\n" : "ALL OK\n", g_nErrors);
	return g_nErrors ? 1 : 0;
}
