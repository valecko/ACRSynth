//
// arm_math.h
//
// ACRSynth: minimal stand-in for the CMSIS-DSP header used by Synth_Dexed.
// Only the handful of functions Synth_Dexed actually calls are provided, as
// plain C++ loops (the compiler auto-vectorizes them with NEON at -O2).
// This avoids pulling the whole CMSIS-DSP library into the bare-metal build.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _dexedcompat_arm_math_h
#define _dexedcompat_arm_math_h

#include <cmath>
#include <cstdint>

typedef float float32_t;
typedef int16_t q15_t;
typedef int32_t q31_t;

struct arm_biquad_casd_df1_inst_f32
{
	uint32_t numStages;
	float32_t* pState;
	const float32_t* pCoeffs;
};

static inline void arm_fill_f32(float32_t value, float32_t* pDst, uint32_t blockSize)
{
	for (uint32_t i = 0; i < blockSize; ++i)
		pDst[i] = value;
}

static inline void arm_scale_f32(const float32_t* pSrc, float32_t scale, float32_t* pDst, uint32_t blockSize)
{
	for (uint32_t i = 0; i < blockSize; ++i)
		pDst[i] = pSrc[i] * scale;
}

static inline void arm_offset_f32(const float32_t* pSrc, float32_t offset, float32_t* pDst, uint32_t blockSize)
{
	for (uint32_t i = 0; i < blockSize; ++i)
		pDst[i] = pSrc[i] + offset;
}

static inline void arm_mult_f32(const float32_t* pSrcA, const float32_t* pSrcB, float32_t* pDst, uint32_t blockSize)
{
	for (uint32_t i = 0; i < blockSize; ++i)
		pDst[i] = pSrcA[i] * pSrcB[i];
}

static inline void arm_sub_f32(const float32_t* pSrcA, const float32_t* pSrcB, float32_t* pDst, uint32_t blockSize)
{
	for (uint32_t i = 0; i < blockSize; ++i)
		pDst[i] = pSrcA[i] - pSrcB[i];
}

static inline void arm_float_to_q15(const float32_t* pSrc, q15_t* pDst, uint32_t blockSize)
{
	for (uint32_t i = 0; i < blockSize; ++i)
	{
		float32_t nValue = pSrc[i] * 32768.0f;
		nValue = nValue > 32767.0f ? 32767.0f : (nValue < -32768.0f ? -32768.0f : nValue);
		pDst[i] = static_cast<q15_t>(nValue);
	}
}

static inline float32_t arm_sin_f32(float32_t x) { return sinf(x); }
static inline float32_t arm_cos_f32(float32_t x) { return cosf(x); }

static inline int arm_sqrt_f32(float32_t in, float32_t* pOut)
{
	*pOut = in > 0.0f ? sqrtf(in) : 0.0f;
	return 0;
}

// Coefficients per stage: {b0, b1, b2, a1, a2} with a1/a2 already negated (CMSIS convention).
// State per stage: {x[n-1], x[n-2], y[n-1], y[n-2]}.
static inline void arm_biquad_cascade_df1_init_f32(arm_biquad_casd_df1_inst_f32* S, uint8_t numStages, const float32_t* pCoeffs, float32_t* pState)
{
	S->numStages = numStages;
	S->pCoeffs = pCoeffs;
	S->pState = pState;
	for (uint32_t i = 0; i < 4u * numStages; ++i)
		pState[i] = 0.0f;
}

static inline void arm_biquad_cascade_df1_f32(const arm_biquad_casd_df1_inst_f32* S, const float32_t* pSrc, float32_t* pDst, uint32_t blockSize)
{
	const float32_t* pIn = pSrc;
	for (uint32_t nStage = 0; nStage < S->numStages; ++nStage)
	{
		const float32_t* c = S->pCoeffs + 5 * nStage;
		float32_t* s = S->pState + 4 * nStage;
		float32_t x1 = s[0], x2 = s[1], y1 = s[2], y2 = s[3];

		for (uint32_t i = 0; i < blockSize; ++i)
		{
			const float32_t x0 = pIn[i];
			const float32_t y0 = c[0] * x0 + c[1] * x1 + c[2] * x2 + c[3] * y1 + c[4] * y2;
			x2 = x1;
			x1 = x0;
			y2 = y1;
			y1 = y0;
			pDst[i] = y0;
		}

		s[0] = x1;
		s[1] = x2;
		s[2] = y1;
		s[3] = y2;
		pIn = pDst;
	}
}

#endif
