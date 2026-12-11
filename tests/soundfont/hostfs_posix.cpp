// hostfs_posix.cpp – host test SoundFontů: náhrada FatFs nad POSIX (viz shim/fatfs/ff.h).
// dirent.h má vlastní DIR, proto procházení složek je v hostfs_dir.cpp.
#include <cstring>
#include <string>

#include "fatfs/ff.h"

void* HostDir_Open(const char* pPath);
bool HostDir_Next(void* pHandle, const char* pDirectory, char* pName, size_t nSize, bool* pIsDir);
void HostDir_Close(void* pHandle);

static std::string Root = ".";

void HostFS_SetRoot(const char* pPath) { Root = pPath; }

static std::string MapPath(const char* pPath)
{
	if (!strncmp(pPath, "SD:", 3))
		return Root + "/" + (pPath + 3);
	if (!strncmp(pPath, "USB:", 4))
		return Root + "/usb/" + (pPath + 4);
	return Root + "/" + pPath;
}

FRESULT f_open(FIL* fp, const char* path, BYTE)
{
	fp->pFile = fopen(MapPath(path).c_str(), "rb");
	if (!fp->pFile)
		return FR_NO_FILE;
	fseek(fp->pFile, 0, SEEK_END);
	fp->nSize = static_cast<FSIZE_t>(ftell(fp->pFile));
	fseek(fp->pFile, 0, SEEK_SET);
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
	return FR_OK;
}

FRESULT f_lseek(FIL* fp, FSIZE_t ofs)
{
	return fseek(fp->pFile, static_cast<long>(ofs), SEEK_SET) == 0 ? FR_OK : FR_INVALID_OBJECT;
}

FSIZE_t f_tell(FIL* fp) { return static_cast<FSIZE_t>(ftell(fp->pFile)); }

FRESULT f_findnext(DIR* dp, FILINFO* fno)
{
	bool bIsDir = false;
	fno->fname[0] = '\0'; // konec složky jako ve FatFs
	if (dp->pHandle && HostDir_Next(dp->pHandle, dp->Directory, fno->fname, sizeof(fno->fname), &bIsDir))
		fno->fattrib = bIsDir ? AM_DIR : 0;
	return FR_OK;
}

FRESULT f_findfirst(DIR* dp, FILINFO* fno, const char* path, const char*)
{
	snprintf(dp->Directory, sizeof(dp->Directory), "%s", MapPath(path).c_str());
	dp->pHandle = HostDir_Open(dp->Directory);
	if (!dp->pHandle)
	{
		fno->fname[0] = '\0';
		return FR_NO_PATH;
	}
	return f_findnext(dp, fno);
}

FRESULT f_closedir(DIR* dp)
{
	if (dp->pHandle)
		HostDir_Close(dp->pHandle);
	dp->pHandle = nullptr;
	return FR_OK;
}
