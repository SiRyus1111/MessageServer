#pragma once

#include <mutex>

class LineLogger {
private:
    std::mutex mtx;
    LineLogger() {}
    ~LineLogger() {}
public:
    static LineLogger& GetInstance() {
        static LineLogger instance;
        return instance;
    }

    template<typename... Args>
    void WriteLog(Args... args) {
        std::lock_guard<std::mutex> lock(mtx);
        (std::cout << ... << args) << '\n';
    }

    LineLogger(const LineLogger&) = delete;
    LineLogger& operator=(const LineLogger&) = delete;
};