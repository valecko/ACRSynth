//
// csoundcompat.c
//
// ACRSynth: POSIX funkce, které knihovna Csound volá a knihovna C cíle nemá
// (kernel Pi: newlib z circle-stdlib, Windows: MinGW / msvcrt). Používá je jen
// Opcodes/control.c (opcody control / setctrl / button / checkbox spouštějí okno
// Tcl/Tk přes /bin/sh): pipe() selže, start_tcl_tk vypíše "Failed to create pipes"
// a okno nespustí. Host test (Linux) je má a tento soubor nepřekládá.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <errno.h>
#include <stddef.h>

// Na Pi definuje pipe a select i pdcompat.c (engine Pd): slabá verze ustoupí
#ifdef _WIN32
#define CSOUNDCOMPAT_WEAK
#else
#define CSOUNDCOMPAT_WEAK __attribute__((weak))
#endif

CSOUNDCOMPAT_WEAK int pipe(int fd[2])
{
	(void)fd;
	errno = ENOSYS;
	return -1;
}

#ifdef _WIN32

// MinGW má execvp a select (ws2_32), chybí fork a kill
int fork(void)
{
	errno = ENOSYS;
	return -1;
}

int kill(int pid, int sig)
{
	(void)pid;
	(void)sig;
	errno = ENOSYS;
	return -1;
}

#else

// newlib z circle-stdlib má fork a kill (stuby), chybí execvp a select
struct timeval;

int execvp(const char* file, char* const argv[])
{
	(void)file;
	(void)argv;
	errno = ENOSYS;
	return -1;
}

CSOUNDCOMPAT_WEAK int select(int n, void* readfds, void* writefds, void* exceptfds, struct timeval* timeout)
{
	(void)n;
	(void)readfds;
	(void)writefds;
	(void)exceptfds;
	(void)timeout;
	return 0;
}

// aligned_alloc z newlib (Engine/memalloc.c) volá posix_memalign, který circle-stdlib nemá.
// memalign z Circle vrací blok z heapu (zarovnání HEAP_BLOCK_ALIGN), uvolní ho free.
void* memalign(size_t nAlign, size_t nSize);

int posix_memalign(void** ppBlock, size_t nAlign, size_t nSize)
{
	void* pBlock = memalign(nAlign, nSize);
	if (!pBlock)
		return ENOMEM;
	*ppBlock = pBlock;
	return 0;
}

#endif
