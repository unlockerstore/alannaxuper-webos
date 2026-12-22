#include "history.hpp"
#include "log.hpp"
#include "third_party/json.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>

using json = nlohmann::json;

namespace ax {

namespace {
constexpr const char* kPrimaryPath      = "/media/developer/temp/alannaxuper-history.json";
constexpr const char* kFallbackPath     = "/tmp/alannaxuper-history.json";
constexpr const char* kLivePrimaryPath  = "/media/developer/temp/alannaxuper-live-history.json";
constexpr const char* kLiveFallbackPath = "/tmp/alannaxuper-live-history.json";

bool writeFileAtomic(const std::string& path, const std::string& content) {
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    size_t wrote = fwrite(content.data(), 1, content.size(), f);
    fclose(f);
    if (wrote != content.size()) {
        remove(tmp.c_str());
        return false;
    }
    if (rename(tmp.c_str(), path.c_str()) != 0) {
        remove(tmp.c_str());
        return false;
    }
    return true;
}

bool readFileAll(const std::string& path, std::string& out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 2 * 1024 * 1024) {
        fclose(f);
        return false;
    }
    out.resize(static_cast<size_t>(sz));
    size_t got = fread(out.data(), 1, out.size(), f);
    fclose(f);
    return got == out.size();
}
} // namespace

void HistoryManager::load() {
    std::lock_guard<std::mutex> lk(mu_);
    entries_.clear();
    liveEntries_.clear();

    // 1. Movie history
    std::string raw;
    bool loadedFallback = false;
    if (readFileAll(kPrimaryPath, raw)) {
        activePath_ = kPrimaryPath;
    } else if (readFileAll(kFallbackPath, raw)) {
        activePath_ = kFallbackPath;
        loadedFallback = true;
    } else {
        AX_LOG("History empty (no file yet)");
    }

    if (!raw.empty()) {
        try {
            json arr = json::parse(raw);
            if (arr.is_array()) {
                for (const auto& j : arr) {
                    if (!j.is_object()) continue;
                    HistoryEntry e;
                    e.item.id = j.value("id", "");
                    e.item.title = j.value("title", "");
                    if (e.item.id.empty() || e.item.title.empty()) continue;
                    e.item.posterUrl = j.value("posterUrl", "");
                    e.item.backdropUrl = j.value("backdropUrl", "");
                    e.item.year = j.value("year", "");
                    e.item.yearNum = j.value("yearNum", 0);
                    e.item.score = j.value("score", 0.0);
                    e.item.genres = j.value("genres", "");
                    e.item.overview = j.value("overview", "");
                    e.item.isSeries = j.value("isSeries", false);
                    e.posSec = j.value("posSec", 0.0);
                    e.durSec = j.value("durSec", 0.0);
                    e.item.durationSec = j.value("durationSec", e.durSec);
                    if (e.item.durationSec <= 0.0 && e.durSec > 0.0) e.item.durationSec = e.durSec;
                    e.watchedAt = j.value("watchedAt", static_cast<int64_t>(0));
                    entries_.push_back(std::move(e));
                }
                AX_OK("History loaded: %zu movies from %s", entries_.size(), activePath_.c_str());
                if (loadedFallback && !entries_.empty()) {
                    saveLocked();
                }
            }
        } catch (const std::exception& ex) {
            AX_WARN("History parse error: %s", ex.what());
        }
    }

    // 2. Live TV history
    std::string lraw;
    bool loadedLiveFallback = false;
    if (readFileAll(kLivePrimaryPath, lraw)) {
        activeLivePath_ = kLivePrimaryPath;
    } else if (readFileAll(kLiveFallbackPath, lraw)) {
        activeLivePath_ = kLiveFallbackPath;
        loadedLiveFallback = true;
    } else {
        AX_LOG("Live history empty (no file yet)");
    }

    if (!lraw.empty()) {
        try {
            json arr = json::parse(lraw);
            if (arr.is_array()) {
                for (const auto& j : arr) {
                    if (!j.is_object()) continue;
                    LiveHistoryEntry e;
                    e.ch.channelCode = j.value("channelCode", "");
                    e.ch.index = j.value("index", 0);
                    e.ch.name = j.value("name", "");
                    e.ch.logo = j.value("logo", "");
                    e.ch.uhd = j.value("uhd", false);
                    e.ch.now = j.value("now", "");
                    e.watchedAt = j.value("watchedAt", static_cast<int64_t>(0));
                    if (e.ch.channelCode.empty() && e.ch.name.empty()) continue;
                    liveEntries_.push_back(std::move(e));
                }
                AX_OK("Live history loaded: %zu channels from %s",
                      liveEntries_.size(), activeLivePath_.c_str());
                if (loadedLiveFallback && !liveEntries_.empty()) {
                    saveLiveLocked();
                }
            }
        } catch (const std::exception& ex) {
            AX_WARN("Live history parse error: %s", ex.what());
        }
    }
}

void HistoryManager::saveLocked() const {
    json arr = json::array();
    for (const auto& e : entries_) {
        json j;
        j["id"] = e.item.id;
        j["title"] = e.item.title;
        j["posterUrl"] = e.item.posterUrl;
        j["backdropUrl"] = e.item.backdropUrl;
        j["year"] = e.item.year;
        j["yearNum"] = e.item.yearNum;
        j["score"] = e.item.score;
        j["genres"] = e.item.genres;
        j["overview"] = e.item.overview;
        j["isSeries"] = e.item.isSeries;
        j["posSec"] = e.posSec;
        j["durSec"] = e.durSec;
        j["durationSec"] = e.item.durationSec > 0.0 ? e.item.durationSec : e.durSec;
        j["watchedAt"] = e.watchedAt;
        arr.push_back(std::move(j));
    }

    std::string data = arr.dump();
    if (!writeFileAtomic(kPrimaryPath, data)) {
        if (!writeFileAtomic(kFallbackPath, data)) {
            AX_WARN("History save failed on both %s and %s", kPrimaryPath, kFallbackPath);
        }
    }
}

void HistoryManager::saveLiveLocked() const {
    json arr = json::array();
    for (const auto& e : liveEntries_) {
        json j;
        j["channelCode"] = e.ch.channelCode;
        j["index"] = e.ch.index;
        j["name"] = e.ch.name;
        j["logo"] = e.ch.logo;
        j["uhd"] = e.ch.uhd;
        j["now"] = e.ch.now;
        j["watchedAt"] = e.watchedAt;
        arr.push_back(std::move(j));
    }

    std::string data = arr.dump();
    if (!writeFileAtomic(kLivePrimaryPath, data)) {
        if (!writeFileAtomic(kLiveFallbackPath, data)) {
            AX_WARN("Live history save failed on both %s and %s", kLivePrimaryPath, kLiveFallbackPath);
        }
    }
}

void HistoryManager::record(const MovieItem& item, double posSec, double durSec) {
    if (item.id.empty() || item.title.empty()) return;
    std::lock_guard<std::mutex> lk(mu_);

    double keepPos = posSec;
    auto it = std::find_if(entries_.begin(), entries_.end(),
                           [&](const HistoryEntry& e) { return e.item.id == item.id; });
    if (it != entries_.end()) {
        if (keepPos <= 1.0 && it->posSec > keepPos) {
            keepPos = it->posSec;
        }
        entries_.erase(it);
    }

    HistoryEntry e;
    e.item = item;
    e.posSec = std::max(0.0, keepPos);
    e.durSec = std::max(0.0, durSec);
    e.watchedAt = static_cast<int64_t>(time(nullptr));
    entries_.insert(entries_.begin(), std::move(e));

    if (entries_.size() > MAX_ENTRIES) {
        entries_.resize(MAX_ENTRIES);
    }
    saveLocked();
}

void HistoryManager::recordLive(const LiveChannel& ch) {
    if (ch.channelCode.empty() && ch.name.empty()) return;
    std::lock_guard<std::mutex> lk(mu_);

    auto it = std::find_if(liveEntries_.begin(), liveEntries_.end(),
                           [&](const LiveHistoryEntry& e) {
                               if (!ch.channelCode.empty()) return e.ch.channelCode == ch.channelCode;
                               return e.ch.name == ch.name;
                           });
    if (it != liveEntries_.end()) {
        liveEntries_.erase(it);
    }

    LiveHistoryEntry e;
    e.ch = ch;
    e.watchedAt = static_cast<int64_t>(time(nullptr));
    liveEntries_.insert(liveEntries_.begin(), std::move(e));

    if (liveEntries_.size() > MAX_LIVE_ENTRIES) {
        liveEntries_.resize(MAX_LIVE_ENTRIES);
    }
    saveLiveLocked();
}

void HistoryManager::remove(const std::string& movieId) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = std::remove_if(entries_.begin(), entries_.end(),
                             [&](const HistoryEntry& e) { return e.item.id == movieId; });
    if (it != entries_.end()) {
        entries_.erase(it, entries_.end());
        saveLocked();
    }
}

double HistoryManager::getResumePos(const std::string& movieId) const {
    std::lock_guard<std::mutex> lk(mu_);
    for (const auto& e : entries_) {
        if (e.item.id == movieId) return e.posSec;
    }
    return 0.0;
}

std::vector<HistoryEntry> HistoryManager::entries() const {
    std::lock_guard<std::mutex> lk(mu_);
    return entries_;
}

std::vector<MovieItem> HistoryManager::movies() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<MovieItem> out;
    out.reserve(entries_.size());
    for (const auto& e : entries_) out.push_back(e.item);
    return out;
}

size_t HistoryManager::count() const {
    std::lock_guard<std::mutex> lk(mu_);
    return entries_.size();
}

std::vector<LiveChannel> HistoryManager::liveChannels() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<LiveChannel> out;
    out.reserve(liveEntries_.size());
    for (const auto& e : liveEntries_) out.push_back(e.ch);
    return out;
}

size_t HistoryManager::liveCount() const {
    std::lock_guard<std::mutex> lk(mu_);
    return liveEntries_.size();
}

} // namespace ax
