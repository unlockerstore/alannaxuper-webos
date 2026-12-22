#pragma once
#include <string>
#include <vector>
#include <functional>

namespace ax {

struct MovieItem {
    std::string id;
    std::string title;
    std::string posterUrl;
    std::string backdropUrl;
    std::string year;
    int yearNum = 0;
    double score = 0.0;
    std::string genres;      // comma-separated
    std::string overview;
    double durationSec = 0.0;
    bool isSeries = false;
};

enum class SortMode {
    Default = 0,
    YearDesc,
    TitleAsc,
    TitleDesc,
    YearAsc,
    ScoreDesc,
    Count
};

inline const char* sortModeLabel(SortMode m) {
    switch (m) {
        case SortMode::Default:   return "Defecto";
        case SortMode::YearDesc:  return "Año ↓";
        case SortMode::TitleAsc:  return "A - Z";
        case SortMode::TitleDesc: return "Z - A";
        case SortMode::YearAsc:   return "Año ↑";
        case SortMode::ScoreDesc: return "Nota ↓";
        default:                  return "Defecto";
    }
}

struct CategoryDef {
    std::string id;
    std::string label;
    bool isSearch = false;
    bool isLive = false;
    bool isHistory = false;
};

struct LiveCategory {
    int id = 0;
    std::string name;
    std::string code;
};

struct LiveChannel {
    std::string channelCode;
    int index = 0;
    std::string name;
    std::string logo;
    bool uhd = false;
    std::string now;
};

struct StreamInfo {
    std::string proxyPath;
    std::string directUrl;
    std::string mime;
    bool isHls = false;
    bool isRelay = false;
    double durationSec = 0.0;
    std::string audioTracks;
    std::string errorText;
};

struct RelayStatus {
    std::string phase;   // idle, connecting, retrying, streaming, failed
    std::string plan;
    std::string detail;
    bool running = false;
    int elapsedMs = 0;
};

struct UpdateInfo {
    bool updateAvailable = false;
    std::string currentVersion;
    std::string latestVersion;
    std::string ipkUrl;
    std::string changelog;
    std::string releaseDate;
    std::string errorText;
};

struct UpdateProgress {
    std::string state;   // idle, downloading, installing, success, error
    int percent = 0;
    std::string message;
    std::string error;
};

struct ApiStatus {
    bool connected = false;
    bool sessionReady = false;
    int poolCount = 0;
    std::string message;
    bool relayAvailable = false;
    std::string relayState;
    int proxyReqs = 0;
    int proxyErrors = 0;
    int uptimeSec = 0;
    std::string loadErrorsSummary;
};

class ApiClient {
public:
    ApiClient();
    ~ApiClient();

    // Blocking helpers (call from background threads only!)
    bool ping(ApiStatus& outStatus);
    bool wakeServiceAndWait(int maxAttempts, ApiStatus& outStatus);

    bool fetchCatalog(std::vector<MovieItem>& outItems, int& outTotalPool, bool requestMore = false);
    bool fetchHomeMovies(std::vector<MovieItem>& outItems);
    bool searchMovies(const std::string& query, int pageNum, std::vector<MovieItem>& outItems);
    bool fetchDetail(const std::string& contentId, MovieItem& inOutItem);

    bool fetchLiveCategories(std::vector<LiveCategory>& outCats);
    bool fetchLiveChannels(int columnId, int pageNum, int pageSize, std::vector<LiveChannel>& outChannels, bool& outHasMore);
    bool resolveLive(const std::string& channelCode, const std::string& name, bool force, StreamInfo& outStream);
    bool resolveVod(const std::string& contentId, const std::string& title, bool smoothMode, const std::string& quality, StreamInfo& outStream);
    void abortMedia();
    bool fetchRelayStatus(RelayStatus& outStatus);
    bool detectCountry(std::string& outCountryName, std::string& outCountryCode);
    bool checkUpdate(UpdateInfo& outInfo);
    bool startApplyUpdate(const std::string& ipkUrl, const std::string& targetVersion);
    bool fetchUpdateProgress(UpdateProgress& outProgress);

    // Static helpers
    static std::vector<CategoryDef> defaultCategories();
    static std::vector<MovieItem> filterAndSort(
        const std::vector<MovieItem>& pool,
        const std::string& categoryId,
        SortMode sortMode);

    static std::string urlEncode(const std::string& s);

private:
    bool httpGet(const std::string& url, std::string& outBody, long timeoutSec = 15);
    static std::string baseUrl_;
};

} // namespace ax
