#pragma once

#include "world.hpp"

namespace world {
struct Options {
    ScenarioSpec spec;
    std::string slot="main";
    bool explicitSlot=false,explicitMode=false,newWorld=false;
};
bool validName(const std::string& slot);
bool ordinaryDirectory(const std::string& path);
std::string storagePath(const std::string& directory,const std::string& slot);
bool parseSetting(Options&,const std::string& key,const std::string& value,std::string& error);
bool parseAmount(const std::string& value,Amount& amount);
std::string summary(const World& w,int id);
int runCli(int argc,char** argv,bool (*read)(std::string&),void (*write)(const std::string&));
} // namespace world
