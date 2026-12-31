//
// ff.h – ACRSynth for Windows: the part of the FatFs API that mt32-pi and the
// ACRSynth engines use, on top of stdio. "SD:" and paths without a drive refer to
// the application root (the folder with ACRSynth.exe, set by ACR_SetRootDirectory);
// "USB:" refers to its subfolder "usb".
//

#ifndef _fatfs_ff_h
#define _fatfs_ff_h

#include <cstdint>
#include <cstdio>

typedef unsigned int UINT;
typedef uint8_t BYTE;
typedef uint64_t FSIZE_t;

typedef enum
{
	FR_OK = 0,
	FR_DISK_ERR,
	FR_INT_ERR,
	FR_NOT_READY,
	FR_NO_FILE,
	FR_NO_PATH,
	FR_INVALID_NAME,
	FR_DENIED,
	FR_EXIST,
	FR_INVALID_OBJECT,
} FRESULT;

#define FA_READ 0x01
#define FA_WRITE 0x02
#define FA_OPEN_EXISTING 0x00
#define FA_CREATE_NEW 0x04
#define FA_CREATE_ALWAYS 0x08
#define FA_OPEN_ALWAYS 0x10
#define FA_OPEN_APPEND 0x30

#define AM_RDO 0x01
#define AM_HID 0x02
#define AM_SYS 0x04
#define AM_DIR 0x10
#define AM_ARC 0x20

struct FATFS
{
	int nUnused;
};

struct FIL
{
	FILE* pFile;
	FSIZE_t nSize;
};

struct FILINFO
{
	FSIZE_t fsize;
	BYTE fattrib;
	char fname[256];
};

struct DIR
{
	void* pHandle; // Win32 find handle
	char Pattern[64];
	char Directory[512];
};

// Root folder for "SD:" (UTF-8 / ANSI path)
// FatFs on a host folder (win/shim/winshim.cpp, player/posix/posixshim.cpp): "SD:" paths
// are mapped by ACR_MapPath; engines test this macro where a host build differs from the Pi
#define ACR_HOST_FATFS 1

void ACR_SetRootDirectory(const char* pPath);
// Log file name in the root directory (default "ACRSynth.log"); set before the first log line
void ACR_SetLogName(const char* pName);
// Maps a FatFs path to a host path; returns pOut
const char* ACR_MapPath(const char* pPath, char* pOut, size_t nOutSize);

FRESULT f_open(FIL* fp, const char* path, BYTE mode);
FRESULT f_close(FIL* fp);
FRESULT f_read(FIL* fp, void* buff, UINT btr, UINT* br);
FRESULT f_write(FIL* fp, const void* buff, UINT btw, UINT* bw);
FRESULT f_lseek(FIL* fp, FSIZE_t ofs);
FRESULT f_stat(const char* path, FILINFO* fno);
FRESULT f_findfirst(DIR* dp, FILINFO* fno, const char* path, const char* pattern);
FRESULT f_findnext(DIR* dp, FILINFO* fno);
FRESULT f_closedir(DIR* dp);

inline FSIZE_t f_size(const FIL* fp) { return fp->nSize; }
inline FSIZE_t f_tell(FIL* fp) { return static_cast<FSIZE_t>(ftell(fp->pFile)); }

#endif
