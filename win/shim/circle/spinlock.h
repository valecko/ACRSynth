// ACRSynth for Windows: Circle's CSpinLock as a recursive mutex.
#ifndef _circle_spinlock_h
#define _circle_spinlock_h

#include <mutex>

#define TASK_LEVEL 0
#define IRQ_LEVEL 1
#define FIQ_LEVEL 2

class CSpinLock
{
public:
	CSpinLock(unsigned nTargetLevel = IRQ_LEVEL) { (void)nTargetLevel; }
	void Acquire() { m_Mutex.lock(); }
	void Release() { m_Mutex.unlock(); }

private:
	std::recursive_mutex m_Mutex;
};

#endif
