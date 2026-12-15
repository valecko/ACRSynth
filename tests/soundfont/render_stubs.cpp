// render_stubs.cpp – render test SoundFontu: CTimer, CUserInterface a CZoneAllocator
// bez Circle. Linux: CString a CLogger jsou v host_stubs.cpp, FatFs nad POSIX v
// hostfs_*.cpp; Windows (MinGW): CTimer, CLogger, CString a FatFs dává win/shim/winshim.cpp.
#include <chrono>
#include <cstdlib>
#include <thread>

#include <circle/timer.h>

#include "lcd/ui.h"
#include "zoneallocator.h"

#ifndef _WIN32 // Windows: CTimer je ve win/shim/winshim.cpp
static const auto StartTime = std::chrono::steady_clock::now();

CTimer* CTimer::Get()
{
	static CTimer Timer;
	return &Timer;
}
u64 CTimer::GetClockTicks64()
{
	return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - StartTime).count();
}
unsigned CTimer::GetClockTicks() { return static_cast<unsigned>(GetClockTicks64()); }
void CTimer::SimpleMsDelay(unsigned nMilliSeconds) { std::this_thread::sleep_for(std::chrono::milliseconds(nMilliSeconds)); }
void CTimer::SimpleusDelay(unsigned nMicroSeconds) { std::this_thread::sleep_for(std::chrono::microseconds(nMicroSeconds)); }
unsigned CTimer::GetTicks() const { return static_cast<unsigned>(GetClockTicks64() / (CLOCKHZ / HZ)); }
#endif

// Test nemá displej (m_pUI je nullptr): jen symboly pro linker
void CUserInterface::ShowSystemMessage(const char*, bool) {}
void CUserInterface::ClearSpinnerMessage() {}
void CUserInterface::DrawChannelLevels(CLCD&, u8, float*, float*, u8, bool) {}
void CUserInterface::ShowSysExText(TSysExDisplayMessage, const u8*, size_t, u8) {}
void CUserInterface::ShowSysExBitmap(TSysExDisplayMessage, const u8*, size_t) {}

// Zónový alokátor kernelu (fluid_alloc v soundfontsynth.cpp) nad haldou C
CZoneAllocator* CZoneAllocator::s_pThis = nullptr;
CZoneAllocator::CZoneAllocator() { s_pThis = this; }
CZoneAllocator::~CZoneAllocator() { s_pThis = nullptr; }
void* CZoneAllocator::Alloc(size_t nSize, TZoneTag) { return malloc(nSize); }
void* CZoneAllocator::Realloc(void* pPtr, size_t nSize, TZoneTag) { return realloc(pPtr, nSize); }
void CZoneAllocator::Free(void* pPtr) { free(pPtr); }
