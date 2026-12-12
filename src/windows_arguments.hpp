#pragma once
// MSVC's narrow argv follows the system code page. SDL and SQLite take UTF-8.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <string>
#include <vector>

inline int runUtf8(int argc,wchar_t** argv,int (*run)(int,char**)) {
    std::vector<std::string> utf8(argc);
    std::vector<char*> args(argc);
    for(int i=0;i<argc;++i) {
        const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,argv[i],-1,nullptr,0,nullptr,nullptr);
        if(!n) return 2;
        utf8[i].resize(static_cast<size_t>(n));
        if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,argv[i],-1,&utf8[i][0],n,nullptr,nullptr)) return 2;
        args[i]=&utf8[i][0];
    }
    return run(argc,args.data());
}
