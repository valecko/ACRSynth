//
// ftw.h
//
// ACRSynth: newlib nemá ftw.h. Pure Data volá nftw() jen v objektu [file delete]
// s rekurzivním mazáním; náhrada v src/synth/pd/pdcompat.c vrací -1 (kernel a
// kontrola aarch64).
//

#ifndef _pd_ftw_h
#define _pd_ftw_h

#include <sys/stat.h>

#ifdef __cplusplus
extern "C" {
#endif

struct FTW
{
	int base;
	int level;
};

#define FTW_F		0
#define FTW_D		1
#define FTW_DNR		2
#define FTW_NS		3
#define FTW_PHYS	1
#define FTW_MOUNT	2
#define FTW_DEPTH	8

int nftw(const char* path, int (*fn)(const char*, const struct stat*, int, struct FTW*), int fds, int flags);

#ifdef __cplusplus
}
#endif

#endif
