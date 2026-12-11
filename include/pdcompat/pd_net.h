//
// pd_net.h
//
// ACRSynth: síťové typy a konstanty BSD socketů pro překlad Pure Data (libpd) na
// Circle (newlib bez socketů). Pd je potřebuje jen pro GUI a objekty netsend /
// netreceive; všechny funkce jsou v src/synth/pd/pdcompat.c a vrací chybu
// (socket() = -1, getaddrinfo() = EAI_FAIL), takže síť v patchi jen „selže“.
// Vkládají ji náhradní hlavičky sys/socket.h, netinet/in.h, netinet/tcp.h,
// arpa/inet.h a netdb.h v této složce (jen kernel a kontrola aarch64).
//

#ifndef _pd_net_h
#define _pd_net_h

#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#include <sys/select.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t socklen_t;
typedef uint16_t sa_family_t;
typedef uint16_t in_port_t;
typedef uint32_t in_addr_t;

struct sockaddr
{
	sa_family_t sa_family;
	char sa_data[14];
};

struct sockaddr_storage
{
	sa_family_t ss_family;
	char ss_data[126];
};

struct in_addr
{
	in_addr_t s_addr;
};

struct sockaddr_in
{
	sa_family_t sin_family;
	in_port_t sin_port;
	struct in_addr sin_addr;
	char sin_zero[8];
};

struct in6_addr
{
	uint8_t s6_addr[16];
};

struct sockaddr_in6
{
	sa_family_t sin6_family;
	in_port_t sin6_port;
	uint32_t sin6_flowinfo;
	struct in6_addr sin6_addr;
	uint32_t sin6_scope_id;
};

struct ip_mreq
{
	struct in_addr imr_multiaddr;
	struct in_addr imr_interface;
};

struct ipv6_mreq
{
	struct in6_addr ipv6mr_multiaddr;
	unsigned ipv6mr_interface;
};

struct addrinfo
{
	int ai_flags;
	int ai_family;
	int ai_socktype;
	int ai_protocol;
	socklen_t ai_addrlen;
	struct sockaddr* ai_addr;
	char* ai_canonname;
	struct addrinfo* ai_next;
};

#define AF_UNSPEC		0
#define AF_INET			2
#define AF_INET6		10
#define PF_INET			AF_INET
#define PF_INET6		AF_INET6

#define SOCK_STREAM		1
#define SOCK_DGRAM		2

#define IPPROTO_IP		0
#define IPPROTO_TCP		6
#define IPPROTO_UDP		17
#define IPPROTO_IPV6		41

#define SOL_SOCKET		1
#define SO_REUSEADDR		2
#define SO_ERROR		4
#define SO_BROADCAST		6
#define SO_SNDBUF		7
#define SO_RCVBUF		8

#define TCP_NODELAY		1
#define IP_ADD_MEMBERSHIP	35
#define IP_DROP_MEMBERSHIP	36
#define IPV6_JOIN_GROUP		20
#define IPV6_LEAVE_GROUP	21
#define IPV6_V6ONLY		26

#define AI_PASSIVE		0x01
#define AI_V4MAPPED		0x08
#define AI_ALL			0x10

#define EAI_BADFLAGS		(-1)
#define EAI_FAIL		(-4)

#define INADDR_ANY		((in_addr_t) 0)
#define INET_ADDRSTRLEN		16
#define INET6_ADDRSTRLEN	46

#ifndef FIONBIO
#define FIONBIO			0x5421
#endif
#ifndef FIONREAD
#define FIONREAD		0x541B
#endif

#define htons(x)		__builtin_bswap16((uint16_t) (x))
#define ntohs(x)		__builtin_bswap16((uint16_t) (x))
#define htonl(x)		__builtin_bswap32((uint32_t) (x))
#define ntohl(x)		__builtin_bswap32((uint32_t) (x))

int socket(int domain, int type, int protocol);
int bind(int fd, const struct sockaddr* addr, socklen_t len);
int listen(int fd, int backlog);
int accept(int fd, struct sockaddr* addr, socklen_t* len);
int connect(int fd, const struct sockaddr* addr, socklen_t len);
ssize_t send(int fd, const void* buf, size_t len, int flags);
ssize_t sendto(int fd, const void* buf, size_t len, int flags, const struct sockaddr* addr, socklen_t alen);
ssize_t recv(int fd, void* buf, size_t len, int flags);
ssize_t recvfrom(int fd, void* buf, size_t len, int flags, struct sockaddr* addr, socklen_t* alen);
int setsockopt(int fd, int level, int name, const void* val, socklen_t len);
int getsockopt(int fd, int level, int name, void* val, socklen_t* len);
int getsockname(int fd, struct sockaddr* addr, socklen_t* len);
int getpeername(int fd, struct sockaddr* addr, socklen_t* len);
int shutdown(int fd, int how);
int getaddrinfo(const char* node, const char* service, const struct addrinfo* hints, struct addrinfo** res);
void freeaddrinfo(struct addrinfo* res);
const char* gai_strerror(int code);
const char* inet_ntop(int af, const void* src, char* dst, socklen_t size);
int inet_pton(int af, const char* src, void* dst);
int ioctl(int fd, unsigned long request, ...);

#ifdef __cplusplus
}
#endif

#endif
