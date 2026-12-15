//
// combofilter.cpp
//
// ACRSynth: voicing filters of the Combo engine computed from component values
// (ladder network -> H(s) -> poles / zeros -> bilinear transform -> biquads).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/combo/combofilter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Combo
{
namespace
{
	// Komplexní číslo (bez <complex>, jádro má být co nejjednodušší pro newlib)
	struct TComplex
	{
		double re, im;
	};

	inline TComplex Add(TComplex a, TComplex b) { return {a.re + b.re, a.im + b.im}; }
	inline TComplex Sub(TComplex a, TComplex b) { return {a.re - b.re, a.im - b.im}; }
	inline TComplex Mul(TComplex a, TComplex b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
	inline TComplex Div(TComplex a, TComplex b)
	{
		const double d = b.re * b.re + b.im * b.im;
		return {(a.re * b.re + a.im * b.im) / d, (a.im * b.re - a.re * b.im) / d};
	}
	inline double Abs(TComplex a) { return std::sqrt(a.re * a.re + a.im * a.im); }

	// Normalizovaná proměnná: s = Omega0 * x (koeficienty polynomů v rozumném rozsahu)
	constexpr double Omega0 = 2.0 * 3.14159265358979323846 * 1000.0;
	constexpr double Pi = 3.14159265358979323846;

	// Pracovní polynomy (delší než výsledný řád, než se zkrátí společné x^k)
	constexpr unsigned WorkDeg = 24;

	struct TPoly
	{
		double c[WorkDeg + 1];
		int nDeg; // -1 = nulový polynom

		void Set(double c0, double c1 = 0.0, double c2 = 0.0)
		{
			memset(c, 0, sizeof(c));
			c[0] = c0;
			c[1] = c1;
			c[2] = c2;
			Trim(2);
		}

		void Trim(int nFrom)
		{
			nDeg = nFrom;
			while (nDeg >= 0 && c[nDeg] == 0.0)
				--nDeg;
		}
	};

	bool PolyMul(const TPoly& A, const TPoly& B, TPoly& Out)
	{
		TPoly R;
		memset(R.c, 0, sizeof(R.c));
		if (A.nDeg < 0 || B.nDeg < 0)
		{
			R.nDeg = -1;
			Out = R;
			return true;
		}
		if (A.nDeg + B.nDeg > static_cast<int>(WorkDeg))
			return false;
		for (int i = 0; i <= A.nDeg; ++i)
			for (int j = 0; j <= B.nDeg; ++j)
				R.c[i + j] += A.c[i] * B.c[j];
		R.Trim(A.nDeg + B.nDeg);
		Out = R;
		return true;
	}

	bool PolyAdd(const TPoly& A, const TPoly& B, TPoly& Out)
	{
		TPoly R;
		memset(R.c, 0, sizeof(R.c));
		const int nDeg = A.nDeg > B.nDeg ? A.nDeg : B.nDeg;
		for (int i = 0; i <= nDeg; ++i)
			R.c[i] = (i <= A.nDeg ? A.c[i] : 0.0) + (i <= B.nDeg ? B.c[i] : 0.0);
		R.Trim(nDeg);
		Out = R;
		return true;
	}

	TComplex PolyEval(const double* pCoef, int nDeg, TComplex x)
	{
		TComplex r = {0.0, 0.0};
		for (int i = nDeg; i >= 0; --i)
			r = Add(Mul(r, x), TComplex{pCoef[i], 0.0});
		return r;
	}

	// Kořeny polynomu (Durand-Kerner + dočištění Newtonem); vrací počet kořenů
	unsigned PolyRoots(const double* pCoef, int nDeg, TComplex* pRoots)
	{
		if (nDeg < 1)
			return 0;

		// Monický polynom
		double a[CVoicingFilter::MaxOrder + 1];
		for (int i = 0; i <= nDeg; ++i)
			a[i] = pCoef[i] / pCoef[nDeg];

		// Odhad poloměru (Cauchyho mez) a počáteční body na kružnici
		double nRadius = 0.0;
		for (int i = 0; i < nDeg; ++i)
			nRadius = std::max(nRadius, std::fabs(a[i]));
		nRadius = 1.0 + nRadius;
		// Kořeny RC žebříků leží v širokém rozsahu - začít uvnitř meze
		nRadius = std::min(nRadius, 1e4);

		TComplex z[CVoicingFilter::MaxOrder];
		for (int i = 0; i < nDeg; ++i)
		{
			const double nAngle = 2.0 * Pi * i / nDeg + 0.4;
			const double r = nRadius * (0.5 + 0.5 * i / nDeg);
			z[i] = {r * std::cos(nAngle), r * std::sin(nAngle)};
		}

		for (unsigned nIter = 0; nIter < 2000; ++nIter)
		{
			double nMaxStep = 0.0;
			for (int i = 0; i < nDeg; ++i)
			{
				TComplex nDenom = {1.0, 0.0};
				for (int j = 0; j < nDeg; ++j)
					if (j != i)
						nDenom = Mul(nDenom, Sub(z[i], z[j]));
				if (Abs(nDenom) == 0.0)
					nDenom = {1e-12, 1e-12};
				const TComplex nStep = Div(PolyEval(a, nDeg, z[i]), nDenom);
				z[i] = Sub(z[i], nStep);
				nMaxStep = std::max(nMaxStep, Abs(nStep) / (1e-30 + Abs(z[i])));
			}
			if (nMaxStep < 1e-14)
				break;
		}

		// Newton na původním polynomu
		double d[CVoicingFilter::MaxOrder];
		for (int i = 1; i <= nDeg; ++i)
			d[i - 1] = a[i] * i;
		for (int i = 0; i < nDeg; ++i)
			for (unsigned k = 0; k < 8; ++k)
			{
				const TComplex nDer = PolyEval(d, nDeg - 1, z[i]);
				if (Abs(nDer) == 0.0)
					break;
				z[i] = Sub(z[i], Div(PolyEval(a, nDeg, z[i]), nDer));
			}

		// Téměř reálné kořeny zaokrouhlit na reálné
		for (int i = 0; i < nDeg; ++i)
		{
			if (std::fabs(z[i].im) < 1e-7 * (1e-30 + Abs(z[i])))
				z[i].im = 0.0;
			pRoots[i] = z[i];
		}
		return static_cast<unsigned>(nDeg);
	}

	// Rozdělení kořenů do skupin po 1-2 (komplexně sdružené páry spolu)
	struct TRootGroup
	{
		TComplex r[2];
		unsigned n;
	};

	unsigned GroupRoots(TComplex* pRoots, unsigned nCount, TRootGroup* pGroups)
	{
		bool Used[CVoicingFilter::MaxOrder] = {};
		unsigned nGroups = 0;

		// Komplexní páry
		for (unsigned i = 0; i < nCount; ++i)
		{
			if (Used[i] || pRoots[i].im == 0.0)
				continue;
			unsigned nBest = i;
			double nBestDist = 1e300;
			for (unsigned j = 0; j < nCount; ++j)
			{
				if (j == i || Used[j] || pRoots[j].im == 0.0)
					continue;
				const double nDist = Abs(Sub(pRoots[j], TComplex{pRoots[i].re, -pRoots[i].im}));
				if (nDist < nBestDist)
				{
					nBestDist = nDist;
					nBest = j;
				}
			}
			Used[i] = true;
			Used[nBest] = true;
			// Vynutit přesně sdružený pár
			const TComplex c = {0.5 * (pRoots[i].re + pRoots[nBest].re), 0.5 * (std::fabs(pRoots[i].im) + std::fabs(pRoots[nBest].im))};
			pGroups[nGroups++] = {{c, {c.re, -c.im}}, 2};
		}

		// Reálné kořeny seřazené podle velikosti, po dvou
		double Real[CVoicingFilter::MaxOrder];
		unsigned nReal = 0;
		for (unsigned i = 0; i < nCount; ++i)
			if (!Used[i])
				Real[nReal++] = pRoots[i].re;
		for (unsigned i = 1; i < nReal; ++i)
			for (unsigned j = i; j > 0 && std::fabs(Real[j]) < std::fabs(Real[j - 1]); --j)
			{
				const double t = Real[j];
				Real[j] = Real[j - 1];
				Real[j - 1] = t;
			}
		for (unsigned i = 0; i < nReal; i += 2)
		{
			TRootGroup& G = pGroups[nGroups++];
			G.r[0] = {Real[i], 0.0};
			G.n = 1;
			if (i + 1 < nReal)
			{
				G.r[1] = {Real[i + 1], 0.0};
				G.n = 2;
			}
		}
		return nGroups;
	}

	// Číslicové kořeny (bilineární transformace) skupiny -> koeficienty 1 + k1 z^-1 + k2 z^-2
	void DigitalPoly(const TRootGroup& G, double nTwoFs, unsigned nOrder, double& k1, double& k2)
	{
		// Nevyplněné kořeny (nuly v nekonečnu) -> z = -1
		TComplex Alpha[2] = {{-1.0, 0.0}, {-1.0, 0.0}};
		for (unsigned i = 0; i < G.n; ++i)
		{
			const TComplex s = {G.r[i].re * Omega0, G.r[i].im * Omega0};
			Alpha[i] = Div(Add(TComplex{nTwoFs, 0.0}, s), Sub(TComplex{nTwoFs, 0.0}, s));
		}
		if (nOrder == 1)
		{
			k1 = -Alpha[0].re;
			k2 = 0.0;
			return;
		}
		// (1 - a0 z^-1)(1 - a1 z^-1)
		const TComplex nSum = Add(Alpha[0], Alpha[1]);
		const TComplex nProd = Mul(Alpha[0], Alpha[1]);
		k1 = -nSum.re;
		k2 = nProd.re;
	}

	double CascadeMagnitude(const TBiquad* pSections, unsigned nSections, double nOmega)
	{
		const TComplex z1 = {std::cos(nOmega), -std::sin(nOmega)}; // z^-1
		const TComplex z2 = Mul(z1, z1);
		double nMag = 1.0;
		for (unsigned i = 0; i < nSections; ++i)
		{
			const TBiquad& Q = pSections[i];
			const TComplex nNum = Add(Add(TComplex{Q.b0, 0.0}, Mul(TComplex{Q.b1, 0.0}, z1)), Mul(TComplex{Q.b2, 0.0}, z2));
			const TComplex nDen = Add(Add(TComplex{1.0, 0.0}, Mul(TComplex{Q.a1, 0.0}, z1)), Mul(TComplex{Q.a2, 0.0}, z2));
			nMag *= Abs(nNum) / Abs(nDen);
		}
		return nMag;
	}
}

CVoicingFilter::CVoicingFilter()
	: m_nNumDeg(0),
	  m_nDenDeg(0),
	  m_nSections(0),
	  m_nPoles(0),
	  m_nNormGain(1.0f),
	  m_nSampleRate(48000.0f)
{
	memset(m_Num, 0, sizeof(m_Num));
	memset(m_Den, 0, sizeof(m_Den));
	m_Num[0] = m_Den[0] = 1.0;
}

bool CVoicingFilter::Design(const TNetwork& Network, float nSampleRate, bool bNormalize)
{
	m_nSampleRate = nSampleRate;
	m_nSections = 0;
	m_nPoles = 0;
	m_nNormGain = 1.0f;

	// ABCD matice žebříku: [[a b][c d]] / q
	TPoly a, b, c, d, q;
	a.Set(1.0);
	b.Set(0.0);
	c.Set(0.0);
	d.Set(1.0);
	q.Set(1.0);

	// Zdroj = sériový odpor
	const unsigned nTotal = Network.nCount + 1;
	for (unsigned k = 0; k < nTotal; ++k)
	{
		TElement E = k == 0 ? TElement{TElem::SeriesR, Network.nSourceR, 0.0f} : Network.pElements[k - 1];
		const double v1 = E.nValue1, v2 = E.nValue2;
		TPoly n, m; // impedance (sériový prvek) nebo admitance (paralelní) = n / m
		bool bSeries = true;
		switch (E.Type)
		{
			case TElem::SeriesR: n.Set(v1); m.Set(1.0); break;
			case TElem::SeriesC: n.Set(1.0); m.Set(0.0, Omega0 * v1); break;
			case TElem::SeriesL: n.Set(v2, Omega0 * v1); m.Set(1.0); break;
			case TElem::SeriesRparC: n.Set(v1); m.Set(1.0, Omega0 * v1 * v2); break;
			case TElem::ShuntR: n.Set(1.0); m.Set(v1); bSeries = false; break;
			case TElem::ShuntC: n.Set(0.0, Omega0 * v1); m.Set(1.0); bSeries = false; break;
			case TElem::ShuntL: n.Set(1.0); m.Set(0.0, Omega0 * v1); bSeries = false; break;
			case TElem::ShuntLparC: n.Set(1.0, 0.0, Omega0 * Omega0 * v1 * v2); m.Set(0.0, Omega0 * v1); bSeries = false; break;
		}

		TPoly t1, t2;
		bool bOK = true;
		if (bSeries)
		{
			// a' = a m, b' = a n + b m, c' = c m, d' = c n + d m
			TPoly na, nb, nc, nd;
			bOK &= PolyMul(a, m, na);
			bOK &= PolyMul(a, n, t1) && PolyMul(b, m, t2) && PolyAdd(t1, t2, nb);
			bOK &= PolyMul(c, m, nc);
			bOK &= PolyMul(c, n, t1) && PolyMul(d, m, t2) && PolyAdd(t1, t2, nd);
			a = na; b = nb; c = nc; d = nd;
		}
		else
		{
			// a' = a m + b n, b' = b m, c' = c m + d n, d' = d m
			TPoly na, nb, nc, nd;
			bOK &= PolyMul(a, m, t1) && PolyMul(b, n, t2) && PolyAdd(t1, t2, na);
			bOK &= PolyMul(b, m, nb);
			bOK &= PolyMul(c, m, t1) && PolyMul(d, n, t2) && PolyAdd(t1, t2, nc);
			bOK &= PolyMul(d, m, nd);
			a = na; b = nb; c = nc; d = nd;
		}
		bOK &= PolyMul(q, m, t1);
		q = t1;
		if (!bOK)
			return false;
	}

	// H = R_L q / (a R_L + b), virtuální země: H = 1 kOhm * q / b
	TPoly N, D;
	if (Network.nLoadR > 0.0f)
	{
		TPoly RL;
		RL.Set(Network.nLoadR);
		TPoly t;
		PolyMul(q, RL, N);
		PolyMul(a, RL, t);
		PolyAdd(t, b, D);
	}
	else
	{
		TPoly K;
		K.Set(1000.0);
		PolyMul(q, K, N);
		D = b;
	}

	// Zkrátit společné x^k
	int nShift = 0;
	while (nShift <= N.nDeg && nShift <= D.nDeg && N.c[nShift] == 0.0 && D.c[nShift] == 0.0)
		++nShift;
	if (N.nDeg - nShift > static_cast<int>(MaxOrder) || D.nDeg - nShift > static_cast<int>(MaxOrder) || D.nDeg < 0 || N.nDeg < 0)
		return false;
	m_nNumDeg = N.nDeg - nShift;
	m_nDenDeg = D.nDeg - nShift;
	if (m_nNumDeg > m_nDenDeg)
		return false; // nevlastní přenos (u pasivních žebříků nenastane)
	for (unsigned i = 0; i <= MaxOrder; ++i)
	{
		m_Num[i] = i <= m_nNumDeg ? N.c[i + nShift] : 0.0;
		m_Den[i] = i <= m_nDenDeg ? D.c[i + nShift] : 0.0;
	}

	// Póly a nuly
	TComplex Poles[MaxOrder], Zeros[MaxOrder];
	const unsigned nPoles = PolyRoots(m_Den, static_cast<int>(m_nDenDeg), Poles);
	const unsigned nZeros = PolyRoots(m_Num, static_cast<int>(m_nNumDeg), Zeros);
	m_nPoles = nPoles;

	TRootGroup PoleGroups[MaxOrder], ZeroGroups[MaxOrder];
	const unsigned nPoleGroups = GroupRoots(Poles, nPoles, PoleGroups);
	unsigned nZeroGroups = GroupRoots(Zeros, nZeros, ZeroGroups);

	// Sekce: každá skupina pólů dostane skupinu nul (zbytek = nuly v nekonečnu -> z = -1).
	// Nuly se přiřazují k pólům nejbližším v absolutní hodnotě.
	bool ZeroUsed[MaxOrder] = {};
	const double nTwoFs = 2.0 * nSampleRate;
	for (unsigned p = 0; p < nPoleGroups && m_nSections < MaxSections; ++p)
	{
		const TRootGroup& P = PoleGroups[p];
		TRootGroup Z = {{{0.0, 0.0}, {0.0, 0.0}}, 0};
		// Nejlépe sedící skupina nul se stejným nebo menším počtem kořenů
		int nBest = -1;
		double nBestDist = 1e300;
		for (unsigned z = 0; z < nZeroGroups; ++z)
		{
			if (ZeroUsed[z] || ZeroGroups[z].n > P.n)
				continue;
			const double nDist = std::fabs(std::log((1e-30 + Abs(ZeroGroups[z].r[0])) / (1e-30 + Abs(P.r[0]))));
			if (nDist < nBestDist)
			{
				nBestDist = nDist;
				nBest = static_cast<int>(z);
			}
		}
		if (nBest >= 0)
		{
			Z = ZeroGroups[nBest];
			ZeroUsed[nBest] = true;
			// Jednu nulu k páru pólů doplnit ještě jednou reálnou nulou, je-li volná
			if (Z.n == 1 && P.n == 2)
				for (unsigned z = 0; z < nZeroGroups; ++z)
					if (!ZeroUsed[z] && ZeroGroups[z].n == 1)
					{
						Z.r[1] = ZeroGroups[z].r[0];
						Z.n = 2;
						ZeroUsed[z] = true;
						break;
					}
		}

		double a1, a2, b1, b2;
		DigitalPoly(P, nTwoFs, P.n, a1, a2);
		DigitalPoly(Z, nTwoFs, P.n, b1, b2);
		m_Sections[m_nSections++] = {1.0f, static_cast<float>(b1), static_cast<float>(b2), static_cast<float>(a1), static_cast<float>(a2)};
	}
	// Každá nula musí skončit v některé sekci
	for (unsigned z = 0; z < nZeroGroups; ++z)
		if (!ZeroUsed[z])
			return false;

	// Zesílení: shoda s analogovou odezvou na kmitočtu maxima (do 5 kHz, kde je
	// zkreslení bilineární transformace malé)
	double nPeak = 0.0, nRefFreq = 1000.0, nRefMag = 0.0;
	for (unsigned i = 0; i <= 200; ++i)
	{
		const double f = 20.0 * std::pow(1000.0, i / 200.0);
		const double nMag = AnalogMagnitude(f);
		nPeak = std::max(nPeak, nMag);
		if (f <= std::min(5000.0, 0.1 * nSampleRate) && nMag > nRefMag)
		{
			nRefMag = nMag;
			nRefFreq = f;
		}
	}
	const double nDigital = CascadeMagnitude(m_Sections, m_nSections, 2.0 * Pi * nRefFreq / nSampleRate);
	if (!(nDigital > 0.0) || !(nPeak > 0.0))
		return false;
	double nGain = nRefMag / nDigital;
	if (bNormalize)
		nGain /= nPeak;
	m_nNormGain = static_cast<float>(nGain);
	return true;
}

double CVoicingFilter::AnalogMagnitude(double nFrequency) const
{
	const TComplex x = {0.0, nFrequency / 1000.0}; // s / Omega0
	const TComplex nNum = PolyEval(m_Num, static_cast<int>(m_nNumDeg), x);
	const TComplex nDen = PolyEval(m_Den, static_cast<int>(m_nDenDeg), x);
	return Abs(nNum) / Abs(nDen);
}

double CVoicingFilter::DigitalMagnitude(double nFrequency) const
{
	return m_nNormGain * CascadeMagnitude(m_Sections, m_nSections, 2.0 * Pi * nFrequency / m_nSampleRate);
}

size_t WriteSpiceNetlist(const TNetwork& Network, char* pBuffer, size_t nSize)
{
	size_t nPos = 0;
	bool bOK = true;
	auto Out = [&](const char* pFormat, auto... Args) {
		if (!bOK)
			return;
		const int n = snprintf(pBuffer + nPos, nSize - nPos, pFormat, Args...);
		if (n < 0 || static_cast<size_t>(n) >= nSize - nPos)
			bOK = false;
		else
			nPos += static_cast<size_t>(n);
	};

	Out("* ACRSynth Combo voicing filter: %s\n", Network.pName);
	Out("%s", "V1 in 0 DC 0 AC 1\n");
	Out("RS in n0 %g\n", static_cast<double>(Network.nSourceR));
	unsigned nNode = 0, nPart = 0;
	for (unsigned k = 0; k < Network.nCount; ++k)
	{
		const TElement& E = Network.pElements[k];
		const double v1 = E.nValue1, v2 = E.nValue2;
		switch (E.Type)
		{
			case TElem::SeriesR: Out("R%u n%u n%u %g\n", ++nPart, nNode, nNode + 1, v1); ++nNode; break;
			case TElem::SeriesC: Out("C%u n%u n%u %g\n", ++nPart, nNode, nNode + 1, v1); ++nNode; break;
			case TElem::SeriesL:
				if (v2 > 0.0)
				{
					Out("L%u n%u m%u %g\n", ++nPart, nNode, nNode, v1);
					Out("R%u m%u n%u %g\n", ++nPart, nNode, nNode + 1, v2);
				}
				else
					Out("L%u n%u n%u %g\n", ++nPart, nNode, nNode + 1, v1);
				++nNode;
				break;
			case TElem::SeriesRparC:
				Out("R%u n%u n%u %g\n", ++nPart, nNode, nNode + 1, v1);
				Out("C%u n%u n%u %g\n", ++nPart, nNode, nNode + 1, v2);
				++nNode;
				break;
			case TElem::ShuntR: Out("R%u n%u 0 %g\n", ++nPart, nNode, v1); break;
			case TElem::ShuntC: Out("C%u n%u 0 %g\n", ++nPart, nNode, v1); break;
			case TElem::ShuntL: Out("L%u n%u 0 %g\n", ++nPart, nNode, v1); break;
			case TElem::ShuntLparC:
				Out("L%u n%u 0 %g\n", ++nPart, nNode, v1);
				Out("C%u n%u 0 %g\n", ++nPart, nNode, v2);
				break;
		}
	}
	if (Network.nLoadR > 0.0f)
	{
		Out("RL n%u 0 %g\n", nNode, static_cast<double>(Network.nLoadR));
		Out(".control\nset wr_singlescale\nac dec 20 20 20000\nlet m = mag(v(n%u))\nwrdata %s.txt m\n.endc\n.end\n", nNode, Network.pName);
	}
	else
	{
		// Virtuální země: proud do 0 V zdroje * 1 kOhm
		Out("VM n%u 0 DC 0\n", nNode);
		Out(".control\nset wr_singlescale\nac dec 20 20 20000\nlet m = mag(i(vm)) * 1000\nwrdata %s.txt m\n.endc\n.end\n", Network.pName);
	}
	return bOK ? nPos : 0;
}
}
