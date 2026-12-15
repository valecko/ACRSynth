//
// combofilter.h
//
// ACRSynth: voicing filters of the Combo engine computed from component values.
// A filter is a ladder network (series / shunt R, C, L) between a source
// resistance and a load (resistor or virtual ground of a summing amplifier),
// as drawn in the organ schematics. Its transfer function H(s) is built from
// the ABCD matrices of the elements, the poles and zeros are found numerically
// and every pair is mapped to a biquad by the bilinear transform.
// Portable C++ without Circle (host test tests/combo).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _combofilter_h
#define _combofilter_h

#include <cstddef>

namespace Combo
{
	// Prvek žebříku (hodnoty v ohmech, faradech, henry)
	enum class TElem : unsigned char
	{
		SeriesR,     // sériový odpor
		SeriesC,     // sériový kondenzátor
		SeriesL,     // sériová cívka (Value2 = odpor vinutí, 0 = ideální)
		SeriesRparC, // sériově R || C
		ShuntR,      // odpor k zemi
		ShuntC,      // kondenzátor k zemi
		ShuntL,      // cívka k zemi
		ShuntLparC,  // paralelní LC obvod k zemi (Value1 = L, Value2 = C)
	};

	struct TElement
	{
		TElem Type;
		float nValue1;
		float nValue2;
	};

	// Celý obvod: zdroj (napětí přes nSourceR) -> prvky -> zátěž.
	// nLoadR = 0: výstup do virtuální země (proud * 1 kOhm), jinak napětí na zátěži.
	struct TNetwork
	{
		const char* pName;
		const TElement* pElements;
		unsigned nCount;
		float nSourceR;
		float nLoadR;
	};

	struct TBiquad
	{
		float b0, b1, b2, a1, a2;
	};

	// Stav jednoho biquadu (transponovaná přímá forma II)
	struct TBiquadState
	{
		float z1, z2;
	};

	inline float ProcessBiquad(const TBiquad& Q, TBiquadState& S, float x)
	{
		const float y = Q.b0 * x + S.z1;
		S.z1 = Q.b1 * x - Q.a1 * y + S.z2;
		S.z2 = Q.b2 * x - Q.a2 * y;
		return y;
	}

	class CVoicingFilter
	{
	public:
		static constexpr unsigned MaxOrder = 10;
		static constexpr unsigned MaxSections = MaxOrder / 2 + 1;

		CVoicingFilter();

		// Spočítá H(s) z obvodu a biquady pro vzorkovací kmitočet. bNormalize:
		// zesílení tak, aby maximum analogové odezvy v pásmu 20 Hz - 20 kHz bylo 1.
		bool Design(const TNetwork& Network, float nSampleRate, bool bNormalize = true);

		// Analogová odezva |H(j 2 pi f)| bez normalizace (pro srovnání s ngspice)
		double AnalogMagnitude(double nFrequency) const;
		// Číslicová odezva kaskády biquadů včetně normalizace
		double DigitalMagnitude(double nFrequency) const;

		unsigned GetSectionCount() const { return m_nSections; }
		const TBiquad* GetSections() const { return m_Sections; }
		float GetNormGain() const { return m_nNormGain; }
		unsigned GetPoleCount() const { return m_nPoles; }

		// Zpracování jednoho vzorku (stav patří volajícímu, pole GetSectionCount())
		inline float Process(TBiquadState* pState, float x) const
		{
			x *= m_nNormGain;
			for (unsigned i = 0; i < m_nSections; ++i)
				x = ProcessBiquad(m_Sections[i], pState[i], x);
			return x;
		}

	private:
		// Polynom ve tvaru c[0] + c[1] s + ... (normalizované s = s' / Omega0)
		double m_Num[MaxOrder + 1];
		double m_Den[MaxOrder + 1];
		unsigned m_nNumDeg, m_nDenDeg;

		TBiquad m_Sections[MaxSections];
		unsigned m_nSections;
		unsigned m_nPoles;
		float m_nNormGain;
		float m_nSampleRate;
	};

	// Netlist pro ngspice (AC analýza, výstup V(out) nebo proud do virtuální země)
	// do pBuffer; vrací délku nebo 0, když se nevejde.
	size_t WriteSpiceNetlist(const TNetwork& Network, char* pBuffer, size_t nSize);
}

#endif
