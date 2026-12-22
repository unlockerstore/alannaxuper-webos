#pragma once
#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <list>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>
#include <cstdint>

namespace ax {

class PosterCache {
public:
    static constexpr size_t MAX_GPU_TEXTURES = 27;

    PosterCache();
    ~PosterCache();

    void start();
    void stop();

    // Request a poster URL for display. Returns cached GPU texture or nullptr if still loading.
    SDL_Texture* get(const std::string& url);

    // Call once per frame on the main render thread: uploads up to maxPerFrame decoded images to GPU.
    void pumpUploads(SDL_Renderer* renderer, int maxPerFrame = 2);

    // Prune pending download queue to only URLs still relevant to the active window.
    void retainOnly(const std::unordered_set<std::string>& wantedUrls);

    void destroyAllTextures();

    size_t gpuCount() const { return lru_.size(); }
    size_t diskHits() const { return diskHits_.load(); }
    size_t netHits() const { return netHits_.load(); }
    size_t pendingCount();

private:
    struct GpuEntry {
        std::string url;
        SDL_Texture* tex = nullptr;
        int w = 0;
        int h = 0;
    };

    struct DecodedImage {
        std::string url;
        std::vector<uint8_t> rgba;
        int w = 0;
        int h = 0;
    };

    void workerLoop();
    bool downloadToMemory(const std::string& url, std::vector<uint8_t>& outBytes);
    std::string diskPathFor(const std::string& url) const;
    bool loadFromDisk(const std::string& path, std::vector<uint8_t>& outBytes) const;
    void saveToDisk(const std::string& path, const std::vector<uint8_t>& bytes) const;

    std::string cacheDir_ = "/tmp/alannaxuper-posters";

    // GPU LRU (main thread only)
    std::list<GpuEntry> lru_;
    std::unordered_map<std::string, std::list<GpuEntry>::iterator> gpuMap_;

    // Background worker sync
    std::mutex mu_;
    std::condition_variable cv_;
    std::deque<std::string> queue_;
    std::unordered_set<std::string> queuedOrInFlight_;
    std::unordered_set<std::string> failed_;
    std::deque<DecodedImage> ready_;
    std::vector<std::thread> workers_;
    std::atomic<bool> running_{false};

    std::atomic<size_t> diskHits_{0};
    std::atomic<size_t> netHits_{0};
};

} // namespace ax
