// hostfs_dir.cpp – host test SoundFontů: procházení složky přes dirent (bez „.“ a „..“)
#include <dirent.h>
#include <sys/stat.h>
#include <cstdio>
#include <cstring>

void* HostDir_Open(const char* pPath) { return opendir(pPath); }

bool HostDir_Next(void* pHandle, const char* pDirectory, char* pName, size_t nSize, bool* pIsDir)
{
	while (dirent* pEntry = readdir(static_cast<DIR*>(pHandle)))
	{
		if (!strcmp(pEntry->d_name, ".") || !strcmp(pEntry->d_name, ".."))
			continue;
		snprintf(pName, nSize, "%s", pEntry->d_name);
		char Path[1024];
		snprintf(Path, sizeof(Path), "%s/%s", pDirectory, pEntry->d_name);
		struct stat Info;
		*pIsDir = stat(Path, &Info) == 0 && S_ISDIR(Info.st_mode);
		return true;
	}
	return false;
}

void HostDir_Close(void* pHandle) { closedir(static_cast<DIR*>(pHandle)); }
