// ACRSynth for Windows: Circle's CIPAddress (only stored, the Windows version has no network).
#ifndef _circle_net_ipaddress_h
#define _circle_net_ipaddress_h

#include <cstring>
#include "circle/types.h"

class CIPAddress
{
public:
	CIPAddress() : m_Address{0} {}
	CIPAddress(u32 nAddress) { Set(nAddress); }
	void Set(u32 nAddress)
	{
		m_Address[0] = nAddress >> 24;
		m_Address[1] = nAddress >> 16;
		m_Address[2] = nAddress >> 8;
		m_Address[3] = nAddress;
	}
	void Set(const u8* pAddress) { memcpy(m_Address, pAddress, 4); }
	const u8* Get() const { return m_Address; }

private:
	u8 m_Address[4];
};

#endif
