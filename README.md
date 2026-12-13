# UEFI utilies
Some small UEFI shell quality of life tools. 

Targeted at x64, compiled binaries will be in the release sections.
This is an ongoing project, will be adding more stuff in the future


## Binaries and source code added (so far)
- url2file: Downloads a file over http
    - Needs IPv4, no auth, TCP connection. It fetches via GET.  
- file2url: Uploads a file over http (need a simple server listening on the IP)
    - Needs IPv4 server listening for a PUT without auth. Do not use over public network. Unless you are into that sort of thing.
- bsfix - Keyboard fix for UTF-8 based ios layout when connecting over terminal. Tested in UTM SE.
    - This makes backspace acts like backspace and not delete. Claude wanted me to use CTRL+H, not acceptable! 
- keyfix - same thing as the other one, except for this is for Putty on Windows.
    - You dont really need it if using windows terminal.
- Included: python getEfi.py. Its a small server you can run to get and serve files to those two binaries above. Instructions in the file itself. 


## I also have a SSH server for UEFI shell
**That it's own repository at [SSHd UEFI Shell Server](https://github.com/revoconner/EFI-sshServer)**

## Fun little thing: 

 - To add everything to PATH in the shell, so you don't have to go searching for the drivers and utils,
 - put everything in subfolder in EFI\ and add it recursively using startup.nsh file.
 - `edit sstartup.nsh` in the root fs0:
```UEFI
echo -off
for %a in fs0:\efi\*
    set path %path%;%a
endfor
```
- Enjoy from next boot
