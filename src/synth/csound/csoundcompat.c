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

int pipe(int fd[2])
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

int select(int n, void* readfds, void* writefds, void* exceptfds, struct timeval* timeout)
{
	(void)n;
	(void)readfds;
	(void)writefds;
	(void)exceptfds;
	(void)timeout;
	return 0;
}

#endif
