#include "include/conn.h"
#include <mqueue.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <vector>
#include <cerrno>

class ConnMQ : public Conn {
private:
    mqd_t mq_;
    std::string queue_name_;

public:
    ConnMQ(const std::string& id, bool create);
    ~ConnMQ() override;

    bool read(void *buf, size_t count) override;
    bool write(const void *buf, size_t count) override;
    bool waitForConnection() override;
};