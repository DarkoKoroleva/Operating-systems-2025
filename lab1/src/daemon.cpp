#include <cstring>
#include <fstream>
#include <vector>
#include <sys/stat.h>
#include <sys/syslog.h>
#include "daemon.h"

static std::atomic<bool> g_terminate{false};
static std::atomic<bool> g_reload{false};

Daemon& Daemon::instance()
{
    static Daemon d;
    return d;
}

int Daemon::run()
{
    openlog("diskmon", LOG_PID | LOG_NDELAY, LOG_LOCAL0);

    // 1) Определить путь к конфигу: сначала из файла состояния, иначе из ./config.ini
    std::string cfgPath = "./config.ini";
    {
        // если существует state-файл с абсолютным путём — используем его
        if (std::filesystem::exists(defaultStatePath))
        {
            std::ifstream s(defaultStatePath);
            std::string remembered;
            std::getline(s, remembered);
            if (!remembered.empty() && std::filesystem::exists(remembered))
                cfgPath = remembered;
        }
        // затем, если рядом с бинарником есть config.ini и state не задан — возьмём его и запомним абсолютный путь
        if (std::filesystem::exists("config.ini"))
            cfgPath = "config.ini";
    }

    // Прочитать конфиг (первый раз ещё до демонизации — чтобы знать pid file / state path)
    cfg = Config::parse(cfgPath);
    if (cfg.configPathState.empty())
        cfg.configPathState = defaultStatePath;

    // Запомнить абсолютный путь к конфигу (создаём/обновляем state-файл)
    try {
        auto abs_cfg = std::filesystem::absolute(cfgPath).string();
        ensureParentExists(cfg.configPathState);
        std::ofstream s(cfg.configPathState, std::ios::trunc);
        s << abs_cfg << "\n";
    }
    catch (const std::exception& e) {
        syslog(LOG_ERR, "Failed to write config path state: %s", e.what());
    }

    // если в pid-файле кто-то жив — послать SIGTERM
    if (!cfg.pidFile.empty())
        killExistingFromPidFile(cfg.pidFile);

    // Демонизация
    if (daemonize() != 0) {
        syslog(LOG_ERR, "daemonize failed");
        closelog();
        return 1;
    }

    // записать свой PID в pid-файл
    if (!cfg.pidFile.empty()) {
        try {
            ensureParentExists(cfg.pidFile);
            std::ofstream pf(cfg.pidFile, std::ios::trunc);
            pf << getpid() << "\n";
        }
        catch (const std::exception& e) {
            syslog(LOG_ERR, "Cannot write pid file: %s", e.what());
        }
    }

    syslog(LOG_INFO, "Started");

    installSignals();

    if (!initInotify()) {
        syslog(LOG_ERR, "inotify init failed");
        cleanup();
        return 2;
    }
    if (!applyWatches())
        syslog(LOG_WARNING, "No valid watch dirs, waiting for SIGHUP...");

    mainLoop();

    syslog(LOG_INFO, "Exiting");
    cleanup();
    closelog();
    return 0;
}

void Daemon::ensureParentExists(const std::string& path)
{
    std::filesystem::path p(path);
    if (p.has_parent_path())
        create_directories(p.parent_path());
}

bool Daemon::isProcAlive(pid_t pid)
{
    std::filesystem::path p = std::filesystem::path("/proc") / std::to_string(pid);
    return exists(p);
}

void Daemon::killExistingFromPidFile(const std::string& pidfile)
{
    std::ifstream pf(pidfile);
    if (!pf) return;
    pid_t oldpid{};
    pf >> oldpid;
    if (oldpid > 0 && isProcAlive(oldpid)) {
        syslog(LOG_WARNING, "Found running pid %d, sending SIGTERM", oldpid);
        kill(oldpid, SIGTERM);
        // подождём до ~3 секунд
        for (int i = 0; i < 30 && isProcAlive(oldpid); ++i)
            usleep(100000);
    }
}

int Daemon::daemonize()
{
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid > 0)
        _exit(0); // родитель уходит
    if (setsid() < 0)
        return -1;

    pid = fork();
    if (pid < 0)
        return -1;
    if (pid > 0)
        _exit(0); // первый потомок уходит

    umask(0);
    chdir("/");

    // закрыть стандартные дескрипторы
    int fd = open("/dev/null", O_RDWR);
    if (fd >= 0) {
        dup2(fd, STDIN_FILENO);
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        if (fd > 2)
            close(fd);
    }
    return 0;
}

void Daemon::onSigterm(int)
{
    g_terminate.store(true);
}

void Daemon::onSighup(int)
{
    g_reload.store(true);
}

void Daemon::installSignals()
{
    struct sigaction sa{};
    sa.sa_handler = onSigterm;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGINT,  &sa, nullptr);

    struct sigaction sb{};
    sb.sa_handler = onSighup;
    sigemptyset(&sb.sa_mask);
    sb.sa_flags = 0;
    sigaction(SIGHUP, &sb, nullptr);
}

bool Daemon::initInotify()
{
    inotifyFd = inotify_init1(IN_NONBLOCK);
    return inotifyFd >= 0;
}

bool Daemon::applyWatches()
{
    // снять старые
    for (auto& [wd,_] : wd2path_)
        inotify_rm_watch(inotifyFd, wd);

    wd2path_.clear();

    // перечитать конфиг (вдруг путь поменяли)
    std::string cfg_path = cfg.configPathState;
    if (std::filesystem::exists(cfg.configPathState)) {
        std::ifstream s(cfg.configPathState);
        std::string remembered;
        std::getline(s, remembered);
        if (!remembered.empty())
            cfg_path = remembered;
    }
    cfg = Config::parse(cfg_path);

    // проставить маску
    uint32_t mask = (cfg.inotifyMask == UINT32_MAX)
                    ? (IN_CREATE | IN_DELETE | IN_MODIFY | IN_MOVED_FROM | IN_MOVED_TO |
                       IN_ATTRIB | IN_OPEN | IN_ACCESS | IN_CLOSE_WRITE | IN_CLOSE_NOWRITE)
                    : cfg.inotifyMask;

    int added = 0;
    for (const auto& dir : cfg.watchDirs) {
        if (!std::filesystem::exists(dir) || !std::filesystem::is_directory(dir)) {
            syslog(LOG_WARNING, "Watch directory invalid: %s", dir.c_str());
            continue;
        }

        int wd = inotify_add_watch(inotifyFd, dir.c_str(), mask);
        if (wd < 0) {
            syslog(LOG_ERR, "inotify_add_watch failed for %s: %s", dir.c_str(), strerror(errno));
            continue;
        }

        wd2path_[wd] = dir;
        ++added;
        syslog(LOG_INFO, "Watching: %s (wd=%d)", dir.c_str(), wd);
    }

    return added > 0;
}

std::string Daemon::eventMaskToText(uint32_t event)
{
    std::vector<std::string> parts;
    auto add=[&](uint32_t bit, const char* name)
    {
        if (event & bit)
            parts.emplace_back(name);
    };

    add(IN_CREATE, "CREATE"); add(IN_DELETE,"DELETE"); add(IN_MODIFY,"MODIFY"); add(IN_MOVED_FROM,"MOVED_FROM");
    add(IN_MOVED_TO,"MOVED_TO"); add(IN_ATTRIB,"ATTRIB"); add(IN_OPEN,"OPEN"); add(IN_ACCESS,"ACCESS");
    add(IN_CLOSE_WRITE,"CLOSE_WRITE"); add(IN_CLOSE_NOWRITE,"CLOSE_NOWRITE"); add(IN_DELETE_SELF,"DELETE_SELF");
    add(IN_MOVE_SELF,"MOVE_SELF"); add(IN_IGNORED,"IGNORED"); add(IN_ISDIR,"ISDIR");

    std::ostringstream os;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        if(i)
            os<<'|';
        os<<parts[i];
    }

    return os.str();
}

void Daemon::mainLoop()
{
    constexpr size_t BUF_LEN = 16 * 1024;
    std::vector<char> buf(BUF_LEN);

    while (!g_terminate.load()) {
        if (g_reload.exchange(false)) {
            syslog(LOG_INFO, "SIGHUP received: reloading config and watches");
            applyWatches();
        }

        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(inotifyFd, &rfds);
        timeval tv{1, 0}; // 1 сек: чтобы регулярно проверять флаги
        int rv = select(inotifyFd + 1, &rfds, nullptr, nullptr, &tv);
        if (rv <= 0)
            continue;
        if (!FD_ISSET(inotifyFd, &rfds))
            continue;

        ssize_t len = read(inotifyFd, buf.data(), buf.size());
        if (len <= 0) {
            if (errno == EAGAIN)
                continue;
            syslog(LOG_ERR, "inotify read error: %s", strerror(errno));
            continue;
        }

        size_t i = 0;
        while (i < static_cast<size_t>(len)) {
            auto* ev = reinterpret_cast<inotify_event*>(buf.data() + i);
            std::string dir = wd2path_.count(ev->wd) ? wd2path_[ev->wd] : "?";
            std::string name = ev->len ? std::string(ev->name) : std::string();
            std::string flags = eventMaskToText(ev->mask);
            syslog(LOG_INFO, "[%s] %s %s", dir.c_str(), name.c_str(), flags.c_str());
            i += sizeof(inotify_event) + ev->len;
        }
    }
}

void Daemon::cleanup()
{
    if (inotifyFd >= 0) {
        for (auto& [wd,_] : wd2path_) inotify_rm_watch(inotifyFd, wd);
        close(inotifyFd);
        inotifyFd = -1;
    }
    if (!cfg.pidFile.empty()) {
        // удаляем pid-файл
        std::error_code ec;
        std::filesystem::remove(cfg.pidFile, ec);
    }
}
