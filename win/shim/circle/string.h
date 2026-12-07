// ACRSynth for Windows: Circle's CString. Like Circle's, the text lives on the heap
// (mt32-pi swaps objects with memcpy, which must stay valid).
#ifndef _circle_string_h
#define _circle_string_h

#include <cstdarg>
#include "circle/types.h"
#include <cstddef>

class CString
{
public:
	CString();
	CString(const char* pString);
	CString(const CString& String);
	~CString();

	CString& operator=(const char* pString);
	CString& operator=(const CString& String);
	operator const char*() const;

	size_t GetLength() const;
	void Append(const char* pString);
	int Compare(const char* pString) const;
	void Format(const char* pFormat, ...) __attribute__((format(printf, 2, 3)));
	void FormatV(const char* pFormat, va_list Args);

private:
	char* m_pBuffer;
};

#endif
