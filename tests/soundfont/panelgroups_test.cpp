// panelgroups_test.cpp – host test položek menu se skupinou (CPanel): víc položek
// sdílí jeden engine (skupiny SoundFontů), tlačítka 3/4 přepínají skupiny bez
// přepnutí enginu, název a pozice odpovídají aktuální skupině.
#include <cstdio>
#include <cstring>

#include <circle/timer.h>

#include "panel.h"
#include "synth/synthbase.h"

// CMIDIMonitor potřebuje čas; test ho nepoužívá
unsigned CTimer::GetClockTicks() { return 0; }
u64 CTimer::GetClockTicks64() { return 0; }

static int Failures = 0;
#define CHECK(cond)                                                          \
	do                                                                       \
	{                                                                        \
		if (!(cond))                                                         \
		{                                                                    \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
			++Failures;                                                      \
		}                                                                    \
	} while (0)

// Engine bez zvuku; volitelně se skupinami
class CFakeSynth : public CSynthBase
{
public:
	explicit CFakeSynth(int nGroups) : CSynthBase(48000), m_nGroups(nGroups), m_nGroup(0) {}
	virtual bool Initialize() override { return true; }
	virtual void HandleMIDISysExMessage(const u8*, size_t) override {}
	virtual bool IsActive() override { return false; }
	virtual void SetMasterVolume(u8) override {}
	virtual size_t Render(s16*, size_t nFrames) override { return nFrames; }
	virtual size_t Render(float*, size_t nFrames) override { return nFrames; }
	virtual void ReportStatus() const override {}
	virtual void UpdateLCD(CLCD&, unsigned int) override {}
	virtual int GetGroupIndex() const override { return m_nGroups ? m_nGroup : -1; }
	virtual bool SetGroup(size_t nGroup) override
	{
		if (static_cast<int>(nGroup) >= m_nGroups)
			return false;
		m_nGroup = static_cast<int>(nGroup);
		++m_nSetGroupCalls;
		return true;
	}
	int m_nGroups, m_nGroup, m_nSetGroupCalls = 0;
};

class CHost : public CPanel::IHost
{
public:
	virtual void PanelSwitchSynth(TSynth, CSynthBase* pSynth) override
	{
		pCurrent = pSynth;
		++nSwitches;
	}
	CSynthBase* pCurrent = nullptr;
	int nSwitches = 0;
};

int main()
{
	CFakeSynth MT32(0), SoundFont(3), Hammond(0);
	CHost Host;
	CPanel Panel;
	Panel.SetHost(&Host);
	Panel.AddEngine(TSynth::MT32, &MT32, "MT-32");
	Panel.AddEngine(TSynth::SoundFont, &SoundFont, "SoundFont", 0);
	Panel.AddEngine(TSynth::SoundFont, &SoundFont, "SF GM", 1);
	Panel.AddEngine(TSynth::SoundFont, &SoundFont, "SF Retro", 2);
	Panel.AddEngine(TSynth::Hammond, &Hammond, "Hammond");
	Panel.SetSelectMode(CPanel::TSelectMode::Engine);

	// MT-32 -> SoundFont (skupina 0): přepnutí enginu
	Host.pCurrent = &MT32;
	Panel.Button(3, false, Host.pCurrent);
	CHECK(Host.pCurrent == &SoundFont && Host.nSwitches == 1);
	CHECK(SoundFont.m_nGroup == 0);
	CHECK(!strcmp(Panel.GetEngineName(Host.pCurrent), "SoundFont"));

	// -> SF GM, -> SF Retro: jen skupina, engine se nepřepíná
	Panel.Button(3, false, Host.pCurrent);
	CHECK(Host.nSwitches == 1 && SoundFont.m_nGroup == 1);
	CHECK(!strcmp(Panel.GetEngineName(Host.pCurrent), "SF GM"));
	CHECK(Panel.GetEngineID(Host.pCurrent) == TSynth::SoundFont);
	Panel.Button(3, false, Host.pCurrent);
	CHECK(SoundFont.m_nGroup == 2 && !strcmp(Panel.GetEngineName(Host.pCurrent), "SF Retro"));

	// -> Hammond a zpět (dolů): skupina Retro
	Panel.Button(3, false, Host.pCurrent);
	CHECK(Host.pCurrent == &Hammond && Host.nSwitches == 2);
	Panel.Button(2, false, Host.pCurrent);
	CHECK(Host.pCurrent == &SoundFont && SoundFont.m_nGroup == 2);
	CHECK(!strcmp(Panel.GetEngineName(Host.pCurrent), "SF Retro"));

	// Skupina změněná mimo panel (SysEx / jiný SoundFont): název ji sleduje
	SoundFont.m_nGroup = 1;
	CHECK(!strcmp(Panel.GetEngineName(Host.pCurrent), "SF GM"));

	// Engine bez skupin a nedostupný engine (zástupce) beze změny
	CHECK(!strcmp(Panel.GetEngineName(&MT32), "MT-32"));
	CHECK(Panel.GetEngine(TSynth::SoundFont) == &SoundFont);
	CPanel Panel2;
	Panel2.AddEngine(TSynth::SoundFont, nullptr, "SoundFont", 0);
	CHECK(Panel2.GetEngine(TSynth::SoundFont) != nullptr);
	CHECK(Panel2.GetEngine(TSynth::SoundFont)->GetGroupIndex() == -1);

	if (Failures)
		printf("panelgroups_test: %d FAILED\n", Failures);
	else
		printf("panelgroups_test: OK\n");
	return Failures ? 1 : 0;
}
