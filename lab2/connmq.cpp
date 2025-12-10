#include "connmq.h"

ConnMQ::ConnMQ(const std::string& id, bool create) : Conn(id, create) {
    std::cout << "DEBUG ConnMQ: id = " << id << ", create = " << create << std::endl;

    queue_name_ = "/wolf_game_" + id;
    std::cout << "DEBUG ConnMQ: queue_name = " << queue_name_ << std::endl;

    if (create) {
        std::cout << "DEBUG ConnMQ: Creating queue..." << std::endl;
        struct mq_attr attr;
        attr.mq_flags = 0;
        attr.mq_maxmsg = 10;
        attr.mq_msgsize = 1024;
        attr.mq_curmsgs = 0;

        mq_ = mq_open(queue_name_.c_str(), O_CREAT | O_RDWR, 0666, &attr);
        if (mq_ == (mqd_t)-1) {
            std::cerr << "ERROR ConnMQ: mq_open failed: " << strerror(errno) << std::endl;
            throw std::runtime_error("mq_open failed: " + std::string(strerror(errno)));
        }
        std::cout << "DEBUG ConnMQ: Queue created successfully" << std::endl;
    } else {
        std::cout << "DEBUG ConnMQ: Connecting to existing queue..." << std::endl;
        mq_ = mq_open(queue_name_.c_str(), O_RDWR);
        if (mq_ == (mqd_t)-1) {
            std::cerr << "ERROR ConnMQ: mq_open failed: " << strerror(errno) << std::endl;
            throw std::runtime_error("mq_open failed: " + std::string(strerror(errno)));
        }
        std::cout << "DEBUG ConnMQ: Connected to queue successfully" << std::endl;
    }
}

ConnMQ::~ConnMQ() {
    mq_close(mq_);
    if (is_creator_) {
        mq_unlink(queue_name_.c_str());
    }
}

bool ConnMQ::read(void *buf, size_t count) {
    struct mq_attr attr;
    if (mq_getattr(mq_, &attr) == -1) {
        std::cerr << "mq_getattr failed: " << strerror(errno) << std::endl;
        return false;
    }

    std::vector<char> full_message(attr.mq_msgsize);

    ssize_t received_bytes = mq_receive(mq_, full_message.data(), attr.mq_msgsize, NULL);
    if (received_bytes == -1) {
        std::cerr << "mq_receive failed: " << strerror(errno) << std::endl;
        return false;
    }

    size_t bytes_to_copy = received_bytes;
    if (bytes_to_copy > count) {
        bytes_to_copy = count;
        std::cerr << "WARNING: Truncating message from " << received_bytes
                  << " to " << count << " bytes" << std::endl;
    }

    memcpy(buf, full_message.data(), bytes_to_copy);

    return true;
}

bool ConnMQ::write(const void *buf, size_t count) {
    if (mq_send(mq_, (const char*)buf, count, 0) == -1) {
        std::cerr << "mq_send failed: " << strerror(errno) << std::endl;
        return false;
    }
    return true;
}

bool ConnMQ::waitForConnection() {
    return true;
}

Conn* CreateConnMQ(const std::string& id, bool create) {
    return new ConnMQ(id, create);
}
