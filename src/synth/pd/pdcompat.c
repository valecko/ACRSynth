//
// pdcompat.c
//
// ACRSynth: náhrady funkcí POSIX, které Pure Data (libpd) volá a které newlib v
// Circle nemá. Překládá se jen do kernelu (Kernel.mk) a v kontrole aarch64;
// Windows (MinGW) a host test mají skutečné funkce.
//
// Nic se neemuluje, funkce jen hlásí chybu nebo nic nedělají:
//  - sockety (GUI Pd, netsend / netreceive / netserver): socket() = -1, ENOSYS,
//    getaddrinfo() = EAI_FAIL – objekty v patchi jen vypíšou chybu spojení;
//  - vlákna (jen readsf~ / writesf~): mutexy a podmínky nic nedělají (Pd má zámek
//    sys_lock jako no-op mutex, engine drží vlastní zámek), pthread_create = EAGAIN;
//  - glob() = chyba = žádná shoda ([file glob]), nftw() = -1 ([file delete] rekurzivně),
//    lstat() = stat(), access() podle stat(), readlink() = -1;
//  - usleep() / select() bez souborů: Pd je volá jen ve vlastním plánovači a při
//    čekání na GUI, libpd je v ACRSynth nepoužívá;
//  - fork / exec / pipe / signály / priority / uživatelé: -1 nebo 0.
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include <errno.h>
#include <glob.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include <ftw.h>
#include <netdb.h>
#include <sys/mman.h>
#include <sys/socket.h>

// Sockety

int socket(int domain, int type, int protocol)
{
	(void)domain;
	(void)type;
	(void)protocol;
	errno = ENOSYS;
	return -1;
}

int bind(int fd, const struct sockaddr* addr, socklen_t len)
{
	(void)fd;
	(void)addr;
	(void)len;
	errno = ENOSYS;
	return -1;
}

int listen(int fd, int backlog)
{
	(void)fd;
	(void)backlog;
	errno = ENOSYS;
	return -1;
}

int accept(int fd, struct sockaddr* addr, socklen_t* len)
{
	(void)fd;
	(void)addr;
	(void)len;
	errno = ENOSYS;
	return -1;
}

int connect(int fd, const struct sockaddr* addr, socklen_t len)
{
	(void)fd;
	(void)addr;
	(void)len;
	errno = ENOSYS;
	return -1;
}

ssize_t send(int fd, const void* buf, size_t len, int flags)
{
	(void)fd;
	(void)buf;
	(void)len;
	(void)flags;
	errno = ENOSYS;
	return -1;
}

ssize_t sendto(int fd, const void* buf, size_t len, int flags, const struct sockaddr* addr, socklen_t alen)
{
	(void)fd;
	(void)buf;
	(void)len;
	(void)flags;
	(void)addr;
	(void)alen;
	errno = ENOSYS;
	return -1;
}

ssize_t recv(int fd, void* buf, size_t len, int flags)
{
	(void)fd;
	(void)buf;
	(void)len;
	(void)flags;
	errno = ENOSYS;
	return -1;
}

ssize_t recvfrom(int fd, void* buf, size_t len, int flags, struct sockaddr* addr, socklen_t* alen)
{
	(void)fd;
	(void)buf;
	(void)len;
	(void)flags;
	(void)addr;
	(void)alen;
	errno = ENOSYS;
	return -1;
}

int setsockopt(int fd, int level, int name, const void* val, socklen_t len)
{
	(void)fd;
	(void)level;
	(void)name;
	(void)val;
	(void)len;
	errno = ENOSYS;
	return -1;
}

int getsockopt(int fd, int level, int name, void* val, socklen_t* len)
{
	(void)fd;
	(void)level;
	(void)name;
	(void)val;
	(void)len;
	errno = ENOSYS;
	return -1;
}

int getsockname(int fd, struct sockaddr* addr, socklen_t* len)
{
	(void)fd;
	(void)addr;
	(void)len;
	errno = ENOSYS;
	return -1;
}

int getpeername(int fd, struct sockaddr* addr, socklen_t* len)
{
	(void)fd;
	(void)addr;
	(void)len;
	errno = ENOSYS;
	return -1;
}

int shutdown(int fd, int how)
{
	(void)fd;
	(void)how;
	errno = ENOSYS;
	return -1;
}

int getaddrinfo(const char* node, const char* service, const struct addrinfo* hints, struct addrinfo** res)
{
	(void)node;
	(void)service;
	(void)hints;
	if (res)
		*res = 0;
	return EAI_FAIL;
}

void freeaddrinfo(struct addrinfo* res)
{
	(void)res;
}

const char* gai_strerror(int code)
{
	(void)code;
	return "no network";
}

const char* inet_ntop(int af, const void* src, char* dst, socklen_t size)
{
	(void)af;
	(void)src;
	if (dst && size)
		dst[0] = '\0';
	return dst;
}

int inet_pton(int af, const char* src, void* dst)
{
	(void)af;
	(void)src;
	(void)dst;
	return 0;
}

int ioctl(int fd, unsigned long request, ...)
{
	(void)fd;
	(void)request;
	errno = ENOSYS;
	return -1;
}

int select(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds, struct timeval* timeout)
{
	(void)nfds;
	(void)readfds;
	(void)writefds;
	(void)exceptfds;
	(void)timeout;
	return 0;
}

// Vlákna

int pthread_create(pthread_t* thread, const pthread_attr_t* attr, void* (*start)(void*), void* arg)
{
	(void)thread;
	(void)attr;
	(void)start;
	(void)arg;
	return EAGAIN;
}

int pthread_join(pthread_t thread, void** ret)
{
	(void)thread;
	(void)ret;
	return ESRCH;
}

pthread_t pthread_self(void)
{
	return 0;
}

int pthread_equal(pthread_t a, pthread_t b)
{
	return a == b;
}

int pthread_mutex_init(pthread_mutex_t* mutex, const pthread_mutexattr_t* attr)
{
	(void)mutex;
	(void)attr;
	return 0;
}

int pthread_mutex_destroy(pthread_mutex_t* mutex)
{
	(void)mutex;
	return 0;
}

int pthread_mutex_lock(pthread_mutex_t* mutex)
{
	(void)mutex;
	return 0;
}

int pthread_mutex_trylock(pthread_mutex_t* mutex)
{
	(void)mutex;
	return 0;
}

int pthread_mutex_unlock(pthread_mutex_t* mutex)
{
	(void)mutex;
	return 0;
}

int pthread_cond_init(pthread_cond_t* cond, const pthread_condattr_t* attr)
{
	(void)cond;
	(void)attr;
	return 0;
}

int pthread_cond_destroy(pthread_cond_t* cond)
{
	(void)cond;
	return 0;
}

int pthread_cond_wait(pthread_cond_t* cond, pthread_mutex_t* mutex)
{
	(void)cond;
	(void)mutex;
	return 0;
}

int pthread_cond_timedwait(pthread_cond_t* cond, pthread_mutex_t* mutex, const struct timespec* abstime)
{
	(void)cond;
	(void)mutex;
	(void)abstime;
	return ETIMEDOUT;
}

int pthread_cond_signal(pthread_cond_t* cond)
{
	(void)cond;
	return 0;
}

// Soubory

int glob(const char* pattern, int flags, int (*errfunc)(const char*, int), glob_t* pglob)
{
	(void)pattern;
	(void)flags;
	(void)errfunc;
	if (pglob)
	{
		pglob->gl_pathc = 0;
		pglob->gl_pathv = 0;
	}
	// newlib nemá GLOB_NOMATCH; [file glob] bere každou nenulovou hodnotu jako "nic"
	return GLOB_ABEND;
}

void globfree(glob_t* pglob)
{
	(void)pglob;
}

int nftw(const char* path, int (*fn)(const char*, const struct stat*, int, struct FTW*), int fds, int flags)
{
	(void)path;
	(void)fn;
	(void)fds;
	(void)flags;
	errno = ENOSYS;
	return -1;
}

int lstat(const char* path, struct stat* buf)
{
	return stat(path, buf);
}

int access(const char* path, int mode)
{
	(void)mode;
	struct stat Info;
	return stat(path, &Info);
}

ssize_t readlink(const char* path, char* buf, size_t size)
{
	(void)path;
	(void)buf;
	(void)size;
	errno = EINVAL;
	return -1;
}

// Procesy, signály, uživatelé, čas

int execl(const char* path, const char* arg, ...)
{
	(void)path;
	(void)arg;
	errno = ENOSYS;
	return -1;
}

int pipe(int fds[2])
{
	(void)fds;
	errno = ENOSYS;
	return -1;
}

int sigaction(int sig, const struct sigaction* act, struct sigaction* old)
{
	(void)sig;
	(void)act;
	(void)old;
	return 0;
}

int setitimer(int which, const struct itimerval* value, struct itimerval* old)
{
	(void)which;
	(void)value;
	(void)old;
	return 0;
}

int mlockall(int flags)
{
	(void)flags;
	return 0;
}

int munlockall(void)
{
	return 0;
}

uid_t getuid(void)
{
	return 0;
}

uid_t geteuid(void)
{
	return 0;
}

int setuid(uid_t uid)
{
	(void)uid;
	return 0;
}

int usleep(useconds_t usec)
{
	(void)usec;
	return 0;
}
