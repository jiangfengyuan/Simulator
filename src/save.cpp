#include "save.hpp"
#include "display_config.hpp"
#include "file_guard.hpp"

#include <atomic>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <iomanip>
#include <locale>
#include <sstream>
#include <utility>

#ifndef _WIN32
#include <sys/file.h>
#endif

namespace {
constexpr std::size_t fileLimit = 128 * 1024;
constexpr int receiptLimit = 4096;
const char header[] = "SIMULATOR 1\n";

bool fail(std::string& err, const char* msg) {
    err = msg;
    return false;
}

// Detect accidental damage, including a change from one valid number to another.
std::string checksum(const std::string& data) {
    std::uint32_t crc = 0xffffffffU;
    for (unsigned char b : data) {
        crc ^= b;
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
    }
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::hex << std::setw(8) << std::setfill('0') << (crc ^ 0xffffffffU);
    return os.str();
}

std::string encode(const sim::State& s) {
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << "state " << s.week << ' ' << static_cast<int>(s.mode) << ' ' << s.cash
       << ' ' << s.home << ' ' << s.debt << ' ' << s.ordered << ' ' << s.completed
       << ' ' << s.won << ' ' << s.ended << ' ' << s.market << '\n';
    os << "businesses " << s.businesses.size() << '\n';
    for (const auto& b : s.businesses)
        os << b.sector << ' ' << b.level << ' ' << b.stake << '\n';
    os << "receipts " << s.receipts.size() << '\n';
    for (const auto& r : s.receipts)
        os << r.due << ' ' << r.amount << '\n';
    return os.str();
}

bool decode(sim::State& dest, const std::string& data, std::string& error) {
    if (data.compare(0, sizeof(header) - 1, header) != 0)
        return fail(error, "文件不是受支持的 Simulator 第 1 版存档。");
    const std::size_t pos = sizeof(header) - 1;
    if (data.size() < pos + 9 || data[pos + 8] != '\n')
        return fail(error, "存档头部不完整。");
    const std::string body = data.substr(pos + 9);
    if (data.compare(pos, 8, checksum(body)) != 0)
        return fail(error, "存档校验失败，文件可能已损坏。");
    sim::State candidate;
    std::istringstream in(body);
    in.imbue(std::locale::classic());
    std::string tag;
    int mode = -1, count = 0;
    if (!(in >> tag) || tag != "state" ||
        !(in >> candidate.week >> mode >> candidate.cash >> candidate.home >> candidate.debt
          >> candidate.ordered >> candidate.completed >> candidate.won >> candidate.ended >> candidate.market) ||
        mode < 0 || mode > 2)
        return fail(error, "存档经营状态无效。");
    candidate.mode = static_cast<sim::Mode>(mode);
    if (!(in >> tag >> count) || tag != "businesses" || count < 1 ||
        static_cast<std::size_t>(count) > sim::sectors().size())
        return fail(error, "存档业务数量无效。");
    for (int i = 0; i < count; ++i) {
        sim::Business b;
        if (!(in >> b.sector >> b.level >> b.stake))
            return fail(error, "存档业务记录不完整。");
        candidate.businesses.push_back(std::move(b));
    }
    if (!(in >> tag >> count) || tag != "receipts" || count < 0 || count > receiptLimit)
        return fail(error, "存档应收记录数量无效。");
    for (int i = 0; i < count; ++i) {
        sim::Receipt r;
        if (!(in >> r.due >> r.amount))
            return fail(error, "存档应收记录不完整。");
        candidate.receipts.push_back(r);
    }
    if ((in >> tag) || !sim::valid(candidate))
        return fail(error, "存档数据不符合经营规则。");
    dest = std::move(candidate);
    return true;
}

using fileguard::Identity;
using fileguard::Status;
using fileguard::usable;
#ifdef _WIN32
using fileguard::wide;
#endif

// The file we read must be the ordinary file we inspected. Do not wait on
// named pipes, follow a link or allocate memory based on an external size.
Status readSmallFile(const std::string& path,std::string& data,Identity& id) {
    const auto status=fileguard::inspect(path,&id);
    if(status!=Status::Regular) return status;
    data.resize(fileLimit+1);
    Identity opened;
    std::size_t size=0;
#ifdef _WIN32
    HANDLE file=CreateFileW(wide(path).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(file==INVALID_HANDLE_VALUE) return Status::Unsafe;
    bool ok=fileguard::inspect(file,&opened)==Status::Regular && opened==id;
    while(ok && size<data.size()) {
        DWORD n=0;
        ok=ReadFile(file,&data[size],static_cast<DWORD>(data.size()-size),&n,nullptr)!=0;
        if(!ok || !n) break;
        size+=n;
    }
    CloseHandle(file);
#else
    const int fd=open(path.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0) return Status::Unsafe;
    struct stat info{};
    bool ok=!fstat(fd,&info) && fileguard::inspect(info,&opened)==Status::Regular && opened==id;
    while(ok && size<data.size()) {
        const auto n=read(fd,&data[size],data.size()-size);
        if(n<0 && errno==EINTR) continue;
        if(n<0) ok=false;
        if(n<=0) break;
        size+=static_cast<std::size_t>(n);
    }
    close(fd);
#endif
    if(!ok || size>fileLimit) return Status::Unsafe;
    data.resize(size);
    return Status::Regular;
}

bool stillCurrent(const std::string& path,const Identity& expected) {
    Identity current;
    return fileguard::inspect(path,&current)==Status::Regular && current==expected;
}

std::atomic<unsigned> serial{0};
#ifdef _WIN32
bool publishFile(const std::string& path, const std::string& data, const Identity* replace, std::string& error) {
    const auto dst = wide(path);
    if (dst.empty()) return fail(error, "路径不是有效的 UTF-8。");
    // CREATE_NEW prevents two processes or a stale temp file sharing a handle.
    for (int attempt = 0; attempt < 32; ++attempt) {
        const auto tmp = dst + L".tmp." + std::to_wstring(GetCurrentProcessId()) +
                         L"." + std::to_wstring(serial.fetch_add(1));
        HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS) continue;
            return fail(error, "无法在存档目录创建临时文件。");
        }
        DWORD written = 0;
        bool ok = WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &written, nullptr)
                  && written == data.size() && FlushFileBuffers(f);
        if (!CloseHandle(f)) ok = false;
        const DWORD flags = MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0);
        if (ok && (!replace || stillCurrent(path,*replace)) && MoveFileExW(tmp.c_str(), dst.c_str(), flags)) return true;
        DeleteFileW(tmp.c_str());
        if (!replace) return fail(error, "目标存档已存在或无法写入。");
        return fail(error, "写入或替换存档失败，请检查磁盘空间、权限和文件占用。");
    }
    return fail(error, "无法创建独立的临时存档。");
}
#else
bool publishFile(const std::string& path, const std::string& data, const Identity* replace, std::string& error) {
    for (int attempt = 0; attempt < 32; ++attempt) {
        const auto tmp = path + ".tmp." + std::to_string(getpid()) + "." +
                         std::to_string(serial.fetch_add(1));
        const int fd = open(tmp.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0600);
        if (fd < 0) {
            if (errno == EEXIST) continue;
            return fail(error, "无法在存档目录创建临时文件。");
        }
        std::size_t written = 0;
        while (written < data.size()) {
            const auto n = write(fd, data.data() + written, data.size() - written);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) break;
            written += static_cast<std::size_t>(n);
        }
        bool ok = written == data.size() && fsync(fd) == 0;
        if (close(fd) != 0) ok = false;
        if (ok && replace && stillCurrent(path,*replace) && std::rename(tmp.c_str(), path.c_str()) == 0) return true;
        // link publishes the complete file only when the new slot is still unused.
        const bool created = ok && !replace && link(tmp.c_str(), path.c_str()) == 0;
        unlink(tmp.c_str());
        if (created) return true;
        if (!replace) return fail(error, "目标存档已存在或无法写入。");
        return fail(error, "写入或替换存档失败，请检查磁盘空间与权限。");
    }
    return fail(error, "无法创建独立的临时存档。");
}
#endif

// A shared prefix such as "view=" is not enough to identify a file we may replace.
bool validPreferences(const std::string& data) {
    if (data.size()>fileLimit || data.find('\0')!=std::string::npos) return false;
    bool seen=false;
    std::istringstream lines(data);
    std::string line;
    while (std::getline(lines,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.empty()) continue;
        seen=true;
        const auto split=line.find('=');
        if (split==std::string::npos) return false;
        const auto key=line.substr(0,split), value=line.substr(split+1);
        if (key=="view") {
            if (value!="office" && value!="terminal") return false;
        } else if (key=="motion" || key=="labels") {
            if (value!="0" && value!="1") return false;
        } else if (key=="textScale") {
            if (value.size()!=3 || value.find_first_not_of("0123456789")!=std::string::npos ||
                value<"100" || value>"200") return false;
        } else if (key.compare(0,4,"gfx.")==0) {
            if(!storage::DisplayConfig::valid(key.substr(4),value)) return false;
        } else if (key=="lastSlot") {
            if (value.empty() || value.size()>48 ||
                value.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos)
                return false;
        } else if (key.compare(0,6,"alias.")==0) {
            int id=0;
            for (std::size_t i=6;i<key.size();++i) {
                const int digit=key[i]-'0';
                if (digit<0 || digit>9 || id>(INT_MAX-digit)/10) return false;
                id=id*10+digit;
            }
            if (!id || value.size()>384) return false;
        } else return false;
    }
    return seen;
}
}

namespace storage {
bool writeNewFile(const std::string& path, const std::string& data, std::string& error) {
    error.clear();
    if (!usable(path) || data.size() > UINT_MAX) return fail(error, "文件路径或大小无效。");
    return publishFile(path, data, nullptr, error);
}

static bool readSettings(const std::string& path,std::string& settings,Identity& id,std::string& error) {
    error.clear();
    if(!usable(path) || path.size()<5 || path.compare(path.size()-4,4,".cfg"))
        return fail(error,"界面偏好需要单独的 .cfg 文件。");
    std::string data;
    const auto status=readSmallFile(path,data,id);
    if(status==Status::Missing) { settings.clear(); return false; }
    if(status!=Status::Regular || !validPreferences(data))
        return fail(error,"已有文件不是界面偏好，已保留原文件。");
    settings=std::move(data);
    return true;
}

bool readPreferences(const std::string& path,std::string& settings,std::string& error) {
    Identity id;
    return readSettings(path,settings,id,error);
}

bool writePreferences(const std::string& path,const std::string& settings,std::string& error) {
    if(settings.compare(0,5,"view=") || !validPreferences(settings))
        return fail(error,"界面偏好格式无效。");
    std::string previous;
    Identity id;
    const bool exists=readSettings(path,previous,id,error);
    return error.empty() && publishFile(path,settings,exists ? &id : nullptr,error);
}

static bool writeSave(const sim::State& state, const std::string& path, const Identity* replace, std::string& error) {
    error.clear();
    if (!usable(path)) return fail(error, "存档路径无效。");
    if (state.receipts.size() > receiptLimit || state.businesses.size() > sim::sectors().size() ||
        !sim::valid(state))
        return fail(error, "当前经营状态无效，未写入存档。");
    const auto body = encode(state);
    const std::string data = header + checksum(body) + "\n" + body;
    if (data.size() > fileLimit) return fail(error, "存档超出大小限制。");
    return publishFile(path, data, replace, error);
}

bool create(const sim::State& state, const std::string& path, std::string& error) {
    return writeSave(state,path,nullptr,error);
}

bool save(const sim::State& state, const std::string& path, std::string& error) {
    std::string data;
    Identity id;
    sim::State previous;
    const auto status=readSmallFile(path,data,id);
    if(status==Status::Missing) return create(state,path,error);
    if(status!=Status::Regular || !decode(previous,data,error))
        return fail(error,"目标不是可替换的单店存档，已保留原文件。");
    return writeSave(state,path,&id,error);
}

bool saveIfCurrent(const sim::State& next, const sim::State& expected,
                   const std::string& path, std::string& error) {
    error.clear();
    if (!usable(path)) return fail(error,"存档路径无效。");
    const char* conflict = "存档已变化或正被占用，请重新加载。";
    sim::State actual;
#ifdef _WIN32
    const auto name = wide(path);
    if(name.empty()) return fail(error,"路径不是有效的 UTF-8。");
    // MoveFileEx can reject a destination with an open handle, even with
    // FILE_SHARE_DELETE. Serialize cooperating writers on a separate, exclusive
    // file. CREATE_NEW never modifies a pre-existing sibling, and Windows
    // removes our lock when the handle closes (including process exit).
    struct Lock {
        HANDLE value;
        ~Lock() { if(value!=INVALID_HANDLE_VALUE) CloseHandle(value); }
    } held{CreateFileW((name+L".saving").c_str(),DELETE,0,nullptr,CREATE_NEW,
                       FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,nullptr)};
    if(held.value==INVALID_HANDLE_VALUE) return fail(error,conflict);
    Identity lockedId;
    if(fileguard::inspect(path,&lockedId)!=Status::Regular) return fail(error,conflict);
#else
    // Hold the old file through the atomic rename. A contender either sees
    // the new file or fails the lock/identity check on the retired inode.
    struct Handle {
        int value;
        ~Handle() { if (value >= 0) close(value); }
    } held{open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)};
    struct stat locked{};
    Identity lockedId;
    if (held.value < 0 || flock(held.value, LOCK_EX | LOCK_NB) ||
        fstat(held.value, &locked) || fileguard::inspect(locked,&lockedId)!=Status::Regular)
        return fail(error,conflict);
#endif
    Identity id;
    std::string data;
    if(readSmallFile(path,data,id)!=Status::Regular || !(id==lockedId)) return fail(error,conflict);
    if(!decode(actual,data,error)) return false;
    if (encode(actual) != encode(expected)) return fail(error,conflict);
    return writeSave(next,path,&id,error);
}

bool load(sim::State& state, const std::string& path, std::string& error) {
    error.clear();
    if (!usable(path)) return fail(error, "存档路径无效。");
    Identity id;
    std::string data;
    if(readSmallFile(path,data,id)!=Status::Regular)
        return fail(error,"无法读取存档，请检查文件类型、大小与读取权限。");
    return decode(state, data, error);
}
}
