#include <fstream>
#include <sys/syslog.h>
#include "config.h"

Config Config::parse(const std::string& path)
{
    Config cfg;
    std::ifstream in(path);
    if (!in) {
        syslog(LOG_ERR, "Cannot open config: %s", path.c_str());
        return cfg;
    }

    std::string line;
    while (std::getline(in, line)) {
        auto pos_comment = line.find('#');

        if (pos_comment != std::string::npos)
            line = line.substr(0, pos_comment);

        auto trim = [](std::string s){
            auto issp = [](int c)
            {
                return c==' '||c=='\t'||c=='\r'||c=='\n';
            };

            size_t b = 0;
            size_t e = s.size();
            while (b < e && issp(s[b]))
                ++b;
            while (e > b && issp(s[e-1]))
                --e;
            return s.substr(b, e-b);
        };

        line = trim(line);
        if (line.empty())
            continue;

        auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;

        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq+1));
        if (key == "pid_file")
            cfg.pidFile = val;
        else if (key == "config_path_state")
            cfg.configPathState = val;
        else if (key == "watch_dirs") {
            std::stringstream ss(val);
            std::string item;

            while (std::getline(ss, item, ',')) {
                if (!item.empty())
                    cfg.watchDirs.insert(item);
            }
        } else if (key == "inotify_mask") {
            if (val == "-1")
                cfg.inotifyMask = UINT32_MAX;
            else
                cfg.inotifyMask = static_cast<uint32_t>(std::stoul(val));
        }
    }

    return cfg;
}
