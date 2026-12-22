#include "watchlist.hpp"
#include "log.hpp"
#include "third_party/json.hpp"

#include <algorithm>
#include <cstdio>

using json = nlohmann::json;

namespace ax {

namespace {
constexpr const char* kPrimaryPath  = "/media/developer/temp/alannaxuper-mylist.json";
constexpr const char* kFallbackPath = "/tmp/alannaxuper-mylist.json";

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

void WatchlistManager::load() {
    std::lock_guard<std::mutex> lk(mu_);
    items_.clear();

    std::string raw;
    bool loadedFallback = false;
    if (readFileAll(kPrimaryPath, raw)) {
        activePath_ = kPrimaryPath;
    } else if (readFileAll(kFallbackPath, raw)) {
        activePath_ = kFallbackPath;
        loadedFallback = true;
    } else {
        AX_LOG("Watchlist empty (no file yet)");
        return;
    }

    try {
        json arr = json::parse(raw);
        if (!arr.is_array()) return;
        for (const auto& j : arr) {
            if (!j.is_object()) continue;
            MovieItem m;
            m.id = j.value("id", "");
            m.title = j.value("title", "");
            if (m.id.empty() || m.title.empty()) continue;
            m.posterUrl = j.value("posterUrl", "");
            m.backdropUrl = j.value("backdropUrl", "");
            m.year = j.value("year", "");
            m.yearNum = j.value("yearNum", 0);
            m.score = j.value("score", 0.0);
            m.genres = j.value("genres", "");
            m.overview = j.value("overview", "");
            m.durationSec = j.value("durationSec", 0.0);
            m.isSeries = j.value("isSeries", false);
            items_.push_back(std::move(m));
        }
        AX_OK("Watchlist loaded: %zu movies from %s", items_.size(), activePath_.c_str());
        if (loadedFallback && !items_.empty()) {
            saveLocked();
        }
    } catch (const std::exception& ex) {
        AX_WARN("Watchlist parse error: %s", ex.what());
    }
}

void WatchlistManager::saveLocked() const {
    json arr = json::array();
    for (const auto& m : items_) {
        json j;
        j["id"] = m.id;
        j["title"] = m.title;
        j["posterUrl"] = m.posterUrl;
        j["backdropUrl"] = m.backdropUrl;
        j["year"] = m.year;
        j["yearNum"] = m.yearNum;
        j["score"] = m.score;
        j["genres"] = m.genres;
        j["overview"] = m.overview;
        j["durationSec"] = m.durationSec;
        j["isSeries"] = m.isSeries;
        arr.push_back(std::move(j));
    }

    std::string data = arr.dump();
    if (!writeFileAtomic(kPrimaryPath, data)) {
        if (!writeFileAtomic(kFallbackPath, data)) {
            AX_WARN("Watchlist save failed on both %s and %s", kPrimaryPath, kFallbackPath);
        }
    }
}

bool WatchlistManager::toggle(const MovieItem& item) {
    if (item.id.empty() || item.title.empty()) return false;
    std::lock_guard<std::mutex> lk(mu_);

    auto it = std::find_if(items_.begin(), items_.end(),
                           [&](const MovieItem& m) { return m.id == item.id; });
    if (it != items_.end()) {
        items_.erase(it);
        saveLocked();
        AX_LOG("Watchlist removed: %s (%zu left)", item.title.c_str(), items_.size());
        return false;
    }

    items_.insert(items_.begin(), item);
    if (items_.size() > MAX_ENTRIES) {
        items_.resize(MAX_ENTRIES);
    }
    saveLocked();
    AX_OK("Watchlist added: %s (%zu total)", item.title.c_str(), items_.size());
    return true;
}

bool WatchlistManager::contains(const std::string& movieId) const {
    std::lock_guard<std::mutex> lk(mu_);
    for (const auto& m : items_) {
        if (m.id == movieId) return true;
    }
    return false;
}

std::vector<MovieItem> WatchlistManager::movies() const {
    std::lock_guard<std::mutex> lk(mu_);
    return items_;
}

size_t WatchlistManager::count() const {
    std::lock_guard<std::mutex> lk(mu_);
    return items_.size();
}

} // namespace ax
