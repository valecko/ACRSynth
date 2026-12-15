//
// ensoniqcore.cpp
//
// ACRSynth: engine Ensoniq – stroj VFX / VFX-SD / SD-1 / SD-1 32 podle MAME
// src/mame/ensoniq/esq5505.cpp (paměťová mapa, přerušení, výstupní port DUARTu,
// analogové vstupy, pumpa OTIS → ESP) a esqpanel.cpp / esqvfd.cpp (panel a VFD),
// viz include/synth/ensoniq/ensoniqcore.h.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/ensoniq/ensoniqcore.h"

#include <math.h>
#include <string.h>
#ifdef ENSONIQ_TRACE
#include <stdio.h>
#endif

#include <new>

#include "synth/ensoniq/esqemu.h"

#include "ensm68k_config.h"
#include "m68k.h"

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double KaiserBeta = 8.0;
	constexpr double CutoffFactor = 0.45;
	constexpr float DCPole = 0.9995f;
	constexpr float SampleScale = 1.0f / 32768.0f;

	// Náběh firmwaru: nejvýš 10 s emulovaného času do zapnutí příjmu MIDI
	constexpr unsigned BootLimitMillis = 10000;
	// Po zapnutí MIDI ještě chvíli běží (dokončení inicializace, VFD)
	constexpr unsigned BootSettleMillis = 1000;
	// Atributy znaků VFD (esqvfd: AT_BLINK, AT_UNDERLINE)
	constexpr uint8_t AttrUnderline = 0x02;
	constexpr uint8_t AttrBlink = 0x04;
	// Tlačítko pro "PRESS ANY KEY" (62 = Increment na VFX panelu) a doba reinicializace
	constexpr uint8_t ReinitButton = 62;
	constexpr unsigned ReinitMillis = 3000;
	// Čtení názvů programů z VFD: krok, doba klidu displeje a nejdelší čekání na banku
	constexpr unsigned ScanStepMillis = 20;
	constexpr unsigned ScanStableMillis = 300;
	constexpr unsigned ScanMaxMillis = 4000;

	constexpr unsigned QueueSize = 4096; // fronta MIDI bajtů (mocnina 2)
	constexpr unsigned PanelQueueSize = 256;

	constexpr double MIDIByteSeconds = 320e-6;          // 10 bitů při 31 250 Bd
	constexpr double PanelByteSeconds = 11.0 / 62500.0; // 8N2 při 62 500 Bd

	double BesselI0(double x)
	{
		double nSum = 1.0, nTerm = 1.0;
		const double y = x * x / 4.0;
		for (int k = 1; k < 50; ++k)
		{
			nTerm *= y / (static_cast<double>(k) * k);
			nSum += nTerm;
			if (nTerm < 1e-12 * nSum)
				break;
		}
		return nSum;
	}

	struct TModelInfo
	{
		const char* pName;
		const char* pDir;
		double nClock;        // CPU = OTIS = ESP
		uint32_t nDUARTClock;
		uint32_t nLowerEnd;   // konec dolní oblasti (ROM/RAM podle FC)
		uint32_t nROMEnd;     // konec firmwaru od 0xC00000
		bool bSD;             // disketa, sekvencer, banka 1 (SD-1)
	};

	const TModelInfo ModelInfo[CEnsoniqCore::ModelCount] = {
		{"VFX",     "vfx",   10000000.0,       5000000, 0x8000,  0x20000, false},
		{"VFX-SD",  "vfxsd", 10000000.0,       5000000, 0x10000, 0x40000, false},
		{"SD-1",    "sd1",   10000000.0,       5000000, 0x10000, 0x40000, true},
		{"SD-1 32", "sd132", 30476180.0 / 2.0, 4000000, 0x10000, 0x40000, true},
	};

	// ROM_START v esq5505.cpp (VFX: 2.30 je v aktualizaci MAME 0.287)
	const CEnsoniqCore::TRomNames RomNames[CEnsoniqCore::ModelCount] = {
		{{"vfx230-high.bin", "vfx210b-high.bin"}, {"vfx230-low.bin", "vfx210b-low.bin"},
		 "u14.bin", "u15.bin", "u16.bin", nullptr, nullptr},
		{{"vfxsd_200_upper.bin", "vfxsd_133_upper.bin"}, {"vfxsd_200_lower.bin", "vfxsd_133_lower.bin"},
		 "u57.bin", "u58.bin", "u60.bin", nullptr, nullptr},
		{{"sd1_21_300b_upper.bin", nullptr}, {"sd1_21_300b_lower.bin", nullptr},
		 "u34.bin", "u35.bin", "u36.bin", "u38.bin", "u37.bin"},
		{{"sd1_410_hi.bin", "sd1_32_402_hi.bin"}, {"sd1_410_lo.bin", "sd1_32_402_lo.bin"},
		 "u34.bin", "u35.bin", "u36.bin", "u38.bin", "u37.bin"},
	};
}

const CEnsoniqCore::TRomNames& CEnsoniqCore::GetRomNames(TModel Model)
{
	return RomNames[Model < ModelCount ? Model : ModelVFX];
}

namespace EnsoniqEmu
{

// Celý stroj (globální kvůli Musashi: callbacky paměti nemají kontext)
struct TMachine
{
	CEnsoniqCore::TModel Model;
	const TModelInfo* pInfo;
	bool bFloppy;   // VFX-SD a SD-1 mají WD1772 a sekvencer

	uint8_t* pOSROM;    // 0x40000 bajtů, big-endian
	uint8_t* pOSRAM;    // 0x10000 bajtů
	uint8_t* pSeqRAM;   // 0x50000 bajtů (VFX-SD / SD-1)
	uint16_t* pWave0;   // banka 0: 0x100000 slov
	uint16_t* pWave1;   // banka 1: 0x100000 slov (jen SD-1)

	es5505_device Otis;
	es5510_device Esp;
	duart_device Duart;

	unsigned nFC;
	uint8_t nDuartIO;
	bool bOtisIRQ;
	bool bFloppyActive;
	bool bESPHalted;
	int nIRQLevel;
	uint16_t AnalogValues[8];

	// Fronty do DUARTu
	uint8_t MIDIQueue[QueueSize];
	unsigned nMIDIRead, nMIDIWrite;
	double nMIDINext;   // čas (cykly CPU), kdy smí přijít další bajt
	uint8_t PanelQueue[PanelQueueSize];
	unsigned nPanelRead, nPanelWrite;
	double nPanelNext;

	// Panel: stav příjmu příkazů z desky
	bool bExpectCalibration;
	bool bExpectLight;
	// VFD 2×40
	char Display[2][CEnsoniqCore::DisplayCols + 1];
	uint8_t Attr[2][CEnsoniqCore::DisplayCols]; // AttrBlink | AttrUnderline
	int nCursX, nCursY, nSavedX, nSavedY;
	uint8_t nCurAttr;

	double nCycleDebt;  // zbytek / přesah cyklů CPU
	uint64_t nTotalCycles;
	unsigned nUnmapped;
	uint32_t nLastUnmapped;

	TMachine()
		: Model(CEnsoniqCore::ModelVFX), pInfo(&ModelInfo[0]), bFloppy(false),
		  pOSROM(nullptr), pOSRAM(nullptr), pSeqRAM(nullptr), pWave0(nullptr), pWave1(nullptr),
		  nFC(0), nDuartIO(0), bOtisIRQ(false), bFloppyActive(false), bESPHalted(true), nIRQLevel(0),
		  nMIDIRead(0), nMIDIWrite(0), nMIDINext(0.0),
		  nPanelRead(0), nPanelWrite(0), nPanelNext(0.0),
		  bExpectCalibration(false), bExpectLight(false),
		  nCursX(0), nCursY(0), nSavedX(0), nSavedY(0), nCurAttr(0),
		  nCycleDebt(0.0), nTotalCycles(0), nUnmapped(0), nLastUnmapped(0)
	{
		memset(AnalogValues, 0, sizeof(AnalogValues));
		ClearDisplay();
	}

	~TMachine()
	{
		delete[] pOSROM;
		delete[] pOSRAM;
		delete[] pSeqRAM;
		delete[] pWave0;
		delete[] pWave1;
	}

	void ClearDisplay()
	{
		for (int r = 0; r < 2; ++r)
		{
			memset(Display[r], ' ', CEnsoniqCore::DisplayCols);
			Display[r][CEnsoniqCore::DisplayCols] = '\0';
		}
		memset(Attr, 0, sizeof(Attr));
		nCursX = nCursY = 0;
		nCurAttr = 0;
	}

	// --- panel -------------------------------------------------------------

	bool PanelQueueByte(uint8_t nByte)
	{
		const unsigned nNext = (nPanelWrite + 1) % PanelQueueSize;
		if (nNext == nPanelRead)
			return false;
		PanelQueue[nPanelWrite] = nByte;
		nPanelWrite = nNext;
		return true;
	}

	void CursorRight()
	{
		if (++nCursX >= static_cast<int>(CEnsoniqCore::DisplayCols))
		{
			nCursX = 0;
			nCursY ^= 1;
		}
	}

	void CursorLeft()
	{
		if (--nCursX < 0)
		{
			nCursX = CEnsoniqCore::DisplayCols - 1;
			nCursY ^= 1;
		}
	}

	// esq2x40_device::write_char (příkazy VFX / SD-1)
	void VFDWrite(uint8_t nData)
	{
		if (nData >= 0x80 && nData < 0xd0)
		{
			nCursY = ((nData & 0x7f) >= 40) ? 1 : 0;
			nCursX = (nData & 0x7f) % 40;
		}
		else if (nData >= 0xd0)
		{
			switch (nData)
			{
			case 0xd0: nCurAttr |= AttrBlink; break;
			case 0xd1:
			case 0xe8: nCurAttr = 0; break;
			case 0xd2: nCurAttr |= AttrBlink | AttrUnderline; break;
			case 0xd3: nCurAttr |= AttrUnderline; break;
			case 0xd4: CursorRight(); break;
			case 0xd5: CursorLeft(); break;
			case 0xd6:
			case 0xfd: ClearDisplay(); break;
			case 0xd9: Attr[nCursY][nCursX] |= AttrUnderline; break;
			case 0xdb: Attr[nCursY][nCursX] &= ~AttrUnderline; break;
			case 0xf5: nSavedX = nCursX; nSavedY = nCursY; nCurAttr = 0; break;
			case 0xf6: nCursX = nSavedX; nCursY = nSavedY; nCurAttr = Attr[nCursY][nCursX]; break;
			default: break;
			}
		}
		else if (nData >= 0x20 && nData <= 0x5f)
		{
			Display[nCursY][nCursX] = static_cast<char>(nData);
			Attr[nCursY][nCursX] = nCurAttr;
			CursorRight();
		}
	}

	// esqpanel_device::rcv_complete: bajt z desky do panelu
	void PanelReceive(uint8_t nData)
	{
		if (bExpectCalibration)
		{
			if (nData == 0xfd) // požadavek kalibrace
				PanelQueueByte(0xff); // "kalibrace OK"
			bExpectCalibration = false;
		}
		else if (bExpectLight)
			bExpectLight = false; // stav kontrolky (neukazuje se)
		else if (nData == 0xfb)
			bExpectCalibration = true;
		else if (nData == 0xff)
			bExpectLight = true;
		else
			VFDWrite(nData);
	}

	// --- přerušení ---------------------------------------------------------

	void UpdateIRQ()
	{
		// IRQ1 = OTIS nebo výměna diskety (disketa aktivní, žádná vložená), IRQ3 = DUART
		const bool bDocIRQ = bOtisIRQ || (bFloppy && bFloppyActive);
		const int nLevel = Duart.irq() ? 3 : (bDocIRQ ? 1 : 0);
		if (nLevel != nIRQLevel)
		{
			nIRQLevel = nLevel;
			m68k_set_irq(static_cast<unsigned>(nLevel));
		}
	}

	// --- paměť -------------------------------------------------------------

	void Unmapped(uint32_t nAddress)
	{
		nUnmapped++;
		nLastUnmapped = nAddress;
	}

	uint16_t Read16(uint32_t a)
	{
		a &= 0xfffffe;
		if (a < pInfo->nLowerEnd)
		{
			// lower_r: supervisor program = ROM, jinak RAM (zrcadlo osram)
			const uint32_t b = a & 0xffff;
			const uint8_t* p = (nFC == 6) ? pOSROM : pOSRAM;
			return static_cast<uint16_t>((p[b] << 8) | p[b + 1]);
		}
		if (a >= 0xff0000)
		{
			const uint32_t b = a & 0xffff;
			return static_cast<uint16_t>((pOSRAM[b] << 8) | pOSRAM[b + 1]);
		}
		if (a >= 0xc00000 && a < 0xc00000 + pInfo->nROMEnd)
		{
			const uint32_t b = a - 0xc00000;
			return static_cast<uint16_t>((pOSROM[b] << 8) | pOSROM[b + 1]);
		}
		// Po přístupu k OTIS / DUART se linka IRQ obnoví hned (čtení ISR nebo stop
		// čítače příznak smaže; se starou úrovní by CPU po RTE znovu vstoupilo do
		// obsluhy s prázdným ISR a firmware skončí "SYSTEM ERROR 145")
		if (a >= 0x200000 && a < 0x200020)
		{
			const uint16_t v = Otis.read((a >> 1) & 0x0f);
			UpdateIRQ();
			return v;
		}
		if (a >= 0x260000 && a < 0x260200)
			return Esp.host_r((a - 0x260000) >> 1);
		if (a >= 0x280000 && a < 0x280020)
		{
			const uint16_t v = Duart.read((a >> 1) & 0x0f);
			UpdateIRQ();
			return v;
		}
		if (a >= 0x2e0000 && a < 0x300000)
			return 0x00ff; // cartridge: žádná není (vfxcart vrací 0xff)
		if (pInfo->nLowerEnd > 0x8000)
		{
			if (a >= 0x2c0000 && a < 0x2c0008)
				return 0x0000; // WD1772 bez diskety: stav 0 (nečinný)
			if (a >= 0x330000 && a < 0x380000)
			{
				const uint32_t b = a - 0x330000;
				return static_cast<uint16_t>((pSeqRAM[b] << 8) | pSeqRAM[b + 1]);
			}
		}
		Unmapped(a);
		return 0;
	}

	uint8_t Read8(uint32_t a)
	{
		a &= 0xffffff;
		const uint16_t w = Read16(a);
		return (a & 1) ? static_cast<uint8_t>(w) : static_cast<uint8_t>(w >> 8);
	}

	void Write16(uint32_t a, uint16_t nData, uint16_t nMask)
	{
		a &= 0xfffffe;
		uint8_t* p = nullptr;
		uint32_t b = 0;

		if (a < pInfo->nLowerEnd)
		{
			// lower_w: dolních 16 kB slov v režimu supervisor program je ROM
			if (a < 0x8000 && nFC == 6)
				return;
			p = pOSRAM;
			b = a & 0xffff;
		}
		else if (a >= 0xff0000)
		{
			p = pOSRAM;
			b = a & 0xffff;
		}
		else if (a >= 0xc00000 && a < 0xc00000 + pInfo->nROMEnd)
			return;
		else if (a >= 0x200000 && a < 0x200020)
		{
			Otis.write((a >> 1) & 0x0f, nData, nMask);
			UpdateIRQ();
			return;
		}
		else if (a >= 0x260000 && a < 0x260200)
		{
			if (nMask & 0x00ff)
				Esp.host_w((a - 0x260000) >> 1, static_cast<uint8_t>(nData));
			return;
		}
		else if (a >= 0x280000 && a < 0x280020)
		{
			if (nMask & 0x00ff)
			{
				Duart.write((a >> 1) & 0x0f, static_cast<uint8_t>(nData));
				UpdateIRQ();
			}
			return;
		}
		else if (a >= 0x2e0000 && a < 0x300000)
			return;
		else if (pInfo->nLowerEnd > 0x8000 && a >= 0x2c0000 && a < 0x2c0008)
			return;
		else if (pInfo->nLowerEnd > 0x8000 && a >= 0x330000 && a < 0x380000)
		{
			p = pSeqRAM;
			b = a - 0x330000;
		}
		else
		{
			Unmapped(a);
			return;
		}

		if (nMask & 0xff00)
			p[b] = static_cast<uint8_t>(nData >> 8);
		if (nMask & 0x00ff)
			p[b + 1] = static_cast<uint8_t>(nData);
	}

	// --- běh ---------------------------------------------------------------

	// Jeden nativní vzorek: CPU, DUART a fronty, OTIS, pumpa (ESP). Výsledek L/P ±32768.
	void Tick(bool bEffects, int32_t* pOut)
	{
		const double nCycles = 16.0 * Otis.active_voices();

		nCycleDebt += nCycles;
		if (nCycleDebt >= 1.0)
		{
			const int nRun = m68k_execute(static_cast<int>(nCycleDebt));
			nCycleDebt -= nRun;
			nTotalCycles += static_cast<uint64_t>(nRun);
		}

		Duart.advance(nCycles);
		const double nNow = Duart.now();
		const double nClock = pInfo->nClock;

		// MIDI do kanálu A (bajt nejdřív po 320 µs; při plném FIFO počká)
		if (nMIDIRead != nMIDIWrite && nNow >= nMIDINext && Duart.rx_can_accept(0))
		{
			Duart.rx_byte(0, MIDIQueue[nMIDIRead]);
			nMIDIRead = (nMIDIRead + 1) & (QueueSize - 1);
			nMIDINext = nNow + MIDIByteSeconds * nClock;
		}
		// Panel do kanálu B
		if (nPanelRead != nPanelWrite && nNow >= nPanelNext && Duart.rx_can_accept(1))
		{
#ifdef ENSONIQ_TRACE
			printf("[%.4f] rxB %02x\n", nTotalCycles / nClock, PanelQueue[nPanelRead]);
#endif
			Duart.rx_byte(1, PanelQueue[nPanelRead]);
			nPanelRead = (nPanelRead + 1) % PanelQueueSize;
			nPanelNext = nNow + PanelByteSeconds * nClock;
		}

		int32_t Ch[8];
		Otis.generate_sample(Ch);
		UpdateIRQ();
#ifdef ENSONIQ_TRACE
		static uint64_t s_nNextTrace = 0;
		if (nTotalCycles >= s_nNextTrace)
		{
			s_nNextTrace = nTotalCycles + static_cast<uint64_t>(nClock / 10);
			printf("[%.4f] pc=%06x sr=%04x irq=%d otis=%d duart=%d fdc=%d esphalt=%d\n", nTotalCycles / nClock,
			       m68k_get_reg(nullptr, M68K_REG_PC), m68k_get_reg(nullptr, M68K_REG_SR), nIRQLevel, bOtisIRQ,
			       Duart.irq(), bFloppyActive, bESPHalted);
			const unsigned nSP = m68k_get_reg(nullptr, M68K_REG_SP);
			printf("        d0=%08x sp=%06x:", m68k_get_reg(nullptr, M68K_REG_D0), nSP);
			for (unsigned i = 0; i < 24; i += 2)
				printf(" %04x", Read16(nSP + i));
			printf("\n");
		}
#endif

		// esq_5505_5510_pump_device: kanály 2–7 do sériových vstupů ESP (÷16 = 16 bitů)
		int32_t Ser[6];
		for (int i = 0; i < 6; ++i)
		{
			int32_t v = Ch[2 + i] / 16;
			v = v > 32767 ? 32767 : (v < -32768 ? -32768 : v);
			Ser[i] = v;
		}

		if (bEffects)
		{
			for (int i = 0; i < 6; ++i)
				Esp.ser_w(i, static_cast<int16_t>(Ser[i]));
			if (!bESPHalted)
				Esp.run_once();
			pOut[0] = Esp.ser_r(6);
			pOut[1] = Esp.ser_r(7);
		}
		else
		{
			// bez ESP: součet kanálů jako PUMP_FAKE_ESP_PROCESSING
			pOut[0] = Ser[0] + Ser[2] + Ser[4];
			pOut[1] = Ser[1] + Ser[3] + Ser[5];
		}
	}
};

TMachine* s_pMachine = nullptr;

// --- callbacky čipů --------------------------------------------------------

static uint16_t AnalogRead(void* pParam)
{
	TMachine* m = static_cast<TMachine*>(pParam);
	return m->AnalogValues[m->nDuartIO & 7];
}

static void OtisIRQ(void* pParam, int nState)
{
	static_cast<TMachine*>(pParam)->bOtisIRQ = nState != 0;
}

static void DuartTx(void* pParam, int nChannel, uint8_t nData)
{
	TMachine* m = static_cast<TMachine*>(pParam);
#ifdef ENSONIQ_TRACE
	printf("[%.4f] tx%c %02x pc=%06x\n", m->nTotalCycles / m->pInfo->nClock, 'A' + nChannel, nData,
	       m68k_get_reg(nullptr, M68K_REG_PC));
#endif
	if (nChannel == 1)
		m->PanelReceive(nData);
	// kanál A = MIDI OUT (nepoužívá se)
}

static void DuartOutport(void* pParam, uint8_t nData)
{
	TMachine* m = static_cast<TMachine*>(pParam);
	// bity 0–2 výběr analogového vstupu, bit 4 DSEL (disketa), bit 6 ESPHALT
	m->nDuartIO = nData;
	m->bESPHalted = (nData & 0x40) != 0;
	m->bFloppyActive = (nData & 0x10) != 0;
}

} // namespace EnsoniqEmu

using EnsoniqEmu::s_pMachine;

// --- Musashi (C linkage, přejmenováno v ensm68k_config.h) ------------------

extern "C" {

void ens_m68k_set_fc(unsigned int fc)
{
	if (s_pMachine)
		s_pMachine->nFC = fc;
}

int ens_m68k_int_ack(int level)
{
	// cpu_space_map: úroveň 3 = vektor z DUARTu, ostatní autovektor
	if (level == 3 && s_pMachine)
		return s_pMachine->Duart.irq_vector();
	return static_cast<int>(M68K_INT_ACK_AUTOVECTOR);
}

unsigned int m68k_read_memory_8(unsigned int address)
{
	return s_pMachine ? s_pMachine->Read8(address) : 0;
}

unsigned int m68k_read_memory_16(unsigned int address)
{
	return s_pMachine ? s_pMachine->Read16(address) : 0;
}

unsigned int m68k_read_memory_32(unsigned int address)
{
	if (!s_pMachine)
		return 0;
	return (static_cast<unsigned>(s_pMachine->Read16(address)) << 16) | s_pMachine->Read16(address + 2);
}

void m68k_write_memory_8(unsigned int address, unsigned int value)
{
	if (s_pMachine)
		s_pMachine->Write16(address, static_cast<uint16_t>((value & 0xff) * 0x0101), (address & 1) ? 0x00ff : 0xff00);
}

void m68k_write_memory_16(unsigned int address, unsigned int value)
{
	if (s_pMachine)
		s_pMachine->Write16(address, static_cast<uint16_t>(value), 0xffff);
}

void m68k_write_memory_32(unsigned int address, unsigned int value)
{
	if (s_pMachine)
	{
		s_pMachine->Write16(address, static_cast<uint16_t>(value >> 16), 0xffff);
		s_pMachine->Write16(address + 2, static_cast<uint16_t>(value), 0xffff);
	}
}

unsigned int m68k_read_disassembler_8(unsigned int address) { return m68k_read_memory_8(address); }
unsigned int m68k_read_disassembler_16(unsigned int address) { return m68k_read_memory_16(address); }
unsigned int m68k_read_disassembler_32(unsigned int address) { return m68k_read_memory_32(address); }

} // extern "C"

// --- CEnsoniqCore ----------------------------------------------------------

CEnsoniqCore::CEnsoniqCore(unsigned nSampleRate)
	: m_nSampleRate(nSampleRate ? nSampleRate : 48000),
	  m_Model(ModelVFX),
	  m_pMachine(nullptr),
	  m_nBootMillis(0),
	  m_bEffects(true)
{
	memset(m_PresetNames, 0, sizeof(m_PresetNames));
	InitResampler(10000000.0 / 336.0);
}

CEnsoniqCore::~CEnsoniqCore()
{
	if (m_pMachine && s_pMachine == m_pMachine)
		s_pMachine = nullptr;
	delete m_pMachine;
}

const char* CEnsoniqCore::GetModelName(TModel Model)
{
	return Model < ModelCount ? ModelInfo[Model].pName : "";
}

const char* CEnsoniqCore::GetModelDir(TModel Model)
{
	return Model < ModelCount ? ModelInfo[Model].pDir : "";
}

uint32_t CEnsoniqCore::CRC32(const uint8_t* pData, size_t nSize)
{
	uint32_t nCRC = 0xFFFFFFFF;
	for (size_t i = 0; i < nSize; ++i)
	{
		nCRC ^= pData[i];
		for (int b = 0; b < 8; ++b)
			nCRC = (nCRC >> 1) ^ (0xEDB88320 & (0U - (nCRC & 1)));
	}
	return ~nCRC;
}

bool CEnsoniqCore::Start(TModel Model, const TRoms& Roms)
{
	using EnsoniqEmu::TMachine;

	if (m_pMachine)
	{
		if (s_pMachine == m_pMachine)
			s_pMachine = nullptr;
		delete m_pMachine;
		m_pMachine = nullptr;
	}
	m_nBootMillis = 0;

	if (Model >= ModelCount || s_pMachine)
		return false;

	const TModelInfo& Info = ModelInfo[Model];
	const bool bBank1 = Info.bSD;

	// Firmware: horní soubor sudé bajty, dolní liché (ROM_LOAD16_BYTE)
	if (!Roms.pOSHigh || !Roms.pOSLow || Roms.nOSHighSize == 0 || Roms.nOSLowSize == 0 ||
	    Roms.nOSHighSize * 2 > 0x40000 || Roms.nOSLowSize * 2 > 0x40000)
		return false;
	if (!Roms.pWave0 || !Roms.pWave1 || !Roms.pNibbles)
		return false;
	if (bBank1 && (!Roms.pWave2A || !Roms.pWave2B))
		return false;

	TMachine* m = new (std::nothrow) TMachine;
	if (!m)
		return false;
	m->Model = Model;
	m->pInfo = &Info;
	m->bFloppy = Model != ModelVFX;
	m->pOSROM = new (std::nothrow) uint8_t[0x40000];
	m->pOSRAM = new (std::nothrow) uint8_t[0x10000];
	m->pSeqRAM = new (std::nothrow) uint8_t[0x50000];
	m->pWave0 = new (std::nothrow) uint16_t[0x100000];
	if (bBank1)
		m->pWave1 = new (std::nothrow) uint16_t[0x100000];
	if (!m->pOSROM || !m->pOSRAM || !m->pSeqRAM || !m->pWave0 || (bBank1 && !m->pWave1) || !m->Esp.start())
	{
		delete m;
		return false;
	}

	memset(m->pOSROM, 0, 0x40000);
	for (size_t i = 0; i < Roms.nOSHighSize; ++i)
		m->pOSROM[2 * i] = Roms.pOSHigh[i];
	for (size_t i = 0; i < Roms.nOSLowSize; ++i)
		m->pOSROM[2 * i + 1] = Roms.pOSLow[i];
	memset(m->pOSRAM, 0, 0x10000);
	memset(m->pSeqRAM, 0, 0x50000);

	// init_denib: 12bitové vzorky = 8 bitů z u14/u15 + 4 bity z u16
	for (size_t i = 0; i < WaveSize; ++i)
	{
		m->pWave0[i] = static_cast<uint16_t>((Roms.pWave0[i] << 8) | ((Roms.pNibbles[i] & 0x0f) << 4));
		m->pWave0[WaveSize + i] = static_cast<uint16_t>((Roms.pWave1[i] << 8) | (Roms.pNibbles[i] & 0xf0));
	}
	// banka 1 (SD-1): ROM_LOAD16_WORD_SWAP, slova big-endian
	if (bBank1)
	{
		for (size_t i = 0; i < Wave2Size / 2; ++i)
		{
			m->pWave1[i] = static_cast<uint16_t>((Roms.pWave2A[2 * i] << 8) | Roms.pWave2A[2 * i + 1]);
			m->pWave1[Wave2Size / 2 + i] = static_cast<uint16_t>((Roms.pWave2B[2 * i] << 8) | Roms.pWave2B[2 * i + 1]);
		}
	}

	// machine_reset: výchozí analogové vstupy (10 bitů zarovnaných vlevo)
	m->AnalogValues[0] = 0x7fc0; // pitch bend uprostřed
	m->AnalogValues[1] = 0x0000; // patch select: nic
	m->AnalogValues[2] = 0xffc0; // mod wheel dole
	m->AnalogValues[3] = 0xccc0; // data entry
	m->AnalogValues[4] = 0xffc0; // pedál naplno
	m->AnalogValues[5] = 0xffc0; // hlasitost naplno
	m->AnalogValues[6] = 0x7fc0; // baterie
	m->AnalogValues[7] = 0x5540; // reference baterie

	m->Otis.start(static_cast<uint32_t>(Info.nClock), m->pWave0, 0x100000, m->pWave1, bBank1 ? 0x100000 : 0);
	m->Otis.set_read_port(EnsoniqEmu::AnalogRead, m);
	m->Otis.set_irq(EnsoniqEmu::OtisIRQ, m);
	m->Esp.reset();

	m->Duart.start(Info.nClock, Info.nDUARTClock, 500000, 1000000);
	m->Duart.set_tx(EnsoniqEmu::DuartTx, m);
	m->Duart.set_outport(EnsoniqEmu::DuartOutport, m);
	m->Duart.reset(); // výstupní port 0xff: ESP stojí
	// IP0 = disketa připravená (ne), IP1 = cartridge (aktivní v 0: žádná)
	m->Duart.ip_w(1, 1);

	s_pMachine = m;
	m68k_init();
	m68k_set_cpu_type(M68K_CPU_TYPE_68000);
	m->nFC = 6;
	m68k_pulse_reset();

	// Náběh: firmware inicializuje OTIS / ESP, zobrazí uvítání a zapne příjem MIDI
	const double nLimit = Info.nClock * BootLimitMillis / 1000.0;
	int32_t Out[2];
	while (!m->Duart.rx_enabled(0) && m->nTotalCycles < nLimit)
		m->Tick(false, Out); // náběh bez ESP (rychlejší; firmware ESP nečte)
	if (!m->Duart.rx_enabled(0))
	{
		m_nBootMillis = static_cast<unsigned>(m->nTotalCycles * 1000.0 / Info.nClock);
		s_pMachine = nullptr;
		delete m;
		return false;
	}
	auto Settle = [&](unsigned nMillis)
	{
		const double nEnd = m->nTotalCycles + Info.nClock * nMillis / 1000.0;
		while (m->nTotalCycles < nEnd)
			m->Tick(false, Out); // náběh bez ESP (rychlejší; firmware ESP nečte)
	};
	Settle(BootSettleMillis);

	// Prázdná zálohovaná RAM: firmware hlásí "SYSTEM ERROR … REINITIALIZE / PRESS ANY
	// KEY TO CONTINUE" (jako MAME bez NVRAM). Stisk tlačítka spustí reinicializaci
	// (tovární programy), pak se čeká na její dokončení.
	m_pMachine = m;
	for (unsigned nTry = 0; nTry < 3 && strstr(m->Display[1], "PRESS ANY KEY"); ++nTry)
	{
		PressButton(ReinitButton);
		Settle(ReinitMillis);
	}

	// Čeká, až VFD ukáže obrazovku výběru programu banky nBank ("INTn") a 300 ms se
	// nezmění (překreslení jde po jednom bajtu za tik časovače); false = nedočkal se
	auto WaitBank = [&](unsigned nBank) -> bool
	{
		char Last[2][DisplayCols + 1];
		unsigned nStable = 0;
		for (unsigned t = 0; t < ScanMaxMillis; t += ScanStepMillis)
		{
			memcpy(Last, m->Display, sizeof(Last));
			Settle(ScanStepMillis);
			const bool bSame = memcmp(Last, m->Display, sizeof(Last)) == 0;
			nStable = bSame ? nStable + ScanStepMillis : 0;
			if (nStable >= ScanStableMillis && memcmp(m->Display[0], "INT", 3) == 0 &&
			    m->Display[0][3] == static_cast<char>('0' + nBank))
				return true;
		}
		return false;
	};

	// Názvy programů: banka po bance (PC 0, 6, … 54) se na VFD ukáže šest názvů.
	// Nejdřív se počká na konec uvítací obrazovky.
	WaitBank(0);
	for (unsigned nBank = 0; nBank < PresetCount / 6; ++nBank)
	{
		ShortMessage(0xC0u | (nBank * 6u) << 8);
		if (!WaitBank(nBank))
			continue; // název zůstane prázdný (obal ukáže číslo)
		for (unsigned i = 0; i < 6; ++i)
			ReadSlotName(i, m_PresetNames[nBank * 6 + i]);
	}
	ShortMessage(0x00C0);
	WaitBank(0);
	m_pMachine = nullptr;
	m_nBootMillis = static_cast<unsigned>(m->nTotalCycles * 1000.0 / Info.nClock);

	m_pMachine = m;
	m_Model = Model;
	InitResampler(GetNativeRate());
	return true;
}

// Pole programu na VFD: řádky 0/1, sloupce 5, 17, 29, 11 znaků (obrazovka výběru programu)
void CEnsoniqCore::ReadSlotName(unsigned nSlot, char* pName) const
{
	const char* pRow = m_pMachine->Display[nSlot / 3];
	const unsigned nCol = 5 + 12 * (nSlot % 3);
	unsigned nStart = nCol, nEnd = nCol + NameLength;
	while (nStart < nEnd && pRow[nStart] == ' ')
		++nStart;
	while (nEnd > nStart && pRow[nEnd - 1] == ' ')
		--nEnd;
	memcpy(pName, pRow + nStart, nEnd - nStart);
	pName[nEnd - nStart] = '\0';
}

const char* CEnsoniqCore::GetPresetName(unsigned nPreset) const
{
	return nPreset < PresetCount ? m_PresetNames[nPreset] : "";
}

bool CEnsoniqCore::GetSelectedName(char* pName) const
{
	if (!m_pMachine)
		return false;
	// Vybraný program je na obrazovce výběru podtržený
	for (unsigned nSlot = 0; nSlot < 6; ++nSlot)
		if (m_pMachine->Attr[nSlot / 3][5 + 12 * (nSlot % 3)] & AttrUnderline)
		{
			ReadSlotName(nSlot, pName);
			return pName[0] != '\0';
		}
	return false;
}

void CEnsoniqCore::SetEffects(bool bOn)
{
	m_bEffects = bOn;
}

bool CEnsoniqCore::QueueByte(uint8_t nByte)
{
	if (!m_pMachine)
		return false;
	const unsigned nNext = (m_pMachine->nMIDIWrite + 1) & (QueueSize - 1);
	if (nNext == m_pMachine->nMIDIRead)
		return false;
	m_pMachine->MIDIQueue[m_pMachine->nMIDIWrite] = nByte;
	m_pMachine->nMIDIWrite = nNext;
	return true;
}

bool CEnsoniqCore::ShortMessage(uint32_t nMessage)
{
	const uint8_t nStatus = nMessage & 0xFF;
	if (nStatus < 0x80)
		return false;

	unsigned nLength = 3;
	if ((nStatus & 0xE0) == 0xC0 || nStatus == 0xF1 || nStatus == 0xF3)
		nLength = 2;
	else if (nStatus >= 0xF4 || nStatus == 0xF0)
		nLength = 1;

	bool bOk = true;
	for (unsigned i = 0; i < nLength; ++i)
		bOk = QueueByte(static_cast<uint8_t>(nMessage >> (8 * i))) && bOk;
	return bOk;
}

bool CEnsoniqCore::SysEx(const uint8_t* pData, size_t nSize)
{
	bool bOk = true;
	for (size_t i = 0; i < nSize; ++i)
		bOk = QueueByte(pData[i]) && bOk;
	return bOk;
}

void CEnsoniqCore::AllNotesOff()
{
	if (!m_pMachine)
		return;

	// Čekající bajty pryč, pak na všech kanálech: sustain off, All Notes Off
	// (VFX nezná All Sound Off, ignoruje ho)
	m_pMachine->nMIDIRead = m_pMachine->nMIDIWrite;
	for (uint8_t nChannel = 0; nChannel < 16; ++nChannel)
	{
		const uint8_t nStatus = static_cast<uint8_t>(0xB0 | nChannel);
		const uint8_t Message[] = {nStatus, 0x40, 0x00, nStatus, 0x7B, 0x00};
		SysEx(Message, sizeof(Message));
	}
}

bool CEnsoniqCore::PressButton(uint8_t nButton)
{
	if (!m_pMachine)
		return false;
	// esqpanel_device::set_button: stisk 0x80|tlačítko, 0x00; puštění tlačítko, 0x00
	bool bOk = m_pMachine->PanelQueueByte(static_cast<uint8_t>(0x80 | nButton));
	bOk = m_pMachine->PanelQueueByte(0x00) && bOk;
	bOk = m_pMachine->PanelQueueByte(nButton) && bOk;
	bOk = m_pMachine->PanelQueueByte(0x00) && bOk;
	return bOk;
}

double CEnsoniqCore::GetNativeRate() const
{
	if (!m_pMachine)
		return 10000000.0 / 336.0;
	return m_pMachine->pInfo->nClock / (16.0 * m_pMachine->Otis.active_voices());
}

unsigned CEnsoniqCore::GetVoices() const
{
	return m_pMachine ? m_pMachine->Otis.active_voices() : 0;
}

unsigned CEnsoniqCore::GetActiveVoices() const
{
	return m_pMachine ? m_pMachine->Otis.playing_voices() : 0;
}

unsigned CEnsoniqCore::GetPendingMIDIBytes() const
{
	return m_pMachine ? (m_pMachine->nMIDIWrite - m_pMachine->nMIDIRead) & (QueueSize - 1) : 0;
}

unsigned CEnsoniqCore::GetMIDIOverruns() const
{
	return m_pMachine ? m_pMachine->Duart.rx_overruns() : 0;
}

unsigned CEnsoniqCore::GetESPProgramLength() const
{
	if (!m_pMachine || !m_bEffects || m_pMachine->bESPHalted)
		return 0;
	return m_pMachine->Esp.last_program_length();
}

unsigned CEnsoniqCore::GetUnmappedAccesses() const
{
	return m_pMachine ? m_pMachine->nUnmapped : 0;
}

uint32_t CEnsoniqCore::GetLastUnmappedAddress() const
{
	return m_pMachine ? m_pMachine->nLastUnmapped : 0;
}

uint32_t CEnsoniqCore::GetPC() const
{
	return m_pMachine ? m68k_get_reg(nullptr, M68K_REG_PC) : 0;
}

uint8_t CEnsoniqCore::GetDisplayAttr(unsigned nRow, unsigned nCol) const
{
	if (!m_pMachine || nRow > 1 || nCol >= DisplayCols)
		return 0;
	return m_pMachine->Attr[nRow][nCol];
}

const char* CEnsoniqCore::GetDisplayRow(unsigned nRow) const
{
	if (!m_pMachine || nRow > 1)
		return "";
	return m_pMachine->Display[nRow];
}

// --- Převzorkování ---------------------------------------------------------

void CEnsoniqCore::InitResampler(double nNativeRate)
{
	const double nIn = nNativeRate, nOut = m_nSampleRate;
	const double nCutoff = CutoffFactor * (nIn < nOut ? nIn : nOut) / nIn; // v násobcích vstupního kmitočtu
	const double nHalf = Taps / 2;
	const double nNorm = BesselI0(KaiserBeta);

	for (unsigned p = 0; p <= Phases; ++p)
	{
		const double f = static_cast<double>(p) / Phases;
		double nSum = 0.0;
		double Coef[Taps];
		for (unsigned k = 0; k < Taps; ++k)
		{
			const double x = (static_cast<double>(k) - (nHalf - 1)) - f;
			const double a = 2.0 * nCutoff * x;
			const double nSinc = fabs(a) < 1e-9 ? 1.0 : sin(Pi * a) / (Pi * a);
			const double w = x / nHalf;
			const double nWin = fabs(w) >= 1.0 ? 0.0 : BesselI0(KaiserBeta * sqrt(1.0 - w * w)) / nNorm;
			Coef[k] = nSinc * nWin;
			nSum += Coef[k];
		}
		for (unsigned k = 0; k < Taps; ++k)
			m_Coef[p][k] = static_cast<float>(Coef[k] / nSum);
	}

	memset(m_In, 0, sizeof(m_In));
	m_nFill = Taps / 2 - 1;
	m_nPos = static_cast<uint64_t>(Taps / 2 - 1) << 32;
	m_nStepRate = nNativeRate;
	m_nStep = static_cast<uint64_t>(nNativeRate / m_nSampleRate * 4294967296.0 + 0.5);
	m_nDCIn[0] = m_nDCIn[1] = 0.0f;
	m_nDCOut[0] = m_nDCOut[1] = 0.0f;
}

// Další blok nativních vzorků
void CEnsoniqCore::FillInput()
{
	unsigned nCount = RunSamples;
	if (m_nFill + nCount > InCap)
		nCount = InCap - m_nFill;

	if (!m_pMachine)
	{
		for (unsigned n = 0; n < nCount; ++n)
			m_In[0][m_nFill + n] = m_In[1][m_nFill + n] = 0.0f;
		m_nFill += nCount;
		return;
	}

	int32_t Out[2];
	for (unsigned n = 0; n < nCount; ++n)
	{
		m_pMachine->Tick(m_bEffects, Out);
		m_In[0][m_nFill + n] = Out[0] * SampleScale;
		m_In[1][m_nFill + n] = Out[1] * SampleScale;
	}
	m_nFill += nCount;

	// firmware může změnit počet hlasů (kmitočet OTIS): krok převzorkování za ním
	const double nRate = GetNativeRate();
	if (nRate != m_nStepRate)
	{
		m_nStepRate = nRate;
		m_nStep = static_cast<uint64_t>(nRate / m_nSampleRate * 4294967296.0 + 0.5);
	}
}

void CEnsoniqCore::Render(float* pOut, size_t nFrames)
{
	constexpr unsigned H = Taps / 2;
	constexpr size_t Chunk = 256;
	while (nFrames)
	{
		const size_t nCount = nFrames < Chunk ? nFrames : Chunk;
		for (size_t f = 0; f < nCount; ++f)
		{
			const unsigned i = static_cast<unsigned>(m_nPos >> 32);
			while (i + H >= m_nFill && m_nFill < InCap)
				FillInput();

			const uint32_t nFrac = static_cast<uint32_t>(m_nPos);
			const unsigned p = nFrac >> 25; // 7 bitů = 128 fází
			const float w = static_cast<float>((nFrac >> 9) & 0xFFFF) * (1.0f / 65536.0f);
			const float* c0 = m_Coef[p];
			const float* c1 = m_Coef[p + 1];
			for (unsigned ch = 0; ch < 2; ++ch)
			{
				const float* x = &m_In[ch][i - (H - 1)];
				float y = 0.0f;
				for (unsigned k = 0; k < Taps; ++k)
					y += (c0[k] + w * (c1[k] - c0[k])) * x[k];

				// potlačení stejnosměrné složky
				const float nOut = y - m_nDCIn[ch] + DCPole * m_nDCOut[ch];
				m_nDCIn[ch] = y;
				m_nDCOut[ch] = nOut;
				*pOut++ = nOut;
			}
			m_nPos += m_nStep;
		}
		nFrames -= nCount;

		// spotřebované vstupní vzorky pryč (zůstane historie H-1)
		const unsigned i = static_cast<unsigned>(m_nPos >> 32);
		if (i > H - 1)
		{
			const unsigned nDrop = i - (H - 1);
			const unsigned nKeep = m_nFill > nDrop ? m_nFill - nDrop : 0;
			memmove(m_In[0], m_In[0] + nDrop, nKeep * sizeof(float));
			memmove(m_In[1], m_In[1] + nDrop, nKeep * sizeof(float));
			m_nFill = nKeep;
			m_nPos -= static_cast<uint64_t>(nDrop) << 32;
		}
	}
}
