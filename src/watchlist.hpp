#pragma once

#include "api.hpp"
#include <mutex>
#include <string>
#include <vector>

namespace ax {

class WatchlistManager {
public:
    static constexpr size_t MAX_ENTRIES = 60;

    void load();
    bool toggle(const MovieItem& item); // returns true if now in list, false if removed
    bool contains(const std::string& movieId) const;
    std::vector<MovieItem> movies() const;
    size_t count() const;

private:
    void saveLocked() const;
    std::string activePath_ = "/media/developer/alannaxuper-mylist.json";
    mutable std::mutex mu_;
    std::vector<MovieItem> items_;
};

} // namespace ax
