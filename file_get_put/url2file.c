// url2file.efi
// Just like the name, it does the exact opposite of what the other one does. Fancy!!
// Someone needs to serve file over a ipv4 address via http only for this to work, but yeah you download files.

#include "common.h"

// Takes the last path segment of the URL as the local file name, without any query string. 
// Nothing fancy again. You expect way too much of me!
static BOOLEAN NameFromPath(const char *path, CHAR16 *name, UINTN max)
{
    UINTN start = 0, end, i;

    for (end = 0; path[end] != 0 && path[end] != '?' && path[end] != '#'; end++) {
        if (path[end] == '/') {
            start = end + 1;
        }
    }
    if (end == start || end - start >= max) {
        return FALSE;
    }
    for (i = start; i < end; i++) {
        name[i - start] = (CHAR16)(unsigned char)path[i];
    }
    name[end - start] = 0;
    return TRUE;
}

EFI_STATUS EFIAPI EfiMain(EFI_HANDLE image, EFI_SYSTEM_TABLE *systemTable)
{
    CHAR16          **argv;
    CHAR16            derived[256];
    const CHAR16     *name;
    SHELL_FILE_HANDLE file = NULL;
    NET_CONN          conn;
    HTTP_RESP         resp;
    URL               url;
    UINTN             argc, off, len;
    UINT64            got = 0, shown = 0;
    EFI_STATUS        st;

    st = AppInit(image, systemTable, &argc, &argv);
    if (EFI_ERROR(st)) {
        return st;
    }
    if (argc < 2 || argc > 3) {
        Print("Downloads a file over HTTP.\n\n  url2file <url> [file]\n\n  url    http://x.x.x.x[:port]/path, where the <path> is the filename so it's more like path.ext.\n The host must be an IPv4 address\n\nExample: url2file http://192.168.1.10:8000/filename.ext\n");
        return EFI_INVALID_PARAMETER;
    }
    if (!UrlParse(argv[1], &url)) {
        return EFI_INVALID_PARAMETER;
    }
    if (argc == 3) {
        name = argv[2];
    } else if (NameFromPath(url.Path, derived, sizeof(derived) / sizeof(derived[0]))) {
        name = derived;
    } else {
        Print("The URL does not end in a file name, give one, include extension at the end, if present: url2file <url> <file>\n");
        return EFI_INVALID_PARAMETER;
    }

    st = NetConnect(&conn, &url);
    if (EFI_ERROR(st)) {
        return st;
    }

    len = SPrint((char *)gIoBuf, IO_BUF_SIZE, "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: url2file.efi\r\nAccept: */*\r\nConnection: close\r\n\r\n", url.Path, url.Host);
    st = NetSend(&conn, gIoBuf, len);
    if (!EFI_ERROR(st)) {
        st = HttpReadHead(&conn, &resp, &off, &len);
    }
    if (EFI_ERROR(st)) {
        Print("No usable answer from %s: %r\n", url.Host, st);
        goto done;
    }
    if (resp.Status != 200) {
        Print("Server answered: %s\n", resp.Line);
        if (resp.Location[0] != 0) {
            Print("It points to: %s\n", resp.Location);
        }
        st = resp.Status == 404 ? EFI_NOT_FOUND : EFI_PROTOCOL_ERROR;
        goto done;
    }
    if (resp.Chunked) {
        Print("The server sent a chunked body, which this tool does not decode.\n");
        st = EFI_UNSUPPORTED;
        goto done;
    }

    // The local file is only targeted  after the servers 200
    // This is to prevent overwriting something that exists with corrupted stuff. 
    st = FileCreate(name, &file);
    if (EFI_ERROR(st)) {
        goto done;
    }

    for (;;) {
        INTN n;
        if (resp.HasLength && got + len > resp.Length) {
            len = (UINTN)(resp.Length - got);
        }
        if (len > 0) {
            UINTN wrote = len;
            st = gShell->WriteFile(file, &wrote, gIoBuf + off);
            if (!EFI_ERROR(st) && wrote != len) {
                st = EFI_VOLUME_FULL;
            }
            if (EFI_ERROR(st)) {
                Print("\nWrite to %S failed: %r\n", name, st);
                break;
            }
            got += len;
            if (got - shown >= 1024 * 1024) {
                shown = got;
                Progress(got, resp.Length, resp.HasLength);
            }
        }
        if (resp.HasLength && got >= resp.Length) {
            break;
        }
        n = NetRecv(&conn, gIoBuf, IO_BUF_SIZE);
        if (n == 0) {
            if (resp.HasLength) {
                Print("\nThe server closed the connection early, %lu of %lu bytes arrived.\n", got, resp.Length);
                st = EFI_DEVICE_ERROR;
            }
            break;
        }
        if (n < 0) {
            st = conn.Error;
            Print("\nReceive failed after %lu bytes: %r\n", got, st);
            break;
        }
        off = 0;
        len = (UINTN)n;
    }

    if (!EFI_ERROR(st)) {
        if (shown != 0) {
            Progress(got, resp.Length, resp.HasLength);
            Print("\n");
        }
        Print("Saved %S, %lu bytes\n", name, got);
    } else {
        Print("%S is incomplete.\n", name);
    }

done:
    if (file != NULL) {
        gShell->CloseFile(file);
    }
    NetClose(&conn);
    return st;
}
