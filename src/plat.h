/* PS5 File Type - what differs between the console and the PC test build. GPLv3 or later. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define sock_close closesocket
#define BAD_SOCK INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
typedef int sock_t;
#define sock_close close
#define BAD_SOCK (-1)
#endif

typedef struct { int pid; char name[40]; } proc_t;

void plat_init(void);
uint32_t plat_fw(void);                       /* 0x14200000, 0 = not known */
int plat_procs(proc_t *out, int max);         /* -1 = could not be read */
void plat_name_self(const char *name);
void plat_notify(const char *text);
void plat_crash_handlers(void);
void plat_sock_timeout(sock_t s, int ms);
int plat_connect(int port, int ms, sock_t *out); /* 127.0.0.1; 0 = connected */
void plat_sync(int fd);
int plat_mkdir(const char *p);
void plat_sleep_ms(int ms);
