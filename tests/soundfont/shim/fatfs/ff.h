//
// ff.h – host test SoundFontů: část FatFs API (soubory a hledání ve složce) nad
// POSIX. „SD:“ je kořen nastavený HostFS_SetRoot, „USB:“ podsložka „usb“.
//
#ifndef _fatfs_ff_h
#define _fatfs_ff_h

#include <cstdint>
#include <cstdio>

typedef unsigned int UINT;
typedef uint8_t BYTE;
typedef uint64_t FSIZE_t;

typedef enum { FR_OK = 0, FR_NO_FILE, FR_NO_PATH, FR_INVALID_OBJECT } FRESULT;

#define FA_READ 0x01
#define AM_HID 0x02
#define AM_SYS 0x04
#define AM_DIR 0x10

struct FIL { FILE* pFile; FSIZE_t nSize; };
struct FILINFO { FSIZE_t fsize; BYTE fattrib; char fname[256]; };
struct DIR { void* pHandle; char Directory[512]; };

void HostFS_SetRoot(const char* pPath);

FRESULT f_open(FIL* fp, const char* path, BYTE mode);
FRESULT f_close(FIL* fp);
FRESULT f_read(FIL* fp, void* buff, UINT btr, UINT* br);
FRESULT f_lseek(FIL* fp, FSIZE_t ofs);
FSIZE_t f_tell(FIL* fp);
#define f_size(fp) ((fp)->nSize)
FRESULT f_findfirst(DIR* dp, FILINFO* fno, const char* path, const char* pattern);
FRESULT f_findnext(DIR* dp, FILINFO* fno);
FRESULT f_closedir(DIR* dp);

#endif
