#pragma once

#include <atomic>
#include <cerrno>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace dbpath {
using std::string;
using Error = std::runtime_error;
inline void require(bool ok,const char* message) { if(!ok) throw Error(message); }
inline void pathOK(const string& p) {
    require(!p.empty() && p.size() < 32768 && p.find('\0') == string::npos,
            "存档路径无效。");
}
#ifdef _WIN32
inline std::wstring widePath(const string& p) {
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p.c_str(),-1,nullptr,0);
    require(n>0,"存档路径不是有效的 UTF-8。"); std::wstring w(n,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p.c_str(),-1,&w[0],n); w.pop_back(); return w;
}
#endif
// Stale journals must never be replayed against a newly published database.
inline void requireNoSidecars(const string& path) {
    for(const char* suffix:{"-journal","-wal","-shm"}) {
        const auto file=path+suffix;
#ifdef _WIN32
        const auto attrs=GetFileAttributesW(widePath(file).c_str());
        const bool absent=attrs==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND;
#else
        struct stat info{};
        const bool absent=lstat(file.c_str(),&info)!=0 && errno==ENOENT;
#endif
        require(absent,"存档旁存在日志文件或无法检查。请关闭所有客户端并保留完整备份。");
    }
}
struct Temp {
    string name;
    explicit Temp(const string& dst) {
        static std::atomic<unsigned> seq{0};
        pathOK(dst);
        for (int attempt=0;attempt<64;++attempt) {
#ifdef _WIN32
            name=dst+".creating."+std::to_string(GetCurrentProcessId())+"."+std::to_string(seq.fetch_add(1));
            HANDLE h=CreateFileW(widePath(name).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(h!=INVALID_HANDLE_VALUE) { CloseHandle(h); return; }
            if(GetLastError()!=ERROR_FILE_EXISTS) break;
#else
            name=dst+".creating."+std::to_string(getpid())+"."+std::to_string(seq.fetch_add(1));
            int fd=open(name.c_str(),O_CREAT|O_EXCL|O_WRONLY,0600);
            if(fd>=0) { close(fd); return; }
            if(errno!=EEXIST) break;
#endif
        }
        throw Error("无法创建临时存档，请检查目录权限和磁盘空间。");
    }
    Temp(const Temp&)=delete;
    Temp& operator=(const Temp&)=delete;
    ~Temp() {
        if(name.empty()) return;
#ifdef _WIN32
        DeleteFileW(widePath(name).c_str());
#else
        unlink(name.c_str());
#endif
    }
    void publish(const string& dst) {
        requireNoSidecars(dst);
        requireNoSidecars(name);
#ifdef _WIN32
        require(MoveFileExW(widePath(name).c_str(),widePath(dst).c_str(),MOVEFILE_WRITE_THROUGH)!=0,
                "目标存档已存在或无法写入。");
        name.clear();
#else
        require(link(name.c_str(),dst.c_str())==0,"目标存档已存在或无法写入。");
#endif
    }
};
} // namespace dbpath
