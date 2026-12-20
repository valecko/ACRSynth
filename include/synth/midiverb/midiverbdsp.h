// license:BSD-3-Clause
// copyright-holders:m1macrophage
//
// midiverbdsp.h
//
// ACRSynth: Alesis MIDIverb (1986) – port of the discrete-logic DSP and the
// analog audio path from MAME (src/mame/alesis/midiverb.cpp, commit
// 148ff819fe7d13dde7a208f65566f4e747b5f3c5) without the MAME framework.
//
//   CMidiverbDSP  midiverb_dsp_device: 128 microcode instructions per sample
//                 at 23437.5 Hz, 16K x 16-bit delay RAM, 12(+1)-bit ADC/DAC.
//   CMidiverbFx   midiverb_state::configure_audio(): input RC high-pass and
//                 gain, mono sum, 3 Sallen-Key low-pass stages, resampling to
//                 the DSP rate, DAC hold + Sallen-Key reconstruction filter,
//                 dry/wet pot and output attenuator. Runs at the host rate and
//                 processes a stereo buffer in place (usable as an insert).
//
// The 80C31 firmware is not emulated: it only reads the buttons, drives the
// 7-segment display and writes the program number (P1.2-P1.7) to the DSP.
//

#ifndef _midiverbdsp_h
#define _midiverbdsp_h

#include <cstddef>
#include <cstdint>

class CMidiverbDSP
{
public:
	static constexpr unsigned MicrocodeSize = 0x4000;  // 64 programs x 128 instructions x 2 bytes
	static constexpr unsigned RamSize = 0x4000;        // 4 x TMS4416 (16K x 4 bit)
	static constexpr unsigned ProgramCount = 64;       // program 63 = silence ("defeat")
	static constexpr unsigned InstructionsPerSample = 128;
	static constexpr double SampleRate = 6000000.0 / 2 / InstructionsPerSample;  // 23437.5 Hz
	static constexpr float DacMaxVolts = 4.8f;

	CMidiverbDSP();

	// 16 KB microcode (the used half of the U51 ROM); nullptr = silence
	void SetMicrocode(const uint8_t* pMicrocode);
	void SetProgram(unsigned nProgram);
	unsigned GetProgram() const { return m_nProgram; }
	void Reset();

	// One DSP sample: input voltage in, left/right DAC voltages out
	void Step(float nInput, float& nLeft, float& nRight);

private:
	static uint16_t AnalogToDigital(float nSample);
	static float DigitalToAnalog(uint16_t nSample);
	void Decode();

	const uint8_t* m_pMicrocode;
	unsigned m_nProgram;
	uint16_t m_nAccum;
	uint16_t m_nReg;
	uint16_t m_nRamOffset;
	float m_nLeft;
	float m_nRight;
	uint8_t m_Op[InstructionsPerSample];      // opcode executed at each pc
	uint16_t m_Delta[InstructionsPerSample];  // RAM offset delta after each pc
	uint16_t m_Ram[RamSize];
};

// ACRSynth: 2-pole low-pass of an op-amp Sallen-Key stage, prewarped bilinear
// transform as in MAME's filter_biquad_device (opamp_sk_lowpass_setup)
class CMidiverbBiquad
{
public:
	void SetupSallenKey(float nSampleRate, double r1, double r2, double r3, double r4, double c1, double c2);
	float Process(float x)
	{
		const float y = m_b0 * x + m_z1;
		m_z1 = m_b1 * x - m_a1 * y + m_z2;
		m_z2 = m_b2 * x - m_a2 * y;
		return y;
	}
	void Reset() { m_z1 = m_z2 = 0.0f; }

private:
	float m_b0 = 1.0f, m_b1 = 0.0f, m_b2 = 0.0f, m_a1 = 0.0f, m_a2 = 0.0f;
	float m_z1 = 0.0f, m_z2 = 0.0f;
};

class CMidiverbFx
{
public:
	explicit CMidiverbFx(unsigned nSampleRate);

	CMidiverbDSP& GetDSP() { return m_DSP; }
	const CMidiverbDSP& GetDSP() const { return m_DSP; }

	// Dry/wet pot 0..1 (MAME: "DRY/WET MIX" adjuster, 1 = wet only)
	void SetMix(float nWet);
	float GetMix() const { return m_nWet; }
	// ACRSynth: level of the source in front of the unit (1 = as MAME's microphone input)
	void SetInputGain(float nGain) { m_nInputGain = nGain; }
	void Reset();

	// Stereo interleaved buffer, processed in place (host sample rate)
	void Process(float* pBuffer, size_t nFrames);

	// Peak of the ADC input (volts) since the last call, for the clip indicator
	float TakeInputPeak()
	{
		const float n = m_nInputPeak;
		m_nInputPeak = 0.0f;
		return n;
	}

private:
	CMidiverbDSP m_DSP;

	float m_nWet;
	float m_nInputGain;
	float m_nInputPeak;

	// Input RC high-pass (51k / 0.1u, ~31 Hz), one per channel
	float m_nHpfCoef;
	float m_nHpfIn[2];
	float m_nHpfOut[2];

	// Input Sallen-Key cascade (mono) and output reconstruction filters
	CMidiverbBiquad m_InFilter[3];
	CMidiverbBiquad m_OutFilter[2];

	// Resampling host rate <-> DSP rate (linear interpolation in, DAC hold out)
	double m_nPhaseStep;
	double m_nPhase;
	float m_nPrevIn;
	float m_nDacLeft;
	float m_nDacRight;
};

#endif
