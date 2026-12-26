#pragma once

#include <cerrno>
#include <cstdint>
#include <string>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fileguard {
enum class Status { Missing, Regular, Unsafe };
struct Identity {
    std::uint64_t volume=0, file=0;
    bool operator==(const Identity& other) const {
        return volume==other.volume && file==other.file;
    }
};

inline bool usable(const std::string& path) {
    if(path.empty() || path.size()>=32768 || path.find('\0')!=std::string::npos) return false;
#ifdef _WIN32
    // An alternate NTFS stream does not have an independent file identity.
    auto slash=[](char c){ return c=='\\' || c=='/'; };
    auto drive=[](char c){ return (c>='A' && c<='Z') || (c>='a' && c<='z'); };
    const bool ext=path.size()>=4 && slash(path[0]) && slash(path[1]) && slash(path[3]);
    if(ext && path[2]=='.') return false;
    const auto start=ext && path[2]=='?' ? 4u : 0u;
    const auto colon=path.find(':');
    if(colon!=std::string::npos && (colon!=start+1 || !drive(path[start]) ||
                                  path.find(':',colon+1)!=std::string::npos)) return false;
    if(path.back()=='.' || path.back()==' ') return false;
#endif
    return true;
}

#ifdef _WIN32
inline std::wstring wide(const std::string& path) {
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path.c_str(),-1,nullptr,0);
    if(!n) return {};
    std::wstring out(static_cast<std::size_t>(n),L'\0');
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path.c_str(),-1,&out[0],n)) return {};
    out.pop_back();
    return out;
}
inline Status inspect(HANDLE handle,Identity* id=nullptr) {
    BY_HANDLE_FILE_INFORMATION info{};
    if(GetFileType(handle)!=FILE_TYPE_DISK || !GetFileInformationByHandle(handle,&info) ||
       (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE)) ||
       info.nNumberOfLinks!=1) return Status::Unsafe;
    if(id) *id={info.dwVolumeSerialNumber,(std::uint64_t(info.nFileIndexHigh)<<32)|info.nFileIndexLow};
    return Status::Regular;
}
#else
inline Status inspect(const struct stat& info,Identity* id=nullptr) {
    if(!S_ISREG(info.st_mode) || info.st_nlink!=1) return Status::Unsafe;
    if(id) *id={std::uint64_t(info.st_dev),std::uint64_t(info.st_ino)};
    return Status::Regular;
}
#endif

// Opening and closing a second descriptor on Unix could release SQLite's
// process-wide locks. Inspect the directory entry without following links.
inline Status inspect(const std::string& path,Identity* id=nullptr) {
    if(!usable(path)) return Status::Unsafe;
#ifdef _WIN32
    const auto name=wide(path);
    if(name.empty()) return Status::Unsafe;
    HANDLE file=CreateFileW(name.c_str(),FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(file==INVALID_HANDLE_VALUE)
        return GetLastError()==ERROR_FILE_NOT_FOUND ? Status::Missing : Status::Unsafe;
    const auto status=inspect(file,id);
    CloseHandle(file);
    return status;
#else
    struct stat info{};
    if(lstat(path.c_str(),&info)!=0) return errno==ENOENT ? Status::Missing : Status::Unsafe;
    return inspect(info,id);
#endif
}
} // namespace fileguard
