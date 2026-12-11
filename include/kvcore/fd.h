#pragma once 

namespace kv {

class Fd {
private:
    int fd = -1;
public:
    Fd() = default;
    explicit Fd(int fd);

    Fd(const Fd& other) = delete;
    Fd& operator=(const Fd& other) = delete;

    Fd(Fd&& other) noexcept;
    Fd& operator=(Fd&& other) noexcept;

    int get() const;
    bool valid() const;
    int release();
    void reset(int new_fd = -1);

    ~Fd();
};

}