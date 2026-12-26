#pragma once

#include "dbpath.hpp"
#include <sqlite3.h>
#include <memory>

namespace dbpath {
inline const char* message(sqlite3* db) {
    if(sqlite3_extended_errcode(db)==SQLITE_READONLY_ROLLBACK)
        return "上次写入中断。请关闭所有游戏窗口，保留存档和 -journal 日志，用 save-backup.py recover 恢复到新目录。";
    return sqlite3_errmsg(db);
}
// Keep every SQLite client on the same file and connection policy. Existing
// databases may have recovery journals. A new file must have none (Temp).
class Connection {
    const string filename;
    fileguard::Identity identity;
    std::unique_ptr<sqlite3,decltype(&sqlite3_close_v2)> owner{nullptr,sqlite3_close_v2};

    void checkJournals() const {
        for(const char* suffix:{"-journal","-wal","-shm"})
            require(fileguard::inspect(filename+suffix)!=fileguard::Status::Unsafe,
                    "存档日志不是独立的普通文件或无法读取。请保留完整备份。");
    }
    void configure(int option,int value) {
        int applied=-1;
        require(sqlite3_db_config(handle,option,value,&applied)==SQLITE_OK && applied==value,
                "无法启用存档保护。");
    }
public:
    sqlite3* handle=nullptr;
    Connection(const string& file,bool writable,int timeout,int maxBytes):filename(file) {
        pathOK(filename);
        require(fileguard::inspect(filename,&identity)==fileguard::Status::Regular,
                "请使用独立的普通存档文件，检查路径、链接和读取权限。");
        checkJournals();
        const int mode=writable ? SQLITE_OPEN_READWRITE : SQLITE_OPEN_READONLY;
        const int rc=sqlite3_open_v2(filename.c_str(),&handle,
            mode|SQLITE_OPEN_PRIVATECACHE|SQLITE_OPEN_NOFOLLOW,nullptr);
        owner.reset(handle);
        if(rc!=SQLITE_OK) throw Error(handle ? message(handle) : sqlite3_errstr(rc));
        require(matchesFile(),"存档文件已被替换，请重新打开。");
        require(sqlite3_busy_timeout(handle,timeout)==SQLITE_OK,"无法设置存档等待时间。");
        sqlite3_limit(handle,SQLITE_LIMIT_LENGTH,maxBytes);
        sqlite3_limit(handle,SQLITE_LIMIT_ATTACHED,0);
        configure(SQLITE_DBCONFIG_DEFENSIVE,1);
        configure(SQLITE_DBCONFIG_TRUSTED_SCHEMA,0);
        configure(SQLITE_DBCONFIG_ENABLE_TRIGGER,0);
    }
    bool matchesFile() const {
        fileguard::Identity now;
        if(fileguard::inspect(filename,&now)!=fileguard::Status::Regular || !(now==identity)) return false;
        checkJournals();
        return true;
    }
    void sql(const char* query) {
        if(sqlite3_exec(handle,query,nullptr,nullptr,nullptr)!=SQLITE_OK)
            throw Error(message(handle));
    }
};
} // namespace dbpath
