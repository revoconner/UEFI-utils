"""
Server for file2url and url2file:
shares one folder over plain HTTP. 
No auth or anything, runs smooth even on iOS, what more can you expect
"""

print("Run it with no arguments to be asked for the folder and the port \n or include it directly: python getEfi.py [folder] [-p PORT] [-b ADDRESS]")
print("python will be python3 in anything other than windows \n python getEfi.py D:\\My_OpenSource\\EFI\\nettools -p 8080 -b 192.168.22.10")

## Or just use HFS, if you don't have python. But then why are inside an UEFI shell trying to upload/download files?

import argparse
import functools
import http.server
import os
import socket
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


class Handler(http.server.SimpleHTTPRequestHandler):
    def do_PUT(self):
        # translate_path drops .. and drive parts, so the target always stays inside the shared folder
        target = self.translate_path(self.path)
        if self.path.endswith("/") or os.path.isdir(target):
            self.send_error(400, "PUT needs a file name")
            return
        try:
            remaining = int(self.headers.get("Content-Length", ""))
        except ValueError:
            self.send_error(411, "Content-Length required")
            return
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target, "wb") as out:
            while remaining > 0:
                chunk = self.rfile.read(min(remaining, 1 << 16))
                if not chunk:
                    break
                out.write(chunk)
                remaining -= len(chunk)
        if remaining > 0:
            self.send_error(400, "Body shorter than Content-Length")
            return
        self.send_response(201, "Created")
        self.send_header("Content-Length", "0")
        self.end_headers()


def addresses():
    ## IPv4 addresses of server, the one where you are running this.
    ## On windows you get this via ipconfig /all, on unix, linux you get this via ifconfig -l 
    found = []
    try:
        # connecting a UDP socket sends nothing, it only makes the system pick the outgoing interface
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            probe.connect(("192.0.2.1", 9))
            found.append(probe.getsockname()[0])
    except OSError:
        pass
    try:
        found += socket.gethostbyname_ex(socket.gethostname())[2]
    except OSError:
        pass
    unique = []
    for ip in found:
        # 169.254 is what an adapter gives itself when it has no network, nothing can reach it there
        # Only claude can know this, so thanks claude!
        if ip not in unique and ip != "0.0.0.0" and not ip.startswith(("127.", "169.254.")):
            unique.append(ip)
    return unique


def ask():
    while True:
        text = input(f"Folder to share, Enter for {HERE}: ").strip().strip("\"'")
        folder = os.path.abspath(os.path.expanduser(text)) if text else HERE
        if os.path.isdir(folder):
            break
        print(f"{folder} is not a folder.")
    while True:
        text = input("Port, Enter for 8000: ").strip()
        if not text:
            return folder, 8000
        if text.isdigit() and 0 < int(text) < 65536:
            return folder, int(text)
        print("The port is a number from 1 to 65535.")


def main():
    parser = argparse.ArgumentParser(description="Share a folder over HTTP for url2file.efi and file2url.efi")
    parser.add_argument("folder", nargs="?", default=HERE, help="folder to share. default is is wherever this script is located")
    parser.add_argument("-p", "--port", type=int, default=8000, help="port, default 8000")
    parser.add_argument("-b", "--bind", default="0.0.0.0", help="address to listen on, default is every interface, but do get the IP since you will need it on EFI shell for this to work")
    args = parser.parse_args()

    folder, port = os.path.abspath(args.folder), args.port
    if len(sys.argv) == 1:
        try:
            folder, port = ask()
        except (EOFError, KeyboardInterrupt):
            return
    elif not os.path.isdir(folder):
        parser.error(f"{folder} is not a folder")

    try:
        server = http.server.ThreadingHTTPServer((args.bind, port), functools.partial(Handler, directory=folder))
    except OSError as err:
        sys.exit(f"Cannot listen on port {port}: {err}")

    ips = [args.bind] if args.bind != "0.0.0.0" else addresses()
    ip = ips[0] if ips else "ipaddress"
    print(f"\nSharing {folder}")
    print(f"file2url should upload at {ip}:{port} in the format:  file2url filename.ext http://{ip}:{port}/filename.ext")
    print(f"url2file downloads from the same folder\n  url2file http://{ip}:{port}/filename.ext")
    if not ips:
        print("Could not work out this device's IP address, look it up and put it in place of ipaddress.")
    elif len(ips) > 1:
        print(f"This device also has {', '.join(ips[1:])}, use one of those if {ip} is not reachable from the EFI machine.")
    print("Anyone who can reach this port can read and overwrite files in that folder. \n Don't use on a public network \n Ctrl+C to stop! \n")
    with server:
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
