// file2url.efi: uploads one file with an HTTP PUT. No SSL or anything fancy here. You get a file from a simple server.
// What else can you expect!
// Appends the local file's own name to a URL path that ends in a slash, the way curl -T does.
// so if you have a server running say 192.168.70.10 at port 8080 listening, 
// you can throw in a file or screenshot from inside efi using url2file filename.ext http://192.168.70.10:8080/filename_new.ext 
#include "common.h"

// Thaks to whoever tried to adapt CURL 
// I can't find your repository, but I owe you one for sure to have made this one work. 


static BOOLEAN AppendName(URL *url, const CHAR16 *file)
{
    UINTN n = strlen(url->Path);
    UINTN start = 0, i;

    for (i = 0; file[i] != 0; i++) {
        if (file[i] == '\\' || file[i] == '/' || file[i] == ':') {
            start = i + 1;
        }
    }
    for (i = start; file[i] != 0; i++) {
        if (file[i] < 0x21 || file[i] > 0x7e || file[i] == '%' || file[i] == '?' || file[i] == '#' || n + 1 >= sizeof(url->Path)) {
            return FALSE;
        }
        url->Path[n++] = (char)file[i];
    }
    url->Path[n] = 0;
    return (BOOLEAN)(i != start);
}

EFI_STATUS EFIAPI EfiMain(EFI_HANDLE image, EFI_SYSTEM_TABLE *systemTable)
{
    CHAR16          **argv;
    SHELL_FILE_HANDLE file = NULL;
    NET_CONN          conn;
    HTTP_RESP         resp;
    URL               url;
    UINTN             argc, have, off, len;
    UINT64            total = 0, sent = 0;
    EFI_STATUS        st;

    st = AppInit(image, systemTable, &argc, &argv);
    if (EFI_ERROR(st)) {
        return st;
    }
    if (argc != 3) {
        Print("Uploads a file with an HTTP PUT.\n\n  file2url <file> <url>\n\n  file   local file to send\n  url    http://x.x.x.x[:port]/path, the host must be an IPv4 address.\n         if you just end at / the filename will be the same as it is on the EFI disk.\n\nExample: file2url dump.log http://192.168.1.10:8000/ will get you dump.log\n");
        return EFI_INVALID_PARAMETER;
    }
    if (!UrlParse(argv[2], &url)) {
        return EFI_INVALID_PARAMETER;
    }
    if (url.Path[strlen(url.Path) - 1] == '/' && !AppendName(&url, argv[1])) {
        Print("The local name cannot be same as the remote one Put a filename at the end. Read the help section brother with -h.\n");
        return EFI_INVALID_PARAMETER;
    }
    st = FileOpenRead(argv[1], &file, &total);
    if (EFI_ERROR(st)) {
        return st;
    }
    st = NetConnect(&conn, &url);
    if (EFI_ERROR(st)) {
        gShell->CloseFile(file);
        return st;
    }

    // Big packets on good network or something. I tested it on LAN and wifi 7. Over the net, this might fail, who knows. 
    have = SPrint((char *)gIoBuf, IO_BUF_SIZE, "PUT %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: file2url.efi\r\nContent-Type: application/octet-stream\r\nContent-Length: %lu\r\nConnection: close\r\n\r\n", url.Path, url.Host, total);
    do {
        UINTN want = IO_BUF_SIZE - have;
        UINTN size;
        if (want > total - sent) {
            want = (UINTN)(total - sent);
        }
        size = want;
        if (want > 0) {
            st = gShell->ReadFile(file, &size, gIoBuf + have);
            if (!EFI_ERROR(st) && size != want) {
                st = EFI_DEVICE_ERROR;
            }
            if (EFI_ERROR(st)) {
                Print("\nRead from %S failed after %lu bytes: %r\n", argv[1], sent, st);
                conn.Broken = TRUE;
                goto done;
            }
        }
        st = NetSend(&conn, gIoBuf, have + size);
        if (EFI_ERROR(st)) {
            break;
        }
        sent += size;
        have = 0;
        if (total > IO_BUF_SIZE) {
            Progress(sent, total, TRUE);
        }
    } while (sent < total);
    if (total > IO_BUF_SIZE) {
        Print("\n");
    }

    if (EFI_ERROR(st)) {
        Print("Send failed after %lu of %lu bytes: %r\n", sent, total, st);
        /* A server that refuses the upload answers and hangs up without reading the body. Show that answer if it can still be read.
        - Thanks claude! */
        if (st != EFI_ABORTED && !EFI_ERROR(HttpReadHead(&conn, &resp, &off, &len))) {
            Print("Server answered: %s\n", resp.Line);
        }
        goto done;
    }

    st = HttpReadHead(&conn, &resp, &off, &len);
    if (EFI_ERROR(st)) {
        Print("The file was sent, but the server gave no usable answer: %r\n", st);
        goto done;
    }
    if (resp.Status < 200 || resp.Status > 299) {
        Print("Server answered: %s\n", resp.Line);
        if (resp.Status == 405 || resp.Status == 501) {
            Print("You need a server working on the URL you send this to and it needs to be simple. \n The easiest way to handle this is to have python and run python -m http.server 8080\n");
        }
        st = EFI_PROTOCOL_ERROR;
    } else {
        Print("Uploaded %S, %lu bytes. Server replied: %s\n", argv[1], total, resp.Line);
    }

done:
    gShell->CloseFile(file);
    NetClose(&conn);
    return st;
}
