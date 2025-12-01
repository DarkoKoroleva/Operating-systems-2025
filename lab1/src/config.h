#include <atomic>
#include <fcntl.h>
#include <filesystem>
#include <set>
#include <string>
#include <sys/inotify.h>

struct Config {
    std::string pidFile = "/var/run/diskmon.pid";
    std::string configPathState = "/var/run/diskmon.configpath";
    std::set<std::string> watchDirs;
    uint32_t inotifyMask = UINT32_MAX; // UINT32_MAX => использовать набор по умолчанию

    static Config parse(const std::string& path);
};