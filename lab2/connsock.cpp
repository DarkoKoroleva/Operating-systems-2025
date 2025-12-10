//
// Created by daria on 09.12.2025.
//

#include "connsock.h"

ConnSock::ConnSock(const std::string &id, bool create) : Conn(id, create),
                                                         server_fd_(-1), client_fd_(-1) {
    sock_path_ = "/tmp/wolf_sock_" + id;

    if (create) {
        server_fd_ = socket(AF_UNIX, SOCK_STREAM, 0);
        if (server_fd_ == -1) {
            throw std::runtime_error("socket failed: " + std::string(strerror(errno)));
        }

        struct sockaddr_un addr;
        memset(&addr, 0, sizeof(addr));
        addr.sun_family = AF_UNIX;
        strncpy(addr.sun_path, sock_path_.c_str(), sizeof(addr.sun_path) - 1);

        unlink(sock_path_.c_str());

        if (bind(server_fd_, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
            close(server_fd_);
            throw std::runtime_error("bind failed: " + std::string(strerror(errno)));
        }

        if (listen(server_fd_, 1) == -1) {
            close(server_fd_);
            throw std::runtime_error("listen failed: " + std::string(strerror(errno)));
        }

        std::cout << "Socket server created: " << sock_path_ << std::endl;
    } else {
        client_fd_ = socket(AF_UNIX, SOCK_STREAM, 0);
        if (client_fd_ == -1) {
            throw std::runtime_error("socket failed: " + std::string(strerror(errno)));
        }

        struct sockaddr_un addr;
        memset(&addr, 0, sizeof(addr));
        addr.sun_family = AF_UNIX;
        strncpy(addr.sun_path, sock_path_.c_str(), sizeof(addr.sun_path) - 1);

        if (connect(client_fd_, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
            close(client_fd_);
            throw std::runtime_error("connect failed: " + std::string(strerror(errno)));
        }

        std::cout << "Socket client connected: " << sock_path_ << std::endl;
    }
}

ConnSock::~ConnSock() {
    if (client_fd_ != -1) close(client_fd_);
    if (server_fd_ != -1) {
        close(server_fd_);
        unlink(sock_path_.c_str());
    }
}

bool ConnSock::read(void *buf, size_t count) {
    int fd = is_creator_ ? client_fd_ : client_fd_;
    ssize_t total = 0;

    while (total < static_cast<ssize_t>(count)) {
        ssize_t bytes = ::read(fd, (char*)buf + total, count - total);
        if (bytes <= 0) {
            if (bytes == 0) {
                std::cerr << "Connection closed by peer" << std::endl;
            } else {
                std::cerr << "socket read failed: " << strerror(errno) << std::endl;
            }
            return false;
        }
        total += bytes;
    }
    return true;
}

bool ConnSock::write(const void *buf, size_t count)  {
    int fd = is_creator_ ? client_fd_ : client_fd_;
    ssize_t total = 0;

    while (total < static_cast<ssize_t>(count)) {
        ssize_t bytes = ::write(fd, (const char*)buf + total, count - total);
        if (bytes == -1) {
            std::cerr << "socket write failed: " << strerror(errno) << std::endl;
            return false;
        }
        total += bytes;
    }
    return true;
}

bool ConnSock::waitForConnection() {
    if (!is_creator_) return true;

    std::cout << "Waiting for client connection..." << std::endl;
    client_fd_ = accept(server_fd_, NULL, NULL);
    if (client_fd_ == -1) {
        std::cerr << "accept failed: " << strerror(errno) << std::endl;
        return false;
    }
    std::cout << "Client connected" << std::endl;
    return true;
}

Conn* CreateConnSock(const std::string& id, bool create) {
    return new ConnSock(id, create);
}
