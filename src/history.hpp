#pragma once

#include "api.hpp"
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace ax {

struct HistoryEntry {
    MovieItem item;
    double posSec = 0.0;
    double durSec = 0.0;
    int64_t watchedAt = 0;
};

struct LiveHistoryEntry {
    LiveChannel ch;
    int64_t watchedAt = 0;
};

class HistoryManager {
public:
    static constexpr size_t MAX_ENTRIES = 40;
    static constexpr size_t MAX_LIVE_ENTRIES = 20;

    void load();

    // VOD movies history
    void record(const MovieItem& item, double posSec, double durSec);
    void remove(const std::string& movieId);
    double getResumePos(const std::string& movieId) const;
    std::vector<HistoryEntry> entries() const;
    std::vector<MovieItem> movies() const;
    size_t count() const;

    // Live TV channels history
    void recordLive(const LiveChannel& ch);
    std::vector<LiveChannel> liveChannels() const;
    size_t liveCount() const;

private:
    void saveLocked() const;
    void saveLiveLocked() const;
    std::string activePath_ = "/media/developer/temp/alannaxuper-history.json";
    std::string activeLivePath_ = "/media/developer/temp/alannaxuper-live-history.json";
    mutable std::mutex mu_;
    std::vector<HistoryEntry> entries_;
    std::vector<LiveHistoryEntry> liveEntries_;
};

} // namespace ax
