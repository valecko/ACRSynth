//
// posixshim.cpp – ACRMidiPlayer for Linux and the host tests: implementation of the
// Circle / FatFs stand-ins of win/shim (timer, logger, CString, file system on a
// host folder) without Windows. The POSIX counterpart of win/shim/winshim.cpp;
// needs C++17 (std::filesystem, so that dirent's DIR does not clash with FatFs' DIR).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

#include <strings.h>

#include "circle/logger.h"
#include "circle/string.h"
#include "circle/timer.h"
#include "fatfs/ff.h"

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
// Logger (a file in the application root; ACR_SetLogName("") = no file)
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

	std::lock_guard<std::mutex> Lock(LogMutex);
	if (!pLogFile && !LogName.empty())
		pLogFile = fopen((RootDirectory + "/" + LogName).c_str(), "w");
	if (pLogFile)
	{
		fprintf(pLogFile, "%10.3f %s %-12s %s\n", CTimer::GetClockTicks64() / 1e6, SeverityNames[Severity], pSource, Text);
		fflush(pLogFile);
	}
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
// FatFs on a host folder ("SD:" = the root, "USB:" = its usb/ subfolder)
// ---------------------------------------------------------------------------

namespace
{
	namespace stdfs = std::filesystem;

	// FAT is case-insensitive and the engines open their ROMs and banks by fixed
	// names: a path that does not exist as written is looked up component by
	// component without regard to case
	std::string ResolveCase(const std::string& Path)
	{
		std::error_code Error;
		if (stdfs::exists(Path, Error))
			return Path;

		std::string Result = Path[0] == '/' ? "/" : "";
		size_t nPos = Path[0] == '/' ? 1 : 0;
		while (nPos <= Path.size())
		{
			size_t nEnd = Path.find('/', nPos);
			if (nEnd == std::string::npos)
				nEnd = Path.size();
			const std::string Name = Path.substr(nPos, nEnd - nPos);
			nPos = nEnd + 1;
			if (Name.empty())
				continue;

			std::string Next = Result.empty() ? Name : Result.back() == '/' ? Result + Name : Result + "/" + Name;
			if (!stdfs::exists(Next, Error))
			{
				stdfs::directory_iterator It(Result.empty() ? "." : Result, Error), End;
				for (; !Error && It != End; It.increment(Error))
				{
					const std::string Entry = It->path().filename().string();
					if (!strcasecmp(Entry.c_str(), Name.c_str()))
					{
						Next = It->path().string();
						break;
					}
				}
			}
			Result = Next;
		}
		return Result;
	}

	std::string MapPath(const char* pPath)
	{
		std::string Base = RootDirectory;
		if (!strncasecmp(pPath, "SD:", 3))
			pPath += 3;
		else if (!strncasecmp(pPath, "USB:", 4))
		{
			pPath += 4;
			Base += "/usb";
		}
		while (*pPath == '/' || *pPath == '\\')
			++pPath;

		std::string Full = Base + "/" + pPath;
		for (char& ch : Full)
			if (ch == '\\')
				ch = '/';
		return ResolveCase(Full);
	}

	struct TDirectory
	{
		stdfs::directory_iterator It;
	};

	void FillInfo(const stdfs::directory_entry& Entry, FILINFO* fno)
	{
		std::error_code Error;
		const bool bDirectory = Entry.is_directory(Error);
		fno->fsize = bDirectory ? 0 : static_cast<FSIZE_t>(Entry.file_size(Error));
		fno->fattrib = bDirectory ? AM_DIR : 0;
		const std::string Name = Entry.path().filename().string();
		if (Name[0] == '.')
			fno->fattrib |= AM_HID;
		snprintf(fno->fname, sizeof(fno->fname), "%s", Name.c_str());
	}

	// Only the patterns the engines use: "*" and "*.ext"
	bool MatchesPattern(const char* pName, const char* pPattern)
	{
		if (!strcmp(pPattern, "*") || !strcmp(pPattern, "*.*"))
			return true;
		if (pPattern[0] == '*')
		{
			const size_t nName = strlen(pName), nSuffix = strlen(pPattern + 1);
			return nName >= nSuffix && !strcasecmp(pName + nName - nSuffix, pPattern + 1);
		}
		return !strcasecmp(pName, pPattern);
	}
}

void ACR_SetRootDirectory(const char* pPath)
{
	RootDirectory = pPath;
}

const char* ACR_MapPath(const char* pPath, char* pOut, size_t nOutSize)
{
	snprintf(pOut, nOutSize, "%s", MapPath(pPath).c_str());
	return pOut;
}

FRESULT f_open(FIL* fp, const char* path, BYTE mode)
{
	const std::string Path = MapPath(path);
	const char* pMode = (mode & FA_WRITE) ? ((mode & (FA_CREATE_ALWAYS | FA_CREATE_NEW)) ? "wb" : "r+b") : "rb";
	fp->pFile = fopen(Path.c_str(), pMode);
	if (!fp->pFile && (mode & FA_WRITE) && (mode & FA_OPEN_ALWAYS))
		fp->pFile = fopen(Path.c_str(), "w+b");
	if (!fp->pFile)
		return FR_NO_FILE;

	fseeko(fp->pFile, 0, SEEK_END);
	fp->nSize = static_cast<FSIZE_t>(ftello(fp->pFile));
	fseeko(fp->pFile, 0, SEEK_SET);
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
	return fseeko(fp->pFile, static_cast<off_t>(ofs), SEEK_SET) == 0 ? FR_OK : FR_DISK_ERR;
}

FRESULT f_stat(const char* path, FILINFO* fno)
{
	std::error_code Error;
	const stdfs::directory_entry Entry(MapPath(path), Error);
	if (Error || !Entry.exists(Error))
		return FR_NO_FILE;
	if (fno)
		FillInfo(Entry, fno);
	return FR_OK;
}

FRESULT f_findnext(DIR* dp, FILINFO* fno)
{
	TDirectory* const pDirectory = static_cast<TDirectory*>(dp->pHandle);
	fno->fname[0] = '\0'; // end of directory, as in FatFs
	std::error_code Error;
	while (pDirectory && pDirectory->It != stdfs::directory_iterator())
	{
		const stdfs::directory_entry Entry = *pDirectory->It;
		pDirectory->It.increment(Error);
		if (Error)
			pDirectory->It = stdfs::directory_iterator();
		if (MatchesPattern(Entry.path().filename().string().c_str(), dp->Pattern))
		{
			FillInfo(Entry, fno);
			break;
		}
	}
	return FR_OK;
}

FRESULT f_findfirst(DIR* dp, FILINFO* fno, const char* path, const char* pattern)
{
	const std::string Path = MapPath(path);
	snprintf(dp->Directory, sizeof(dp->Directory), "%s", Path.c_str());
	snprintf(dp->Pattern, sizeof(dp->Pattern), "%s", pattern);

	std::error_code Error;
	stdfs::directory_iterator It(Path, Error);
	if (Error)
	{
		dp->pHandle = nullptr;
		fno->fname[0] = '\0';
		return FR_NO_PATH;
	}
	dp->pHandle = new TDirectory{It};
	return f_findnext(dp, fno);
}

FRESULT f_closedir(DIR* dp)
{
	delete static_cast<TDirectory*>(dp->pHandle);
	dp->pHandle = nullptr;
	return FR_OK;
}
