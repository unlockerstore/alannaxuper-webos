#pragma once
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <deque>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace ax {

enum class LogLevel { Info = 0, Ok, Warn, Err };

struct LogEntry {
    std::string ts;
    LogLevel level = LogLevel::Info;
    std::string text;
};

class Logger {
public:
    static constexpr size_t kMaxEntries = 120;

    static Logger& instance() {
        static Logger inst;
        return inst;
    }

    void setPath(const std::string& p) {
        std::lock_guard<std::mutex> lk(mu_);
        path_ = p;
    }

    int okCount() const { return okCount_.load(std::memory_order_relaxed); }
    int warnCount() const { return warnCount_.load(std::memory_order_relaxed); }
    int errCount() const { return errCount_.load(std::memory_order_relaxed); }

    void log(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        logV(LogLevel::Info, fmt, ap);
        va_end(ap);
    }

    void logLevel(LogLevel lvl, const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        logV(lvl, fmt, ap);
        va_end(ap);
    }

    std::vector<LogEntry> recentEntries(size_t maxCount) const {
        std::lock_guard<std::mutex> lk(mu_);
        if (maxCount == 0 || entries_.empty()) return {};
        size_t count = maxCount < entries_.size() ? maxCount : entries_.size();
        size_t start = entries_.size() - count;
        std::vector<LogEntry> out;
        out.reserve(count);
        for (size_t i = start; i < entries_.size(); ++i) {
            out.push_back(entries_[i]);
        }
        return out;
    }

private:
    static const char* levelTag(LogLevel lvl) {
        switch (lvl) {
            case LogLevel::Ok:   return "OK";
            case LogLevel::Warn: return "WARN";
            case LogLevel::Err:  return "ERR";
            case LogLevel::Info:
            default:             return "INFO";
        }
    }

    void logV(LogLevel lvl, const char* fmt, va_list ap) {
        if (!fmt) return;

        char msg[1024];
        vsnprintf(msg, sizeof(msg), fmt, ap);

        switch (lvl) {
            case LogLevel::Ok:   okCount_.fetch_add(1, std::memory_order_relaxed); break;
            case LogLevel::Warn: warnCount_.fetch_add(1, std::memory_order_relaxed); break;
            case LogLevel::Err:  errCount_.fetch_add(1, std::memory_order_relaxed); break;
            case LogLevel::Info:
            default:             break;
        }

        time_t now = time(nullptr);
        struct tm tmv;
        localtime_r(&now, &tmv);
        char ts[32];
        snprintf(ts, sizeof(ts), "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);

        const char* tag = levelTag(lvl);

        std::lock_guard<std::mutex> lk(mu_);
        fprintf(stderr, "[%s] [%s] %s\n", ts, tag, msg);

        if (entries_.size() >= kMaxEntries) {
            entries_.pop_front();
        }
        entries_.push_back(LogEntry{ ts, lvl, msg });

        if (!path_.empty()) {
            struct stat st;
            if (stat(path_.c_str(), &st) == 0 && st.st_size > 131072) {
                FILE* rf = fopen(path_.c_str(), "w");
                if (rf) fclose(rf);
            }
            FILE* f = fopen(path_.c_str(), "a");
            if (f) {
                fprintf(f, "[%s] [%s] %s\n", ts, tag, msg);
                fclose(f);
            }
        }
    }

    mutable std::mutex mu_;
    std::string path_ = "/tmp/alannaxuper-native.log";
    std::deque<LogEntry> entries_;
    std::atomic<int> okCount_{0};
    std::atomic<int> warnCount_{0};
    std::atomic<int> errCount_{0};
};

} // namespace ax

#define AX_LOG(...)  ::ax::Logger::instance().logLevel(::ax::LogLevel::Info, __VA_ARGS__)
#define AX_OK(...)   ::ax::Logger::instance().logLevel(::ax::LogLevel::Ok, __VA_ARGS__)
#define AX_WARN(...) ::ax::Logger::instance().logLevel(::ax::LogLevel::Warn, __VA_ARGS__)
#define AX_ERR(...)  ::ax::Logger::instance().logLevel(::ax::LogLevel::Err, __VA_ARGS__)
