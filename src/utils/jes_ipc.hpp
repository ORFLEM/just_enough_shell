#pragma once
#include <functional>
#include <string>
#include <unordered_map>
namespace JES {
class IPC {
public:
    using Handler = std::function<void(const std::string&)>;
    IPC() = default;
    ~IPC();
    IPC(const IPC&) = delete;
    IPC& operator=(const IPC&) = delete;
    void bind(std::string name, Handler handler);
    void bind(std::string name, std::function<void()> handler);
    void start();
    void stop() noexcept;
    int fd() const noexcept { return fd_; }
    bool dispatch();
private:
    int fd_ = -1, lock_ = -1;
    std::string path_;
    std::unordered_map<std::string, Handler> handlers_;
};
}
