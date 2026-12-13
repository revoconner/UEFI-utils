// Shared runtime for url2file.efi and file2url.efi: 
// console output
// Shell file access
//  TCP4 client
// the HTTP response parser 
// Include this in the .c, my man
#ifndef NETTOOLS_COMMON_H_
#define NETTOOLS_COMMON_H_

#include "uefi.h"

#define IO_BUF_SIZE        (1024 * 1024)
#define CONNECT_TIMEOUT_MS 15000
#define IO_TIMEOUT_MS      60000

extern EFI_SYSTEM_TABLE   *gST;
extern EFI_BOOT_SERVICES  *gBS;
extern EFI_SHELL_PROTOCOL *gShell;

//request headers, response headers, file data in one buffer.
extern UINT8 gIoBuf[IO_BUF_SIZE];

void  *memcpy(void *d, const void *s, size_t n);
void  *memmove(void *d, const void *s, size_t n);
void  *memset(void *d, int c, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);

/* Sets the globals and fetches argc and argv from the Shell. Fails when not started from a UEFI Shell 2.x.
- Claude  */
EFI_STATUS AppInit(EFI_HANDLE image, EFI_SYSTEM_TABLE *st, UINTN *argc, CHAR16 ***argv);

/* Formats %d %u %x %lu %lx %s (char *) %S (CHAR16 *) %c %r (EFI_STATUS) %%. SPrint returns the length written, without the terminator.
-claude */
void  Print(const char *fmt, ...);
UINTN SPrint(char *out, UINTN size, const char *fmt, ...);

// TRUE once Ctrl-C is sent
BOOLEAN Aborted(void);

// Redraws the progress line.
//  total is ignored unless known is TRUE. 
void Progress(UINT64 done, UINT64 total, BOOLEAN known);

typedef struct {
    EFI_IPv4_ADDRESS Ip;
    UINT16           Port;
    char             Host[32];
    char             Path[1024];
} URL;

// Accepts http://a.b.c.d[:port][/path]
// returns true or false
BOOLEAN UrlParse(const CHAR16 *text, URL *url);

EFI_STATUS FileOpenRead(const CHAR16 *name, SHELL_FILE_HANDLE *file, UINT64 *size);
EFI_STATUS FileCreate(const CHAR16 *name, SHELL_FILE_HANDLE *file);

typedef struct {
    EFI_SERVICE_BINDING_PROTOCOL *Sb;
    EFI_HANDLE                    Child;
    EFI_TCP4_PROTOCOL            *Tcp;
    EFI_EVENT                     Event;
    BOOLEAN                       Connected;
    BOOLEAN                       Broken;
    EFI_STATUS                    Error;
} NET_CONN;

EFI_STATUS NetConnect(NET_CONN *c, const URL *url);

// Blocks until the whole buffer is sent and acknowledged. 
EFI_STATUS NetSend(NET_CONN *c, const VOID *buf, UINTN len);

// Returns the number of bytes received, 0 on server con close, -1 on error with the reason in c ---> Error.
INTN NetRecv(NET_CONN *c, VOID *buf, UINTN max);

void NetClose(NET_CONN *c);

typedef struct {
    int     Status;
    BOOLEAN HasLength;
    UINT64  Length;
    BOOLEAN Chunked;
    char    Line[96];
    char    Location[256];
} HTTP_RESP;

// Reads the response header into gIoBuf. Body bytes that arrived with it are left at gIoBuf + *bodyOff, *bodyLen of them. Prints nothing. 
// - claude*/
EFI_STATUS HttpReadHead(NET_CONN *c, HTTP_RESP *r, UINTN *bodyOff, UINTN *bodyLen);

#endif
