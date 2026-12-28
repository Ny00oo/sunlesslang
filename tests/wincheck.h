// Declaration-only aid for compiling the Windows branches without an SDK.
// No implementations, linking or runtime emulation. Never used in the PE build.
#ifndef SUNLESS_WIN_CHECK
#error Only for windows-check
#endif
typedef void *HANDLE,*BCRYPT_ALG_HANDLE,*BCRYPT_HASH_HANDLE;
typedef uint32_t DWORD,ULONG,UINT;
typedef uint16_t USHORT;
typedef int32_t NTSTATUS,BOOL;
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
typedef struct { DWORD dwLowDateTime,dwHighDateTime; } FILETIME;
typedef struct { DWORD dwFileAttributes; } BY_HANDLE_FILE_INFORMATION;
typedef struct { USHORT Length,MaximumLength; wchar_t *Buffer; } UNICODE_STRING;
typedef struct { ULONG Length; HANDLE RootDirectory; UNICODE_STRING *ObjectName;
    ULONG Attributes; void *SecurityDescriptor,*SecurityQualityOfService; } OBJECT_ATTRIBUTES;
typedef struct { uintptr_t Status,Information; } IO_STATUS_BLOCK;
typedef struct { BOOL ReplaceIfExists; HANDLE RootDirectory; DWORD FileNameLength;
    wchar_t FileName[1]; } FILE_RENAME_INFO;
typedef struct { BOOL DeleteFile; } FILE_DISPOSITION_INFO;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define BCRYPT_SHA256_ALGORITHM L"SHA256"
enum { FALSE=0,TRUE=1,_O_BINARY,CP_UTF8,MB_ERR_INVALID_CHARS,WC_ERR_INVALID_CHARS,
    STD_OUTPUT_HANDLE,ERROR_FILE_NOT_FOUND,ERROR_PATH_NOT_FOUND,ERROR_ALREADY_EXISTS,
    ERROR_FILE_EXISTS,ERROR_SHARING_VIOLATION,ERROR_ACCESS_DENIED,ERROR_DISK_FULL,
    ERROR_NOT_ENOUGH_MEMORY,FILE_TYPE_DISK,FILE_ATTRIBUTE_REPARSE_POINT,FILE_ATTRIBUTE_DIRECTORY,
    OBJ_CASE_INSENSITIVE,FILE_READ_ATTRIBUTES,SYNCHRONIZE,FILE_TRAVERSE,FILE_WRITE_DATA,DELETE,
    FILE_READ_DATA,FILE_SHARE_READ,FILE_SHARE_WRITE,FILE_ATTRIBUTE_NORMAL,FILE_CREATE,FILE_OPEN,
    FILE_OPEN_REPARSE_POINT,FILE_SYNCHRONOUS_IO_NONALERT,FILE_DIRECTORY_FILE,FILE_NON_DIRECTORY_FILE,
    DRIVE_FIXED,DRIVE_REMOVABLE,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,FILE_FLAG_OPEN_REPARSE_POINT,
    DUPLICATE_SAME_ACCESS,FILE_BEGIN,FileLinkInformation,FileRenameInformation,FILE_DELETE_ON_CLOSE,BCRYPT_USE_SYSTEM_PREFERRED_RNG,FileDispositionInfo };
int MultiByteToWideChar(UINT,DWORD,const char *,int,wchar_t *,int);
int WideCharToMultiByte(UINT,DWORD,const wchar_t *,int,char *,int,const char *,BOOL *);
int _setmode(int,int);
int _fileno(FILE *);
FILE *_wfopen(const wchar_t *,const wchar_t *);
NTSTATUS BCryptOpenAlgorithmProvider(HANDLE *,const wchar_t *,const wchar_t *,ULONG);
NTSTATUS BCryptCreateHash(HANDLE,HANDLE *,unsigned char *,ULONG,unsigned char *,ULONG,ULONG);
NTSTATUS BCryptHashData(HANDLE,unsigned char *,ULONG,ULONG);
NTSTATUS BCryptFinishHash(HANDLE,unsigned char *,ULONG,ULONG);
NTSTATUS BCryptDestroyHash(HANDLE);
NTSTATUS BCryptCloseAlgorithmProvider(HANDLE,ULONG);
NTSTATUS BCryptGenRandom(HANDLE,unsigned char *,ULONG,ULONG);
BOOL CloseHandle(HANDLE);
HANDLE GetStdHandle(DWORD);
BOOL GetConsoleMode(HANDLE,DWORD *);
BOOL WriteConsoleW(HANDLE,const void *,DWORD,DWORD *,void *);
DWORD GetFileType(HANDLE);
BOOL GetFileInformationByHandle(HANDLE,BY_HANDLE_FILE_INFORMATION *);
NTSTATUS NtCreateFile(HANDLE *,ULONG,OBJECT_ATTRIBUTES *,IO_STATUS_BLOCK *,LARGE_INTEGER *,
                      ULONG,ULONG,ULONG,ULONG,void *,ULONG);
ULONG RtlNtStatusToDosError(NTSTATUS);
DWORD GetFullPathNameW(const wchar_t *,DWORD,wchar_t *,wchar_t **);
UINT GetDriveTypeW(const wchar_t *);
HANDLE CreateFileW(const wchar_t *,DWORD,DWORD,void *,DWORD,DWORD,HANDLE);
HANDLE GetCurrentProcess(void);
BOOL DuplicateHandle(HANDLE,HANDLE,HANDLE,HANDLE *,DWORD,BOOL,DWORD);
BOOL GetFileSizeEx(HANDLE,LARGE_INTEGER *);
BOOL GetFileTime(HANDLE,FILETIME *,FILETIME *,FILETIME *);
DWORD GetLastError(void);
BOOL SetFilePointerEx(HANDLE,LARGE_INTEGER,LARGE_INTEGER *,DWORD);
BOOL ReadFile(HANDLE,void *,DWORD,DWORD *,void *);
BOOL WriteFile(HANDLE,const void *,DWORD,DWORD *,void *);
BOOL FlushFileBuffers(HANDLE);
NTSTATUS NtSetInformationFile(HANDLE,IO_STATUS_BLOCK *,void *,ULONG,int);
BOOL SetFileInformationByHandle(HANDLE,int,void *,DWORD);
