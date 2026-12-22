#pragma once

#include <SDL2/SDL.h>
#include <atomic>
#include <mutex>
#include <string>

namespace ax {

struct PlayerStats {
    bool active = false;
    bool paused = false;
    bool isLive = false;
    bool isSmooth = false;
    bool eof = false;
    bool gstReady = false;     // HW media ready (uMediaClient + SDL_webOS)
    bool audioReady = false;   // HW audio ready (uMediaServer)
    int bufferingPercent = 100;
    int videoW = 0;
    int videoH = 0;
    float videoFps = 0.0f;
    double posSec = 0.0;
    double durSec = 0.0;
    int audioTrack = 0;
    int audioQueuedKb = 0;
    std::string stateName = "IDLE";
    std::string title;
    std::string url;
    std::string lastError;
};

class NativePlayer {
public:
    NativePlayer();
    ~NativePlayer();

    NativePlayer(const NativePlayer&) = delete;
    NativePlayer& operator=(const NativePlayer&) = delete;

    bool init();
    void shutdown();

    bool play(const std::string& url, const std::string& title,
              bool isLive, bool isSmooth, double startPosSec = 0.0,
              double durSec = 0.0, int audioTrack = 0);
    void stop();
    void togglePause();
    void setPaused(bool wantPause);
    void seekRelative(int deltaSec);
    void seekTo(double targetSec);
    void setAudioTrack(int trackIdx);

    void pollBus();
    void renderVideo(SDL_Renderer* renderer, int dstX, int dstY, int dstW, int dstH);

    PlayerStats getStats() const;
    bool isGstReady() const { return hwReady_.load(std::memory_order_acquire); }
    bool isAudioReady() const { return hwReady_.load(std::memory_order_acquire); }

private:
    bool loadStreamOnWindow(const std::string& effectiveUrl, bool isLive);

    void* hdl_ = nullptr; // uMediaClientHandle
    std::string windowId_;
    std::string baseUrl_;
    bool isRelay_ = false;
    int audioTrack_ = 0;
    double durSec_ = 0.0;

    std::atomic<bool> hwReady_{false};
    std::atomic<bool> active_{false};
    std::atomic<bool> paused_{false};
    std::atomic<bool> isLive_{false};

    Uint32 playStartTick_ = 0;
    Uint32 lastTick_ = 0;
    double pendingSeekSec_ = 0.0;
    bool seekApplied_ = true;

    mutable std::mutex statsMu_;
    PlayerStats stats_;
};

} // namespace ax
