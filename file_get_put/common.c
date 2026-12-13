/* Shared runtime for url2file.efi and file2url.efi. Freestanding: no EDK2, no libc. */

#include "common.h"
#include <stdarg.h>

EFI_SYSTEM_TABLE   *gST;
EFI_BOOT_SERVICES  *gBS;
EFI_SHELL_PROTOCOL *gShell;
UINT8               gIoBuf[IO_BUF_SIZE];

static EFI_RUNTIME_SERVICES *mRT;
static EFI_HANDLE            mImage;
static BOOLEAN               mAborted;

static EFI_GUID mTcp4ServiceBindingGuid = { 0x00720665, 0x67eb, 0x4a99, { 0xba, 0xf7, 0xd3, 0xc3, 0x3a, 0x1c, 0x7c, 0xc9 } };
static EFI_GUID mTcp4Guid               = { 0x65530bc7, 0xa359, 0x410f, { 0xb0, 0x10, 0x5a, 0xad, 0xc7, 0xec, 0x2b, 0x62 } };
static EFI_GUID mShellGuid              = { 0x6302d008, 0x7f9b, 0x4f30, { 0x87, 0xac, 0x60, 0xc9, 0xfe, 0xf5, 0xda, 0x4e } };
static EFI_GUID mShellParametersGuid    = { 0x752f3136, 0x4e16, 0x4fdc, { 0xa2, 0x2a, 0xe5, 0xf4, 0x68, 0x12, 0xf4, 0xca } };

/* Referenced by clang if any floating point sneaks in. */
int _fltused = 0;

/* Byte loops on purpose, clang emits calls to these for struct copies and there is no libc to provide them. */

void *memcpy(void *d, const void *s, size_t n)
{
    unsigned char *dd = d;
    const unsigned char *ss = s;
    while (n-- > 0) {
        *dd++ = *ss++;
    }
    return d;
}

void *memmove(void *d, const void *s, size_t n)
{
    unsigned char *dd = d;
    const unsigned char *ss = s;
    if (dd < ss) {
        while (n-- > 0) {
            *dd++ = *ss++;
        }
    } else if (dd > ss) {
        dd += n;
        ss += n;
        while (n-- > 0) {
            *--dd = *--ss;
        }
    }
    return d;
}

void *memset(void *d, int c, size_t n)
{
    unsigned char *dd = d;
    while (n-- > 0) {
        *dd++ = (unsigned char)c;
    }
    return d;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = a;
    const unsigned char *y = b;
    while (n-- > 0) {
        if (*x != *y) {
            return *x - *y;
        }
        x++;
        y++;
    }
    return 0;
}

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n] != 0) {
        n++;
    }
    return n;
}

static char Lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static BOOLEAN StartsNoCase(const char *s, const char *prefix)
{
    while (*prefix != 0) {
        if (Lower(*s) != Lower(*prefix)) {
            return FALSE;
        }
        s++;
        prefix++;
    }
    return TRUE;
}

static const char *StatusText(EFI_STATUS s)
{
    switch (s) {
    case EFI_SUCCESS:             return "Success";
    case EFI_INVALID_PARAMETER:   return "Invalid Parameter";
    case EFI_UNSUPPORTED:         return "Unsupported";
    case EFI_BAD_BUFFER_SIZE:     return "Bad Buffer Size";
    case EFI_NOT_READY:           return "Not Ready";
    case EFI_DEVICE_ERROR:        return "Device Error";
    case EFI_WRITE_PROTECTED:     return "Write Protected";
    case EFI_OUT_OF_RESOURCES:    return "Out of Resources";
    case EFI_VOLUME_FULL:         return "Volume Full";
    case EFI_NOT_FOUND:           return "Not Found";
    case EFI_ACCESS_DENIED:       return "Access Denied";
    case EFI_NO_RESPONSE:         return "No Response";
    case EFI_NO_MAPPING:          return "No Mapping";
    case EFI_TIMEOUT:             return "Time Out";
    case EFI_ABORTED:             return "Aborted";
    case EFI_PROTOCOL_ERROR:      return "Protocol Error";
    case EFI_NETWORK_UNREACHABLE: return "Network Unreachable";
    case EFI_HOST_UNREACHABLE:    return "Host Unreachable";
    case EFI_PORT_UNREACHABLE:    return "Port Unreachable";
    case EFI_CONNECTION_FIN:      return "Connection Closed";
    case EFI_CONNECTION_RESET:    return "Connection Reset";
    case EFI_CONNECTION_REFUSED:  return "Connection Refused";
    default:                      return NULL;
    }
}

static void PutChar(char **w, char *end, char c)
{
    if (*w < end) {
        *(*w)++ = c;
    }
}

static void PutStr(char **w, char *end, const char *s)
{
    while (*s != 0) {
        PutChar(w, end, *s++);
    }
}

static void PutNum(char **w, char *end, UINT64 v, unsigned base)
{
    char tmp[24];
    int  n = 0;
    do {
        unsigned d = (unsigned)(v % base);
        tmp[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
        v /= base;
    } while (v != 0);
    while (n > 0) {
        PutChar(w, end, tmp[--n]);
    }
}

static UINTN VFormat(char *out, UINTN size, const char *fmt, va_list ap)
{
    char *w = out;
    char *end = out + size - 1;

    while (*fmt != 0) {
        char c = *fmt++;
        if (c != '%') {
            PutChar(&w, end, c);
            continue;
        }
        c = *fmt++;
        switch (c) {
        case 'd': {
            int v = va_arg(ap, int);
            if (v < 0) {
                PutChar(&w, end, '-');
            }
            PutNum(&w, end, (UINT64)(v < 0 ? -(INT64)v : v), 10);
            break;
        }
        case 'u':
            PutNum(&w, end, va_arg(ap, unsigned), 10);
            break;
        case 'x':
            PutNum(&w, end, va_arg(ap, unsigned), 16);
            break;
        case 'l':
            if (*fmt != 0) {
                c = *fmt++;
            }
            PutNum(&w, end, va_arg(ap, UINT64), c == 'x' ? 16 : 10);
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            PutStr(&w, end, s != NULL ? s : "(null)");
            break;
        }
        case 'S': {
            const CHAR16 *s = va_arg(ap, const CHAR16 *);
            while (s != NULL && *s != 0) {
                PutChar(&w, end, (*s >= 0x20 && *s < 0x7f) ? (char)*s : '?');
                s++;
            }
            break;
        }
        case 'c':
            PutChar(&w, end, (char)va_arg(ap, int));
            break;
        case 'r': {
            EFI_STATUS  s = va_arg(ap, EFI_STATUS);
            const char *t = StatusText(s);
            if (t != NULL) {
                PutStr(&w, end, t);
            } else {
                PutStr(&w, end, "status 0x");
                PutNum(&w, end, s, 16);
            }
            break;
        }
        case 0:
            fmt--;
            break;
        default:
            PutChar(&w, end, '%');
            PutChar(&w, end, c);
            break;
        }
    }
    *w = 0;
    return (UINTN)(w - out);
}

UINTN SPrint(char *out, UINTN size, const char *fmt, ...)
{
    va_list ap;
    UINTN   n;
    va_start(ap, fmt);
    n = VFormat(out, size, fmt, ap);
    va_end(ap);
    return n;
}

void Print(const char *fmt, ...)
{
    char    text[400];
    CHAR16  wide[2 * sizeof(text) + 1];
    va_list ap;
    UINTN   n, i, w = 0;

    va_start(ap, fmt);
    n = VFormat(text, sizeof(text), fmt, ap);
    va_end(ap);
    for (i = 0; i < n; i++) {
        if (text[i] == '\n') {
            wide[w++] = '\r';
        }
        wide[w++] = (CHAR16)(unsigned char)text[i];
    }
    wide[w] = 0;
    gST->ConOut->OutputString(gST->ConOut, wide);
}

EFI_STATUS AppInit(EFI_HANDLE image, EFI_SYSTEM_TABLE *st, UINTN *argc, CHAR16 ***argv)
{
    EFI_SHELL_PARAMETERS_PROTOCOL *params = NULL;

    gST = st;
    gBS = st->BootServices;
    mRT = st->RuntimeServices;
    mImage = image;

    /* Same lookup order as EDK2's UefiShellLib, so a nested Shell is found the way its own tools find it. */
    if (EFI_ERROR(gBS->OpenProtocol(image, &mShellGuid, (VOID **)&gShell, image, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL)) || gShell == NULL) {
        if (EFI_ERROR(gBS->LocateProtocol(&mShellGuid, NULL, (VOID **)&gShell))) {
            gShell = NULL;
        }
    }
    if (gShell == NULL || EFI_ERROR(gBS->OpenProtocol(image, &mShellParametersGuid, (VOID **)&params, image, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL)) || params == NULL) {
        Print("This tool has to be started from a UEFI Shell, version 2.0 or newer.\n");
        return EFI_UNSUPPORTED;
    }
    *argc = params->Argc;
    *argv = params->Argv;
    return EFI_SUCCESS;
}

/* The Shell signals ExecutionBreak on Ctrl-C. CheckEvent clears the signal, so the result is latched. */
BOOLEAN Aborted(void)
{
    if (!mAborted && gShell != NULL && gShell->ExecutionBreak != NULL && gBS->CheckEvent(gShell->ExecutionBreak) == EFI_SUCCESS) {
        mAborted = TRUE;
    }
    return mAborted;
}

void Progress(UINT64 done, UINT64 total, BOOLEAN known)
{
    if (known) {
        Print("\r%lu / %lu KB", done / 1024, total / 1024);
    } else {
        Print("\r%lu KB", done / 1024);
    }
}

static BOOLEAN ParseIp(const char **text, EFI_IPv4_ADDRESS *ip)
{
    const char *p = *text;
    int         i;

    for (i = 0; i < 4; i++) {
        unsigned v = 0;
        int      digits = 0;
        while (*p >= '0' && *p <= '9' && digits < 3) {
            v = v * 10 + (unsigned)(*p++ - '0');
            digits++;
        }
        if (digits == 0 || v > 255) {
            return FALSE;
        }
        ip->Addr[i] = (UINT8)v;
        if (i < 3) {
            if (*p != '.') {
                return FALSE;
            }
            p++;
        }
    }
    *text = p;
    return TRUE;
}

BOOLEAN UrlParse(const CHAR16 *text, URL *url)
{
    char        a[sizeof(url->Path) + 64];
    const char *p = a;
    unsigned    port = 80;
    UINTN       n = 0, i;

    for (i = 0; text[i] != 0; i++) {
        if (text[i] < 0x21 || text[i] > 0x7e || n >= sizeof(a) - 1) {
            Print("The URL is too long, or has a space or a non ASCII character in it (percent encode those).\n");
            return FALSE;
        }
        a[n++] = (char)text[i];
    }
    a[n] = 0;

    if (StartsNoCase(p, "http://")) {
        p += 7;
    } else if (StartsNoCase(p, "https://")) {
        Print("HTTPS is not supported, only plain http://\n");
        return FALSE;
    } else {
        for (i = 0; i + 2 < n; i++) {
            if (a[i] == ':' && a[i + 1] == '/' && a[i + 2] == '/') {
                Print("Only http:// URLs are supported.\n");
                return FALSE;
            }
        }
    }

    if (!ParseIp(&p, &url->Ip) || (*p != 0 && *p != ':' && *p != '/')) {
        Print("The host has to be an IPv4 address like 192.168.1.10, names are not resolved.\n");
        return FALSE;
    }
    if (*p == ':') {
        p++;
        port = 0;
        for (i = 0; i < 5 && *p >= '0' && *p <= '9'; i++) {
            port = port * 10 + (unsigned)(*p++ - '0');
        }
        if (i == 0 || port == 0 || port > 65535 || (*p != 0 && *p != '/')) {
            Print("Bad port number in the URL.\n");
            return FALSE;
        }
    }
    url->Port = (UINT16)port;
    SPrint(url->Host, sizeof(url->Host), port == 80 ? "%u.%u.%u.%u" : "%u.%u.%u.%u:%u", url->Ip.Addr[0], url->Ip.Addr[1], url->Ip.Addr[2], url->Ip.Addr[3], port);

    n = strlen(p);
    if (n >= sizeof(url->Path)) {
        Print("The path in the URL is too long.\n");
        return FALSE;
    }
    if (n == 0) {
        url->Path[0] = '/';
        url->Path[1] = 0;
    } else {
        memcpy(url->Path, p, n + 1);
    }
    return TRUE;
}

static void OpenFailed(const char *verb, const CHAR16 *name, EFI_STATUS st)
{
    BOOLEAN hasDrive = FALSE;
    UINTN   i;

    for (i = 0; name[i] != 0; i++) {
        if (name[i] == ':') {
            hasDrive = TRUE;
        }
    }
    Print("Cannot %s %S: %r\n", verb, name, st);
    if (st == EFI_NOT_FOUND && !hasDrive) {
        Print("A name without a drive is looked up in the current directory. At a bare Shell> prompt there is none: switch first (fs0:) or give a full path like fs0:\\file.\n");
    }
}

EFI_STATUS FileOpenRead(const CHAR16 *name, SHELL_FILE_HANDLE *file, UINT64 *size)
{
    EFI_FILE_INFO *info;
    EFI_STATUS     st;

    *file = NULL;
    st = gShell->OpenFileByName(name, file, EFI_FILE_MODE_READ);
    if (EFI_ERROR(st) || *file == NULL) {
        OpenFailed("open", name, st);
        return EFI_ERROR(st) ? st : EFI_NOT_FOUND;
    }
    info = gShell->GetFileInfo(*file);
    if (info == NULL || (info->Attribute & EFI_FILE_DIRECTORY) != 0) {
        Print(info == NULL ? "Cannot read the size of %S\n" : "%S is a directory\n", name);
        if (info != NULL) {
            gBS->FreePool(info);
        }
        gShell->CloseFile(*file);
        *file = NULL;
        return EFI_INVALID_PARAMETER;
    }
    *size = info->FileSize;
    gBS->FreePool(info);
    return EFI_SUCCESS;
}

EFI_STATUS FileCreate(const CHAR16 *name, SHELL_FILE_HANDLE *file)
{
    EFI_FILE_INFO *info;
    EFI_STATUS     st;

    *file = NULL;
    st = gShell->CreateFile(name, 0, file);
    if (EFI_ERROR(st) || *file == NULL) {
        OpenFailed("create", name, st);
        return EFI_ERROR(st) ? st : EFI_NOT_FOUND;
    }
    /* CreateFile opens an existing file as it is. Cut it to zero length so a shorter download leaves no old tail behind. */
    info = gShell->GetFileInfo(*file);
    if (info != NULL) {
        st = EFI_SUCCESS;
        if ((info->Attribute & EFI_FILE_DIRECTORY) != 0) {
            Print("%S is a directory\n", name);
            st = EFI_INVALID_PARAMETER;
        } else if (info->FileSize != 0) {
            info->FileSize = 0;
            st = gShell->SetFileInfo(*file, info);
            if (EFI_ERROR(st)) {
                Print("Cannot overwrite the existing %S: %r\n", name, st);
            }
        }
        gBS->FreePool(info);
        if (EFI_ERROR(st)) {
            gShell->CloseFile(*file);
            *file = NULL;
            return st;
        }
    }
    return EFI_SUCCESS;
}

/* Wall clock seconds from GetTime, only good for measuring elapsed time. Returns 0 if GetTime fails. */
static UINT64 NowSeconds(void)
{
    EFI_TIME t;
    if (EFI_ERROR(mRT->GetTime(&t, NULL))) {
        return 0;
    }
    return ((UINT64)t.Year * 372 + (UINT64)t.Month * 31 + t.Day) * 86400ULL + (UINT64)t.Hour * 3600 + (UINT64)t.Minute * 60 + t.Second;
}

/* Spins on Poll plus CheckEvent, the TCP driver only makes progress while it is polled. Returns EFI_SUCCESS once the event fired, EFI_TIMEOUT, or EFI_ABORTED on Ctrl-C. The wall clock decides the timeout, the spin count is a backstop for firmware with a broken GetTime. */
static EFI_STATUS WaitEvent(NET_CONN *c, EFI_EVENT event, UINTN timeoutMs, BOOLEAN breakable)
{
    UINTN  spins = 0;
    UINT64 start = NowSeconds();

    for (;;) {
        c->Tcp->Poll(c->Tcp);
        if (gBS->CheckEvent(event) == EFI_SUCCESS) {
            return EFI_SUCCESS;
        }
        gBS->Stall(100);
        spins++;
        if ((spins & 255) != 0) {
            continue;
        }
        if (breakable && Aborted()) {
            return EFI_ABORTED;
        }
        if (start != 0) {
            UINT64 now = NowSeconds();
            if (now > start && (now - start) * 1000 > timeoutMs + 1000) {
                return EFI_TIMEOUT;
            }
        }
        if (spins * 100 > timeoutMs * 4000) {
            return EFI_TIMEOUT;
        }
    }
}

/* Waits for a posted token. On timeout or Ctrl-C the token is cancelled so the driver no longer points at our stack. */
static EFI_STATUS RunToken(NET_CONN *c, EFI_TCP4_COMPLETION_TOKEN *tok, UINTN timeoutMs)
{
    EFI_STATUS why = WaitEvent(c, tok->Event, timeoutMs, TRUE);
    if (why == EFI_SUCCESS) {
        return tok->Status;
    }
    c->Tcp->Cancel(c->Tcp, tok);
    WaitEvent(c, tok->Event, 1000, FALSE);
    return why;
}

void NetClose(NET_CONN *c)
{
    if (c->Tcp != NULL) {
        if (c->Connected) {
            EFI_TCP4_CLOSE_TOKEN ct;
            memset(&ct, 0, sizeof(ct));
            ct.CompletionToken.Event = c->Event;
            ct.CompletionToken.Status = EFI_NOT_READY;
            ct.AbortOnClose = c->Broken;
            if (!EFI_ERROR(c->Tcp->Close(c->Tcp, &ct))) {
                WaitEvent(c, c->Event, 3000, FALSE);
            }
        }
        c->Tcp->Configure(c->Tcp, NULL);
    }
    if (c->Event != NULL) {
        gBS->CloseEvent(c->Event);
    }
    if (c->Sb != NULL && c->Child != NULL) {
        c->Sb->DestroyChild(c->Sb, c->Child);
    }
    memset(c, 0, sizeof(*c));
}

/* One attempt on one network interface. EFI_NO_MAPPING means that interface has no IP address yet. */
static EFI_STATUS TryConnect(NET_CONN *c, EFI_HANDLE service, EFI_TCP4_CONFIG_DATA *cfg)
{
    EFI_TCP4_CONNECTION_TOKEN tok;
    EFI_STATUS                st;

    memset(c, 0, sizeof(*c));
    st = gBS->OpenProtocol(service, &mTcp4ServiceBindingGuid, (VOID **)&c->Sb, mImage, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (EFI_ERROR(st)) {
        c->Sb = NULL;
        return st;
    }
    st = c->Sb->CreateChild(c->Sb, &c->Child);
    if (EFI_ERROR(st)) {
        c->Child = NULL;
        return st;
    }
    st = gBS->OpenProtocol(c->Child, &mTcp4Guid, (VOID **)&c->Tcp, mImage, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (EFI_ERROR(st)) {
        c->Tcp = NULL;
    } else {
        st = c->Tcp->Configure(c->Tcp, cfg);
    }
    /* Event type 0: nothing is notified, the event is only signalled by the TCP driver and read with CheckEvent. */
    if (!EFI_ERROR(st)) {
        st = gBS->CreateEvent(0, TPL_CALLBACK, NULL, NULL, &c->Event);
        if (EFI_ERROR(st)) {
            c->Event = NULL;
        }
    }
    if (!EFI_ERROR(st)) {
        memset(&tok, 0, sizeof(tok));
        tok.CompletionToken.Event = c->Event;
        tok.CompletionToken.Status = EFI_NOT_READY;
        st = c->Tcp->Connect(c->Tcp, &tok);
        if (!EFI_ERROR(st)) {
            st = RunToken(c, &tok.CompletionToken, CONNECT_TIMEOUT_MS);
        }
    }
    if (EFI_ERROR(st)) {
        NetClose(c);
        return st;
    }
    c->Connected = TRUE;
    return EFI_SUCCESS;
}

EFI_STATUS NetConnect(NET_CONN *c, const URL *url)
{
    EFI_TCP4_CONFIG_DATA cfg;
    EFI_HANDLE          *handles = NULL;
    UINTN                count = 0, i, pass;
    EFI_STATUS           st, result = EFI_NO_MAPPING;

    memset(c, 0, sizeof(*c));
    st = gBS->LocateHandleBuffer(ByProtocol, &mTcp4ServiceBindingGuid, NULL, &count, &handles);
    if (EFI_ERROR(st) || count == 0 || handles == NULL) {
        Print("No TCP4 service found, the firmware network stack is not loaded.\n");
        return EFI_NOT_FOUND;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.TimeToLive = 64;
    cfg.AccessPoint.UseDefaultAddress = TRUE;
    cfg.AccessPoint.RemoteAddress = url->Ip;
    cfg.AccessPoint.RemotePort = url->Port;
    cfg.AccessPoint.ActiveFlag = TRUE;

    /* Up to ten seconds for DHCP to finish, as long as no interface has an address at all. */
    for (pass = 0; pass < 20; pass++) {
        for (i = 0; i < count && !Aborted(); i++) {
            st = TryConnect(c, handles[i], &cfg);
            if (!EFI_ERROR(st)) {
                gBS->FreePool(handles);
                return EFI_SUCCESS;
            }
            if (st != EFI_NO_MAPPING) {
                result = st;
            }
        }
        if (result != EFI_NO_MAPPING || Aborted()) {
            break;
        }
        if (pass == 0) {
            Print("Waiting for an IP address. If this never finishes, run: ifconfig -s eth0 dhcp\n");
        }
        gBS->Stall(500000);
    }
    gBS->FreePool(handles);
    if (Aborted()) {
        Print("Aborted.\n");
        return EFI_ABORTED;
    }
    if (result == EFI_NO_MAPPING) {
        Print("No network interface has an IP address.\n");
    } else {
        Print("Cannot connect to %s: %r\n", url->Host, result);
    }
    return result;
}

EFI_STATUS NetSend(NET_CONN *c, const VOID *buf, UINTN len)
{
    EFI_TCP4_IO_TOKEN      tok;
    EFI_TCP4_TRANSMIT_DATA td;
    EFI_STATUS             st;

    if (len == 0) {
        return EFI_SUCCESS;
    }
    memset(&tok, 0, sizeof(tok));
    memset(&td, 0, sizeof(td));
    td.Push = TRUE;
    td.DataLength = (UINT32)len;
    td.FragmentCount = 1;
    td.FragmentTable[0].FragmentLength = (UINT32)len;
    td.FragmentTable[0].FragmentBuffer = (VOID *)buf;
    tok.CompletionToken.Event = c->Event;
    tok.CompletionToken.Status = EFI_NOT_READY;
    tok.Packet.TxData = &td;
    st = c->Tcp->Transmit(c->Tcp, &tok);
    if (!EFI_ERROR(st)) {
        st = RunToken(c, &tok.CompletionToken, IO_TIMEOUT_MS);
    }
    if (EFI_ERROR(st)) {
        c->Broken = TRUE;
        c->Error = st;
    }
    return st;
}

INTN NetRecv(NET_CONN *c, VOID *buf, UINTN max)
{
    EFI_TCP4_IO_TOKEN     tok;
    EFI_TCP4_RECEIVE_DATA rd;
    EFI_STATUS            st;

    memset(&tok, 0, sizeof(tok));
    memset(&rd, 0, sizeof(rd));
    rd.DataLength = (UINT32)max;
    rd.FragmentCount = 1;
    rd.FragmentTable[0].FragmentLength = (UINT32)max;
    rd.FragmentTable[0].FragmentBuffer = buf;
    tok.CompletionToken.Event = c->Event;
    tok.CompletionToken.Status = EFI_NOT_READY;
    tok.Packet.RxData = &rd;
    st = c->Tcp->Receive(c->Tcp, &tok);
    if (!EFI_ERROR(st)) {
        st = RunToken(c, &tok.CompletionToken, IO_TIMEOUT_MS);
    }
    /* The driver reports the server's FIN either from Receive itself or through the token. */
    if (st == EFI_CONNECTION_FIN) {
        return 0;
    }
    if (EFI_ERROR(st)) {
        c->Broken = TRUE;
        c->Error = st;
        return -1;
    }
    return (INTN)rd.DataLength;
}

/* Finds a header in the NUL terminated response head and returns its value, or NULL. The status line is skipped because the search starts after the first line break. */
static const char *HeaderValue(const char *head, const char *name)
{
    UINTN       n = strlen(name);
    const char *p = head;

    while (*p != 0) {
        if (*p++ != '\n') {
            continue;
        }
        if (StartsNoCase(p, name) && p[n] == ':') {
            p += n + 1;
            while (*p == ' ' || *p == '\t') {
                p++;
            }
            return p;
        }
    }
    return NULL;
}

static void CopyLine(char *dst, UINTN size, const char *src)
{
    UINTN i = 0;
    while (i + 1 < size && src[i] != 0 && src[i] != '\r' && src[i] != '\n') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

EFI_STATUS HttpReadHead(NET_CONN *c, HTTP_RESP *r, UINTN *bodyOff, UINTN *bodyLen)
{
    char       *b = (char *)gIoBuf;
    const char *v;
    UINTN       have = 0, end = 0, i;

    memset(r, 0, sizeof(*r));
    *bodyOff = 0;
    *bodyLen = 0;

    /* The head ends at the first empty line. Anything that came with it in the same read is body. */
    while (end == 0) {
        INTN n;
        if (have >= 16384) {
            return EFI_PROTOCOL_ERROR;
        }
        n = NetRecv(c, b + have, IO_BUF_SIZE - 1 - have);
        if (n <= 0) {
            return n == 0 ? EFI_CONNECTION_FIN : c->Error;
        }
        have += (UINTN)n;
        for (i = 0; i + 1 < have && end == 0; i++) {
            if (b[i] != '\n') {
                continue;
            }
            if (b[i + 1] == '\n') {
                end = i + 2;
            } else if (i + 2 < have && b[i + 1] == '\r' && b[i + 2] == '\n') {
                end = i + 3;
            }
        }
    }
    b[end - 1] = 0;

    if (!StartsNoCase(b, "HTTP/")) {
        return EFI_PROTOCOL_ERROR;
    }
    CopyLine(r->Line, sizeof(r->Line), b);
    v = b;
    while (*v != 0 && *v != ' ' && *v != '\n') {
        v++;
    }
    while (*v == ' ') {
        v++;
    }
    for (i = 0; i < 3 && v[i] >= '0' && v[i] <= '9'; i++) {
        r->Status = r->Status * 10 + (v[i] - '0');
    }
    if (i != 3) {
        return EFI_PROTOCOL_ERROR;
    }

    v = HeaderValue(b, "Content-Length");
    if (v != NULL && *v >= '0' && *v <= '9') {
        r->HasLength = TRUE;
        while (*v >= '0' && *v <= '9') {
            r->Length = r->Length * 10 + (UINT64)(*v++ - '0');
        }
    }
    v = HeaderValue(b, "Transfer-Encoding");
    while (v != NULL && *v != 0 && *v != '\r' && *v != '\n') {
        if (StartsNoCase(v, "chunked")) {
            r->Chunked = TRUE;
            break;
        }
        v++;
    }
    v = HeaderValue(b, "Location");
    if (v != NULL) {
        CopyLine(r->Location, sizeof(r->Location), v);
    }

    *bodyOff = end;
    *bodyLen = have - end;
    return EFI_SUCCESS;
}
