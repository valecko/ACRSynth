// ACRSynth for Windows: Circle's I2C master. Writes go to a callback, which emulates
// the SSD1306 OLED controller (see win/hat.cpp).
#ifndef _circle_i2cmaster_h
#define _circle_i2cmaster_h

#include "circle/types.h"

class CI2CMaster
{
public:
	typedef void TWriteHandler(u8 nAddress, const u8* pData, unsigned nCount, void* pParam);

	CI2CMaster() : m_pHandler(nullptr), m_pParam(nullptr) {}
	void SetWriteHandler(TWriteHandler* pHandler, void* pParam)
	{
		m_pHandler = pHandler;
		m_pParam = pParam;
	}

	int Write(u8 ucAddress, const void* pBuffer, unsigned nCount)
	{
		if (m_pHandler)
			m_pHandler(ucAddress, static_cast<const u8*>(pBuffer), nCount, m_pParam);
		return static_cast<int>(nCount);
	}
	int Read(u8 ucAddress, void* pBuffer, unsigned nCount) { (void)ucAddress; (void)pBuffer; return -1; }

private:
	TWriteHandler* m_pHandler;
	void* m_pParam;
};

#endif
