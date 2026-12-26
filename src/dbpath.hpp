#pragma once

#include "file_guard.hpp"
#include <atomic>
#include <stdexcept>

namespace dbpath {
using std::string;
using Error = std::runtime_error;
inline void require(bool ok,const char* message) { if(!ok) throw Error(message); }
inline void pathOK(const string& p) {
    require(fileguard::usable(p) && p!=":memory:" && p.compare(0,5,"file:")!=0,
            "存档路径无效。");
}
#ifdef _WIN32
inline std::wstring widePath(const string& p) {
    auto name=fileguard::wide(p);
    require(!name.empty(),"存档路径不是有效的 UTF-8。");
    return name;
}
#endif
// Stale journals must never be replayed against a newly published database.
inline void requireNoSidecars(const string& path) {
    for(const char* suffix:{"-journal","-wal","-shm"}) {
        require(fileguard::inspect(path+suffix)==fileguard::Status::Missing,
                "存档旁存在日志文件或无法检查。请关闭所有客户端并保留完整备份。");
    }
}
struct Temp {
    string name;
#ifdef _WIN32
    std::wstring native;
#endif
    explicit Temp(const string& dst) {
        static std::atomic<unsigned> seq{0};
        pathOK(dst);
        for (int attempt=0;attempt<64;++attempt) {
#ifdef _WIN32
            name=dst+".creating."+std::to_string(GetCurrentProcessId())+"."+std::to_string(seq.fetch_add(1));
            native=widePath(name);
            HANDLE h=CreateFileW(native.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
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
        DeleteFileW(native.c_str());
#else
        unlink(name.c_str());
#endif
    }
    void publish(const string& dst) {
        require(fileguard::inspect(name)==fileguard::Status::Regular,"临时存档已变化，未发布。");
        requireNoSidecars(dst);
        requireNoSidecars(name);
#ifdef _WIN32
        require(MoveFileExW(native.c_str(),widePath(dst).c_str(),MOVEFILE_WRITE_THROUGH)!=0,
                "目标存档已存在或无法写入。");
        name.clear();
#else
        require(link(name.c_str(),dst.c_str())==0,"目标存档已存在或无法写入。");
#endif
    }
};
} // namespace dbpath
