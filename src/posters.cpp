#include "posters.hpp"
#include "log.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_PSD
#define STBI_NO_TGA
#define STBI_NO_GIF
#define STBI_NO_HDR
#define STBI_NO_PIC
#define STBI_NO_PNM
#include "third_party/stb_image.h"

#include <curl/curl.h>
#include <sys/stat.h>
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace ax {

static uint64_t fnv1a64(const std::string& s) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

static size_t curlWriteBytes(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total = size * nmemb;
    auto* v = static_cast<std::vector<uint8_t>*>(userp);
    if (v->size() + total > 4 * 1024 * 1024) return 0; // cap 4 MB per poster
    const uint8_t* p = static_cast<const uint8_t*>(contents);
    v->insert(v->end(), p, p + total);
    return total;
}

PosterCache::PosterCache() {
    mkdir(cacheDir_.c_str(), 0755);
}

PosterCache::~PosterCache() {
    stop();
    destroyAllTextures();
}

void PosterCache::start() {
    if (running_.exchange(true)) return;
    for (int i = 0; i < 2; ++i) {
        workers_.emplace_back(&PosterCache::workerLoop, this);
    }
    AX_LOG("PosterCache started (2 workers, max %zu GPU textures, dir=%s)",
           MAX_GPU_TEXTURES, cacheDir_.c_str());
}

void PosterCache::stop() {
    if (!running_.exchange(false)) return;
    cv_.notify_all();
    for (auto& t : workers_) {
        if (t.joinable()) t.join();
    }
    workers_.clear();
}

void PosterCache::destroyAllTextures() {
    for (auto& e : lru_) {
        if (e.tex) SDL_DestroyTexture(e.tex);
    }
    lru_.clear();
    gpuMap_.clear();
}

std::string PosterCache::diskPathFor(const std::string& url) const {
    char buf[64];
    snprintf(buf, sizeof(buf), "/%016llx.img", static_cast<unsigned long long>(fnv1a64(url)));
    return cacheDir_ + buf;
}

bool PosterCache::loadFromDisk(const std::string& path, std::vector<uint8_t>& outBytes) const {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 16 || sz > 4 * 1024 * 1024) {
        fclose(f);
        return false;
    }
    outBytes.resize(static_cast<size_t>(sz));
    size_t got = fread(outBytes.data(), 1, outBytes.size(), f);
    fclose(f);
    return got == outBytes.size();
}

void PosterCache::saveToDisk(const std::string& path, const std::vector<uint8_t>& bytes) const {
    if (bytes.size() <= 16) return;
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return;
    fwrite(bytes.data(), 1, bytes.size(), f);
    fclose(f);
    rename(tmp.c_str(), path.c_str());
}

bool PosterCache::downloadToMemory(const std::string& url, std::vector<uint8_t>& outBytes) {
    CURL* curl = curl_easy_init();
    if (!curl) return false;
    outBytes.clear();

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteBytes);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &outBytes);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 4L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 3L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Ranger/4.9.4-17294ac0");

    CURLcode rc = curl_easy_perform(curl);
    long code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(curl);

    return (rc == CURLE_OK && code >= 200 && code < 300 && outBytes.size() > 64);
}

static void downscaleIfNeeded(std::vector<uint8_t>& rgba, int& w, int& h, int maxDim) {
    if (w <= maxDim && h <= maxDim) return;
    float scale = std::min(static_cast<float>(maxDim) / w, static_cast<float>(maxDim) / h);
    int nw = std::max(1, static_cast<int>(w * scale));
    int nh = std::max(1, static_cast<int>(h * scale));
    std::vector<uint8_t> dst(static_cast<size_t>(nw * nh * 4));
    const float xRatio = static_cast<float>(w) / static_cast<float>(nw);
    const float yRatio = static_cast<float>(h) / static_cast<float>(nh);
    for (int y = 0; y < nh; ++y) {
        float fy = (y + 0.5f) * yRatio - 0.5f;
        int y0 = std::max(0, std::min(h - 1, static_cast<int>(fy)));
        int y1 = std::min(h - 1, y0 + 1);
        float wy = std::max(0.0f, std::min(1.0f, fy - y0));
        for (int x = 0; x < nw; ++x) {
            float fx = (x + 0.5f) * xRatio - 0.5f;
            int x0 = std::max(0, std::min(w - 1, static_cast<int>(fx)));
            int x1 = std::min(w - 1, x0 + 1);
            float wx = std::max(0.0f, std::min(1.0f, fx - x0));
            const uint8_t* p00 = &rgba[(y0 * w + x0) * 4];
            const uint8_t* p10 = &rgba[(y0 * w + x1) * 4];
            const uint8_t* p01 = &rgba[(y1 * w + x0) * 4];
            const uint8_t* p11 = &rgba[(y1 * w + x1) * 4];
            uint8_t* out = &dst[(y * nw + x) * 4];
            float w00 = (1.0f - wx) * (1.0f - wy);
            float w10 = wx * (1.0f - wy);
            float w01 = (1.0f - wx) * wy;
            float w11 = wx * wy;
            for (int c = 0; c < 4; ++c) {
                float v = p00[c] * w00 + p10[c] * w10 + p01[c] * w01 + p11[c] * w11;
                out[c] = static_cast<uint8_t>(std::max(0.0f, std::min(255.0f, v + 0.5f)));
            }
        }
    }
    rgba.swap(dst);
    w = nw;
    h = nh;
}

void PosterCache::workerLoop() {
    while (running_) {
        std::string url;
        {
            std::unique_lock<std::mutex> lk(mu_);
            cv_.wait(lk, [&]() { return !running_ || !queue_.empty(); });
            if (!running_) break;
            url = std::move(queue_.front());
            queue_.pop_front();
        }

        std::string dpath = diskPathFor(url);
        std::vector<uint8_t> bytes;
        bool fromDisk = loadFromDisk(dpath, bytes);
        if (fromDisk) {
            diskHits_.fetch_add(1);
        } else {
            if (downloadToMemory(url, bytes)) {
                saveToDisk(dpath, bytes);
                netHits_.fetch_add(1);
            } else {
                std::lock_guard<std::mutex> lk(mu_);
                queuedOrInFlight_.erase(url);
                failed_.insert(url);
                continue;
            }
        }

        int w = 0, h = 0, comp = 0;
        unsigned char* pix = stbi_load_from_memory(
            bytes.data(), static_cast<int>(bytes.size()), &w, &h, &comp, 4);
        if (!pix || w <= 0 || h <= 0) {
            if (pix) stbi_image_free(pix);
            // Corrupt disk cache file? Remove it
            if (fromDisk) remove(dpath.c_str());
            std::lock_guard<std::mutex> lk(mu_);
            queuedOrInFlight_.erase(url);
            failed_.insert(url);
            continue;
        }

        DecodedImage di;
        di.url = url;
        di.w = w;
        di.h = h;
        di.rgba.assign(pix, pix + static_cast<size_t>(w * h * 4));
        stbi_image_free(pix);

        // Keep GPU textures crisp (HD 1280px) while strictly capped at 27 LRU textures
        downscaleIfNeeded(di.rgba, di.w, di.h, 1280);

        {
            std::lock_guard<std::mutex> lk(mu_);
            queuedOrInFlight_.erase(url);
            // Keep ready queue bounded
            if (ready_.size() < MAX_GPU_TEXTURES + 4) {
                ready_.push_back(std::move(di));
            }
        }
    }
}

SDL_Texture* PosterCache::get(const std::string& url) {
    if (url.empty()) return nullptr;

    auto it = gpuMap_.find(url);
    if (it != gpuMap_.end()) {
        lru_.splice(lru_.begin(), lru_, it->second);
        return it->second->tex;
    }

    // Queue background fetch if not already queued/failed
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (failed_.count(url) == 0 && queuedOrInFlight_.count(url) == 0) {
            if (queue_.size() < MAX_GPU_TEXTURES) {
                queuedOrInFlight_.insert(url);
                queue_.push_back(url);
                cv_.notify_one();
            }
        }
    }
    return nullptr;
}

void PosterCache::pumpUploads(SDL_Renderer* renderer, int maxPerFrame) {
    int uploaded = 0;
    while (uploaded < maxPerFrame) {
        DecodedImage di;
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (ready_.empty()) break;
            di = std::move(ready_.front());
            ready_.pop_front();
        }

        if (gpuMap_.count(di.url)) continue;

        // Strict LRU cap: max 27 GPU textures
        while (lru_.size() >= MAX_GPU_TEXTURES) {
            auto& back = lru_.back();
            if (back.tex) SDL_DestroyTexture(back.tex);
            gpuMap_.erase(back.url);
            lru_.pop_back();
        }

        SDL_Texture* tex = SDL_CreateTexture(
            renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, di.w, di.h);
        if (tex) {
            SDL_UpdateTexture(tex, nullptr, di.rgba.data(), di.w * 4);
            SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
            GpuEntry ge;
            ge.url = std::move(di.url);
            ge.tex = tex;
            ge.w = di.w;
            ge.h = di.h;
            lru_.push_front(std::move(ge));
            gpuMap_[lru_.front().url] = lru_.begin();
            ++uploaded;
        }
    }
}

void PosterCache::retainOnly(const std::unordered_set<std::string>& wantedUrls) {
    std::lock_guard<std::mutex> lk(mu_);
    std::deque<std::string> filtered;
    for (auto& u : queue_) {
        if (wantedUrls.count(u)) {
            filtered.push_back(std::move(u));
        } else {
            queuedOrInFlight_.erase(u);
        }
    }
    queue_.swap(filtered);
}

size_t PosterCache::pendingCount() {
    std::lock_guard<std::mutex> lk(mu_);
    return queue_.size() + ready_.size();
}

} // namespace ax
