//
// winshim.cpp – ACRSynth for Windows: implementation of the Circle / FatFs stand-ins
// (timer, logger, CString, file system on a host folder).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <windows.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>

// Circle's "boolean" (bool) clashes with the Windows SDK's "boolean" (unsigned char);
// the shim types are only needed by name here, so include them after windows.h
// under a different name
#define boolean circle_boolean
#include "circle/logger.h"
#include "circle/string.h"
#include "circle/timer.h"
#include "fatfs/ff.h"
#undef boolean

// ---------------------------------------------------------------------------
// Timer
// ---------------------------------------------------------------------------

namespace
{
	const auto StartTime = std::chrono::steady_clock::now();
}

CTimer* CTimer::Get()
{
	static CTimer Timer;
	return &Timer;
}

u64 CTimer::GetClockTicks64()
{
	return static_cast<u64>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - StartTime).count());
}

unsigned CTimer::GetClockTicks()
{
	return static_cast<unsigned>(GetClockTicks64());
}

void CTimer::SimpleMsDelay(unsigned nMilliSeconds)
{
	std::this_thread::sleep_for(std::chrono::milliseconds(nMilliSeconds));
}

void CTimer::SimpleusDelay(unsigned nMicroSeconds)
{
	std::this_thread::sleep_for(std::chrono::microseconds(nMicroSeconds));
}

unsigned CTimer::GetTicks() const
{
	return static_cast<unsigned>(GetClockTicks64() / (CLOCKHZ / HZ));
}

// ---------------------------------------------------------------------------
// Logger (ACRSynth.log in the application root + debugger output)
// ---------------------------------------------------------------------------

namespace
{
	std::mutex LogMutex;
	FILE* pLogFile = nullptr;
	std::string RootDirectory = ".";
	std::string LogName = "ACRSynth.log";
}

void ACR_SetLogName(const char* pName)
{
	LogName = pName;
}

CLogger* CLogger::Get()
{
	static CLogger Logger;
	return &Logger;
}

void CLogger::Write(const char* pSource, TLogSeverity Severity, const char* pMessage, ...)
{
	static const char* const SeverityNames[] = {"PANIC", "ERROR", "WARN ", "note ", "debug"};

	char Text[1024];
	va_list Args;
	va_start(Args, pMessage);
	vsnprintf(Text, sizeof(Text), pMessage, Args);
	va_end(Args);

	char Line[1200];
	snprintf(Line, sizeof(Line), "%10.3f %s %-12s %s\n", CTimer::GetClockTicks64() / 1e6, SeverityNames[Severity], pSource, Text);

	std::lock_guard<std::mutex> Lock(LogMutex);
	if (!pLogFile)
		pLogFile = fopen((RootDirectory + "\\" + LogName).c_str(), "w");
	if (pLogFile)
	{
		fputs(Line, pLogFile);
		fflush(pLogFile);
	}
	OutputDebugStringA(Line);
}

// ---------------------------------------------------------------------------
// CString
// ---------------------------------------------------------------------------

namespace
{
	char* Duplicate(const char* pString)
	{
		const size_t nLength = pString ? strlen(pString) : 0;
		char* pCopy = static_cast<char*>(malloc(nLength + 1));
		if (pString)
			memcpy(pCopy, pString, nLength);
		pCopy[nLength] = '\0';
		return pCopy;
	}
}

CString::CString() : m_pBuffer(Duplicate("")) {}
CString::CString(const char* pString) : m_pBuffer(Duplicate(pString)) {}
CString::CString(const CString& String) : m_pBuffer(Duplicate(String.m_pBuffer)) {}
CString::~CString() { free(m_pBuffer); }

CString& CString::operator=(const char* pString)
{
	char* pCopy = Duplicate(pString);
	free(m_pBuffer);
	m_pBuffer = pCopy;
	return *this;
}

CString& CString::operator=(const CString& String)
{
	return *this = String.m_pBuffer;
}

CString::operator const char*() const { return m_pBuffer; }
size_t CString::GetLength() const { return strlen(m_pBuffer); }
int CString::Compare(const char* pString) const { return strcmp(m_pBuffer, pString); }

void CString::Append(const char* pString)
{
	const size_t nOld = strlen(m_pBuffer), nAdd = strlen(pString);
	m_pBuffer = static_cast<char*>(realloc(m_pBuffer, nOld + nAdd + 1));
	memcpy(m_pBuffer + nOld, pString, nAdd + 1);
}

void CString::FormatV(const char* pFormat, va_list Args)
{
	va_list Copy;
	va_copy(Copy, Args);
	const int nLength = vsnprintf(nullptr, 0, pFormat, Copy);
	va_end(Copy);
	char* pBuffer = static_cast<char*>(malloc(nLength + 1));
	vsnprintf(pBuffer, nLength + 1, pFormat, Args);
	free(m_pBuffer);
	m_pBuffer = pBuffer;
}

void CString::Format(const char* pFormat, ...)
{
	va_list Args;
	va_start(Args, pFormat);
	FormatV(pFormat, Args);
	va_end(Args);
}

// ---------------------------------------------------------------------------
// FatFs on a host folder
// ---------------------------------------------------------------------------

void ACR_SetRootDirectory(const char* pPath)
{
	RootDirectory = pPath;
}

const char* ACR_MapPath(const char* pPath, char* pOut, size_t nOutSize)
{
	std::string Base = RootDirectory;
	if (!_strnicmp(pPath, "SD:", 3))
		pPath += 3;
	else if (!_strnicmp(pPath, "USB:", 4))
	{
		pPath += 4;
		Base += "\\usb";
	}
	while (*pPath == '/' || *pPath == '\\')
		++pPath;

	std::string Full = Base + "\\" + pPath;
	for (char& ch : Full)
		if (ch == '/')
			ch = '\\';
	snprintf(pOut, nOutSize, "%s", Full.c_str());
	return pOut;
}

FRESULT f_open(FIL* fp, const char* path, BYTE mode)
{
	char Path[MAX_PATH * 2];
	ACR_MapPath(path, Path, sizeof(Path));

	const char* pMode = (mode & FA_WRITE) ? ((mode & (FA_CREATE_ALWAYS | FA_CREATE_NEW)) ? "wb" : "r+b") : "rb";
	fp->pFile = fopen(Path, pMode);
	if (!fp->pFile && (mode & FA_WRITE) && (mode & FA_OPEN_ALWAYS))
		fp->pFile = fopen(Path, "w+b");
	if (!fp->pFile)
		return FR_NO_FILE;

	_fseeki64(fp->pFile, 0, SEEK_END);
	fp->nSize = static_cast<FSIZE_t>(_ftelli64(fp->pFile));
	_fseeki64(fp->pFile, 0, SEEK_SET);
	return FR_OK;
}

FRESULT f_close(FIL* fp)
{
	if (fp->pFile)
		fclose(fp->pFile);
	fp->pFile = nullptr;
	return FR_OK;
}

FRESULT f_read(FIL* fp, void* buff, UINT btr, UINT* br)
{
	*br = static_cast<UINT>(fread(buff, 1, btr, fp->pFile));
	return ferror(fp->pFile) ? FR_DISK_ERR : FR_OK;
}

FRESULT f_write(FIL* fp, const void* buff, UINT btw, UINT* bw)
{
	*bw = static_cast<UINT>(fwrite(buff, 1, btw, fp->pFile));
	return *bw == btw ? FR_OK : FR_DISK_ERR;
}

FRESULT f_lseek(FIL* fp, FSIZE_t ofs)
{
	return _fseeki64(fp->pFile, static_cast<long long>(ofs), SEEK_SET) == 0 ? FR_OK : FR_DISK_ERR;
}

namespace
{
	void FillInfo(const WIN32_FIND_DATAA& Data, FILINFO* fno)
	{
		fno->fsize = (static_cast<FSIZE_t>(Data.nFileSizeHigh) << 32) | Data.nFileSizeLow;
		fno->fattrib = 0;
		if (Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			fno->fattrib |= AM_DIR;
		if (Data.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)
			fno->fattrib |= AM_HID;
		if (Data.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)
			fno->fattrib |= AM_SYS;
		snprintf(fno->fname, sizeof(fno->fname), "%s", Data.cFileName);
	}
}

FRESULT f_stat(const char* path, FILINFO* fno)
{
	char Path[MAX_PATH * 2];
	ACR_MapPath(path, Path, sizeof(Path));
	WIN32_FIND_DATAA Data;
	HANDLE hFind = FindFirstFileA(Path, &Data);
	if (hFind == INVALID_HANDLE_VALUE)
		return FR_NO_FILE;
	FindClose(hFind);
	if (fno)
		FillInfo(Data, fno);
	return FR_OK;
}

FRESULT f_findfirst(DIR* dp, FILINFO* fno, const char* path, const char* pattern)
{
	char Path[MAX_PATH * 2];
	ACR_MapPath(path, Path, sizeof(Path));
	snprintf(dp->Directory, sizeof(dp->Directory), "%s", Path);
	snprintf(dp->Pattern, sizeof(dp->Pattern), "%s", pattern);

	char Search[MAX_PATH * 2 + 70];
	snprintf(Search, sizeof(Search), "%s\\%s", Path, pattern);
	WIN32_FIND_DATAA Data;
	HANDLE hFind = FindFirstFileA(Search, &Data);
	dp->pHandle = hFind;
	if (hFind == INVALID_HANDLE_VALUE)
	{
		fno->fname[0] = '\0';
		return FR_NO_PATH;
	}

	// Skip "." and ".."
	while (!strcmp(Data.cFileName, ".") || !strcmp(Data.cFileName, ".."))
	{
		if (!FindNextFileA(hFind, &Data))
		{
			fno->fname[0] = '\0';
			return FR_OK;
		}
	}
	FillInfo(Data, fno);
	return FR_OK;
}

FRESULT f_findnext(DIR* dp, FILINFO* fno)
{
	WIN32_FIND_DATAA Data;
	HANDLE hFind = static_cast<HANDLE>(dp->pHandle);
	do
	{
		if (hFind == INVALID_HANDLE_VALUE || !FindNextFileA(hFind, &Data))
		{
			fno->fname[0] = '\0'; // end of directory, as in FatFs
			return FR_OK;
		}
	} while (!strcmp(Data.cFileName, ".") || !strcmp(Data.cFileName, ".."));
	FillInfo(Data, fno);
	return FR_OK;
}

FRESULT f_closedir(DIR* dp)
{
	HANDLE hFind = static_cast<HANDLE>(dp->pHandle);
	if (hFind && hFind != INVALID_HANDLE_VALUE)
		FindClose(hFind);
	dp->pHandle = nullptr;
	return FR_OK;
}
