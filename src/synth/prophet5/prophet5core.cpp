//
// prophet5core.cpp
//
// ACRSynth: engine Prophet-5 / Six-Trak, viz include/synth/prophet5/prophet5core.h.
//
// Ruční port zvukových obvodů z MAME (m1macrophage, BSD-3-Clause):
//   sequential/prophet5.cpp  – prophet5_voice_device, prophet5_audio_device
//   sequential/sixtrak.cpp   – zapojení CEM3394, mix a výstup
//   sound/cem3340.cpp, cem3310.cpp, cem3320.cpp, cem3394.cpp, va_vco.cpp,
//   va_vcf.cpp (va_lpf4), va_vca.cpp (CA3280), va_eg.cpp (va_ota_eg)
// bez frameworku MAME (zvukové proudy nahrazuje smyčka po vzorcích). Hodnoty
// v obvodu jsou jako v MAME napětí [V] nebo proudy [A]. Komentáře uvádějí
// součástky schématu podle MAME.
//
// Zjednodušení proti MAME (viz docs/README_PROPHET5.md):
//   - firmware Z80 se neemuluje, CV počítá engine (ideální autotune, panel = knoby 0–1),
//   - trimry: kalibrované hodnoty z MAME, vyvážení OTA je ideální (bez DC průniku),
//   - VCO: polyBLEP pila a pulz, trojúhelník bez polyBLAMP, sync jako reset fáze bez BLEP,
//   - filtr a OTA běží na vzorkovací frekvenci enginu * převzorkování (MAME 96 kHz),
//   - LFO, wheel-mod a glide se počítají jednou za ControlPeriod vzorků,
//   - Six-Trak: obálky a LFO firmwaru nahrazuje vlastní implementace.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <cmath>
#include <cstring>
#include <new>

#include "synth/prophet5/prophet5core.h"

namespace
{
	constexpr float Pi = 3.14159265358979f;
	constexpr unsigned ControlPeriod = 16;  // vzorků (vnitřní frekvence) na krok řízení
	constexpr unsigned FilterPeriod = 4;    // vzorků na přepočet koeficientů filtru (bez audio FM)

	// ---- Rychlé matematické funkce (newlib na Pi nemá std::exp2 aj.) ----

	// e^x, relativní chyba ~1e-5 pro |x| < 80
	inline float FastExp(float x)
	{
		if (x < -80.0f)
			return 0.0f;
		if (x > 80.0f)
			x = 80.0f;
		const float y = x * 1.44269504f;  // log2(e)
		const float fi = std::floor(y);
		const float f = y - fi;
		// 2^f na <0, 1)
		const float p = 1.0f + f * (0.693147f + f * (0.240227f + f * (0.0555041f + f * (0.00961813f + f * 0.00133336f))));
		union { float f; int32_t i; } u;
		u.i = (static_cast<int32_t>(fi) + 127) << 23;
		return p * u.f;
	}

	// tanh, Padé aproximace s ořezem (chyba < 0.03 ve zlomu, monotónní)
	inline float FastTanh(float x)
	{
		if (x > 3.0f)
			return 1.0f;
		if (x < -3.0f)
			return -1.0f;
		const float x2 = x * x;
		return x * (27.0f + x2) / (27.0f + 9.0f * x2);
	}

	// tan pro 0 <= x <= ~1.1 (Padé 5/4)
	inline float FastTan(float x)
	{
		const float x2 = x * x;
		return x * (105.0f - 10.0f * x2) / (105.0f - 45.0f * x2 + x2 * x2);
	}

	inline float Clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

	// Odpor z rescap.h
	constexpr float Par(float a, float b) { return a * b / (a + b); }
	constexpr float Div(float r1, float r2) { return r2 / (r1 + r2); }  // RES_VOLTAGE_DIVIDER

	inline float NoteHz(float nNote) { return 440.0f * FastExp((nNote - 69.0f) * (0.693147f / 12.0f)); }

	// polyBLEP (va_vco.cpp, Martin Finke), skok 2 na začátku periody
	inline float PolyBlep(float t, float dt)
	{
		if (t < dt)
		{
			t /= dt;
			return t + t - t * t - 1.0f;
		}
		if (t > 1.0f - dt)
		{
			t = (t - 1.0f) / dt;
			return t * t + t + t + 1.0f;
		}
		return 0.0f;
	}

	inline float Frac(float x) { return x - std::floor(x); }

	// ================= Prophet-5 rev 3 (MAME sequential/prophet5.cpp) =================

	constexpr float VD = 0.6f;       // úbytek diody / B-E
	constexpr float VPLUS = 15.0f;
	constexpr float VMINUS = -15.0f;
	constexpr float VT = 25.7e-3f;   // tepelné napětí (CEM3340, CA3280)
	constexpr float CA3280_IOUT_MAX_SCALE = 4.1f / 5.0f;

	// cv2cc(): převodník napětí -> proud s PNP (Q3xx/Q4xx), řídicí proud OTA
	float CV2CC(float cv, float r)
	{
		constexpr float CV_ZERO = 0.3f;
		constexpr float CV_LINEAR = 0.8f;
		if (cv <= CV_ZERO)
			return 0.0f;
		if (cv >= CV_LINEAR)
			return (cv - VD) / r;
		// kvadratická Bézierova křivka mezi oběma přímkami
		const float P2y = (0.8f - VD) / r;
		const float t = (cv - 0.3f) / (0.8f - 0.3f);
		return t * t * P2y;
	}

	// balance_rveq(): Théveninův odpor trimru vyvážení OTA (napětí se bere ideální 0)
	float BalanceReq(float nTrimmer, float rWiper, float rGnd)
	{
		constexpr float TRIMMER_R_MAX = 100e3f;
		const float rBottom = nTrimmer * TRIMMER_R_MAX;
		const float rTop = TRIMMER_R_MAX - rBottom;
		return Par(rGnd, rWiper + Par(rTop, rBottom));
	}

	// Id linearizovaného CA3280 (ca3280_vca_lin_device::i_d)
	constexpr float CA3280Id(float r) { return (VPLUS - (VMINUS + 2 * VD)) / r; }

	// CEM3340 (cem3340.cpp): f = A * exp(-c0 + c1 * I), I = proud do pinu 15
	constexpr float RS_3340 = 1.8e3f;
	constexpr float VCC_3340 = 15.0f;
	struct TCem3340Const
	{
		float c0, c1;
		float lnA;  // ln(A)
	};
	TCem3340Const Cem3340(float cf, float rr, float rz, float rt)
	{
		TCem3340Const C;
		C.c0 = 22.0f * RS_3340 / rt;
		C.c1 = C.c0 * rz / 3.0f;
		C.lnA = std::log(3.0f * (VCC_3340 / rr) / (2.0f * VCC_3340 * cf));
		return C;
	}

	constexpr float RAMP_MAX = 2.0f * VCC_3340 / 3.0f;   // 10 V
	constexpr float PULSE_MAX = VCC_3340 - 1.5f;         // 13.5 V
	constexpr float TRI_MAX = VCC_3340 / 3.0f;           // 5 V
	constexpr float PW_MAX = VCC_3340 / 3.0f;

	// Odchylky součástek hlasů (prophet5_audio_device::JITTER): Cf A, Rr A, Cf B, Rr B, Cp filtru
	constexpr float Jitter[5][5] = {
		{0.81696f, 0.90818f, 0.14546f, 0.22070f, 0.05212f},
		{-0.77821f, -0.94071f, 0.03588f, -0.11369f, -0.49884f},
		{0.16002f, -0.69243f, -0.12850f, -0.14771f, -0.86846f},
		{0.32065f, -0.30883f, 0.32969f, 0.22658f, -0.32831f},
		{0.45709f, 0.39231f, -0.08091f, 0.82278f, -0.89985f},
	};
	inline float Jittered(float x, float r, float tol) { return x + x * r * tol / 100.0f; }

	// Zbytková chyba autotune (centy) – bez ní by unison zněl jako jeden hlas
	constexpr float TuneErrorCents[6][2] = {
		{0.0f, 1.2f}, {-2.1f, 0.7f}, {1.6f, -1.4f}, {-0.8f, 2.3f}, {2.4f, -0.5f}, {-1.5f, -2.2f},
	};

	// Trimry hlasu (výchozí hodnoty MAME podle servisního manuálu)
	constexpr float TrimOscScale = 0.62f;
	constexpr float TrimFiltScale = 0.14f;
	constexpr float TrimFiltOffset = 0.82f;
	constexpr float TrimVolume = 1.0f;
	constexpr float TrimVcaBal = 0.64f;
	constexpr float TrimFiltEnvBal = 0.69f;
	constexpr float TrimPmodEnvBal = 0.59f;

	// CEM3310 (cem3310.cpp)
	constexpr float EG_VP = 5.0f;    // vrchol
	constexpr float EG_VZ = 6.5f;    // asymptota náběhu
	constexpr float EG_VT = 0.026f;
	constexpr float EG_RX = 24.3e3f; // R440 / R419
	constexpr float EG_CX = 0.039e-6f;

	// prophet5_audio_device::eg_rate_cv(): 0–10 V -> řídicí napětí CEM3310
	float EgRateCV(float cv)
	{
		constexpr float SCALE = Div(24.3e3f, Par(13e3f, 806.0f));
		constexpr float OFFSET = -5.0f * Div(13e3f, Par(24.3e3f, 806.0f));
		return cv * SCALE + OFFSET;
	}

	// glide_rate_cc(): exponenciální převodník napětí -> proud (Q309)
	float GlideRateCC(float cv)
	{
		constexpr float VCE_MIN = 0.1f;
		constexpr float I_EE = (VPLUS - VD) / 30e3f;
		const float vb = cv * Div(100e3f, 2.7e3f);
		const float ic = I_EE / (1.0f + std::exp(vb / VT));
		constexpr float VC_MAX = VD - VCE_MIN;
		constexpr float VIABC = VMINUS + 2 * VD;
		constexpr float IC_MAX = (VC_MAX - VIABC) / 100e3f;
		return ic < IC_MAX ? ic : IC_MAX;
	}

	// lfo_vca_cc(): řídicí proud VCA LFO (klesá se zdrojem wheel-mod)
	float LfoVcaCC(float cv)
	{
		constexpr float R3128 = 10e3f;
		constexpr float R3130 = 20e3f;
		constexpr float MAX_VE = VPLUS * Div(R3128, R3130);
		float ve = cv + VD;
		if (ve > MAX_VE)
			ve = MAX_VE;
		return (VPLUS - ve) / R3128 - ve / R3130;
	}

	// CEM3320 (cem3320.cpp)
	constexpr float R_EQ_3320 = Par(100e3f, 1e6f);
	constexpr float VT_3320 = 0.0252f;
	float Cem3320Res(float resCV)
	{
		// configure_resonance(R4414, R4416, R4415, VCF_OUT_GAIN)
		constexpr float VCF_OUT_GAIN = 1.0f + 240e3f / 100e3f;
		constexpr float Z_RI = 3.6e3f;
		constexpr float zInput = Par(Z_RI, 3e3f);
		constexpr float resA = VCF_OUT_GAIN * zInput / 51e3f;
		const float iRC = resCV / 200e3f;

		constexpr float A[3] = {500e-6f / 30e-6f, (1600e-6f - 1200e-6f) / 300e-6f, 1600e-6f / 300e-6f};
		constexpr float B[3] = {0.0f, 1200e-6f, 0.0f};
		constexpr float C = B[1] / (A[0] - A[1]);
		constexpr float K = 0.015e6f;
		constexpr float MAX_G_M = 2250e-6f;
		const float y = iRC <= C ? A[0] * iRC + B[0] : A[1] * iRC + B[1];
		const float blend = 1.0f / (1.0f + std::exp(-K * std::fabs(iRC - C)));
		float gm = blend * y + (1.0f - blend) * (A[2] * iRC + B[2]);
		if (gm > MAX_G_M)
			gm = MAX_G_M;
		const float gain = resA * (gm * R_EQ_3320 - 1.0f);
		return gain > 0.0f ? gain : 0.0f;
	}

	// Ladder va_lpf4 (Zavalishin TPT, stejné stupně): koeficienty pro jedno fc
	struct TLadder
	{
		float s[4];
		float a, inv, alpha0;  // koeficienty (recalc_filter / recalc_res)
		void Reset() { s[0] = s[1] = s[2] = s[3] = 0.0f; }

		// Koeficienty pro fc; prewarp omezený na wMax (bounded cutoff prewarping)
		inline void SetCutoff(float fc, float res, float fs)
		{
			const float fMax = 0.75f * fs / 2.0f < 16000.0f ? 0.75f * fs / 2.0f : 16000.0f;
			const float x = Pi * fc / fs;
			const float xMax = Pi * fMax / fs;
			const float g = fc <= fMax ? FastTan(x) : FastTan(xMax) / xMax * x;
			inv = 1.0f / (1.0f + g);
			a = g * inv;
			const float a2 = a * a;
			alpha0 = 1.0f / (1.0f + res * a2 * a2);
		}

		// x = vstup (už vynásobený drive), vrací výstup LPF4 (bez /drive)
		inline float Process(float x, float res, float gainComp)
		{
			const float a2 = a * a;
			const float sigma = (a2 * a * s[0] + a2 * s[1] + a * s[2] + s[3]) * inv;
			x *= 1.0f + gainComp * res;
			float u = (x - res * sigma) * alpha0;
			u = FastTanh(u);
			for (int i = 0; i < 4; ++i)
			{
				const float vn = (u - s[i]) * a;
				u = vn + s[i];
				s[i] = vn + u;
			}
			return u;
		}
	};

	inline float OnePoleCoef(float fc, float fs) { return 1.0f - FastExp(-2.0f * Pi * fc / fs); }

	// ================= Six-Trak (CEM3394, MAME sound/cem3394.cpp) =================

	constexpr float ST_PULSE_VOLUME = 0.25f;
	constexpr float ST_SAW_VOLUME = ST_PULSE_VOLUME * 1.27f;
	constexpr float ST_TRI_VOLUME = ST_SAW_VOLUME * 1.27f;
	constexpr float ST_EXT_VOLUME = ST_PULSE_VOLUME;

	// compute_db() / compute_db_volume(): 0 V = -90 dB, 4 V = 0 dB
	float Cem3394DbVolume(float v)
	{
		float db;
		if (v >= 4.0f)
			db = 0.0f;
		else if (v <= 0.0f)
			db = 90.0f;
		else if (v >= 2.5f)
			db = (4.0f - v) * (1.0f / 1.5f) * 20.0f;
		else
		{
			db = 20.0f * FastExp((2.5f - v) * 0.693147f);
			if (db > 90.0f)
				db = 90.0f;
		}
		return FastExp(db * -0.115131f);  // ln(0,891251)
	}

	constexpr float ST_C_VCO_JITTER[6] = {-0.9781f, 0.0426f, 0.6231f, -0.4256f, 0.2138f, -0.0607f};
	constexpr float ST_C_VCF_JITTER[6] = {-0.3612f, -0.8436f, -0.2686f, -0.1601f, 0.7358f, 0.7788f};

	// Časy obálek firmwaru Six-Traku (odhad, firmware se neemuluje): 2 ms – 10 s
	inline float STEnvTime(float k) { return 0.002f * FastExp(k * 8.517f); }

	// Presety: vlastní patche (klasické typy zvuku), ne tovární programy
	// OscAFreq, ASaw, APulse, ASync, APW, OscBFreq, OscBFine, BSaw, BTri, BPulse, BLoFreq, BKbd, BPW,
	// PmodEnv, PmodOscB, PmodFreqA, PmodPWA, PmodFilter, LfoFreq, LfoSaw, LfoTri, LfoSqr,
	// WmodMix, WFreqA, WFreqB, WPWA, WPWB, WFilter, MixA, MixB, MixNoise,
	// Cutoff, Res, FEnvAmt, FKbd, FA, FD, FS, FR, AA, AD, AS, AR, Glide, Unison
	const CProphet5Core::TP5Patch P5Presets[] = {
		{"Brass", 0, true, false, false, 0.5f, 0, 0.07f, true, false, false, false, true, 0.5f,
		 0, 0, false, false, false, 0.55f, false, true, false,
		 0, true, true, false, false, false, 0.85f, 0.85f, 0,
		 0.38f, 0.15f, 0.55f, true, 0.42f, 0.5f, 0.45f, 0.45f, 0.35f, 0.45f, 0.85f, 0.45f, 0, false},
		{"Strings", 0, true, false, false, 0.5f, 0, 0.1f, true, false, false, false, true, 0.5f,
		 0, 0, false, false, false, 0.5f, false, true, false,
		 0, true, true, false, false, false, 0.8f, 0.8f, 0,
		 0.55f, 0.05f, 0.2f, true, 0.6f, 0.6f, 0.7f, 0.6f, 0.6f, 0.5f, 0.9f, 0.62f, 0, false},
		{"Sync Lead", 0, true, false, true, 0.5f, -12, 0, true, false, false, false, true, 0.5f,
		 0.6f, 0, true, false, false, 0.6f, false, true, false,
		 0, true, false, false, false, false, 0.95f, 0, 0,
		 0.6f, 0.25f, 0.35f, true, 0.2f, 0.55f, 0.6f, 0.4f, 0.1f, 0.4f, 0.9f, 0.4f, 0.25f, false},
		{"Poly-Mod Bell", 0, false, true, false, 0.5f, 19, 0, false, true, false, false, true, 0.5f,
		 0, 0.75f, true, false, false, 0.5f, false, true, false,
		 0, true, false, false, false, false, 0.9f, 0, 0,
		 0.7f, 0.05f, 0.25f, true, 0.1f, 0.62f, 0.0f, 0.62f, 0.1f, 0.66f, 0.0f, 0.66f, 0, false},
		{"Bass", 0, true, true, false, 0.35f, -12, 0, false, false, true, false, true, 0.45f,
		 0, 0, false, false, false, 0.5f, false, true, false,
		 0, true, false, false, false, false, 0.85f, 0.75f, 0,
		 0.18f, 0.4f, 0.55f, true, 0.05f, 0.45f, 0.25f, 0.3f, 0.05f, 0.5f, 0.75f, 0.3f, 0, false},
		{"Soft Pad", 0, false, true, false, 0.35f, 0, 0.08f, false, true, false, false, true, 0.5f,
		 0, 0, false, false, false, 0.35f, false, true, false,
		 0, false, false, true, true, false, 0.75f, 0.85f, 0.15f,
		 0.42f, 0.2f, 0.15f, true, 0.7f, 0.7f, 0.6f, 0.7f, 0.72f, 0.6f, 0.9f, 0.72f, 0, false},
		{"Clav", 0, false, true, false, 0.18f, 12, 0, false, false, true, false, true, 0.12f,
		 0, 0, false, false, false, 0.5f, false, true, false,
		 0, true, false, false, false, false, 0.8f, 0.6f, 0,
		 0.32f, 0.3f, 0.5f, true, 0.02f, 0.42f, 0.2f, 0.3f, 0.02f, 0.5f, 0.0f, 0.3f, 0, false},
		{"Unison Lead", 0, true, false, false, 0.5f, 0, 0.12f, true, false, true, false, true, 0.45f,
		 0, 0, false, false, false, 0.6f, false, true, false,
		 0, true, true, false, false, false, 0.85f, 0.8f, 0,
		 0.45f, 0.35f, 0.4f, true, 0.15f, 0.5f, 0.55f, 0.4f, 0.05f, 0.4f, 0.9f, 0.4f, 0.3f, true},
		{"Filter Sweep", 0, true, false, false, 0.5f, 7, 0.05f, true, false, false, false, true, 0.5f,
		 0, 0, false, false, false, 0.2f, false, true, false,
		 0, false, false, false, false, true, 0.8f, 0.8f, 0,
		 0.2f, 0.65f, 0.6f, true, 0.75f, 0.78f, 0.3f, 0.75f, 0.5f, 0.6f, 0.9f, 0.7f, 0, false},
		{"Wind", 0, false, false, false, 0.5f, 0, 0, false, false, false, false, true, 0.5f,
		 0, 0, false, false, false, 0.3f, false, true, false,
		 0.0f, false, false, false, false, true, 0, 0, 0.9f,
		 0.45f, 0.75f, 0.3f, true, 0.7f, 0.7f, 0.6f, 0.75f, 0.7f, 0.6f, 0.9f, 0.75f, 0, false},
		{"Lo-Freq Mod", 0, true, false, false, 0.5f, 24, 0, false, true, false, true, false, 0.5f,
		 0, 0.55f, false, false, true, 0.5f, false, true, false,
		 0, true, false, false, false, false, 0.9f, 0, 0,
		 0.4f, 0.4f, 0.2f, true, 0.1f, 0.5f, 0.7f, 0.4f, 0.1f, 0.5f, 0.9f, 0.4f, 0, false},
	};

	// OscFreq, Tri, Saw, Pulse, PW, Noise, Cutoff, Res, FEnvAmt, Kbd, FMod,
	// FA, FD, FS, FR, AA, AD, AS, AR, LfoRate, LfoAmt, LfoSquare, LfoPitch, LfoFilter, LfoPW,
	// Glide, Unison, Detune
	const CProphet5Core::TSTPatch STPresets[] = {
		{"Trak Bass", -12, false, true, true, 0.4f, 0, 0.28f, 0.35f, 0.5f, 0.5f, 0,
		 0.0f, 0.35f, 0.15f, 0.25f, 0.0f, 0.4f, 0.8f, 0.2f, 0.4f, 0.0f, false, false, false, false, 0, false, 0},
		{"Trak Lead", 0, false, true, false, 0.5f, 0, 0.55f, 0.3f, 0.3f, 0.5f, 0,
		 0.05f, 0.4f, 0.6f, 0.3f, 0.02f, 0.4f, 0.9f, 0.3f, 0.55f, 0.0f, false, true, false, false, 0.2f, false, 0},
		{"Trak Strings", 0, false, true, false, 0.5f, 0, 0.55f, 0.05f, 0.15f, 0.5f, 0,
		 0.55f, 0.5f, 0.7f, 0.55f, 0.55f, 0.5f, 0.9f, 0.55f, 0.45f, 0.08f, false, true, false, false, 0, false, 0},
		{"Trak Brass", 0, false, true, false, 0.5f, 0, 0.35f, 0.15f, 0.5f, 0.5f, 0,
		 0.35f, 0.45f, 0.45f, 0.4f, 0.3f, 0.45f, 0.85f, 0.4f, 0.5f, 0.0f, false, false, false, false, 0, false, 0},
		{"Trak Pluck", 0, false, false, true, 0.3f, 0, 0.3f, 0.3f, 0.6f, 0.6f, 0,
		 0.0f, 0.38f, 0.0f, 0.3f, 0.0f, 0.5f, 0.0f, 0.4f, 0.5f, 0.0f, false, false, false, false, 0, false, 0},
		{"Trak PWM Pad", 0, false, false, true, 0.5f, 0, 0.5f, 0.1f, 0.15f, 0.5f, 0,
		 0.6f, 0.6f, 0.7f, 0.6f, 0.6f, 0.6f, 0.9f, 0.6f, 0.35f, 0.35f, false, false, false, true, 0, false, 0},
		{"Trak FM Bell", 7, true, false, false, 0.5f, 0, 0.45f, 0.2f, 0.3f, 0.7f, 0.8f,
		 0.0f, 0.6f, 0.0f, 0.6f, 0.0f, 0.62f, 0.0f, 0.62f, 0.5f, 0.0f, false, false, false, false, 0, false, 0},
		{"Trak Stack", 0, false, true, false, 0.5f, 0, 0.45f, 0.3f, 0.35f, 0.5f, 0,
		 0.1f, 0.45f, 0.55f, 0.35f, 0.02f, 0.4f, 0.9f, 0.35f, 0.55f, 0.0f, false, true, false, false, 0.15f, true, 0.5f},
		{"Trak Noise Hit", 0, false, false, false, 0.5f, 1.0f, 0.62f, 0.55f, 0.35f, 0.0f, 0,
		 0.0f, 0.4f, 0.1f, 0.4f, 0.0f, 0.45f, 0.0f, 0.45f, 0.5f, 0.0f, false, false, false, false, 0, false, 0},
	};

	constexpr unsigned NumP5Presets = sizeof(P5Presets) / sizeof(P5Presets[0]);
	constexpr unsigned NumSTPresets = sizeof(STPresets) / sizeof(STPresets[0]);
}

// ---- Stav hlasů a společných obvodů ----

struct CProphet5Core::TP5Voice
{
	// Konstanty součástek
	TCem3340Const OscA, OscB;
	float fcZero;             // CEM3320: AI0 / (2 pi R_EQ Cp)
	float tuneA, tuneB;       // zbytková chyba ladění (půltóny)

	// Oscilátory
	float phA, phB;
	float IA, IB;             // základní proudy (nota, ladění, wheel-mod) z kroku řízení
	float stepA, stepB;       // kroky fáze bez poly-mod (krok řízení)
	float noteV, targetV;     // CV klávesnice (glide) [V]
	float filtShI;            // FILT S/H (sledování klávesnice) [A]

	// Obálky CEM3310: 0 = náběh, 1 = pokles, 2 = uvolnění
	float egF, egA;
	int stF, stA;

	// Filtr a výstupní cesta
	float filtCtl;            // LPF součtu řídicích proudů filtru (U433B)
	TLadder Vcf;
	float dcX, dcY;           // vcf_dcblock
	uint32_t nNoise;          // šum na vstupu filtru (samooscilace)
};

struct CProphet5Core::TP5Common
{
	// Konstanty
	float noteStepLn;                // ln(1 / vnitřní frekvence)
	TCem3340Const Lfo;

	// Z patche (UpdateP5Common)
	float oscAmixP, oscAmixM;        // vstupní děliče OTA osc A krát přepínače
	float oscAIabc, oscBIabc;        // řídicí proudy mix VCA
	float oscBmixR, oscBmixP, oscBmixT;
	float pmodR, pmodP, pmodT;
	float triScale, triOffset;       // posun trojúhelníku osc B
	float pmodOscIabc, pmodEnvGain;  // pmodEnvGain: V/V výstupu (ideálně vyvážené OTA)
	float pmodFreqA, pmodPWA, pmodFilt;
	bool syncA, bLoFreq;
	float pwACV, pwBCV;
	float noiseGain;                 // A na vstupu VCF na jednotku šumu
	float filtEnvGain;               // A/V obálky
	float resGain;
	float vcaGain;                   // A/V vstupu VCA na V obálky
	float filtLpCoef, filtRfb, filtScale, filtOffset;
	float coefF[3], coefA[3];        // obálky: náběh, pokles, uvolnění
	float susF, susA;
	float glideSlew;                 // V za krok řízení
	float lfoGainR, lfoGainP, lfoGainT, lfoTriScale, lfoTriOffset;
	float lfoIabc, modNoiseIabc;
	float lfoStepLn;                 // ln(ControlPeriod / fs)
	float lfoI;
	float outScale;

	// Stav společných obvodů (krok řízení)
	float lfoPh;
	float modNoiseLp;
	float wmodV;                     // napětí wheel-mod (buffer U374D)
	float filtSumV;                  // filt sum CV (bez sledování) [V]
	float filtSumLp;
	float pwAV, pwBV;                // řídicí napětí PW (pin 5) bez poly-mod
	float wmodIA, wmodIB;

	// Šum audio (MM5837 -> HPF -> CA3280)
	float noiseHpX, noiseHpY, noiseHpCoef;
	float dcCoef;                    // vcf_dcblock 1,06 Hz
};

struct CProphet5Core::TSTVoice
{
	float ph;
	float freq;               // Hz (krok řízení)
	float fcZero;             // 4.3e-5 / C_VCF
	float tune;               // centy
	float pw;                 // 0–1 (0 = pulz vypnut)
	float fcBase, fcTarget, gain, gainTarget;  // S/H se sítí RC (1 ms): fc filtru a zisk VCA
	float envF, envA;
	int stF, stA;
	float noteV, targetV;     // výška noty v půltónech (glide)
	TLadder Vcf;
	float acX, acY;
	uint32_t nNoise;
};

struct CProphet5Core::TSTCommon
{
	float triGain, sawGain, pulseGain, extGain;
	float res, fmod;
	float smoothCoef;
	float lfoPh;
	float lfo;
	float acCoef;
	float outScale;
};

CProphet5Core::CProphet5Core(unsigned nSampleRate, unsigned nOversample)
	: m_nSampleRate(nSampleRate),
	  m_nOversample(nOversample >= 2 ? 2 : 1),
	  m_nInternalRate(static_cast<float>(nSampleRate) * (nOversample >= 2 ? 2 : 1)),
	  m_nModel(ModelProphet5),
	  m_nPreset(0),
	  m_P5(P5Presets[0]),
	  m_ST(STPresets[0]),
	  m_pP5Voices(new (std::nothrow) TP5Voice[MaxVoices]),
	  m_pSTVoices(new (std::nothrow) TSTVoice[MaxVoices]),
	  m_pP5(new (std::nothrow) TP5Common),
	  m_pST(new (std::nothrow) TSTCommon),
	  m_Voices{},
	  m_nAgeCounter(0),
	  m_NoteStack{},
	  m_nStackSize(0),
	  m_nModWheel(0.0f),
	  m_nBendSemis(0.0f),
	  m_bSustain(false),
	  m_nVolume(1.0f),
	  m_nExpression(1.0f),
	  m_nControlCounter(0),
	  m_nNoise(0x12345678),
	  m_DecimCoef{},
	  m_DecimHist{},
	  m_nDecimPos(0)
{
	// Polovinové pásmo pro decimaci 2:1 (okno Blackman, zlom 0,45 výstupní fs)
	const int M = DecimTaps - 1;
	float nSum = 0.0f;
	for (int i = 0; i <= M; ++i)
	{
		const float n = i - M / 2.0f;
		const float fc = 0.225f;  // vůči vnitřní frekvenci
		const float sinc = n == 0.0f ? 2.0f * fc : std::sin(2.0f * Pi * fc * n) / (Pi * n);
		const float w = 0.42f - 0.5f * std::cos(2.0f * Pi * i / M) + 0.08f * std::cos(4.0f * Pi * i / M);
		m_DecimCoef[i] = sinc * w;
		nSum += m_DecimCoef[i];
	}
	for (float& c : m_DecimCoef)
		c /= nSum;

	if (!m_pP5Voices || !m_pSTVoices || !m_pP5 || !m_pST)
		return;

	for (unsigned v = 0; v < MaxVoices; ++v)
		m_Voices[v].nNote = -1;

	// Prophet-5: konstanty hlasů (prophet5_voice_device::device_add_mconfig)
	constexpr float RT = 5.62e3f;                                  // R4293, R4185
	const float rz = TrimOscScale * 5e3f + 26.7e3f;                // R4294 + R4292
	for (unsigned v = 0; v < MaxVoices; ++v)
	{
		TP5Voice& V = m_pP5Voices[v];
		memset(&V, 0, sizeof(V));
		const float* j = Jitter[v % 5];
		V.OscA = Cem3340(Jittered(1000e-12f, j[0], 5), Jittered(2.21e6f, j[1], 1), rz, RT);
		V.OscB = Cem3340(Jittered(1000e-12f, j[2], 5), Jittered(2.21e6f, j[3], 1), rz, RT);
		V.fcZero = 0.9f / (2.0f * Pi * R_EQ_3320 * Jittered(150e-12f, j[4], 5));
		V.tuneA = TuneErrorCents[v][0] / 100.0f;
		V.tuneB = TuneErrorCents[v][1] / 100.0f;
		V.stF = V.stA = 2;
		V.nNoise = 0x9E3779B9u * (v + 1);
		V.Vcf.Reset();
	}

	TP5Common& C = *m_pP5;
	memset(&C, 0, sizeof(C));
	C.noteStepLn = -std::log(m_nInternalRate);
	// LFO U376: C382, R3138, tempco R3107 / R3108
	C.Lfo = Cem3340(0.1e-6f, 2.21e6f, 30.1e3f, 5.62e3f);
	C.lfoStepLn = std::log(static_cast<float>(ControlPeriod) / m_nInternalRate);
	// noise_hpf: (R4131 + R4132) * C458
	C.noiseHpCoef = 1.0f / (1.0f + 2.0f * Pi * 7.58f / m_nInternalRate);
	C.dcCoef = 1.0f / (1.0f + 2.0f * Pi / (2.0f * Pi * 68e3f * 2.2e-6f) / m_nInternalRate);  // R4460, C4164

	// Six-Trak (sixtrak_common)
	for (unsigned v = 0; v < MaxVoices; ++v)
	{
		TSTVoice& V = m_pSTVoices[v];
		memset(&V, 0, sizeof(V));
		const float cVcf = 0.033e-6f * (1.0f + ST_C_VCF_JITTER[v] * 0.10f);
		V.fcZero = 4.3e-5f / cVcf;
		// Odchylka Cvco ladí autotune, zůstává jen zbytková chyba
		V.tune = TuneErrorCents[v][0] + ST_C_VCO_JITTER[v] * 1.5f;
		V.stF = V.stA = 2;
		V.nNoise = 0x85EBCA6Bu * (v + 1);
		V.Vcf.Reset();
	}
	TSTCommon& S = *m_pST;
	memset(&S, 0, sizeof(S));
	S.smoothCoef = OnePoleCoef(1.0f / (2.0f * Pi * 1e-3f), m_nInternalRate);  // 1M * 1 nF
	S.acCoef = 1.0f / (1.0f + 2.0f * Pi * (1.0f / (2.0f * Pi * 11e3f * 10e-6f)) / m_nInternalRate);

	ApplyPatch();
}

CProphet5Core::~CProphet5Core()
{
	delete[] m_pP5Voices;
	delete[] m_pSTVoices;
	delete m_pP5;
	delete m_pST;
}

const char* CProphet5Core::GetModelName(unsigned nModel)
{
	return nModel == ModelSixTrak ? "Six-Trak" : "Prophet-5";
}

unsigned CProphet5Core::GetVoiceCount(unsigned nModel)
{
	return nModel == ModelSixTrak ? 6 : 5;
}

void CProphet5Core::SetModel(unsigned nModel)
{
	if (nModel >= NumModels || nModel == m_nModel)
		return;
	AllSoundOff();
	m_nModel = nModel;
	SetPreset(0);
}

unsigned CProphet5Core::GetPresetCount() const
{
	return m_nModel == ModelSixTrak ? NumSTPresets : NumP5Presets;
}

const char* CProphet5Core::GetPresetName(unsigned nPreset) const
{
	if (nPreset >= GetPresetCount())
		return "";
	return m_nModel == ModelSixTrak ? STPresets[nPreset].pName : P5Presets[nPreset].pName;
}

void CProphet5Core::SetPreset(unsigned nPreset)
{
	if (nPreset >= GetPresetCount())
		return;
	m_nPreset = nPreset;
	if (m_nModel == ModelSixTrak)
		m_ST = STPresets[nPreset];
	else
		m_P5 = P5Presets[nPreset];
	ApplyPatch();
}

void CProphet5Core::ApplyPatch()
{
	if (!m_pP5 || !m_pST)
		return;
	UpdateP5Common();
	UpdateSTCommon();
}

// Převod patche Prophet-5 na hodnoty obvodů (cv_w(), přepínače *_s_w(), update_*)
void CProphet5Core::UpdateP5Common()
{
	TP5Common& C = *m_pP5;
	const TP5Patch& P = m_P5;
	const float fs = m_nInternalRate;
	constexpr int NumVoicesP5 = 5;

	// Osc A mix VCA U464A: děliče R4364/R4363 a R4366/R4365
	C.oscAmixP = P.ASaw ? Div(150e3f, 330.0f) : 0.0f;
	C.oscAmixM = P.APulse ? Div(200e3f, 330.0f) : 0.0f;
	C.oscAIabc = CV2CC(P.MixA * 10.0f, 33e3f) / NumVoicesP5;   // Q306, R328
	C.oscBIabc = CV2CC(P.MixB * 10.0f, 33e3f) / NumVoicesP5;   // Q302, R322
	C.syncA = P.ASync;
	C.bLoFreq = P.BLoFreq;

	// update_osc_b_mix()
	constexpr float R4241 = 150e3f, R4370 = 330.0f, R4250 = 200e3f, R4285 = 150e3f, R4371 = 330.0f;
	constexpr float R4243 = 150e3f, R4251 = 200e3f, R4280 = 150e3f, R4105 = 330.0f;
	C.oscBmixR = C.pmodR = 0.0f;
	if (P.BSaw)
	{
		C.oscBmixR = Div(R4241, R4370);
		float rGnd = Par(R4105, R4280);
		if (P.BPulse)
			rGnd = Par(rGnd, R4251);
		C.pmodR = Div(R4243, rGnd);
	}
	C.oscBmixP = C.pmodP = 0.0f;
	if (P.BPulse)
	{
		C.oscBmixP = Div(R4250, Par(R4371, R4285));
		float rGnd = Par(R4105, R4280);
		if (P.BSaw)
			rGnd = Par(rGnd, R4243);
		C.pmodP = Div(R4251, rGnd);
	}
	{
		float mixRGnd = R4371, pmodRGnd = R4105;
		if (P.BSaw)
			pmodRGnd = Par(pmodRGnd, R4243);
		if (P.BPulse)
		{
			mixRGnd = Par(mixRGnd, R4250);
			pmodRGnd = Par(pmodRGnd, R4251);
		}
		C.oscBmixT = Div(R4285, mixRGnd);
		C.pmodT = Div(R4280, pmodRGnd);
	}
	C.triScale = P.BTri ? (5.386f + 4.601f) / 5.0f : 0.0f;
	C.triOffset = P.BTri ? -4.601f : 0.0f;

	// Poly-mod (proud z CV dělí 5 hlasů)
	constexpr float R4108 = 30e3f;
	C.pmodOscIabc = CV2CC(P.PmodOscB * 10.0f, 5.6e3f) / NumVoicesP5;       // Q303, R320
	{
		const float cc = CV2CC(P.PmodEnv * 10.0f, 3e3f) / NumVoicesP5;     // Q304, R326
		const float rp = 22e3f;                                            // R445
		const float rm = BalanceReq(TrimPmodEnvBal, 470e3f, 22e3f);        // R444, R447
		C.pmodEnvGain = cc * CA3280_IOUT_MAX_SCALE * R4108 / CA3280Id(120e3f) * 2.0f / (rp + rm);
	}
	C.pmodFreqA = P.PmodFreqA ? 1.0f / 301e3f : 0.0f;   // R4357
	C.pmodPWA = P.PmodPWA ? 1.0f / 30.1e3f : 0.0f;      // R4172
	C.pmodFilt = P.PmodFilter ? 1.0f / 54.9e3f : 0.0f;  // R4181

	C.pwACV = P.APW * 10.0f;
	C.pwBCV = P.BPW * 10.0f;

	// Šum: CA3280 s děličem R4131 / R4132, výstup na R4129, do VCF přes R4367
	C.noiseGain = CA3280_IOUT_MAX_SCALE * CV2CC(P.MixNoise * 10.0f, 75e3f) * 10e3f / 100e3f;

	// Filtr: obálka (U422B), rezonance, součet řídicích proudů a dělič offsetu
	{
		const float cc = CV2CC(P.FEnvAmt * 10.0f, 5.1e3f) / NumVoicesP5;   // Q301, R321
		const float rp = 47.5e3f;                                          // R452
		const float rm = BalanceReq(TrimFiltEnvBal, 475e3f, 47.5e3f);      // R453, R450
		C.filtEnvGain = cc * CA3280_IOUT_MAX_SCALE / CA3280Id(121e3f) * 2.0f / (rp + rm);
	}
	C.resGain = Cem3320Res(P.Res * 10.0f);
	C.filtRfb = 162e3f + 50e3f * TrimFiltScale;                            // R4145 + R4133
	C.filtLpCoef = OnePoleCoef(1.0f / (2.0f * Pi * C.filtRfb * 0.001e-6f), fs);  // C464
	{
		constexpr float R4458 = 187e3f, R4459 = 1.82e3f;
		const float r15v = 249e3f + 100e3f * TrimFiltOffset;               // R4502 + R4501
		C.filtScale = Div(R4458, Par(R4459, r15v));
		C.filtOffset = VPLUS * Div(r15v, Par(R4458, R4459));
	}

	// VCA U477A: Q410/R4496 převádí obálku na řídicí proud; zde jen zesílení vstupu
	{
		const float rp = 20e3f;                                            // R4548
		const float rm = BalanceReq(TrimVcaBal, 200e3f, 20e3f);           // R4536, R4547
		C.vcaGain = CA3280_IOUT_MAX_SCALE / CA3280Id(68e3f) * 2.0f / (rp + rm);
	}

	// Obálky (cv_w CV_*_ATTACK... -> eg_rate_cv): knob max = nejdelší čas
	auto Coef = [fs](float k)
	{
		const float r = EG_RX * FastExp(-EgRateCV(10.0f * (1.0f - k)) / EG_VT);
		return 1.0f - FastExp(-1.0f / (r * EG_CX * fs));
	};
	C.coefF[0] = Coef(P.FA);
	C.coefF[1] = Coef(P.FD);
	C.coefF[2] = Coef(P.FR);
	C.coefA[0] = Coef(P.AA);
	C.coefA[1] = Coef(P.AD);
	C.coefA[2] = Coef(P.AR);
	C.susF = P.FS * 5.0f;   // eg_sustain_cv(): dělič 1:2
	C.susA = P.AS * 5.0f;

	// Glide (va_ota_eg s CA3280 a C376): lineární rampa 2 G za vzorek
	C.glideSlew = P.Glide > 0.0f ? GlideRateCC(P.Glide * 10.0f) * CA3280_IOUT_MAX_SCALE / 0.1e-6f * ControlPeriod / fs : 1e9f;

	// LFO (update_lfo_mix()) a wheel-mod
	constexpr float R3131 = 160e3f, R3132 = 200e3f, R3133 = 160e3f, R3140 = 330.0f;
	C.lfoGainR = C.lfoGainP = 0.0f;
	if (P.LfoSaw)
	{
		float rGnd = Par(R3140, R3131);
		if (P.LfoSqr)
			rGnd = Par(rGnd, R3132);
		C.lfoGainR = Div(R3133, rGnd);
	}
	if (P.LfoSqr)
	{
		float rGnd = Par(R3140, R3131);
		if (P.LfoSaw)
			rGnd = Par(rGnd, R3133);
		C.lfoGainP = Div(R3132, rGnd);
	}
	{
		float rGnd = R3140;
		if (P.LfoSaw)
			rGnd = Par(rGnd, R3133);
		if (P.LfoSqr)
			rGnd = Par(rGnd, R3132);
		C.lfoGainT = Div(R3131, rGnd);
	}
	C.lfoTriScale = P.LfoTri ? (4.941f + 4.889f) / 5.0f : 0.0f;
	C.lfoTriOffset = P.LfoTri ? -4.889f : 0.0f;
	C.lfoIabc = LfoVcaCC(P.WmodMix * 10.0f);
	C.modNoiseIabc = CV2CC(P.WmodMix * 10.0f, 8.2e3f);  // Q307, R3116
	C.lfoI = VPLUS / 487e3f + P.LfoFreq * 10.0f / 110e3f;  // R3135, R3136

	// Výstup: update_voice_volume() (trimry hlasitosti), master VCA (pot 90 %),
	// VOLTAGE_TO_AUDIO_SCALER 0,1
	{
		constexpr float R_VOICE = 39e3f, R_A440 = 30e3f;
		const float rVol = 25e3f * TrimVolume;
		const float rIn = R_VOICE + rVol;
		const float rOther = 1.0f / (4.0f / rIn + 1.0f / R_A440);
		const float voiceGain = rVol * rOther / (rVol + R_VOICE + rOther);
		const float r113Bottom = Par(100e3f * 0.9f, 100e3f);
		const float volCV = 5.0f * r113Bottom / (r113Bottom + 100.0f + 100e3f * 0.1f);
		const float masterGain = CV2CC(volCV, 4.7e3f) * CA3280_IOUT_MAX_SCALE / CA3280Id(68e3f) * 20e3f * 2.0f / (15e3f + 15e3f);
		// * 0,6: akord 4 hlasů s otevřeným filtrem pod plnou úrovní (měřeno host testem)
		C.outScale = voiceGain * masterGain * 0.1f * 0.6f;
	}
}

void CProphet5Core::UpdateSTCommon()
{
	TSTCommon& S = *m_pST;
	const TSTPatch& P = m_ST;

	// Mixer balance CEM3394 (set_mixer_balance_cv): šum 0 -> -4 V (jen VCO), 1 -> +4 V
	const float cv = -4.0f + 8.0f * P.Noise;
	float mixInt, mixExt;
	if (cv >= 0.0f)
	{
		mixInt = Cem3394DbVolume(3.55f - cv);
		mixExt = Cem3394DbVolume(3.55f + 0.45f * (cv * 0.25f));
	}
	else
	{
		mixInt = Cem3394DbVolume(3.55f - 0.45f * (cv * 0.25f));
		mixExt = Cem3394DbVolume(3.55f + cv);
	}
	S.triGain = P.Tri ? ST_TRI_VOLUME * mixInt : 0.0f;
	S.sawGain = P.Saw ? ST_SAW_VOLUME * mixInt : 0.0f;
	S.pulseGain = ST_PULSE_VOLUME * mixInt;
	S.extGain = ST_EXT_VOLUME * mixExt;
	// set_filt_res_cv(): 2,5 V = zisk 4 (samooscilace); knob 0–2,75 V
	S.res = 4.0f * (P.Res * 2.75f) / 2.5f;
	// set_mod_amount_cv(): 0–3,5 V -> 0–1,98
	S.fmod = 1.98f * P.FMod;
	// Výstup: 200 uA na jednotku, R133 4,7k, VOLTAGE_TO_AUDIO_SCALER 1,4
	S.outScale = 200e-6f * 4.7e3f * 1.4f;
}

// ---- MIDI ----

void CProphet5Core::ShortMessage(uint32_t nMessage)
{
	const unsigned nStatus = nMessage & 0xF0;
	const unsigned nData1 = (nMessage >> 8) & 0x7F;
	const unsigned nData2 = (nMessage >> 16) & 0x7F;

	if ((nMessage & 0xFF) == 0xFF)
	{
		// Reset (GM/GS): výchozí ovladače, konec not
		AllSoundOff();
		m_nModWheel = 0.0f;
		m_nBendSemis = 0.0f;
		m_nVolume = m_nExpression = 1.0f;
		return;
	}

	switch (nStatus)
	{
		case 0x80:
			NoteOff(nData1);
			break;
		case 0x90:
			if (nData2)
				NoteOn(nData1);
			else
				NoteOff(nData1);
			break;
		case 0xB0:
			ControlChange(nData1, nData2);
			break;
		case 0xC0:
			SetPreset(nData1);
			break;
		case 0xE0:
			PitchBend(static_cast<int>(nData1 | (nData2 << 7)) - 8192);
			break;
		default:
			break;
	}
}

void CProphet5Core::PitchBend(int nValue)
{
	m_nBendSemis = 2.0f * nValue / 8192.0f;
}

void CProphet5Core::ControlChange(unsigned nCC, unsigned nValue)
{
	const float k = nValue / 127.0f;
	const bool bST = m_nModel == ModelSixTrak;
	TP5Patch& P = m_P5;
	TSTPatch& S = m_ST;

	switch (nCC)
	{
		case 1:  m_nModWheel = k; return;
		case 7:  m_nVolume = k; return;
		case 11: m_nExpression = k; return;
		case 64:
			m_bSustain = nValue >= 64;
			if (!m_bSustain)
				for (unsigned v = 0; v < MaxVoices; ++v)
					if (m_Voices[v].bSustained)
					{
						m_Voices[v].bSustained = false;
						GateOff(v);
					}
			return;
		case 120:
		case 123:
			ReleaseAll();
			if (nCC == 120)
				AllSoundOff();
			return;
		case 121:
			m_nModWheel = 0.0f;
			m_nBendSemis = 0.0f;
			m_nExpression = 1.0f;
			return;

		case 5:   if (bST) S.Glide = k; else P.Glide = k; break;
		case 71:  if (bST) S.Res = k; else P.Res = k; break;
		case 72:  if (bST) S.FR = S.AR = k; else P.FR = P.AR = k; break;
		case 73:  if (bST) S.FA = S.AA = k; else P.FA = P.AA = k; break;
		case 74:  if (bST) S.Cutoff = k; else P.Cutoff = k; break;
		case 75:  if (bST) S.FD = S.AD = k; else P.FD = P.AD = k; break;
		case 76:  if (bST) S.LfoRate = k; else P.LfoFreq = k; break;
		case 77:  if (bST) S.FMod = k; else P.PmodOscB = k; break;
		case 78:  if (bST) S.Noise = k; else P.MixNoise = k; break;
		case 79:  if (bST) S.FEnvAmt = k; else P.FEnvAmt = k; break;
		case 94:  if (bST) S.Detune = k; else P.OscBFine = (static_cast<int>(nValue) - 64) / 64.0f; break;
		case 102:
		{
			const bool bUnison = nValue >= 64;
			if ((bST ? S.Unison : P.Unison) != bUnison)
			{
				ReleaseAll();
				if (bST)
					S.Unison = bUnison;
				else
					P.Unison = bUnison;
			}
			break;
		}
		default:
			return;
	}
	ApplyPatch();
}

void CProphet5Core::NoteOn(unsigned nNote)
{
	const bool bUnison = m_nModel == ModelSixTrak ? m_ST.Unison : m_P5.Unison;
	const unsigned nVoices = GetVoiceCount(m_nModel);

	if (bUnison)
	{
		// Unison: všechny hlasy na poslední klávese, nová obálka jen bez legata
		const bool bLegato = m_nStackSize > 0;
		unsigned j = 0;
		for (unsigned i = 0; i < m_nStackSize; ++i)
			if (m_NoteStack[i] != nNote)
				m_NoteStack[j++] = m_NoteStack[i];
		m_nStackSize = j;
		if (m_nStackSize < sizeof(m_NoteStack))
			m_NoteStack[m_nStackSize++] = static_cast<uint8_t>(nNote);
		for (unsigned v = 0; v < nVoices; ++v)
			StartVoice(v, nNote, !bLegato || !m_Voices[v].bGate);
		return;
	}

	// Poly: stejná nota -> stejný hlas, jinak volný (nejdéle uvolněný), jinak nejstarší
	int nFree = -1;
	unsigned nBestAge = ~0u;
	for (unsigned v = 0; v < nVoices; ++v)
		if (m_Voices[v].nNote == static_cast<int>(nNote))
		{
			nFree = static_cast<int>(v);
			break;
		}
	if (nFree < 0)
		for (unsigned v = 0; v < nVoices; ++v)
			if (!m_Voices[v].bGate && m_Voices[v].nAge < nBestAge)
			{
				nBestAge = m_Voices[v].nAge;
				nFree = static_cast<int>(v);
			}
	if (nFree < 0)
		for (unsigned v = 0; v < nVoices; ++v)
			if (m_Voices[v].nAge < nBestAge)
			{
				nBestAge = m_Voices[v].nAge;
				nFree = static_cast<int>(v);
			}
	StartVoice(static_cast<unsigned>(nFree), nNote, true);
}

void CProphet5Core::NoteOff(unsigned nNote)
{
	const bool bUnison = m_nModel == ModelSixTrak ? m_ST.Unison : m_P5.Unison;
	const unsigned nVoices = GetVoiceCount(m_nModel);

	if (bUnison)
	{
		unsigned j = 0;
		for (unsigned i = 0; i < m_nStackSize; ++i)
			if (m_NoteStack[i] != nNote)
				m_NoteStack[j++] = m_NoteStack[i];
		m_nStackSize = j;
		if (m_nStackSize)
		{
			// zpět na předchozí drženou klávesu (legato)
			for (unsigned v = 0; v < nVoices; ++v)
				StartVoice(v, m_NoteStack[m_nStackSize - 1], false);
			return;
		}
		for (unsigned v = 0; v < nVoices; ++v)
			if (m_Voices[v].bGate)
			{
				if (m_bSustain)
					m_Voices[v].bSustained = true;
				else
					GateOff(v);
			}
		return;
	}

	for (unsigned v = 0; v < nVoices; ++v)
		if (m_Voices[v].nNote == static_cast<int>(nNote) && m_Voices[v].bGate)
		{
			if (m_bSustain)
				m_Voices[v].bSustained = true;
			else
				GateOff(v);
		}
}

void CProphet5Core::StartVoice(unsigned nVoice, unsigned nNote, bool bRetrigger)
{
	TVoiceState& S = m_Voices[nVoice];
	const bool bWasIdle = S.nNote < 0;
	S.nNote = static_cast<int>(nNote);
	S.bSustained = false;
	S.nAge = ++m_nAgeCounter;

	TP5Voice& P = m_pP5Voices[nVoice];
	TSTVoice& T = m_pSTVoices[nVoice];
	// CV klávesnice: Prophet-5 1 V/okt (C2 = 0 V), Six-Trak v půltónech
	P.targetV = (static_cast<float>(nNote) - 36.0f) / 12.0f;
	T.targetV = static_cast<float>(nNote);
	if (bWasIdle)
	{
		// bez předchozí noty glide nezačíná odnikud
		P.noteV = P.targetV;
		T.noteV = T.targetV;
	}

	// výška a obálky nové noty hned v příštím vzorku (krok řízení)
	m_nControlCounter = 0;

	if (bRetrigger || !S.bGate)
	{
		P.stF = P.stA = 0;
		T.stF = T.stA = 0;
	}
	S.bGate = true;
}

void CProphet5Core::GateOff(unsigned nVoice)
{
	m_Voices[nVoice].bGate = false;
	m_pP5Voices[nVoice].stF = m_pP5Voices[nVoice].stA = 2;
	m_pSTVoices[nVoice].stF = m_pSTVoices[nVoice].stA = 2;
}

void CProphet5Core::ReleaseAll()
{
	m_nStackSize = 0;
	for (unsigned v = 0; v < MaxVoices; ++v)
	{
		m_Voices[v].bSustained = false;
		if (m_Voices[v].bGate)
			GateOff(v);
	}
}

void CProphet5Core::AllSoundOff()
{
	if (!m_pP5Voices || !m_pSTVoices)
		return;
	ReleaseAll();
	for (unsigned v = 0; v < MaxVoices; ++v)
	{
		m_Voices[v].nNote = -1;
		TP5Voice& P = m_pP5Voices[v];
		P.egF = P.egA = 0.0f;
		P.Vcf.Reset();
		P.dcX = P.dcY = 0.0f;
		TSTVoice& T = m_pSTVoices[v];
		T.envF = T.envA = 0.0f;
		T.gain = T.gainTarget = 0.0f;
		T.Vcf.Reset();
		T.acX = T.acY = 0.0f;
	}
}

unsigned CProphet5Core::GetActiveVoices() const
{
	if (!m_pP5Voices || !m_pSTVoices)
		return 0;
	unsigned n = 0;
	for (unsigned v = 0; v < GetVoiceCount(m_nModel); ++v)
		if (m_Voices[v].nNote >= 0)
			++n;
	return n;
}

// ---- Prophet-5: krok řízení (LFO, wheel-mod, glide, ladění) ----

void CProphet5Core::ControlTickP5()
{
	TP5Common& C = *m_pP5;
	const TP5Patch& P = m_P5;

	// LFO CEM3340: fáze a tvary (0–10 V pila, 0–13,5 V pulz 50 %, trojúhelník posunutý U380B)
	const float lfoStep = FastExp(C.Lfo.lnA - C.Lfo.c0 + C.Lfo.c1 * C.lfoI + C.lfoStepLn);
	C.lfoPh = Frac(C.lfoPh + lfoStep);
	const float ramp = RAMP_MAX * C.lfoPh;
	const float pulse = C.lfoPh < 0.5f ? PULSE_MAX : 0.0f;
	const float tri = TRI_MAX * (1.0f - std::fabs(2.0f * C.lfoPh - 1.0f));
	const float triC = tri * C.lfoTriScale + C.lfoTriOffset;
	const float iLfo = CA3280_IOUT_MAX_SCALE * C.lfoIabc *
	                   FastTanh((ramp * C.lfoGainR + pulse * C.lfoGainP + triC * C.lfoGainT) / (2.0f * VT));

	// Růžový šum MM5837 -> U374B (±9 V) -> RC 159 Hz -> CA3280 s děličem R3119 / R3120
	m_nNoise ^= m_nNoise << 13;
	m_nNoise ^= m_nNoise >> 17;
	m_nNoise ^= m_nNoise << 5;
	const float noise = (m_nNoise & 1) ? 9.0f : -9.0f;
	C.modNoiseLp += (noise - C.modNoiseLp) * OnePoleCoef(159.0f, m_nInternalRate / ControlPeriod);
	const float iNoise = CA3280_IOUT_MAX_SCALE * C.modNoiseIabc * FastTanh(C.modNoiseLp * Div(20e3f, 330.0f) / (2.0f * VT));

	// update_wmod_amount(): proudy VCA -> napětí (R3113 || R2, kolo modulace, rozsah 0,1)
	const float i2v = Par(10e3f, 100e3f) * m_nModWheel * 0.1f;
	C.wmodV = (iLfo + iNoise) * i2v;

	// Součtové CV oscilátorů (wheel-mod přes R3104 / R3103 do proudu hlasu)
	C.wmodIA = P.WFreqA ? C.wmodV / 182e3f : 0.0f;
	C.wmodIB = P.WFreqB ? C.wmodV / 182e3f : 0.0f;

	// PW sum CV: 0,523 * (CV + wmod * 100k / 15k)
	C.pwAV = 0.523f * (C.pwACV + (P.WPWA ? C.wmodV * 100e3f / 15e3f : 0.0f));
	C.pwBV = 0.523f * (C.pwBCV + (P.WPWB ? C.wmodV * 100e3f / 15e3f : 0.0f));

	// Filt sum CV: cutoff + wmod (R399) - 15 V * R357 / R356, RC 159 Hz (C363)
	const float filtV = P.Cutoff * 10.0f + (P.WFilter ? C.wmodV * 100e3f / 13.3e3f : 0.0f) - VPLUS * 100e3f / 261e3f;
	C.filtSumLp += (filtV - C.filtSumLp) * OnePoleCoef(159.0f, m_nInternalRate / ControlPeriod);
	C.filtSumV = C.filtSumLp;

	// Hlasy: glide CV klávesnice a proudy oscilátorů z ideálního autotune
	for (unsigned v = 0; v < 5; ++v)
	{
		TP5Voice& V = m_pP5Voices[v];
		const float d = V.targetV - V.noteV;
		V.noteV = std::fabs(d) <= C.glideSlew ? V.targetV : V.noteV + (d > 0.0f ? C.glideSlew : -C.glideSlew);

		const float noteA = V.noteV * 12.0f + 36.0f + P.OscAFreq + m_nBendSemis + V.tuneA;
		const float fA = NoteHz(noteA);
		V.IA = (std::log(fA) - V.OscA.lnA + V.OscA.c0) / V.OscA.c1 + C.wmodIA;

		const float keyB = P.BKbd ? V.noteV * 12.0f + 36.0f : 36.0f;
		const float fB = NoteHz(keyB + P.OscBFreq + P.OscBFine + m_nBendSemis + V.tuneB);
		V.IB = (std::log(fB) - V.OscB.lnA + V.OscB.c0) / V.OscB.c1 + C.wmodIB;
		if (P.BLoFreq)
			V.IB -= VPLUS / 200e3f;  // R3105: osc B jako LFO
		V.stepA = Clamp(FastExp(V.OscA.lnA - V.OscA.c0 + V.OscA.c1 * V.IA + C.noteStepLn), 0.0f, 0.45f);
		V.stepB = Clamp(FastExp(V.OscB.lnA - V.OscB.c0 + V.OscB.c1 * V.IB + C.noteStepLn), 0.0f, 0.45f);

		// FILT S/H: CV klávesnice při sledování (R4144)
		V.filtShI = P.FKbd ? Clamp(V.noteV, 0.0f, 10.0f) / 100e3f : 0.0f;
	}
}

// ---- Prophet-5: jeden vzorek všech hlasů (vnitřní frekvence) ----

float CProphet5Core::RenderSampleP5()
{
	TP5Common& C = *m_pP5;
	const float fs = m_nInternalRate;

	// Šum audio: MM5837 (0 / -15 V) -> HPF 7,6 Hz -> CA3280 (dělič R4131 / R4132)
	m_nNoise ^= m_nNoise << 13;
	m_nNoise ^= m_nNoise >> 17;
	m_nNoise ^= m_nNoise << 5;
	const float nx = (m_nNoise & 0x100) ? VMINUS : 0.0f;
	C.noiseHpY = C.noiseHpCoef * (C.noiseHpY + nx - C.noiseHpX);
	C.noiseHpX = nx;
	const float noiseI = C.noiseGain * FastTanh(C.noiseHpY * Div(200e3f, 10e3f) / (2.0f * VT));
	const bool bFilterTick = (m_nControlCounter % FilterPeriod) == 0;

	float out = 0.0f;
	for (unsigned v = 0; v < 5; ++v)
	{
		TP5Voice& V = m_pP5Voices[v];
		if (m_Voices[v].nNote < 0)
			continue;

		// Obálky CEM3310 (RC k cíli, náběh přechází v pokles na 5 V)
		{
			const float tF = V.stF == 0 ? EG_VZ : (V.stF == 1 ? C.susF : 0.0f);
			V.egF += (tF - V.egF) * C.coefF[V.stF];
			if (V.stF == 0 && V.egF >= EG_VP)
				V.stF = 1;
			const float tA = V.stA == 0 ? EG_VZ : (V.stA == 1 ? C.susA : 0.0f);
			V.egA += (tA - V.egA) * C.coefA[V.stA];
			if (V.stA == 0 && V.egA >= EG_VP)
				V.stA = 1;
		}

		// Osc B (U441)
		const float stepB = V.stepB;
		V.phB += stepB;
		bool bWrapB = false;
		float syncFrac = 0.0f;
		if (V.phB >= 1.0f)
		{
			V.phB -= 1.0f;
			bWrapB = true;
			syncFrac = V.phB / stepB;
		}
		const float rampB = RAMP_MAX * V.phB - 0.5f * RAMP_MAX * PolyBlep(V.phB, stepB);
		const float pwB = Clamp(C.pwBV, 0.0f, PW_MAX) / PW_MAX;
		float pulseB = V.phB < pwB ? PULSE_MAX : 0.0f;
		pulseB += 0.5f * PULSE_MAX * (PolyBlep(V.phB, stepB) - PolyBlep(Frac(V.phB - pwB + 1.0f), stepB));
		const float triB = TRI_MAX * (1.0f - std::fabs(2.0f * V.phB - 1.0f));
		const float triBC = triB * C.triScale + C.triOffset;

		// Poly-mod: VCA obálky filtru (U422A) + VCA osc B (U428A), výstup přes R4108
		const float pmodOsc = CA3280_IOUT_MAX_SCALE * C.pmodOscIabc * 30e3f *
		                      FastTanh((rampB * C.pmodR + pulseB * C.pmodP + triBC * C.pmodT) / (2.0f * VT));
		const float pmod = C.pmodEnvGain * V.egF + pmodOsc;

		// Osc A (U454), sync na osc B (reset fáze)
		// poly-mod do frekvence osc A je audio FM: exponenciála po vzorcích jen když je zapnutý
		const float stepA = C.pmodFreqA != 0.0f
		                        ? Clamp(FastExp(V.OscA.lnA - V.OscA.c0 + V.OscA.c1 * (V.IA + pmod * C.pmodFreqA) + C.noteStepLn), 0.0f, 0.45f)
		                        : V.stepA;
		V.phA += stepA;
		if (C.syncA && bWrapB)
			V.phA = syncFrac * stepA;
		else if (V.phA >= 1.0f)
			V.phA -= 1.0f;
		const float rampA = RAMP_MAX * V.phA - 0.5f * RAMP_MAX * PolyBlep(V.phA, stepA);
		const float pwA = Clamp(C.pwAV - 1.7375f * pmod * C.pmodPWA * 30.1e3f, 0.0f, PW_MAX) / PW_MAX;
		float pulseA = V.phA < pwA ? PULSE_MAX : 0.0f;
		pulseA += 0.5f * PULSE_MAX * (PolyBlep(V.phA, stepA) - PolyBlep(Frac(V.phA - pwA + 1.0f), stepA));

		// Mix VCA (U464A, U464B): proudy do vstupu VCF
		const float mixA = CA3280_IOUT_MAX_SCALE * C.oscAIabc * FastTanh((rampA * C.oscAmixP - pulseA * C.oscAmixM) / (2.0f * VT));
		const float mixB = CA3280_IOUT_MAX_SCALE * C.oscBIabc *
		                   FastTanh((rampB * C.oscBmixR - (pulseB * C.oscBmixP + triBC * C.oscBmixT)) / (2.0f * VT));
		V.nNoise = V.nNoise * 1664525u + 1013904223u;
		const float tiny = 1e-6f * (static_cast<int32_t>(V.nNoise) * (1.0f / 2147483648.0f));
		const float in = (mixA + mixB + noiseI) * R_EQ_3320 + tiny;

		// Řízení filtru: součet proudů -> U433B (RC ~940 Hz, zisk -Rfb) -> dělič offsetu
		const float iFilt = (C.filtSumV / 100e3f) + V.filtShI + C.filtEnvGain * V.egF + pmod * C.pmodFilt;
		V.filtCtl += (-C.filtRfb * iFilt - V.filtCtl) * C.filtLpCoef;
		if (bFilterTick)
		{
			// Řízení je za RC ~940 Hz: koeficienty filtru stačí po FilterPeriod vzorcích
			const float vc = V.filtCtl * C.filtScale + C.filtOffset;
			V.Vcf.SetCutoff(V.fcZero * FastExp(-vc / VT_3320), C.resGain, fs);
		}

		// CEM3320: drive 1/5, výstup / drive
		constexpr float Drive = 1.0f / 5.0f;
		const float y = V.Vcf.Process(in * Drive, C.resGain, 0.0f) * (1.0f / Drive);

		// vcf_dcblock (R4460, C4164) a VCF_OUT_GAIN
		const float hp = C.dcCoef * (V.dcY + y - V.dcX);
		V.dcX = y;
		V.dcY = hp;
		const float vin = hp * (1.0f + 240e3f / 100e3f);

		// VCA U477A: obálka -> proud (Q410, R4496) -> lineární CA3280
		const float cc = CV2CC(V.egA, 3.3e3f);
		out += cc * C.vcaGain * vin;

		// Konec hlasu: obálka VCA dozněla
		if (!m_Voices[v].bGate && V.stA == 2 && V.egA < 0.32f)
			m_Voices[v].nNote = -1;
	}
	return out * C.outScale;
}

// ---- Six-Trak: krok řízení (obálky a LFO „firmwaru“) ----

void CProphet5Core::ControlTickST()
{
	TSTCommon& C = *m_pST;
	const TSTPatch& P = m_ST;
	const float dt = ControlPeriod / m_nInternalRate;

	// LFO firmwaru: trojúhelník nebo obdélník 0,05–20 Hz
	const float lfoHz = 0.05f * FastExp(P.LfoRate * 5.99f);
	C.lfoPh = Frac(C.lfoPh + lfoHz * dt);
	C.lfo = P.LfoSquare ? (C.lfoPh < 0.5f ? 1.0f : -1.0f) : 1.0f - 4.0f * std::fabs(C.lfoPh - 0.5f);
	const float lfoAmt = Clamp(P.LfoAmt + m_nModWheel * 0.5f, 0.0f, 1.0f) * C.lfo;

	const float slew = P.Glide > 0.0f ? dt * 12.0f / (0.01f + 2.0f * P.Glide * P.Glide) : 1e9f;
	for (unsigned v = 0; v < 6; ++v)
	{
		TSTVoice& V = m_pSTVoices[v];
		if (m_Voices[v].nNote < 0)
			continue;

		// Obálky: lineární náběh, exponenciální pokles a uvolnění
		auto Env = [dt](float& e, int& st, float a, float d, float s, float r)
		{
			if (st == 0)
			{
				e += dt / STEnvTime(a);
				if (e >= 1.0f)
				{
					e = 1.0f;
					st = 1;
				}
			}
			else if (st == 1)
				e += (s - e) * (1.0f - FastExp(-dt * 4.6f / STEnvTime(d)));
			else
				e += (0.0f - e) * (1.0f - FastExp(-dt * 4.6f / STEnvTime(r)));
		};
		Env(V.envF, V.stF, P.FA, P.FD, P.FS, P.FR);
		Env(V.envA, V.stA, P.AA, P.AD, P.AS, P.AR);

		const float d = V.targetV - V.noteV;
		V.noteV = std::fabs(d) <= slew ? V.targetV : V.noteV + (d > 0.0f ? slew : -slew);

		// VCO: ideální autotune, LFO na výšku (max ±1 půltón), unison rozladění
		float semis = V.noteV + P.OscFreq + m_nBendSemis + V.tune / 100.0f;
		if (P.LfoPitch)
			semis += lfoAmt;
		if (P.Unison)
			semis += (static_cast<float>(v) - 2.5f) / 2.5f * P.Detune * 0.3f;
		V.freq = NoteHz(semis);

		// PW: 0–2 V -> 0–100 %, pulz vypnutý = šířka 0
		const float pw = P.PW + (P.LfoPW ? lfoAmt * 0.45f : 0.0f);
		V.pw = P.Pulse ? Clamp(pw, 0.03f, 0.97f) : 0.0f;

		// Filtr (-0,375 V / okt, 0 V = fcZero): cutoff 20 Hz – 20 kHz, obálka až +8 okt,
		// sledování klávesnice od C4, LFO ±2 okt
		float oct = std::log(20.0f / 1300.0f) * 1.442695f + P.Cutoff * 9.97f + P.FEnvAmt * 8.0f * V.envF +
		            P.Kbd * (V.noteV - 60.0f) / 12.0f;
		if (P.LfoFilter)
			oct += lfoAmt * 2.0f;
		// set_filt_freq_cv(): fc = fcZero * 2^(-CV / 0,375); S/H vyhlazuje už fc
		V.fcTarget = V.fcZero * FastExp(-(-0.375f * oct) * (0.693147f / 0.375f));

		// VCA: 0–4 V (4 V = 0 dB); S/H vyhlazuje už lineární zisk
		V.gainTarget = Cem3394DbVolume(4.0f * V.envA);

		if (!m_Voices[v].bGate && V.stA == 2 && V.envA < 0.0005f)
			m_Voices[v].nNote = -1;
	}
}

float CProphet5Core::RenderSampleST()
{
	TSTCommon& C = *m_pST;
	const float fs = m_nInternalRate;

	// Šum (Rev B: tranzistorový zdroj, VA_NOISE) sdílený všemi hlasy
	m_nNoise ^= m_nNoise << 13;
	m_nNoise ^= m_nNoise >> 17;
	m_nNoise ^= m_nNoise << 5;
	const float noise = static_cast<int32_t>(m_nNoise) * (1.0f / 2147483648.0f);
	const bool bFilterTick = (m_nControlCounter % FilterPeriod) == 0;

	float out = 0.0f;
	for (unsigned v = 0; v < 6; ++v)
	{
		TSTVoice& V = m_pSTVoices[v];
		if (m_Voices[v].nNote < 0)
			continue;

		// S/H s RC (va_smooth_sh): zisk a frekvence filtru
		V.gain += (V.gainTarget - V.gain) * C.smoothCoef;
		V.fcBase += (V.fcTarget - V.fcBase) * C.smoothCoef;

		// VCO (va_vco): pila, trojúhelník, pulz odvozený od trojúhelníku s kompenzací DC
		const float step = Clamp(V.freq / fs, 0.0f, 0.45f);
		V.ph += step;
		if (V.ph >= 1.0f)
			V.ph -= 1.0f;
		const float saw = 2.0f * V.ph - 1.0f - PolyBlep(V.ph, step);
		const float tri = 1.0f - 2.0f * std::fabs(2.0f * V.ph - 1.0f);
		float sig = saw * C.sawGain + tri * C.triGain;
		if (V.pw > 0.0f)
		{
			const float ph = Frac(V.ph + 0.5f * V.pw);
			float pulse = ph < V.pw ? 1.0f : -1.0f;
			pulse += PolyBlep(ph, step) - PolyBlep(Frac(ph - V.pw + 1.0f), step);
			pulse -= V.pw + V.pw - 1.0f;
			sig += pulse * C.pulseGain;
		}
		sig += noise * C.extGain;

		// VCF: fc * (1 + mod * 0,5 * trojúhelník), drive 1, kompenzace basů 0,2
		// Modulace filtru trojúhelníkem VCO je audio FM: koeficienty po vzorcích jen s ní
		if (bFilterTick || C.fmod != 0.0f)
		{
			const float fc = V.fcBase * (1.0f + C.fmod * 0.5f * tri);
			V.Vcf.SetCutoff(fc > 1.0f ? fc : 1.0f, C.res, fs);
		}
		V.nNoise = V.nNoise * 1664525u + 1013904223u;
		const float tiny = 1e-6f * (static_cast<int32_t>(V.nNoise) * (1.0f / 2147483648.0f));
		const float y = V.Vcf.Process(sig + tiny, C.res, 0.2f);

		// AC vazba (11k, 10 uF) a VCA
		const float hp = C.acCoef * (V.acY + y - V.acX);
		V.acX = y;
		V.acY = hp;
		out += hp * V.gain;
	}
	return out * C.outScale;
}

float CProphet5Core::Decimate(const float* pIn)
{
	// Historie zdvojená, aby konvoluce nemusela řešit přetečení indexu
	for (unsigned k = 0; k < 2; ++k)
	{
		m_DecimHist[m_nDecimPos] = m_DecimHist[m_nDecimPos + DecimTaps] = pIn[k];
		m_nDecimPos = (m_nDecimPos + 1) % DecimTaps;
	}
	float y = 0.0f;
	const float* h = &m_DecimHist[m_nDecimPos];
	for (unsigned i = 0; i < DecimTaps; ++i)
		y += m_DecimCoef[i] * h[i];
	return y;
}

void CProphet5Core::Render(float* pOut, size_t nFrames)
{
	if (!m_pP5Voices || !m_pSTVoices || !m_pP5 || !m_pST)
	{
		memset(pOut, 0, nFrames * 2 * sizeof(float));
		return;
	}

	const bool bST = m_nModel == ModelSixTrak;
	const float nGain = m_nVolume * m_nExpression;
	for (size_t i = 0; i < nFrames; ++i)
	{
		float s[2];
		for (unsigned k = 0; k < m_nOversample; ++k)
		{
			if (m_nControlCounter == 0)
			{
				if (bST)
					ControlTickST();
				else
					ControlTickP5();
			}
			m_nControlCounter = (m_nControlCounter + 1) % ControlPeriod;
			s[k] = bST ? RenderSampleST() : RenderSampleP5();
		}
		const float y = (m_nOversample == 2 ? Decimate(s) : s[0]) * nGain;
		pOut[2 * i] = pOut[2 * i + 1] = y;
	}
}
