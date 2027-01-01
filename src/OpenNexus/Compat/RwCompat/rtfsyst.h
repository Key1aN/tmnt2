#pragma once

#include "rwcore.h"

#define RTFS_MAX_PATH 260

enum RtFileSeekMethod {
    RTFILE_POS_BEGIN   = 0,
    RTFILE_POS_CURRENT = 1,
    RTFILE_POS_END     = 2
};

enum RtFileSystemError {
    RTFS_ERROR_NOERROR = 0,
    RTFS_ERROR_FILENOTFOUND,
    RTFS_ERROR_READONLY,
    RTFS_ERROR_UNKNOWN
};

enum RtFileSystemStatus {
    RTFS_STATUS_READY = 0,
    RTFS_STATUS_OPEN,
    RTFS_STATUS_BUSY
};

enum RtFileStatus {
    RTFILE_STATUS_READY = 0,
    RTFILE_STATUS_CLOSED,
    RTFILE_STATUS_OPEN,
    RTFILE_STATUS_INUSE,
    RTFILE_STATUS_ERROR
};

enum RtFileOpenFlags {
    RTFILE_ACCESS_OPEN_READ     = 0x01,
    RTFILE_ACCESS_OPEN_WRITE    = 0x02,
    RTFILE_ACCESS_OPEN_APPEND   = 0x04,
    RTFILE_ACCESS_OPEN_CREATE   = 0x08,
    RTFILE_ACCESS_OPEN_ASYNC    = 0x10
};

struct RtFile;
struct RtFileSystem;

struct RtInt64 {
    int64_t value = 0;
    int64_t supportValue = 0;
    RtInt64() = default;
    RtInt64(int64_t v) : value(v), supportValue(v) {}
    RtInt64& operator=(int64_t v) { value = v; supportValue = v; return *this; }
    RtInt64& operator=(uint32_t v) { value = static_cast<int64_t>(v); supportValue = value; return *this; }
    RtInt64& operator=(int32_t v) { value = static_cast<int64_t>(v); supportValue = value; return *this; }
};

struct RtFSFileFunc {
    RtFileSystemError (*open)(RtFileSystem* fs, RtFile* file, const RwChar* filename, RwUInt32 flags) = nullptr;
    void              (*close)(RtFile* file) = nullptr;
    RwUInt32          (*read)(RtFile* file, void* buffer, RwUInt32 nBytes) = nullptr;
    RwUInt32          (*write)(RtFile* file, const void* buffer, RwUInt32 nBytes) = nullptr;
    RtInt64           (*setPosition)(RtFile* file, RwInt32 offset, RtFileSeekMethod seekMethod) = nullptr;
    RtFileStatus      (*sync)(RtFile* file, RwBool block) = nullptr;
    RwBool            (*abort)(RtFile* file) = nullptr;
    RwBool            (*isEOF)(RtFile* file) = nullptr;
    RtFileStatus      (*getStatus)(RtFile* file) = nullptr;
    RwBool            (*fExists)(RtFileSystem* fs, const RwChar* filename) = nullptr;
};

using RtFSFileOperation = RwInt32 (*)(RtFileSystem* fs, RwInt32 op, void* p1, void* p2, RwInt32 p3);

struct RtFileSystem {
    RwChar            name[32]{};
    RwChar            deviceName[32]{};
    RwInt32           status = RTFS_STATUS_READY;
    RtFileSystemError lastError = RTFS_ERROR_NOERROR;
    void*             userData = nullptr;
    RtFSFileFunc      fsFileFunc{};
    void              (*fsClose)(RtFileSystem* fs) = nullptr;
    RwChar*           (*fsGetDeviceName)(RtFileSystem* fs) = nullptr;
    RtFile*           (*fsGetObject)(RtFileSystem* fs, RwUInt32 index) = nullptr;
};

struct RtFile {
    RtFileSystem* fileSystem = nullptr;
    RwUInt32      length = 0;
    RwUInt32      position = 0;
    RwBool        isAsync = rwFALSE;
    void*         handle = nullptr;
};

inline RtFileSystemError _rtFSInit(RtFileSystem*, RwInt32, const RwChar*, const RwChar*) { return RTFS_ERROR_NOERROR; }
RwBool        RtFSManagerOpen(RwInt32 maxNbFS);
void          RtFSManagerClose(void);
RwBool        RtFSManagerRegister(RtFileSystem* fs);
void          RtFSManagerUnregister(RtFileSystem* fs);
RwBool        RtFSManagerSetDefaultFileSystem(RtFileSystem* fs);
RtFile*       RtFSManagerFOpen(const RwChar* filename, RwInt32 accessFlags);
RtInt64       RtFileSystemGetFileSize(const RwChar* filename);
