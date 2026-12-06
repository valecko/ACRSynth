// Host test stand-in for Circle's CString (only what MiniSynth modules use).
#ifndef _circle_string_h
#define _circle_string_h
#include <cstdarg>
#include <cstdio>
#include <string>
class CString
{
public:
	CString() {}
	CString(const char* p) : m_s(p ? p : "") {}
	operator const char*() const { return m_s.c_str(); }
	CString& operator=(const char* p) { m_s = p ? p : ""; return *this; }
	size_t GetLength() const { return m_s.size(); }
	void Format(const char* pFormat, ...)
	{
		char Buffer[512];
		va_list Args;
		va_start(Args, pFormat);
		vsnprintf(Buffer, sizeof(Buffer), pFormat, Args);
		va_end(Args);
		m_s = Buffer;
	}
private:
	std::string m_s;
};
#endif
