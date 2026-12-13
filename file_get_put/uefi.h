// UEFI 2.x and UEFI Shell 2.2 specifications. 
// Unused table slots are VOID * to keep the layout.
// Minimal clang build

#ifndef UEFI_MIN_H_
#define UEFI_MIN_H_

#include <stdint.h>
#include <stddef.h>

typedef uint8_t   BOOLEAN;
typedef int64_t   INTN;
typedef uint64_t  UINTN;
typedef uint8_t   UINT8;
typedef int16_t   INT16;
typedef uint16_t  UINT16;
typedef int32_t   INT32;
typedef uint32_t  UINT32;
typedef int64_t   INT64;
typedef uint64_t  UINT64;
typedef uint16_t  CHAR16;
typedef void      VOID;
typedef UINTN     EFI_STATUS;
typedef VOID     *EFI_HANDLE;
typedef VOID     *EFI_EVENT;
typedef UINTN     EFI_TPL;

#define CONST const
#define TRUE  ((BOOLEAN)1)
#define FALSE ((BOOLEAN)0)
#ifndef NULL
#define NULL ((VOID *)0)
#endif
#define EFIAPI __attribute__((ms_abi))

typedef struct {
    UINT32 Data1;
    UINT16 Data2;
    UINT16 Data3;
    UINT8  Data4[8];
} EFI_GUID;

#define EFIERR(a)              (0x8000000000000000ULL | (a))
#define EFI_ERROR(s)           (((INTN)(s)) < 0)
#define EFI_SUCCESS            0
#define EFI_INVALID_PARAMETER  EFIERR(2)
#define EFI_UNSUPPORTED        EFIERR(3)
#define EFI_BAD_BUFFER_SIZE    EFIERR(4)
#define EFI_NOT_READY          EFIERR(6)
#define EFI_DEVICE_ERROR       EFIERR(7)
#define EFI_WRITE_PROTECTED    EFIERR(8)
#define EFI_OUT_OF_RESOURCES   EFIERR(9)
#define EFI_VOLUME_FULL        EFIERR(11)
#define EFI_NOT_FOUND          EFIERR(14)
#define EFI_ACCESS_DENIED      EFIERR(15)
#define EFI_NO_RESPONSE        EFIERR(16)
#define EFI_NO_MAPPING         EFIERR(17)
#define EFI_TIMEOUT            EFIERR(18)
#define EFI_ABORTED            EFIERR(21)
#define EFI_PROTOCOL_ERROR     EFIERR(24)
#define EFI_NETWORK_UNREACHABLE EFIERR(100)
#define EFI_HOST_UNREACHABLE   EFIERR(101)
#define EFI_PORT_UNREACHABLE   EFIERR(103)
#define EFI_CONNECTION_FIN     EFIERR(104)
#define EFI_CONNECTION_RESET   EFIERR(105)
#define EFI_CONNECTION_REFUSED EFIERR(106)

#define TPL_CALLBACK 8

#define EFI_OPEN_PROTOCOL_GET_PROTOCOL 0x00000002

typedef enum {
    AllHandles,
    ByRegisterNotify,
    ByProtocol
} EFI_LOCATE_SEARCH_TYPE;

typedef struct {
    UINT64 Signature;
    UINT32 Revision;
    UINT32 HeaderSize;
    UINT32 CRC32;
    UINT32 Reserved;
} EFI_TABLE_HEADER;

typedef struct {
    UINT16 Year;
    UINT8  Month;
    UINT8  Day;
    UINT8  Hour;
    UINT8  Minute;
    UINT8  Second;
    UINT8  Pad1;
    UINT32 Nanosecond;
    INT16  TimeZone;
    UINT8  Daylight;
    UINT8  Pad2;
} EFI_TIME;

typedef VOID (EFIAPI *EFI_EVENT_NOTIFY)(EFI_EVENT Event, VOID *Context);

// only OutputString is used as output. KISS

typedef struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;
typedef EFI_STATUS (EFIAPI *EFI_TEXT_STRING)(EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *This, CHAR16 *String);

struct _EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL {
    VOID           *Reset;
    EFI_TEXT_STRING OutputString;
};

//file info as returned by the Shell protocol's GetFileInfo 

#define EFI_FILE_MODE_READ   0x0000000000000001ULL
#define EFI_FILE_MODE_WRITE  0x0000000000000002ULL
#define EFI_FILE_MODE_CREATE 0x8000000000000000ULL
#define EFI_FILE_DIRECTORY   0x0000000000000010ULL

typedef struct {
    UINT64   Size;
    UINT64   FileSize;
    UINT64   PhysicalSize;
    EFI_TIME CreateTime;
    EFI_TIME LastAccessTime;
    EFI_TIME ModificationTime;
    UINT64   Attribute;
    CHAR16   FileName[1];
} EFI_FILE_INFO;

// Shell parameters and Shell protocol 

typedef VOID *SHELL_FILE_HANDLE;

typedef struct {
    CHAR16          **Argv;
    UINTN             Argc;
    SHELL_FILE_HANDLE StdIn;
    SHELL_FILE_HANDLE StdOut;
    SHELL_FILE_HANDLE StdErr;
} EFI_SHELL_PARAMETERS_PROTOCOL;

typedef EFI_FILE_INFO *(EFIAPI *EFI_SHELL_GET_FILE_INFO)(SHELL_FILE_HANDLE FileHandle);
typedef EFI_STATUS (EFIAPI *EFI_SHELL_SET_FILE_INFO)(SHELL_FILE_HANDLE FileHandle, CONST EFI_FILE_INFO *FileInfo);
typedef EFI_STATUS (EFIAPI *EFI_SHELL_OPEN_FILE_BY_NAME)(CONST CHAR16 *FileName, SHELL_FILE_HANDLE *FileHandle, UINT64 OpenMode);
typedef EFI_STATUS (EFIAPI *EFI_SHELL_CLOSE_FILE)(SHELL_FILE_HANDLE FileHandle);
typedef EFI_STATUS (EFIAPI *EFI_SHELL_CREATE_FILE)(CONST CHAR16 *FileName, UINT64 FileAttribs, SHELL_FILE_HANDLE *FileHandle);
typedef EFI_STATUS (EFIAPI *EFI_SHELL_READ_FILE)(SHELL_FILE_HANDLE FileHandle, UINTN *ReadSize, VOID *Buffer);
typedef EFI_STATUS (EFIAPI *EFI_SHELL_WRITE_FILE)(SHELL_FILE_HANDLE FileHandle, UINTN *BufferSize, VOID *Buffer);

typedef struct {
    VOID                       *Execute;
    VOID                       *GetEnv;
    VOID                       *SetEnv;
    VOID                       *GetAlias;
    VOID                       *SetAlias;
    VOID                       *GetHelpText;
    VOID                       *GetDevicePathFromMap;
    VOID                       *GetMapFromDevicePath;
    VOID                       *GetDevicePathFromFilePath;
    VOID                       *GetFilePathFromDevicePath;
    VOID                       *SetMap;
    VOID                       *GetCurDir;
    VOID                       *SetCurDir;
    VOID                       *OpenFileList;
    VOID                       *FreeFileList;
    VOID                       *RemoveDupInFileList;
    VOID                       *BatchIsActive;
    VOID                       *IsRootShell;
    VOID                       *EnablePageBreak;
    VOID                       *DisablePageBreak;
    VOID                       *GetPageBreak;
    VOID                       *GetDeviceName;
    EFI_SHELL_GET_FILE_INFO     GetFileInfo;
    EFI_SHELL_SET_FILE_INFO     SetFileInfo;
    EFI_SHELL_OPEN_FILE_BY_NAME OpenFileByName;
    EFI_SHELL_CLOSE_FILE        CloseFile;
    EFI_SHELL_CREATE_FILE       CreateFile;
    EFI_SHELL_READ_FILE         ReadFile;
    EFI_SHELL_WRITE_FILE        WriteFile;
    VOID                       *DeleteFile;
    VOID                       *DeleteFileByName;
    VOID                       *GetFilePosition;
    VOID                       *SetFilePosition;
    VOID                       *FlushFile;
    VOID                       *FindFiles;
    VOID                       *FindFilesInDir;
    VOID                       *GetFileSize;
    VOID                       *OpenRoot;
    VOID                       *OpenRootByHandle;
    EFI_EVENT                   ExecutionBreak;
    UINT32                      MajorVersion;
    UINT32                      MinorVersion;
} EFI_SHELL_PROTOCOL;

//service binding

typedef struct _EFI_SERVICE_BINDING_PROTOCOL EFI_SERVICE_BINDING_PROTOCOL;
typedef EFI_STATUS (EFIAPI *EFI_SERVICE_BINDING_CREATE_CHILD)(EFI_SERVICE_BINDING_PROTOCOL *This, EFI_HANDLE *ChildHandle);
typedef EFI_STATUS (EFIAPI *EFI_SERVICE_BINDING_DESTROY_CHILD)(EFI_SERVICE_BINDING_PROTOCOL *This, EFI_HANDLE ChildHandle);

struct _EFI_SERVICE_BINDING_PROTOCOL {
    EFI_SERVICE_BINDING_CREATE_CHILD  CreateChild;
    EFI_SERVICE_BINDING_DESTROY_CHILD DestroyChild;
};

// tcp4

typedef struct {
    UINT8 Addr[4];
} EFI_IPv4_ADDRESS;

typedef struct {
    BOOLEAN          UseDefaultAddress;
    EFI_IPv4_ADDRESS StationAddress;
    EFI_IPv4_ADDRESS SubnetMask;
    UINT16           StationPort;
    EFI_IPv4_ADDRESS RemoteAddress;
    UINT16           RemotePort;
    BOOLEAN          ActiveFlag;
} EFI_TCP4_ACCESS_POINT;

typedef struct {
    UINT8                 TypeOfService;
    UINT8                 TimeToLive;
    EFI_TCP4_ACCESS_POINT AccessPoint;
    VOID                 *ControlOption;
} EFI_TCP4_CONFIG_DATA;

typedef struct {
    EFI_EVENT  Event;
    EFI_STATUS Status;
} EFI_TCP4_COMPLETION_TOKEN;

typedef struct {
    EFI_TCP4_COMPLETION_TOKEN CompletionToken;
} EFI_TCP4_CONNECTION_TOKEN;

typedef struct {
    UINT32 FragmentLength;
    VOID  *FragmentBuffer;
} EFI_TCP4_FRAGMENT_DATA;

typedef struct {
    BOOLEAN                UrgentFlag;
    UINT32                 DataLength;
    UINT32                 FragmentCount;
    EFI_TCP4_FRAGMENT_DATA FragmentTable[1];
} EFI_TCP4_RECEIVE_DATA;

typedef struct {
    BOOLEAN                Push;
    BOOLEAN                Urgent;
    UINT32                 DataLength;
    UINT32                 FragmentCount;
    EFI_TCP4_FRAGMENT_DATA FragmentTable[1];
} EFI_TCP4_TRANSMIT_DATA;

typedef struct {
    EFI_TCP4_COMPLETION_TOKEN CompletionToken;
    union {
        EFI_TCP4_RECEIVE_DATA  *RxData;
        EFI_TCP4_TRANSMIT_DATA *TxData;
    } Packet;
} EFI_TCP4_IO_TOKEN;

typedef struct {
    EFI_TCP4_COMPLETION_TOKEN CompletionToken;
    BOOLEAN                   AbortOnClose;
} EFI_TCP4_CLOSE_TOKEN;

typedef struct _EFI_TCP4_PROTOCOL EFI_TCP4_PROTOCOL;
typedef EFI_STATUS (EFIAPI *EFI_TCP4_CONFIGURE)(EFI_TCP4_PROTOCOL *This, EFI_TCP4_CONFIG_DATA *TcpConfigData);
typedef EFI_STATUS (EFIAPI *EFI_TCP4_CONNECT)(EFI_TCP4_PROTOCOL *This, EFI_TCP4_CONNECTION_TOKEN *ConnectionToken);
typedef EFI_STATUS (EFIAPI *EFI_TCP4_TRANSMIT)(EFI_TCP4_PROTOCOL *This, EFI_TCP4_IO_TOKEN *Token);
typedef EFI_STATUS (EFIAPI *EFI_TCP4_RECEIVE)(EFI_TCP4_PROTOCOL *This, EFI_TCP4_IO_TOKEN *Token);
typedef EFI_STATUS (EFIAPI *EFI_TCP4_CLOSE)(EFI_TCP4_PROTOCOL *This, EFI_TCP4_CLOSE_TOKEN *CloseToken);
typedef EFI_STATUS (EFIAPI *EFI_TCP4_CANCEL)(EFI_TCP4_PROTOCOL *This, EFI_TCP4_COMPLETION_TOKEN *Token);
typedef EFI_STATUS (EFIAPI *EFI_TCP4_POLL)(EFI_TCP4_PROTOCOL *This);

struct _EFI_TCP4_PROTOCOL {
    VOID              *GetModeData;
    EFI_TCP4_CONFIGURE Configure;
    VOID              *Routes;
    EFI_TCP4_CONNECT   Connect;
    VOID              *Accept;
    EFI_TCP4_TRANSMIT  Transmit;
    EFI_TCP4_RECEIVE   Receive;
    EFI_TCP4_CLOSE     Close;
    EFI_TCP4_CANCEL    Cancel;
    EFI_TCP4_POLL      Poll;
};

// Boot services 

typedef EFI_STATUS (EFIAPI *EFI_FREE_POOL)(VOID *Buffer);
typedef EFI_STATUS (EFIAPI *EFI_CREATE_EVENT)(UINT32 Type, EFI_TPL NotifyTpl, EFI_EVENT_NOTIFY NotifyFunction, VOID *NotifyContext, EFI_EVENT *Event);
typedef EFI_STATUS (EFIAPI *EFI_CLOSE_EVENT)(EFI_EVENT Event);
typedef EFI_STATUS (EFIAPI *EFI_CHECK_EVENT)(EFI_EVENT Event);
typedef EFI_STATUS (EFIAPI *EFI_STALL)(UINTN Microseconds);
typedef EFI_STATUS (EFIAPI *EFI_OPEN_PROTOCOL)(EFI_HANDLE Handle, EFI_GUID *Protocol, VOID **Interface, EFI_HANDLE AgentHandle, EFI_HANDLE ControllerHandle, UINT32 Attributes);
typedef EFI_STATUS (EFIAPI *EFI_LOCATE_HANDLE_BUFFER)(EFI_LOCATE_SEARCH_TYPE SearchType, EFI_GUID *Protocol, VOID *SearchKey, UINTN *NoHandles, EFI_HANDLE **Buffer);
typedef EFI_STATUS (EFIAPI *EFI_LOCATE_PROTOCOL)(EFI_GUID *Protocol, VOID *Registration, VOID **Interface);

typedef struct {
    EFI_TABLE_HEADER         Hdr;
    VOID                    *RaiseTPL;
    VOID                    *RestoreTPL;
    VOID                    *AllocatePages;
    VOID                    *FreePages;
    VOID                    *GetMemoryMap;
    VOID                    *AllocatePool;
    EFI_FREE_POOL            FreePool;
    EFI_CREATE_EVENT         CreateEvent;
    VOID                    *SetTimer;
    VOID                    *WaitForEvent;
    VOID                    *SignalEvent;
    EFI_CLOSE_EVENT          CloseEvent;
    EFI_CHECK_EVENT          CheckEvent;
    VOID                    *InstallProtocolInterface;
    VOID                    *ReinstallProtocolInterface;
    VOID                    *UninstallProtocolInterface;
    VOID                    *HandleProtocol;
    VOID                    *Reserved;
    VOID                    *RegisterProtocolNotify;
    VOID                    *LocateHandle;
    VOID                    *LocateDevicePath;
    VOID                    *InstallConfigurationTable;
    VOID                    *LoadImage;
    VOID                    *StartImage;
    VOID                    *Exit;
    VOID                    *UnloadImage;
    VOID                    *ExitBootServices;
    VOID                    *GetNextMonotonicCount;
    EFI_STALL                Stall;
    VOID                    *SetWatchdogTimer;
    VOID                    *ConnectController;
    VOID                    *DisconnectController;
    EFI_OPEN_PROTOCOL        OpenProtocol;
    VOID                    *CloseProtocol;
    VOID                    *OpenProtocolInformation;
    VOID                    *ProtocolsPerHandle;
    EFI_LOCATE_HANDLE_BUFFER LocateHandleBuffer;
    EFI_LOCATE_PROTOCOL      LocateProtocol;
} EFI_BOOT_SERVICES;

typedef EFI_STATUS (EFIAPI *EFI_GET_TIME)(EFI_TIME *Time, VOID *Capabilities);

typedef struct {
    EFI_TABLE_HEADER Hdr;
    EFI_GET_TIME     GetTime;
} EFI_RUNTIME_SERVICES;

typedef struct {
    EFI_TABLE_HEADER                 Hdr;
    CHAR16                          *FirmwareVendor;
    UINT32                           FirmwareRevision;
    EFI_HANDLE                       ConsoleInHandle;
    VOID                            *ConIn;
    EFI_HANDLE                       ConsoleOutHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *ConOut;
    EFI_HANDLE                       StandardErrorHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *StdErr;
    EFI_RUNTIME_SERVICES            *RuntimeServices;
    EFI_BOOT_SERVICES               *BootServices;
} EFI_SYSTEM_TABLE;

#endif
