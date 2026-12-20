// license:BSD-3-Clause
// copyright-holders:m1macrophage
//
// midiverbdsp.cpp
//
// ACRSynth: Alesis MIDIverb DSP and analog audio path, ported from MAME
// (src/mame/alesis/midiverb.cpp, commit 148ff819fe7d13dde7a208f65566f4e747b5f3c5).
// See include/synth/midiverb/midiverbdsp.h. Changes against MAME are marked
// with "ACRSynth:" comments.
//

#include <cmath>
#include <cstring>

#include "synth/midiverb/midiverbdsp.h"

namespace
{
	// rescap.h
	constexpr double RES_K(double r) { return r * 1e3; }
	constexpr double RES_M(double r) { return r * 1e6; }
	constexpr double RES_R(double r) { return r; }
	constexpr double CAP_U(double c) { return c * 1e-6; }
	constexpr double CAP_P(double c) { return c * 1e-12; }
	constexpr double RES_2_PARALLEL(double r1, double r2) { return r1 * r2 / (r1 + r2); }
	constexpr double RES_VOLTAGE_DIVIDER(double r1, double r2) { return r2 / (r1 + r2); }

	constexpr double Pi = 3.14159265358979323846;

	// R3 / R4 of the unity-gain Sallen-Key stages (configure_audio)
	constexpr double SK_R3 = RES_M(999.99);
	constexpr double SK_R4 = RES_R(0.001);

	inline float ClampFloat(float n, float nMin, float nMax) { return n < nMin ? nMin : (n > nMax ? nMax : n); }
}

//
// midiverb_dsp_device
//

CMidiverbDSP::CMidiverbDSP()
	: m_pMicrocode(nullptr),
	  m_nProgram(0),
	  m_Op{},
	  m_Delta{}
{
	Reset();
}

void CMidiverbDSP::Reset()
{
	m_nAccum = 0;
	m_nReg = 0;
	m_nRamOffset = 0;
	m_nLeft = 0.0f;
	m_nRight = 0.0f;
	memset(m_Ram, 0, sizeof(m_Ram));
}

void CMidiverbDSP::SetMicrocode(const uint8_t* pMicrocode)
{
	m_pMicrocode = pMicrocode;
	Decode();
}

void CMidiverbDSP::SetProgram(unsigned nProgram)
{
	nProgram &= 0x3f;
	if (nProgram == m_nProgram)
		return;
	m_nProgram = nProgram;
	Decode();
}

// ACRSynth: the microcode of the selected program is decoded once into the
// opcode executed at each program counter value and the RAM offset delta
// applied after it (MAME decodes it in sound_stream_update() every sample).
void CMidiverbDSP::Decode()
{
	static constexpr uint8_t MAX_PC = 0x7f;

	if (!m_pMicrocode)
		return;

	const uint16_t rom_base = uint16_t(m_nProgram) << 8;
	uint16_t rom_address = rom_base + 2 * (MAX_PC - 1);
	for (uint8_t pc = 0; pc <= MAX_PC; ++pc)
	{
		// Each microcode instruction consists of two bytes. A 2-bit opcode
		// and a 14-bit RAM offset. Microcode execution is pipelined:
		// - The RAM offset in each instruction gets added to the current
		//   RAM address *after* the execution of the instruction, so it
		//   affects the RAM access of the next instruction.
		// - The 2-bit opcode being executed comes from the *previous*
		//   instruction in ROM.
		// - The "program counter" (whose value is used for some control
		//   signals, see below) leads the instruction currently being
		//   executed.

		const uint8_t op = m_pMicrocode[rom_address + 1] >> 6;
		rom_address = rom_base + 2 * ((pc + MAX_PC) & MAX_PC);
		const uint8_t ram_row = m_pMicrocode[rom_address];
		const uint8_t ram_col = m_pMicrocode[rom_address + 1] & 0x3f;
		m_Op[pc] = op;
		m_Delta[pc] = (uint16_t(ram_col) << 8) | ram_row;
	}
}

// ACRSynth: sound_stream_update() for one sample. The control signals depend
// only on the program counter, so the loop is split at the special steps:
//   pc 0          mode_rc0: ADC on the bus, RAM write, no register load
//   pc 0x60, 0x70 ld_dac: bus to the right / left DAC, no register load
//   other steps   ld_dsp: accumulator and register load
// Bus conflicts resolve like in MAME (the last driver in its code order wins).
void CMidiverbDSP::Step(float nInput, float& nLeft, float& nRight)
{
	// ACRSynth: no microcode loaded -> silence
	if (!m_pMicrocode)
	{
		nLeft = nRight = 0.0f;
		return;
	}

	uint16_t accum = m_nAccum;
	uint16_t reg = m_nReg;
	uint16_t offset = m_nRamOffset;
	uint16_t* const ram = m_Ram;
	const uint8_t* const ops = m_Op;
	const uint16_t* const deltas = m_Delta;
	constexpr uint16_t mask = RamSize - 1;

	// Steps with ld_dsp: opcode 0 ADDHF / 1 LDHF read RAM, 2 STPOS / 3 STNEG
	// write the (negated) register to RAM; odd opcodes clear the accumulator
	auto run = [&](unsigned first, unsigned last)
	{
		for (unsigned pc = first; pc <= last; ++pc)
		{
			const uint8_t op = ops[pc];
			uint16_t bus_value;
			if (op & 2)
			{
				bus_value = (op == 0x02) ? reg : static_cast<uint16_t>(~reg);
				ram[offset] = bus_value;
			}
			else
				bus_value = ram[offset];

			if (op & 1)
				accum = 0;

			const uint16_t sign = bus_value >> 15;
			accum += ((sign << 15) | (bus_value >> 1)) + sign;
			reg = accum;

			offset = (offset + deltas[pc]) & mask;
		}
	};

	// Steps without ld_dsp (ADC and DAC): returns the bus value
	auto io = [&](unsigned pc, bool adc, uint16_t adc_value) -> uint16_t
	{
		const uint8_t op = ops[pc];
		uint16_t bus_value = adc ? adc_value : 0;
		if (op == 0x02)
			bus_value = reg;
		else if (op == 0x03)
			bus_value = ~reg;
		else if (!adc)
			bus_value = ram[offset];
		if ((op & 2) || adc)
			ram[offset] = bus_value;
		if (op & 1)
			accum = 0;
		offset = (offset + deltas[pc]) & mask;
		return bus_value;
	};

	io(0, true, AnalogToDigital(nInput));
	run(0x01, 0x5f);
	m_nRight = DigitalToAnalog(io(0x60, false, 0));
	run(0x61, 0x6f);
	m_nLeft = DigitalToAnalog(io(0x70, false, 0));
	run(0x71, 0x7f);

	m_nAccum = accum;
	m_nReg = reg;
	m_nRamOffset = offset;

	nLeft = m_nLeft;
	nRight = m_nRight;
}

uint16_t CMidiverbDSP::AnalogToDigital(float sample)
{
	// Analog-to-digital conversion is done with a 12-bit DAC+SAR.
	// Convert the voltage to the range: -/+1.
	const float transformed = ClampFloat(sample, -DacMaxVolts, DacMaxVolts) / DacMaxVolts;

	// Quantize to 12 bits, keeping in mind that the range is -1 - 1 (reason
	// for "/ 2"). Then convert to 13 bits ("* 2"). Bit 0 is always set ("+ 1").
	const int16_t quantized = static_cast<int16_t>(floorf(transformed * ((1 << 12) / 2 - 1)) * 2 + 1);
	return static_cast<uint16_t>(quantized);
}

float CMidiverbDSP::DigitalToAnalog(uint16_t sample)
{
	// Digital-to-analog conversion uses the 12-bit DAC and 1 extra bit
	// (LSB), for a total of 13 bits. There is also saturation logic to detect
	// overflows and underflows, and set the DAC to the max or min value
	// respectively.
	int16_t saturated = static_cast<int16_t>(sample);
	if (saturated < -4095)
		saturated = -4095;
	else if (saturated > 4095)
		saturated = 4095;
	return DacMaxVolts * float(saturated) / ((1 << 13) / 2 - 1);
}

//
// filter_biquad_device (Sallen-Key low-pass only)
//

void CMidiverbBiquad::SetupSallenKey(float nSampleRate, double r1, double r2, double r3, double r4, double c1, double c2)
{
	// opamp_sk_lowpass_calc()
	const double gain = 1.0 + (r4 / r3);
	double fc = 1.0 / (2 * Pi * sqrt(r1 * r2 * c1 * c2));
	const double q = sqrt(r1 * r2 * c1 * c2) / ((r1 * c2) + (r2 * c2) + ((r2 * c1) * (1.0 - gain)));

	// ACRSynth: keep the cutoff below Nyquist at low host rates
	if (fc > 0.45 * nSampleRate)
		fc = 0.45 * nSampleRate;

	// recalc(), LOWPASS: bilinear transform prewarped at fc
	const double k = tan(Pi * fc / nSampleRate);
	const double k2 = k * k;
	const double normal = 1.0 / (1.0 + k / q + k2);
	m_b0 = static_cast<float>(k2 * normal * gain);
	m_b1 = 2.0f * m_b0;
	m_b2 = m_b0;
	m_a1 = static_cast<float>(2.0 * (k2 - 1.0) * normal);
	m_a2 = static_cast<float>((1.0 - k / q + k2) * normal);
	Reset();
}

//
// midiverb_state::configure_audio()
//

namespace
{
	// Input amplifier after the RC high-pass (non-inverting op-amp, ~5.17x)
	constexpr float InputGain = static_cast<float>(1 + RES_K(10) / RES_K(2.4));
	// Final attenuation to line level, undoing the input gain
	constexpr float OutputGain = static_cast<float>(RES_VOLTAGE_DIVIDER(RES_K(2.4), RES_R(500)));
}

CMidiverbFx::CMidiverbFx(unsigned nSampleRate)
	: m_nWet(0.5f),
	  m_nInputGain(1.0f),
	  m_nInputPeak(0.0f)
{
	const float fs = static_cast<float>(nSampleRate);

	// Each input goes through a highpass RC filter (~31Hz cutoff).
	m_nHpfCoef = static_cast<float>(1.0 - exp(-1.0 / (RES_K(51) * CAP_U(0.1) * fs)));

	// The mono signal passes through a cascade of 3 Sallen-Key filters, which
	// combined form a 6-pole lowpass filter with a cutoff of ~12 Khz and a
	// boost peaking at 9.7 KHz ("preemphasis").
	m_InFilter[0].SetupSallenKey(fs, RES_2_PARALLEL(RES_K(10), RES_K(10)), RES_K(5.1), SK_R3, SK_R4, CAP_U(0.01), CAP_P(3300));
	m_InFilter[1].SetupSallenKey(fs, RES_K(10), RES_K(10), SK_R3, SK_R4, CAP_U(0.01), CAP_P(330));
	// NOTE (MAME): not a pure SK filter, combined with a soft-clipping (?)
	// circuit whose behavior is not emulated.
	m_InFilter[2].SetupSallenKey(fs, RES_K(4.7), RES_K(4.7), SK_R3, SK_R4, CAP_U(0.047), CAP_P(220));

	// Reconstruction: LPF, 2-pole, ~11 KHz cutoff. ACRSynth: the 1-pole RC
	// low-pass at ~106 KHz in front of it is left out (transparent at the
	// host rates, MAME notes the same).
	for (CMidiverbBiquad& Filter : m_OutFilter)
		Filter.SetupSallenKey(fs, RES_K(6.8), RES_K(6.8), SK_R3, SK_R4, CAP_P(3300), CAP_P(1500));

	m_nPhaseStep = nSampleRate / CMidiverbDSP::SampleRate;  // host samples per DSP sample
	Reset();
}

void CMidiverbFx::SetMix(float nWet)
{
	m_nWet = ClampFloat(nWet, 0.0f, 1.0f);
}

void CMidiverbFx::Reset()
{
	m_DSP.Reset();
	for (int i = 0; i < 2; ++i)
		m_nHpfIn[i] = m_nHpfOut[i] = 0.0f;
	for (CMidiverbBiquad& Filter : m_InFilter)
		Filter.Reset();
	for (CMidiverbBiquad& Filter : m_OutFilter)
		Filter.Reset();
	m_nPhase = 0.0;
	m_nPrevIn = 0.0f;
	m_nDacLeft = m_nDacRight = 0.0f;
}

void CMidiverbFx::Process(float* pBuffer, size_t nFrames)
{
	const float nWet = m_nWet;
	const float nDry = 1.0f - nWet;
	float nPeak = m_nInputPeak;

	for (size_t i = 0; i < nFrames; ++i)
	{
		float* const pFrame = pBuffer + i * 2;

		// RC high-pass (MAME filter_rc HIGHPASS: x minus its RC low-pass) and input amplifier
		float Amp[2];
		for (int c = 0; c < 2; ++c)
		{
			const float x = pFrame[c] * m_nInputGain;
			m_nHpfIn[c] += (x - m_nHpfIn[c]) * m_nHpfCoef;
			m_nHpfOut[c] = x - m_nHpfIn[c];
			Amp[c] = m_nHpfOut[c] * InputGain;
		}

		// Mono sum and the input Sallen-Key cascade
		float nMono = 0.5f * (Amp[0] + Amp[1]);
		for (CMidiverbBiquad& Filter : m_InFilter)
			nMono = Filter.Process(nMono);
		const float nAbs = std::fabs(nMono);
		if (nAbs > nPeak)
			nPeak = nAbs;

		// ACRSynth: DSP samples at 23437.5 Hz between the previous and this
		// host sample (linear interpolation), the DAC holds its value
		while (m_nPhase < 1.0)
		{
			const float nIn = m_nPrevIn + (nMono - m_nPrevIn) * static_cast<float>(m_nPhase);
			m_DSP.Step(nIn, m_nDacLeft, m_nDacRight);
			m_nPhase += m_nPhaseStep;
		}
		m_nPhase -= 1.0;
		m_nPrevIn = nMono;

		// Reconstruction filters, dry/wet pot, output attenuator
		const float nWetLeft = m_OutFilter[0].Process(m_nDacLeft);
		const float nWetRight = m_OutFilter[1].Process(m_nDacRight);
		pFrame[0] = (nDry * Amp[0] + nWet * nWetLeft) * OutputGain;
		pFrame[1] = (nDry * Amp[1] + nWet * nWetRight) * OutputGain;
	}

	m_nInputPeak = nPeak;
}
