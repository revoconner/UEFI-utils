/*
keyfix.efi because I am not gonna use ctrl+H for backspace over terminal COM. What am I, some kind of a caveman?
Also its only been tested on the 104-key US ANSI  keyboard layout, your mileage may vary
Now backspace acts like bacskpace and not delete. Del, page up ,page down etc work as well, so you can scroll the screen buffer.
Hooks in conIn Conout
--------------------------------------------
Write in startup.nsh via

fs0:> edit startup.nsh (it works like nano, except ctrl+x is F3 because fancy woooo)
fs0:>  load path\to\keyfix.efi
fs0:> F3, then press Y, adn then enter to save.
------------------------------------------------

Do not use reconnect -r when connecting from windows, as you will more likely than not loose connection. 

Putty aint doing things like them qemu utm ios counterpart! Putty is hardcore!
*/

typedef unsigned long long UINTN;
typedef unsigned long long EFI_STATUS;
typedef unsigned short CHAR16;
typedef void *EFI_HANDLE;

#define EFIAPI __attribute__((ms_abi))

#define SCAN_DELETE 0x08
#define SCAN_PAGE_UP 0x09
#define SCAN_PAGE_DOWN 0x0A
#define SCAN_ESC 0x17
#define CHAR_BACKSPACE 0x08
#define CHAR_ESC 0x1B

// How long to wait for the rest of a sequence. Not forever!
#define WAIT_STEP_US 2000
#define WAIT_TRIES 25

#define QUEUE_MAX 16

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

// HandleProtocol is the 17th function pointer in the table and Stall is the 29th. 
typedef struct {
    EFI_TABLE_HEADER Hdr;
    void *Skipped1[16];
    EFI_STATUS (EFIAPI *HandleProtocol)(EFI_HANDLE Handle, const EFI_GUID *Protocol, void **Interface);
    void *Skipped2[11];
    EFI_STATUS (EFIAPI *Stall)(UINTN Microseconds);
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

// The digit in ESC [ <digit> ~ and the scan code it turns into. 
// ---------Add rows here for more keys.------------------
typedef struct {
    CHAR16 Digit;
    unsigned short ScanCode;
} SEQ_MAP;

static const SEQ_MAP SeqMap[] = {
    {u'3', SCAN_DELETE},
    {u'5', SCAN_PAGE_UP},
    {u'6', SCAN_PAGE_DOWN},
};
#define SEQ_MAP_COUNT (sizeof(SeqMap) / sizeof(SeqMap[0]))

// Held is the part of a possible sequence read so far
// Queue is keys ready to hand out
typedef struct {
    EFI_KEY_DATA Held[4];
    int HeldCount;
    EFI_KEY_DATA Queue[QUEUE_MAX];
    int Head, Count;
} SEQ_STATE;

typedef EFI_STATUS (*KEY_READER)(void *This, EFI_KEY_DATA *Out);

static const EFI_GUID TextInExGuid = {
    0xdd9e7534, 0x7762, 0x4698, {0x8c, 0x14, 0xf5, 0x85, 0x17, 0xa6, 0x25, 0xaa}
};

static EFI_BOOT_SERVICES *Bs;
static EFI_STATUS (EFIAPI *OrigRead)(TEXT_IN *, EFI_INPUT_KEY *);
static EFI_STATUS (EFIAPI *OrigReadEx)(TEXT_IN_EX *, EFI_KEY_DATA *);
static SEQ_STATE PlainState, ExState;

static int MapIndex(CHAR16 Digit) {
    for (UINTN i = 0; i < SEQ_MAP_COUNT; i++) {
        if (SeqMap[i].Digit == Digit) return (int)i;
    }
    return -1;
}

// TRUE if Key is the right key for position Pos of ESC [ <digit> ~
static int IsNext(int Pos, const EFI_INPUT_KEY *Key) {
    if (Pos == 0) {
        return (Key->ScanCode == SCAN_ESC && Key->UnicodeChar == 0) ||
               (Key->ScanCode == 0 && Key->UnicodeChar == CHAR_ESC);
    }
    if (Key->ScanCode != 0) return 0;
    if (Pos == 1) return Key->UnicodeChar == u'[';
    if (Pos == 2) return MapIndex(Key->UnicodeChar) >= 0;
    return Key->UnicodeChar == u'~';
}

static void Push(SEQ_STATE *S, const EFI_KEY_DATA *Key) {
    if (S->Count < QUEUE_MAX) S->Queue[S->Count++] = *Key;
}

// The sequence did not complete
// Handing the down keys out as they comes
static void ReleaseHeld(SEQ_STATE *S) {
    for (int i = 0; i < S->HeldCount; i++) Push(S, &S->Held[i]);
    S->HeldCount = 0;
}

static EFI_STATUS NextKey(SEQ_STATE *S, KEY_READER Read, void *This, EFI_KEY_DATA *Out) {
    EFI_KEY_DATA Key;
    int Waited = 0;

    for (;;) {
        // Hand out a ready key. 
       //unless a sequence is in read and there is room to wait
        if (S->Head < S->Count && (S->HeldCount == 0 || S->Count > QUEUE_MAX - 4)) {
            *Out = S->Queue[S->Head++];
            if (S->Head == S->Count) S->Head = S->Count = 0;
            return 0;
        }

        EFI_STATUS Status = Read(This, &Key);
        if (Status != 0) {
            if (S->HeldCount == 0) return Status;
            if (Waited++ < WAIT_TRIES) {
                Bs->Stall(WAIT_STEP_US);
                continue;
            }
            ReleaseHeld(S);
            continue;
        }
        Waited = 0;

        if (IsNext(S->HeldCount, &Key.Key)) {
            S->Held[S->HeldCount++] = Key;
            if (S->HeldCount == 4) {
                //struct initializer makes clang call memset
                EFI_KEY_DATA Made;
                Made.Key.ScanCode = SeqMap[MapIndex(S->Held[2].Key.UnicodeChar)].ScanCode;
                Made.Key.UnicodeChar = 0;
                Made.KeyShiftState = 0;
                Made.KeyToggleState = 0;
                S->HeldCount = 0;
                Push(S, &Made);
            }
            continue;
        }

        ReleaseHeld(S);
        if (IsNext(0, &Key.Key)) {
            S->Held[0] = Key;
            S->HeldCount = 1;
            continue;
        }

        // Del straight from the firmware is the 0x7F byte, now it is BS
        if (Key.Key.ScanCode == SCAN_DELETE && Key.Key.UnicodeChar == 0) {
            Key.Key.ScanCode = 0;
            Key.Key.UnicodeChar = CHAR_BACKSPACE;
        }
        Push(S, &Key);
    }
}

static EFI_STATUS ReadPlain(void *This, EFI_KEY_DATA *Out) {
    EFI_INPUT_KEY Key;
    EFI_STATUS Status = OrigRead((TEXT_IN *)This, &Key);
    if (Status == 0) {
        Out->Key = Key;
        Out->KeyShiftState = 0;
        Out->KeyToggleState = 0;
    }
    return Status;
}

static EFI_STATUS ReadEx(void *This, EFI_KEY_DATA *Out) {
    return OrigReadEx((TEXT_IN_EX *)This, Out);
}

static EFI_STATUS EFIAPI HookRead(TEXT_IN *This, EFI_INPUT_KEY *Key) {
    EFI_KEY_DATA Data;
    if (!Key) return OrigRead(This, Key);
    EFI_STATUS Status = NextKey(&PlainState, ReadPlain, This, &Data);
    if (Status == 0) *Key = Data.Key;
    return Status;
}

static EFI_STATUS EFIAPI HookReadEx(TEXT_IN_EX *This, EFI_KEY_DATA *KeyData) {
    if (!KeyData) return OrigReadEx(This, KeyData);
    return NextKey(&ExState, ReadEx, This, KeyData);
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE Image, EFI_SYSTEM_TABLE *St) {
    TEXT_IN_EX *InEx = 0;

    Bs = St->BootServices;
    OrigRead = St->ConIn->ReadKeyStroke;
    St->ConIn->ReadKeyStroke = HookRead;

    if (Bs->HandleProtocol(St->ConsoleInHandle, &TextInExGuid, (void **)&InEx) == 0 && InEx) {
        OrigReadEx = InEx->ReadKeyStrokeEx;
        InEx->ReadKeyStrokeEx = HookReadEx;
        St->ConOut->OutputString(St->ConOut, u"keyfix: hooked ConIn and ConInEx\r\n");
    } else {
        St->ConOut->OutputString(St->ConOut, u"keyfix: hooked ConIn only\r\n");
    }
    return 0;
}
