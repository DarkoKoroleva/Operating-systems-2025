#include "include/conn.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <cerrno>
#include <poll.h>

class ConnSock : public Conn {
private:
    int server_fd_;
    int client_fd_;
    std::string sock_path_;

public:
    ConnSock(const std::string& id, bool create);
    ~ConnSock() override;

    bool read(void *buf, size_t count) override;
    bool write(const void *buf, size_t count) override;
    bool waitForConnection() override;
};