// host_stubs.cpp – host test SoundFontů: CString, CLogger, CConfig::ParseOption
// a ini_parse_string bez Circle a bez Windows (winshim.cpp je jen pro Win32).
#include <circle/logger.h>
#include <circle/string.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "config.h"
#include "ini.h"

static char* Duplicate(const char* p) { return strdup(p ? p : ""); }

CString::CString() : m_pBuffer(Duplicate("")) {}
CString::CString(const char* pString) : m_pBuffer(Duplicate(pString)) {}
CString::CString(const CString& String) : m_pBuffer(Duplicate(String.m_pBuffer)) {}
CString::~CString() { free(m_pBuffer); }
CString& CString::operator=(const char* pString)
{
	char* p = Duplicate(pString);
	free(m_pBuffer);
	m_pBuffer = p;
	return *this;
}
CString& CString::operator=(const CString& String) { return *this = String.m_pBuffer; }
CString::operator const char*() const { return m_pBuffer; }
size_t CString::GetLength() const { return strlen(m_pBuffer); }
int CString::Compare(const char* pString) const { return strcmp(m_pBuffer, pString); }
void CString::Append(const char* pString)
{
	CString Tmp;
	Tmp.Format("%s%s", m_pBuffer, pString);
	*this = Tmp;
}
void CString::Format(const char* pFormat, ...)
{
	va_list Args;
	va_start(Args, pFormat);
	FormatV(pFormat, Args);
	va_end(Args);
}
void CString::FormatV(const char* pFormat, va_list Args)
{
	char Buffer[2048];
	vsnprintf(Buffer, sizeof(Buffer), pFormat, Args);
	*this = Buffer;
}

CLogger* CLogger::Get()
{
	static CLogger Logger;
	return &Logger;
}
void CLogger::Write(const char* pSource, TLogSeverity, const char* pMessage, ...)
{
	va_list Args;
	va_start(Args, pMessage);
	printf("  [%s] ", pSource);
	vprintf(pMessage, Args);
	printf("\n");
	va_end(Args);
}

// Render test (soundfont_render_test) překládá skutečný src/config.cpp a inih
#ifndef HOST_REAL_CONFIG
bool CConfig::ParseOption(const char*, bool*) { return false; }
bool CConfig::ParseOption(const char*, int*, bool) { return false; }
bool CConfig::ParseOption(const char*, float*) { return false; }
int ini_parse_string(const char*, ini_handler, void*) { return 0; }
#endif
