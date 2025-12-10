#include "connfifo.h"

ConnFifo::ConnFifo(const std::string &id, bool create) : Conn(id, create) {
    fifo_name_ = "/tmp/wolf_fifo_" + id;

    if (create) {
        if (mkfifo(fifo_name_.c_str(), 0666) == -1 && errno != EEXIST) {
            throw std::runtime_error("mkfifo failed: " + std::string(strerror(errno)));
        }

        fd_ = open(fifo_name_.c_str(), O_RDWR);
        if (fd_ == -1) {
            throw std::runtime_error("open fifo failed: " + std::string(strerror(errno)));
        }
        std::cout << "FIFO created: " << fifo_name_ << std::endl;
    } else {
        std::cout << "DEBUG ConnFIFO: Connecting to existing queue..." << std::endl;
        fd_ = open(fifo_name_.c_str(), O_RDWR);
        if (fd_ == -1) {
            throw std::runtime_error("open fifo failed: " + std::string(strerror(errno)));
        }
        std::cout << "FIFO connected: " << fifo_name_ << std::endl;
    }
}

ConnFifo::~ConnFifo() {
    close(fd_);
    if (is_creator_) {
        unlink(fifo_name_.c_str());
    }
}

bool ConnFifo::read(void *buf, size_t count) {
    ssize_t bytes = ::read(fd_, buf, count);
    if (bytes == -1) {
        std::cerr << "fifo read failed: " << strerror(errno) << std::endl;
        return false;
    }
    return bytes == static_cast<ssize_t>(count);
}

bool ConnFifo::write(const void *buf, size_t count) {
    ssize_t bytes = ::write(fd_, buf, count);
    if (bytes == -1) {
        std::cerr << "fifo write failed: " << strerror(errno) << std::endl;
        return false;
    }
    return bytes == static_cast<ssize_t>(count);
}

bool ConnFifo::waitForConnection() {
    return true;
}

Conn* CreateConnFifo(const std::string& id, bool create) {
    return new ConnFifo(id, create);
}
