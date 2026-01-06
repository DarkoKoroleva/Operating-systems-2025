#pragma once

#include <string>
#include <cstddef>

class Conn {
public:
    Conn(const std::string& id, bool create);
    virtual ~Conn();

    virtual bool read(void *buf, size_t count) = 0;
    virtual bool write(const void *buf, size_t count) = 0;
    virtual bool waitForConnection() = 0;

protected:
    std::string id_;
    bool is_creator_;
};


