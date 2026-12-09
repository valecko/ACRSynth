//
// sampler_test.cpp
//
// ACRSynth: host test enginu Sampler (CSamplerLibrary + CSamplerCore) bez Circle,
// běží v kontejneru mt32pi-build (tests/sampler/build_sampler_test.sh).
//
//   sampler_test <pracovní složka> <výstupní složka> [složka se skutečnými obrazy]
//
// - vygeneruje syntetické obrazy (sampler_images.cpp) do pracovní složky a zkopíruje
//   je i do <výstup>/sampler (pro Windows selftest)
// - Akai S1000 / S3000: názvy svazků a programů, keygroupy (mapování not), velocity
//   vrstvy, smyčka (tón drží), režim bez smyčky (tón skončí), výška tónu (Goertzel),
//   filtr S3000 (DARK tlumí vyšší harmonické proti BRIGHT), limit paměti
// - E-mu: disk EMU3 (FAT, nesouvislé clustery) s bankou E4B a EIIIX, samostatná
//   .e4b, stereo vzorek, výška tónu
// - zátěž: 32 hlasů, doba výpočtu 1 s výstupu (48 kHz)
// - se skutečnými obrazy: projde všechny varianty, načte první programy, změří
//   úroveň (data se jen čtou, nic se nekopíruje)
// Výstup: WAV ukázky do <výstup>. Návratový kód 0 = vše OK, 1 = chyba.
//

#include <dirent.h>

#include <chrono>
#include <cstdarg>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "sampler_images.h"
#include "synth/sampler/samplercore.h"
#include "synth/sampler/samplerlibrary.h"

namespace
{
	constexpr unsigned Rate = 48000;
	int nFailures = 0;

	void Check(bool bCondition, const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void Check(bool bCondition, const char* pFormat, ...)
	{
		char Text[256];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Text, sizeof(Text), pFormat, Args);
		va_end(Args);
		printf("  [%s] %s\n", bCondition ? "OK" : "FAIL", Text);
		if (!bCondition)
			++nFailures;
	}

	class CStdioStorage : public CSamplerStorage
	{
	public:
		int Open(const char* pPath, uint64_t& nSize) override
		{
			for (int i = 0; i < 8; ++i)
				if (!m_pFiles[i])
				{
					m_pFiles[i] = fopen(pPath, "rb");
					if (!m_pFiles[i])
						return 0;
					fseeko(m_pFiles[i], 0, SEEK_END);
					nSize = static_cast<uint64_t>(ftello(m_pFiles[i]));
					return i + 1;
				}
			return 0;
		}
		bool Read(int nFile, uint64_t nOffset, void* pBuffer, size_t nSize) override
		{
			FILE* f = m_pFiles[nFile - 1];
			++m_nReads;
			return fseeko(f, static_cast<off_t>(nOffset), SEEK_SET) == 0 && fread(pBuffer, 1, nSize, f) == nSize;
		}
		void Close(int nFile) override
		{
			fclose(m_pFiles[nFile - 1]);
			m_pFiles[nFile - 1] = nullptr;
		}
		bool List(const char* pDirectory, std::vector<std::string>& Names) override
		{
			DIR* pDir = opendir(pDirectory);
			if (!pDir)
				return false;
			while (dirent* pEntry = readdir(pDir))
				if (pEntry->d_name[0] != '.')
					Names.push_back(pEntry->d_name);
			closedir(pDir);
			return true;
		}
		unsigned m_nReads = 0;

	private:
		FILE* m_pFiles[8] = {};
	};

	void WriteWav(const std::string& Path, const std::vector<float>& Samples)
	{
		FILE* f = fopen(Path.c_str(), "wb");
		if (!f)
			return;
		const uint32_t nData = static_cast<uint32_t>(Samples.size() * 2);
		const uint32_t Header[] = {0x46464952, 36 + nData, 0x45564157, 0x20746D66, 16, 0x00020001, Rate, Rate * 4, 0x00100004, 0x61746164, nData};
		fwrite(Header, 1, sizeof(Header), f);
		for (float x : Samples)
		{
			const float c = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
			const int16_t v = static_cast<int16_t>(c * 32767.0f);
			fwrite(&v, 2, 1, f);
		}
		fclose(f);
	}

	std::vector<float> RenderFor(CSamplerCore& Core, float nSeconds)
	{
		std::vector<float> Out(static_cast<size_t>(nSeconds * Rate) * 2);
		for (size_t i = 0; i < Out.size() / 2; i += 256)
		{
			const size_t n = Out.size() / 2 - i < 256 ? Out.size() / 2 - i : 256;
			Core.Render(&Out[i * 2], n);
		}
		return Out;
	}

	uint32_t Msg(uint8_t s, uint8_t a, uint8_t b = 0) { return s | a << 8 | b << 16; }

	// Amplituda složky f (Goertzel) v kanálu c (0 L, 1 R, 2 L+R)
	double Magnitude(const std::vector<float>& x, size_t nStart, size_t nCount, double f, int c = 2)
	{
		const double w = 2.0 * M_PI * f / Rate, k = 2.0 * std::cos(w);
		double s1 = 0, s2 = 0;
		for (size_t i = nStart; i < nStart + nCount; ++i)
		{
			const double v = c == 2 ? x[i * 2] + x[i * 2 + 1] : x[i * 2 + c];
			// Hannovo okno
			const double h = 0.5 - 0.5 * std::cos(2.0 * M_PI * (i - nStart) / (nCount - 1));
			const double s = v * h + k * s1 - s2;
			s2 = s1;
			s1 = s;
		}
		return std::sqrt(s1 * s1 + s2 * s2 - k * s1 * s2) / nCount;
	}

	// Kmitočet nejsilnější složky v okolí f0 (+-6 %), krok 0,02 Hz po hrubém hledání
	double PeakHz(const std::vector<float>& x, size_t nStart, size_t nCount, double f0, int c = 2)
	{
		double nBest = f0, nBestMag = -1;
		for (double f = f0 * 0.94; f <= f0 * 1.06; f += f0 * 0.002)
		{
			const double m = Magnitude(x, nStart, nCount, f, c);
			if (m > nBestMag)
				nBestMag = m, nBest = f;
		}
		const double nFine0 = nBest;
		for (double f = nFine0 - f0 * 0.002; f <= nFine0 + f0 * 0.002; f += 0.02)
		{
			const double m = Magnitude(x, nStart, nCount, f, c);
			if (m > nBestMag)
				nBestMag = m, nBest = f;
		}
		return nBest;
	}

	double Rms(const std::vector<float>& x, size_t nStart, size_t nCount, int c = 2)
	{
		double s = 0;
		for (size_t i = nStart; i < nStart + nCount && i * 2 + 1 < x.size(); ++i)
		{
			const double v = c == 2 ? 0.5 * (x[i * 2] + x[i * 2 + 1]) : x[i * 2 + c];
			s += v * v;
		}
		return std::sqrt(s / nCount);
	}

	double Cents(double f, double nRef) { return 1200.0 * std::log2(f / nRef); }

	size_t FindVariant(const CSamplerLibrary& Library, const char* pPart)
	{
		for (size_t i = 0; i < Library.GetVariantCount(); ++i)
			if (strstr(Library.GetVariantName(i), pPart))
				return i;
		return SIZE_MAX;
	}

	size_t FindPreset(const CSamplerLibrary& Library, const char* pName)
	{
		for (size_t i = 0; i < Library.GetPresetCount(); ++i)
			if (strcmp(Library.GetPresetName(i), pName) == 0)
				return i;
		return SIZE_MAX;
	}

	TSamplerProgram* Load(CSamplerLibrary& Library, const char* pVariant, const char* pPreset)
	{
		const size_t v = FindVariant(Library, pVariant);
		if (v == SIZE_MAX || !Library.SelectVariant(v))
			return nullptr;
		const size_t p = FindPreset(Library, pPreset);
		const char* pError = nullptr;
		TSamplerProgram* pProgram = p == SIZE_MAX ? nullptr : Library.LoadPreset(p, 64u << 20, pError);
		if (!pProgram)
			printf("  load %s / %s: %s\n", pVariant, pPreset, pError ? pError : "not found");
		return pProgram;
	}

	// Hraje notu, vrací výstup (nota držena nHold s, pak doznění)
	std::vector<float> Play(CSamplerCore& Core, uint8_t nNote, uint8_t nVelocity, float nHold, float nTail = 0.3f)
	{
		Core.ShortMessage(Msg(0x90, nNote, nVelocity));
		std::vector<float> Out = RenderFor(Core, nHold);
		Core.ShortMessage(Msg(0x80, nNote, 0));
		std::vector<float> Tail = RenderFor(Core, nTail);
		Out.insert(Out.end(), Tail.begin(), Tail.end());
		return Out;
	}

	void TestAkai(CSamplerLibrary& Library, const std::string& OutDir)
	{
		printf("Akai S1000 / S3000 (akai_test.iso)\n");
		const size_t v1 = FindVariant(Library, "A:SYNTH S1000"), v2 = FindVariant(Library, "A:S3000 VOL");
		Check(v1 != SIZE_MAX, "volume A:SYNTH S1000 found");
		Check(v2 != SIZE_MAX, "volume A:S3000 VOL found");
		if (v1 == SIZE_MAX || v2 == SIZE_MAX)
			return;
		Check(Library.GetVariantFormat(v1) == TSamplerFormat::Akai, "format Akai");
		Library.SelectVariant(v1);
		Check(Library.GetPresetCount() == 2, "S1000 volume: 2 programs (got %zu)", Library.GetPresetCount());
		Check(FindPreset(Library, "TEST PROG") != SIZE_MAX && FindPreset(Library, "SAW ONLY") != SIZE_MAX, "program names");

		TSamplerProgram* pProgram = Load(Library, "A:SYNTH S1000", "TEST PROG");
		Check(pProgram != nullptr, "TEST PROG loaded");
		if (!pProgram)
			return;
		Check(pProgram->Zones.size() == 4 && pProgram->Samples.size() == 4, "4 zones, 4 samples (got %zu, %zu)", pProgram->Zones.size(),
		      pProgram->Samples.size());
		Check(strcmp(pProgram->Name, "TEST PROG") == 0, "program name '%s'", pProgram->Name);
		Check(pProgram->nMemoryBytes == (8800 + 4400 + 8800 + 4410) * 2u, "sample memory %zu B", pProgram->nMemoryBytes);

		CSamplerCore Core(Rate);
		Core.SetProgram(pProgram);

		// KG1 (24-59): pila 110,25 Hz na A2
		std::vector<float> Out = Play(Core, 45, 100, 0.5f);
		double f = PeakHz(Out, Rate / 10, Rate / 4, 110.25);
		Check(std::fabs(Cents(f, 110.25)) < 3.0, "key 45 -> saw %.2f Hz (expected 110.25)", f);
		Out = Play(Core, 57, 100, 0.5f);
		f = PeakHz(Out, Rate / 10, Rate / 4, 220.5);
		Check(std::fabs(Cents(f, 220.5)) < 3.0, "key 57 -> %.2f Hz (expected 220.5)", f);
		WriteWav(OutDir + "/sampler_akai_saw.wav", Out);

		// KG2 (60-84): vrstva 0-63 sinus, 64-127 trojúhelník, 440 Hz na A4 (441 Hz - 4 centy)
		const double A4 = 441.0 * std::pow(2.0, -4.0 / 1200.0);
		Out = Play(Core, 69, 40, 1.0f);
		f = PeakHz(Out, Rate / 10, Rate / 4, 440.0);
		const double nSine3 = Magnitude(Out, Rate / 10, Rate / 4, 3 * A4) / Magnitude(Out, Rate / 10, Rate / 4, A4);
		Check(std::fabs(Cents(f, A4)) < 2.0, "key 69 vel 40 -> %.2f Hz (expected %.2f)", f, A4);
		Check(nSine3 < 0.01, "vel 40 = sine (3rd harmonic %.4f)", nSine3);
		Check(Rms(Out, Rate * 8 / 10, Rate / 10) > 0.05, "looped sample still sounds after 0.8 s (sample 0.2 s)");
		Check(Rms(Out, Rate * 13 / 10 - Rate / 20, Rate / 20) < 0.001, "silent after release");
		WriteWav(OutDir + "/sampler_akai_sine_loop.wav", Out);
		Out = Play(Core, 69, 100, 0.5f);
		const double nTri3 = Magnitude(Out, Rate / 10, Rate / 4, 3 * A4) / Magnitude(Out, Rate / 10, Rate / 4, A4);
		Check(nTri3 > 0.08 && nTri3 < 0.14, "vel 100 = triangle (3rd harmonic %.3f, expected 1/9)", nTri3);

		// KG3 (85-108): bez smyčky – vzorek 0,1 s skončí i při držené klávese
		Out = Play(Core, 90, 100, 0.6f);
		Check(Rms(Out, Rate / 50, Rate / 50) > 0.05, "no-loop sample starts");
		Check(Rms(Out, Rate * 3 / 10, Rate / 10) < 0.0001, "no-loop sample ended while key held");
		Check(Core.GetActiveVoices() == 0, "no voice left");

		// Oktáva: klávesa 81 = A5
		Out = Play(Core, 81, 40, 0.4f);
		f = PeakHz(Out, Rate / 10, Rate / 4, 880.0);
		Check(std::fabs(Cents(f, 2 * A4)) < 2.0, "key 81 -> %.2f Hz (expected %.2f)", f, 2 * A4);

		// Pitch bend +2 půltóny
		Core.ShortMessage(Msg(0xE0, 0x7F, 0x7F));
		Out = Play(Core, 69, 40, 0.4f);
		Core.ShortMessage(Msg(0xE0, 0x00, 0x40));
		f = PeakHz(Out, Rate / 10, Rate / 4, 494.0);
		Check(std::fabs(Cents(f, A4) - 200.0) < 3.0, "pitch bend +2 st -> %.2f Hz", f);

		// Sustain pedál drží notu po note off
		Core.ShortMessage(Msg(0xB0, 64, 127));
		Out = Play(Core, 69, 40, 0.2f, 0.5f);
		Check(Rms(Out, Rate * 6 / 10, Rate / 20) > 0.05, "sustain pedal holds note");
		Core.ShortMessage(Msg(0xB0, 64, 0));
		Out = RenderFor(Core, 0.3f);
		Check(Rms(Out, Rate / 5, Rate / 20) < 0.001, "pedal up releases note");

		Core.SetProgram(nullptr);
		delete pProgram;

		// S3000: filtr (BRIGHT 99, DARK 45) na pile 440 Hz, hlavička 192 B
		Check(Library.SelectVariant(v2) && Library.GetPresetCount() == 2, "S3000 volume: 2 programs");
		TSamplerProgram* pBright = Load(Library, "A:S3000 VOL", "BRIGHT");
		TSamplerProgram* pDark = Load(Library, "A:S3000 VOL", "DARK");
		Check(pBright && pDark, "S3000 programs loaded");
		if (pBright && pDark)
		{
			Check(pBright->Params[0].Filter == TSamplerFilter::Svf2, "S3000 filter = L7A1045 SVF");
			Core.SetProgram(pBright);
			std::vector<float> B = Play(Core, 69, 100, 0.4f);
			f = PeakHz(B, Rate / 10, Rate / 4, 440.0);
			Check(std::fabs(Cents(f, A4)) < 2.0, "S3000 saw key 69 -> %.2f Hz", f);
			Core.SetProgram(pDark);
			std::vector<float> D = Play(Core, 69, 100, 0.4f);
			const double nBright = Magnitude(B, Rate / 10, Rate / 4, 8 * A4) / Magnitude(B, Rate / 10, Rate / 4, A4);
			const double nDark = Magnitude(D, Rate / 10, Rate / 4, 8 * A4) / Magnitude(D, Rate / 10, Rate / 4, A4);
			Check(nDark < nBright * 0.1, "DARK filter attenuates 8th harmonic (%.4f vs %.4f)", nDark, nBright);
			WriteWav(OutDir + "/sampler_akai_s3000_dark.wav", D);
			Core.SetProgram(nullptr);
		}
		delete pBright;
		delete pDark;

		// Limit paměti
		const char* pError = nullptr;
		Library.SelectVariant(v1);
		TSamplerProgram* pTooBig = Library.LoadPreset(FindPreset(Library, "TEST PROG"), 1000, pError);
		Check(!pTooBig && pError && strcmp(pError, "Program too large") == 0 && Library.GetLastRequiredBytes() == 52820,
		      "memory limit -> '%s' (%zu B needed)", pError ? pError : "", Library.GetLastRequiredBytes());
		delete pTooBig;
	}

	void TestEmu(CSamplerLibrary& Library, const std::string& OutDir)
	{
		printf("E-mu EOS / EIIIX (emu_test.iso, eos_test.e4b)\n");
		const size_t vDisk4 = FindVariant(Library, "EOS DISK BANK"), vDisk3 = FindVariant(Library, "E3 TEST BANK"),
		             vFile = FindVariant(Library, "eos_test");
		Check(vDisk4 != SIZE_MAX, "EMU3 disk: E4B bank (fragmented clusters) found");
		Check(vDisk3 != SIZE_MAX, "EMU3 disk: EIIIX bank found (name from bank)");
		Check(vFile != SIZE_MAX, "standalone .e4b found");
		if (vDisk4 == SIZE_MAX || vDisk3 == SIZE_MAX || vFile == SIZE_MAX)
			return;
		Check(Library.GetVariantFormat(vDisk4) == TSamplerFormat::Emu4 && Library.GetVariantFormat(vDisk3) == TSamplerFormat::Emu3,
		      "formats EOS / EIII");
		Check(Library.SelectVariant(vDisk4) && Library.GetPresetCount() == 2 && FindPreset(Library, "EOS SINE") != SIZE_MAX &&
		          FindPreset(Library, "EOS STEREO") != SIZE_MAX,
		      "E4B presets EOS SINE, EOS STEREO");

		CSamplerCore Core(Rate);
		for (const char* pVariant : {"EOS DISK BANK", "eos_test"})
		{
			TSamplerProgram* pProgram = Load(Library, pVariant, "EOS SINE");
			Check(pProgram && pProgram->Samples.size() == 1 && pProgram->Samples[0].nFrames == 44100, "%s: EOS SINE loaded (44100 frames)",
			      pVariant);
			if (!pProgram)
				continue;
			Core.SetProgram(pProgram);
			std::vector<float> Out = Play(Core, 69, 100, 1.2f);
			const double f = PeakHz(Out, Rate / 10, Rate / 2, 441.0);
			Check(std::fabs(Cents(f, 441.0)) < 2.0, "%s: key 69 -> %.2f Hz (expected 441)", pVariant, f);
			Check(Rms(Out, Rate * 11 / 10, Rate / 20) > 0.05, "%s: loop over the cluster boundary holds", pVariant);
			Core.SetProgram(nullptr);
			delete pProgram;
		}

		TSamplerProgram* pStereo = Load(Library, "EOS DISK BANK", "EOS STEREO");
		Check(pStereo && pStereo->Samples.size() == 2 && pStereo->Zones.size() == 2, "stereo sample -> 2 channels, 2 zones");
		if (pStereo)
		{
			Core.SetProgram(pStereo);
			std::vector<float> Out = Play(Core, 57, 100, 0.5f);
			const double nL = Magnitude(Out, Rate / 10, Rate / 4, 2 * 220.5, 0) / Magnitude(Out, Rate / 10, Rate / 4, 220.5, 0);
			const double nR = Magnitude(Out, Rate / 10, Rate / 4, 2 * 220.5, 1) / Magnitude(Out, Rate / 10, Rate / 4, 220.5, 1);
			Check(nL > 0.3 && nR < 0.02, "left = saw (2nd harm. %.3f), right = sine (%.4f)", nL, nR);
			const double f = PeakHz(Out, Rate / 10, Rate / 4, 220.5, 1);
			Check(std::fabs(Cents(f, 220.5)) < 2.0, "stereo key 57 -> %.2f Hz", f);
			WriteWav(OutDir + "/sampler_eos_stereo.wav", Out);
			Core.SetProgram(nullptr);
			delete pStereo;
		}

		Check(Library.SelectVariant(vDisk3) && Library.GetPresetCount() == 1 && strcmp(Library.GetPresetName(0), "E3 PRESET") == 0,
		      "EIIIX preset E3 PRESET");
		TSamplerProgram* pE3 = Load(Library, "E3 TEST BANK", "E3 PRESET");
		Check(pE3 && pE3->Zones.size() == 1 && pE3->Zones[0].nLowKey == 21 && pE3->Zones[0].nHighKey == 108,
		      "EIIIX zone keys 21-108 (88 keys)");
		if (pE3)
		{
			Core.SetProgram(pE3);
			std::vector<float> Out = Play(Core, 69, 100, 0.6f);
			const double f = PeakHz(Out, Rate / 10, Rate / 4, 441.0);
			Check(std::fabs(Cents(f, 441.0)) < 2.0, "EIIIX key 69 -> %.2f Hz", f);
			Check(Rms(Out, Rate / 2, Rate / 20) > 0.05, "EIIIX loop holds");
			WriteWav(OutDir + "/sampler_e3x.wav", Out);
			Core.SetProgram(nullptr);
			delete pE3;
		}
	}

	void TestLoad(CSamplerLibrary& Library)
	{
		printf("Load (32 voices)\n");
		TSamplerProgram* pProgram = Load(Library, "A:S3000 VOL", "DARK");
		if (!pProgram)
		{
			Check(false, "DARK loaded");
			return;
		}
		CSamplerCore Core(Rate);
		Core.SetProgram(pProgram);
		for (uint8_t n = 0; n < 32; ++n)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(40 + n), 100));
		Check(Core.GetActiveVoices() == 16, "program polyphony 16 respected (%u voices)", Core.GetActiveVoices());
		pProgram->nPolyphony = 32;
		Core.AllSoundOff();
		for (uint8_t n = 0; n < 32; ++n)
			Core.ShortMessage(Msg(0x90, static_cast<uint8_t>(40 + n), 100));
		Check(Core.GetActiveVoices() == 32, "32 voices active");
		const auto t0 = std::chrono::steady_clock::now();
		std::vector<float> Out = RenderFor(Core, 1.0f);
		const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
		printf("  32 voices (sinc 8 taps + SVF): %.1f ms CPU per 1 s at 48 kHz (PC)\n", ms);
		Check(Rms(Out, 0, Rate) > 0.01, "32-voice output not silent");
		Core.SetProgram(nullptr);
		delete pProgram;
	}

	// Skutečné obrazy uživatele (jen čtení)
	void TestReal(const std::string& Directory, const std::string& OutDir)
	{
		printf("Real images in %s\n", Directory.c_str());
		CStdioStorage Storage;
		CSamplerLibrary Library;
		const size_t nVariants = Library.Scan(&Storage, Directory.c_str());
		printf("  %zu variants\n", nVariants);
		CSamplerCore Core(Rate);
		for (size_t v = 0; v < nVariants; ++v)
		{
			if (!Library.SelectVariant(v))
			{
				printf("  %-24s cannot list presets\n", Library.GetVariantName(v));
				continue;
			}
			printf("  %-24s %zu presets:", Library.GetVariantName(v), Library.GetPresetCount());
			for (size_t p = 0; p < Library.GetPresetCount() && p < 6; ++p)
				printf(" [%s]", Library.GetPresetName(p));
			printf("\n");
			const char* pError = nullptr;
			TSamplerProgram* pProgram = Library.LoadPreset(0, 256u << 20, pError);
			if (!pProgram)
			{
				printf("    preset 0: %s (%zu B)\n", pError ? pError : "?", Library.GetLastRequiredBytes());
				continue;
			}
			Core.SetProgram(pProgram);
			std::vector<float> Out = Play(Core, 60, 100, 1.0f, 1.0f);
			double nPeak = 0;
			for (float x : Out)
				nPeak = std::fabs(x) > nPeak ? std::fabs(x) : nPeak;
			printf("    %s: %zu zones, %zu samples, %.1f MB, peak %.3f\n", pProgram->Name, pProgram->Zones.size(), pProgram->Samples.size(),
			       pProgram->nMemoryBytes / 1048576.0, nPeak);
			if (v < 8)
				WriteWav(OutDir + "/sampler_real_" + std::to_string(v) + ".wav", Out);
			Core.SetProgram(nullptr);
			delete pProgram;
		}
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		printf("usage: sampler_test <work dir> <out dir> [real images dir]\n");
		return 1;
	}
	const std::string Work = argv[1], OutDir = argv[2];
	if (!WriteSamplerTestImages(Work))
	{
		printf("cannot write test images to %s\n", Work.c_str());
		return 1;
	}

	CStdioStorage Storage;
	CSamplerLibrary Library;
	const auto t0 = std::chrono::steady_clock::now();
	const size_t nVariants = Library.Scan(&Storage, Work.c_str());
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
	printf("Scan: %zu variants in %.1f ms, %u reads\n", nVariants, ms, Storage.m_nReads);
	for (size_t i = 0; i < nVariants; ++i)
		printf("  %zu: %s\n", i, Library.GetVariantName(i));
	Check(nVariants == 5, "5 variants (2 Akai volumes, 3 E-mu banks)");

	CSamplerLibrary Empty;
	Check(Empty.Scan(&Storage, "/nonexistent") == 0, "missing folder -> 0 variants");

	TestAkai(Library, OutDir);
	TestEmu(Library, OutDir);
	TestLoad(Library);
	if (argc > 3)
		TestReal(argv[3], OutDir);

	printf(nFailures ? "FAILED: %d check(s)\n" : "ALL OK\n", nFailures);
	return nFailures ? 1 : 0;
}
