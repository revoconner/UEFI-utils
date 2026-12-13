/* bsfix.c (Its backspace key, I promise) 

UEFI driver for a serial console connection on iOS. 
Compiled this inside iOS using not gonna name the awesome app, but it is something to do with shell and all. 
Should also work in mac, since it also uses utf-8. (I think)

Pretty much the same thing as the other one, except it is way more helpful.
Have you experienced iOS typing experience?  Now imagine that horror with the added benefit that backspace doesnt work!! 
load path\to\bsfix.efi 
As far as I am concerned, reconnect -r only flickered on UTM se, so I added it to nsh. 
For the other one, it was not needed. Add only whats needed in startup.nsh to compile.

Oh also if you do compile on iOS using the llvm clang, you will likely run into the error. Solution is in the README.md for this folder.

    clang: warning: -lunwind: 'linker' input unused [-Wunused-command-line-argument]
    error: invalid exception model
*/

typedef unsigned long long UINTN;
typedef unsigned long long EFI_STATUS;
typedef unsigned short CHAR16;
typedef void *EFI_HANDLE;

#define EFIAPI __attribute__((ms_abi))
#define SCAN_DELETE 0x08
#define CHAR_BACKSPACE 0x08

typedef struct {
    unsigned int Data1;
    unsigned short Data2, Data3;
    unsigned char Data4[8];
} EFI_GUID;

typedef struct {
    unsigned long long Signature;
    unsigned int Revision, HeaderSize, CRC32, Reserved;
} EFI_TABLE_HEADER;

typedef struct {
    unsigned short ScanCode;
    CHAR16 UnicodeChar;
} EFI_INPUT_KEY;

typedef struct {
    EFI_INPUT_KEY Key;
    unsigned int KeyShiftState;
    unsigned char KeyToggleState;
} EFI_KEY_DATA;

typedef struct TEXT_IN TEXT_IN;
struct TEXT_IN {
    void *Reset;
    EFI_STATUS (EFIAPI *ReadKeyStroke)(TEXT_IN *This, EFI_INPUT_KEY *Key);
    void *WaitForKey;
};

typedef struct TEXT_IN_EX TEXT_IN_EX;
struct TEXT_IN_EX {
    void *Reset;
    EFI_STATUS (EFIAPI *ReadKeyStrokeEx)(TEXT_IN_EX *This, EFI_KEY_DATA *KeyData);
};

typedef struct TEXT_OUT TEXT_OUT;
struct TEXT_OUT {
    void *Reset;
    EFI_STATUS (EFIAPI *OutputString)(TEXT_OUT *This, const CHAR16 *String);
};

// Only handleprotocol  here 
typedef struct {
    EFI_TABLE_HEADER Hdr;
    void *Skipped[16];
    EFI_STATUS (EFIAPI *HandleProtocol)(EFI_HANDLE Handle, const EFI_GUID *Protocol, void **Interface);
} EFI_BOOT_SERVICES;

typedef struct {
    EFI_TABLE_HEADER Hdr;
    CHAR16 *FirmwareVendor;
    unsigned int FirmwareRevision;
    EFI_HANDLE ConsoleInHandle;
    TEXT_IN *ConIn;
    EFI_HANDLE ConsoleOutHandle;
    TEXT_OUT *ConOut;
    EFI_HANDLE StandardErrorHandle;
    TEXT_OUT *StdErr;
    void *RuntimeServices;
    EFI_BOOT_SERVICES *BootServices;
} EFI_SYSTEM_TABLE;

static const EFI_GUID TextInExGuid = {
    0xdd9e7534, 0x7762, 0x4698, {0x8c, 0x14, 0xf5, 0x85, 0x17, 0xa6, 0x25, 0xaa}
};

static EFI_STATUS (EFIAPI *OrigRead)(TEXT_IN *, EFI_INPUT_KEY *);
static EFI_STATUS (EFIAPI *OrigReadEx)(TEXT_IN_EX *, EFI_KEY_DATA *);

static void FixKey(EFI_INPUT_KEY *Key) {
    if (Key->ScanCode == SCAN_DELETE && Key->UnicodeChar == 0) {
        Key->ScanCode = 0;
        Key->UnicodeChar = CHAR_BACKSPACE;
    }
}

static EFI_STATUS EFIAPI HookRead(TEXT_IN *This, EFI_INPUT_KEY *Key) {
    EFI_STATUS Status = OrigRead(This, Key);
    if (Status == 0 && Key) FixKey(Key);
    return Status;
}

static EFI_STATUS EFIAPI HookReadEx(TEXT_IN_EX *This, EFI_KEY_DATA *KeyData) {
    EFI_STATUS Status = OrigReadEx(This, KeyData);
    if (Status == 0 && KeyData) FixKey(&KeyData->Key);
    return Status;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE Image, EFI_SYSTEM_TABLE *St) {
    TEXT_IN_EX *InEx = 0;

    OrigRead = St->ConIn->ReadKeyStroke;
    St->ConIn->ReadKeyStroke = HookRead;

    if (St->BootServices->HandleProtocol(St->ConsoleInHandle, &TextInExGuid, (void **)&InEx) == 0 && InEx) {
        OrigReadEx = InEx->ReadKeyStrokeEx;
        InEx->ReadKeyStrokeEx = HookReadEx;
        St->ConOut->OutputString(St->ConOut, u"bsfix: hooked ConIn and ConInEx\r\n");
    } else {
        St->ConOut->OutputString(St->ConOut, u"bsfix: hooked ConIn only\r\n");
    }
    return 0;
}
