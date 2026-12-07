//
// diag_panel.cpp - DIAGNOSTIKA: drives the emulated JV-880 front panel and prints
// the LCD after every step, to find out how to get a playable state from a
// cleared NVRAM (no jv880_nvram.bin available).
//
// Usage: diag_panel <rom dir> <steps> [nvram out]
//   steps: P patch/perform, U utility, E enter, D data, T tone select, S system,
//          R rhythm, M edit, C compare, O monitor, < > cursor, + - encoder,
//          W wait 1 s, N play C major chord and print the peak level
//   nvram out: writes the NVRAM after the last step (to keep an initialised state)
//
// Build: like build_jv880_test.sh, with this file instead of the test.
//

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "emulator/mcu.h"

static MCU* pMCU;

static float Run(float nSeconds)
{
	float nPeak = 0;
	const int nChunks = static_cast<int>(nSeconds * 32000 / 64);
	for (int c = 0; c < nChunks; ++c)
	{
		pMCU->updateSC55(128);
		for (int i = 0; i < 128; ++i)
			nPeak = std::fmax(nPeak, std::fabs(pMCU->sample_buffer[i] / 32768.0f));
	}
	return nPeak;
}

static std::string Line(int n)
{
	std::string s;
	for (int i = 0; i < 24; ++i)
	{
		const uint8_t ch = pMCU->lcd.LCD_Data[n * 40 + i];
		s += (ch >= 0x20 && ch < 0x7F) ? static_cast<char>(ch) : '.';
	}
	return s;
}

static void Press(int nButton)
{
	pMCU->mcu_button_pressed |= 1u << nButton;
	Run(0.15f);
	pMCU->mcu_button_pressed &= ~(1u << nButton);
	Run(0.35f);
}

static bool Load(const std::string& Path, uint8_t* pData, size_t nSize)
{
	FILE* f = fopen(Path.c_str(), "rb");
	if (!f)
		return false;
	const size_t n = fread(pData, 1, nSize, f);
	fclose(f);
	return n == nSize;
}

int main(int argc, char** argv)
{
	if (argc < 3)
		return 2;
	const std::string Dir = argv[1];
	std::vector<uint8_t> Rom1(ROM1_SIZE), Rom2(ROM2_SIZE), W1(0x200000), W2(0x200000), NV(NVRAM_SIZE, 0);
	if (!Load(Dir + "/jv880_rom1.bin", Rom1.data(), ROM1_SIZE) || !Load(Dir + "/jv880_rom2.bin", Rom2.data(), ROM2_SIZE) ||
	    !Load(Dir + "/jv880_waverom1.bin", W1.data(), 0x200000) || !Load(Dir + "/jv880_waverom2.bin", W2.data(), 0x200000))
		return 1;

	pMCU = new MCU;
	pMCU->startSC55(Rom1.data(), Rom2.data(), W1.data(), W2.data(), NV.data());
	Run(3.0f);
	printf("boot      |%s|%s|\n", Line(0).c_str(), Line(1).c_str());

	for (const char* p = argv[2]; *p; ++p)
	{
		float nPeak = -1;
		switch (*p)
		{
			case 'P': Press(MCU_BUTTON_PATCH_PERFORM); break;
			case 'U': Press(MCU_BUTTON_UTILITY); break;
			case 'E': Press(MCU_BUTTON_ENTER); break;
			case 'D': Press(MCU_BUTTON_DATA); break;
			case 'T': Press(MCU_BUTTON_TONE_SELECT); break;
			case 'S': Press(MCU_BUTTON_SYSTEM); break;
			case 'R': Press(MCU_BUTTON_RHYTHM); break;
			case 'M': Press(MCU_BUTTON_EDIT); break;
			case 'C': Press(MCU_BUTTON_COMPARE); break;
			case 'O': Press(MCU_BUTTON_MONITOR); break;
			case '<': Press(MCU_BUTTON_CURSOR_L); break;
			case '>': Press(MCU_BUTTON_CURSOR_R); break;
			case '+': pMCU->MCU_EncoderTrigger(1); Run(0.3f); break;
			case '-': pMCU->MCU_EncoderTrigger(0); Run(0.3f); break;
			case 'W': Run(1.0f); break;
			case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
				Press(*p - '0'); // raw button bit 0-9
				break;
			case 'a': case 'b': case 'c': case 'd': case 'e':
			{
				// bank select MSB a=0, b=1, c=80, d=81, e=2, LSB 0, then program change 0
				const uint8_t Msb[] = {0, 1, 80, 81, 2};
				const uint8_t Bank[6] = {0xB0, 0x00, Msb[*p - 'a'], 0xB0, 0x20, 0x00};
				const uint8_t Pc[2] = {0xC0, 0x00};
				pMCU->postMidiSC55(Bank, 6);
				pMCU->postMidiSC55(Pc, 2);
				Run(0.5f);
				break;
			}
			case 'x': case 'y': case 'z':
			{
				// program change 64 / 100 / 127 without bank select
				const uint8_t Pc[2] = {0xC0, static_cast<uint8_t>(*p == 'x' ? 64 : (*p == 'y' ? 100 : 127))};
				pMCU->postMidiSC55(Pc, 2);
				Run(0.5f);
				break;
			}
			case 'N':
			{
				for (uint8_t n : {48, 60, 64, 67})
				{
					const uint8_t On[3] = {0x90, n, 100};
					pMCU->postMidiSC55(On, 3);
				}
				nPeak = Run(1.0f);
				for (uint8_t n : {48, 60, 64, 67})
				{
					const uint8_t Off[3] = {0x80, n, 0};
					pMCU->postMidiSC55(Off, 3);
				}
				Run(1.0f);
				break;
			}
			default: continue;
		}
		printf("%c         |%s|%s|", *p, Line(0).c_str(), Line(1).c_str());
		if (nPeak >= 0)
			printf("  peak %.3f", nPeak);
		printf("\n");
	}

	if (argc > 3)
	{
		FILE* f = fopen(argv[3], "wb");
		if (f)
		{
			fwrite(pMCU->nvram, 1, NVRAM_SIZE, f);
			fclose(f);
			printf("NVRAM written to %s\n", argv[3]);
		}
	}
	return 0;
}
