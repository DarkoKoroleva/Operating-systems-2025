#pragma once
#include <csignal>
#include <filesystem>
#include <map>
#include <string>
#include <sys/inotify.h>
#include "config.h"

class Daemon final {
public:
    static Daemon& instance();

    int run();

private:
    Daemon() = default;
    ~Daemon() = default;

    static void ensureParentExists(const std::string& path);
    static bool isProcAlive(pid_t pid);
    static void killExistingFromPidFile(const std::string& pidfile);
    static int daemonize();
    static void onSigterm(int);
    static void onSighup (int);
    static void installSignals();
    bool initInotify();
    bool applyWatches();
    static std::string eventMaskToText(uint32_t event);
    void mainLoop();
    void cleanup();

    Config cfg;
    std::map<int,std::string> wd2path_;
    int inotifyFd{-1};
    const std::string defaultStatePath = "/var/run/diskmon.configpath";
};