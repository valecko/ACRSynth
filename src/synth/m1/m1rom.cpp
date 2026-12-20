//
// m1rom.cpp
//
// ACRSynth: M1 engine – loader of m1rom.bin, see m1rom.h.
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// mt32-pi is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License along with
// mt32-pi. If not, see <http://www.gnu.org/licenses/>.
//

#include "synth/m1/m1rom.h"

#include <cstring>
#include <new>

namespace
{
	constexpr uint32_t FileVersion = 1;

	// Čtení po polích z bloku little-endian bez zarovnání; při přetečení se
	// nastaví chyba a vrací se nuly
	class CReader
	{
	public:
		CReader(const uint8_t* pData, size_t nSize) : m_pData(pData), m_nSize(nSize), m_nPos(0), m_bError(false) {}

		bool Error() const { return m_bError; }
		size_t Remaining() const { return m_nSize - m_nPos; }

		const uint8_t* Bytes(size_t n)
		{
			if (m_bError || n > m_nSize - m_nPos)
			{
				m_bError = true;
				return nullptr;
			}
			const uint8_t* p = m_pData + m_nPos;
			m_nPos += n;
			return p;
		}

		uint8_t U8()
		{
			const uint8_t* p = Bytes(1);
			return p ? p[0] : 0;
		}
		uint16_t U16()
		{
			const uint8_t* p = Bytes(2);
			return p ? static_cast<uint16_t>(p[0] | p[1] << 8) : 0;
		}
		uint32_t U32()
		{
			const uint8_t* p = Bytes(4);
			return p ? static_cast<uint32_t>(p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24) : 0;
		}

		void U8s(uint8_t* p, size_t n)
		{
			const uint8_t* s = Bytes(n);
			if (s)
				memcpy(p, s, n);
		}
		void I8s(int8_t* p, size_t n)
		{
			for (size_t i = 0; i < n; ++i)
				p[i] = static_cast<int8_t>(U8());
		}
		void U16s(uint16_t* p, size_t n)
		{
			for (size_t i = 0; i < n; ++i)
				p[i] = U16();
		}
		void I16s(int16_t* p, size_t n)
		{
			for (size_t i = 0; i < n; ++i)
				p[i] = static_cast<int16_t>(U16());
			m_nValues += n;
		}
		void I32s(int32_t* p, size_t n)
		{
			for (size_t i = 0; i < n; ++i)
				p[i] = static_cast<int32_t>(U32());
			m_nValues += n;
		}
		void F32s(float* p, size_t n)
		{
			for (size_t i = 0; i < n; ++i)
			{
				const uint32_t v = U32();
				memcpy(&p[i], &v, sizeof(float));
			}
			m_nValues += n;
		}

		// Počet skalárů přečtených přes I16s/I32s/F32s (efektové tabulky)
		unsigned m_nValues = 0;

	private:
		const uint8_t* m_pData;
		size_t m_nSize;
		size_t m_nPos;
		bool m_bError;
	};

	// m1::FxTables pole po poli – stejné pořadí jako write_fx() v m1_make_sd.py
	void ReadFx(CReader& R, m1::FxTables& T)
	{
		for (m1::FxRevType& v : T.rev)
		{
			R.F32s(v.g, 4);
			R.F32s(v.comb_out, 8);
			R.I16s(v.ap_d, 4);
			R.I16s(v.comb_d, 4);
			R.I16s(v.tap_l, 4);
			R.I16s(v.tap_r, 4);
			R.F32s(&v.g_in, 1);
			R.F32s(&v.fb[0][0], 4 * 98);
			R.F32s(&v.damp[0][0], 4 * 100);
			R.I16s(&v.base_ap, 1);
			R.I16s(&v.base_erl, 1);
			R.I16s(&v.base_err, 1);
			R.I16s(&v.base_erc, 1);
			R.F32s(v.er_scale, 3);
		}
		R.F32s(T.dly_a, 100);
		R.F32s(T.dly_b, 100);
		R.F32s(T.wt, 0x102 + 130);
		R.F32s(T.wt2, 130);
		R.I32s(T.lfo_inc, 217);
		for (m1::FxErType& e : T.er)
		{
			R.F32s(e.g, 4);
			R.F32s(e.tg, 25);
		}
		R.F32s(T.er_T, 25);
		R.F32s(T.er_A, 4);
		R.F32s(&T.trem_k, 1);
		R.F32s(&T.exc_k, 1);

		m1::FxRotary& r = T.rot;
		float* const pRotF[] = {&r.c20, &r.c24, &r.c28, &r.c2c, &r.c30, &r.c38, &r.c40, &r.c44};
		for (float* p : pRotF)
			R.F32s(p, 1);
		int16_t* const pRotI[] = {&r.h_fb_tap, &r.h_w, &r.h_fix, &r.h_base, &r.d_w, &r.d_base};
		for (int16_t* p : pRotI)
			R.I16s(p, 1);
		R.I16s(r.micL, 5);
		R.I16s(r.micR, 5);
		R.F32s(&r.g120, 1);
		R.F32s(&r.g124, 1);
		R.F32s(&r.g130, 1);
		R.F32s(&r.g134, 1);
		R.I16s(r.accel, 2);
		R.I16s(r.slow, 21);
		R.I16s(r.fast, 21);
		R.F32s(r.depth_k, 4);

		R.F32s(T.sym.mix2, 3);
		R.I16s(T.sym.baseL, 3);
		R.I16s(T.sym.baseR, 3);
		R.I16s(T.sym.inc, 2);
		R.I16s(T.sym.off, 3);

		for (m1::FxComboRev& c : T.crev)
		{
			R.F32s(c.g, 3);
			R.F32s(c.ger, 2);
			R.F32s(c.cout, 4);
			R.I16s(c.ap_d, 3);
			R.I16s(c.comb_d, 4);
			R.I16s(c.comb_tap, 4);
			R.F32s(c.eq, 6);
			R.F32s(&c.g_in, 1);
			R.F32s(&c.fb[0][0], 4 * 98);
			R.F32s(&c.damp[0][0], 4 * 100);
			R.I16s(&c.base_ap, 1);
			R.I16s(&c.base_b, 1);
			R.I16s(&c.base_c, 1);
		}

		R.F32s(T.cer.g, 4);
		R.F32s(T.cer.tg, 25);
		R.F32s(T.cer.T, 25);
		R.F32s(T.cer.A, 4);
		R.F32s(&T.cer.g_in, 1);

		R.I16s(T.eq_k, 5);
		R.I16s(T.eq_gain, 13);
	}
}

CM1Rom::CM1Rom()
	: m_pPcm(nullptr),
	  m_Multisounds{},
	  m_pSplits(nullptr),
	  m_nSplits(0),
	  m_pDrums(nullptr),
	  m_nDrums(0),
	  m_pFx(nullptr),
	  m_nFxValues(0)
{
}

CM1Rom::~CM1Rom()
{
	Free();
}

void CM1Rom::Free()
{
	delete[] m_pPcm;
	delete[] m_pSplits;
	delete[] m_pDrums;
	delete m_pFx;
	m_pPcm = nullptr;
	m_pSplits = nullptr;
	m_pDrums = nullptr;
	m_pFx = nullptr;
	m_nSplits = m_nDrums = 0;
}

const char* CM1Rom::Load(const uint8_t* pData, size_t nSize)
{
	Free();
	CReader R(pData, nSize);

	const uint8_t* pMagic = R.Bytes(8);
	if (!pMagic || memcmp(pMagic, "ACRM1ROM", 8) != 0)
		return "Not an m1rom.bin file";
	if (R.U32() != FileVersion)
		return "Wrong m1rom.bin version";
	m_nSplits = R.U32();
	m_nDrums = R.U32();
	// M1 má 100 multisamplů po nejvýš ~30 zónách a 44 bicích zvuků
	if (m_nSplits == 0 || m_nSplits > 4096 || m_nDrums > 256)
		return "Bad m1rom.bin header";

	m_pPcm = new (std::nothrow) int16_t[PcmWords];
	m_pSplits = new (std::nothrow) m1::Split[m_nSplits];
	m_pDrums = new (std::nothrow) m1::DrumSound[m_nDrums + 1];
	m_pFx = new (std::nothrow) m1::FxTables;
	if (!m_pPcm || !m_pSplits || !m_pDrums || !m_pFx)
	{
		Free();
		return "Out of memory";
	}

	for (uint32_t i = 0; i < PcmWords; ++i)
		m_pPcm[i] = static_cast<int16_t>(R.U16());

	for (m1::Multisound& m : m_Multisounds)
	{
		m.first = R.U16();
		m.count = R.U8();
		m.dwgs = R.U8();
		R.U8s(reinterpret_cast<uint8_t*>(m.name), sizeof(m.name));
		m.name[sizeof(m.name) - 1] = '\0';
	}
	for (unsigned i = 0; i < m_nSplits; ++i)
	{
		m1::Split& s = m_pSplits[i];
		s.start = R.U32();
		s.loop = R.U32();
		s.end = R.U32();
		s.tune128 = static_cast<int16_t>(R.U16());
		s.top = R.U8();
		s.pan = R.U8();
		s.root = R.U8();
		s.flags = R.U8();
		s.tune = static_cast<int8_t>(R.U8());
		s.level = static_cast<int8_t>(R.U8());
		s.cutoff = static_cast<int8_t>(R.U8());
		s.decay = static_cast<int8_t>(R.U8());
	}
	for (unsigned i = 0; i <= m_nDrums; ++i)
	{
		m1::DrumSound& d = m_pDrums[i];
		d.start = R.U32();
		d.loop = R.U32();
		d.end = R.U32();
		d.tune128 = static_cast<int16_t>(R.U16());
		d.flags = R.U8();
	}

	R.U8s(m_Kernel, sizeof(m_Kernel));
	R.U16s(m_Vdf1k, 4096);
	R.U16s(m_Vdf2k, 4096);
	for (unsigned i = 0; i < 4096; ++i)
		m_Vdf1t0[i] = static_cast<int16_t>(R.U16());
	for (unsigned i = 0; i < 4096; ++i)
		m_Vdf2t0[i] = static_cast<int16_t>(R.U16());
	R.U16s(m_EgRise, 256);
	R.U16s(m_EgFall, 256);
	R.U16s(m_VelCurve, 256);
	R.U16s(m_MgFreq, 100);
	R.U16s(m_MgDelay, 100);
	R.U16s(m_MgIntP, 100);
	R.U16s(m_MgIntF, 100);
	R.U16s(m_PitchS, 153);
	R.U16s(m_PitchF, 128);
	R.U16s(m_PanReg, 14);
	R.U16s(m_Pan101, 101);
	R.U16s(m_DelayStart, 100);
	R.I8s(m_Scale, 12);

	R.m_nValues = 0;
	ReadFx(R, *m_pFx);
	m_nFxValues = R.m_nValues;

	R.U8s(m_FactoryMemory, MemorySize);

	const uint8_t* pTrailer = R.Bytes(8);
	if (R.Error() || !pTrailer || memcmp(pTrailer, "M1ROMEND", 8) != 0 || R.Remaining() != 0)
	{
		Free();
		return "Bad m1rom.bin layout";
	}

	// Adresy zón a bicích musí ležet v PCM (engine čte bez kontroly)
	for (unsigned i = 0; i < m_nSplits; ++i)
		if (m_pSplits[i].end >= PcmWords || m_pSplits[i].start > m_pSplits[i].end)
		{
			Free();
			return "Bad multisound table";
		}
	for (const m1::Multisound& m : m_Multisounds)
		if (m.first + m.count > m_nSplits)
		{
			Free();
			return "Bad multisound table";
		}
	for (unsigned i = 1; i <= m_nDrums; ++i)
		if (m_pDrums[i].end >= PcmWords || m_pDrums[i].start > m_pDrums[i].end)
		{
			Free();
			return "Bad drum table";
		}

	return nullptr;
}

m1::RomTables CM1Rom::GetTables() const
{
	m1::RomTables T{};
	T.pcm = m_pPcm;
	T.pcmWords = PcmWords;
	T.ms = m_Multisounds;
	T.splits = m_pSplits;
	T.drums = m_pDrums;
	T.nDrums = static_cast<int>(m_nDrums);
	T.kernel = m_Kernel;
	T.vdf1k = m_Vdf1k;
	T.vdf2k = m_Vdf2k;
	T.vdf1t0 = m_Vdf1t0;
	T.vdf2t0 = m_Vdf2t0;
	T.egRise = m_EgRise;
	T.egFall = m_EgFall;
	T.velCurve = m_VelCurve;
	T.mgFreq = m_MgFreq;
	T.mgDelay = m_MgDelay;
	T.mgIntP = m_MgIntP;
	T.mgIntF = m_MgIntF;
	T.pitchS = m_PitchS;
	T.pitchF = m_PitchF;
	T.panReg = m_PanReg;
	T.pan101 = m_Pan101;
	T.delayStart = m_DelayStart;
	T.fx = m_pFx;
	T.scale = m_Scale;
	return T;
}

size_t CM1Rom::GetRamSize() const
{
	return sizeof(*this) + PcmWords * sizeof(int16_t) + m_nSplits * sizeof(m1::Split) +
	       (m_nDrums + 1) * sizeof(m1::DrumSound) + sizeof(m1::FxTables);
}
