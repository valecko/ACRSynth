// ACRSynth for Windows: Circle's CGPIOPin (only needed for class layouts in headers).
#ifndef _circle_gpiopin_h
#define _circle_gpiopin_h

#include "circle/types.h"

enum TGPIOMode
{
	GPIOModeInput,
	GPIOModeOutput,
	GPIOModeInputPullUp,
	GPIOModeInputPullDown,
};

class CGPIOPin
{
public:
	CGPIOPin() {}
	CGPIOPin(unsigned nPin, TGPIOMode Mode) { (void)nPin; (void)Mode; }
	unsigned Read() const { return 0; }
	void Write(unsigned nValue) { (void)nValue; }
};

#endif
