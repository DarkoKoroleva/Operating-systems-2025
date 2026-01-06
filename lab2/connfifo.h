#include "include/conn.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <cerrno>

class ConnFifo : public Conn {
private:
    int fd_;
    std::string fifo_name_;

public:
    ConnFifo(const std::string& id, bool create);
    ~ConnFifo() override;

    bool read(void *buf, size_t count) override;
    bool write(const void *buf, size_t count) override;
    bool waitForConnection() override;
};