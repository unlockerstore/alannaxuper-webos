#include "player.hpp"
#include "log.hpp"
#include "third_party/json.hpp"

#include <SDL2/SDL_webOS.h>
#include <uMediaClient_wrapper.h>
#include <algorithm>
#include <cstdio>

using json = nlohmann::json;

namespace ax {

namespace {
std::string buildRelayUrl(const std::string& baseUrl, double startSec, int audioTrack) {
    if (baseUrl.empty()) return baseUrl;
    int s = std::max(0, static_cast<int>(startSec));
    if (s <= 0 && audioTrack <= 0) return baseUrl;
    std::string sep = (baseUrl.find('?') == std::string::npos) ? "?" : "&";
    char q[64];
    if (s > 0 && audioTrack > 0) snprintf(q, sizeof(q), "start=%d&a=%d", s, audioTrack);
    else if (s > 0) snprintf(q, sizeof(q), "start=%d", s);
    else snprintf(q, sizeof(q), "a=%d", audioTrack);
    return baseUrl + sep + q;
}
} // namespace

NativePlayer::NativePlayer() = default;

NativePlayer::~NativePlayer() {
    shutdown();
}

bool NativePlayer::init() {
    hwReady_.store(true, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lk(statsMu_);
        stats_.gstReady = true;
        stats_.audioReady = true;
        stats_.stateName = "IDLE";
    }
    AX_OK("LG Hardware Media Player ready (uMediaClient + SDL_webOS)");
    return true;
}

void NativePlayer::shutdown() {
    stop();
}

bool NativePlayer::loadStreamOnWindow(const std::string& effectiveUrl, bool isLive) {
    if (hdl_) {
        uMediaClientUnload(static_cast<uMediaClientHandle>(hdl_));
        uMediaClientDestroy(static_cast<uMediaClientHandle>(hdl_));
        hdl_ = nullptr;
    }

    uMediaClientHandle* rawHdl = uMediaClientCreate();
    if (!rawHdl) {
        AX_ERR("uMediaClientCreate() returned NULL");
        return false;
    }
    hdl_ = static_cast<void*>(rawHdl);

    json opt;
    opt["appId"] = "com.alannaxuper.tv";
    if (!windowId_.empty()) {
        opt["windowId"] = windowId_;
    }
    opt["mediaTransportType"] = "URI";
    if (isLive) {
        opt["live"] = true;
    }
    json payloadObj;
    payloadObj["option"] = opt;
    std::string payload = payloadObj.dump();

    AX_LOG("HW load: %s (live=%d)", effectiveUrl.c_str(), isLive ? 1 : 0);
    int loadRc = uMediaClientLoad(
        static_cast<uMediaClientHandle>(hdl_),
        const_cast<char*>(effectiveUrl.c_str()),
        kMedia,
        const_cast<char*>(payload.c_str()));
    int playRc = uMediaClientPlay(static_cast<uMediaClientHandle>(hdl_));
    AX_LOG("uMediaClientLoad rc=%d play rc=%d", loadRc, playRc);
    return (loadRc != 0 || playRc != 0);
}

bool NativePlayer::play(const std::string& url, const std::string& title,
                        bool isLive, bool isSmooth, double startPosSec,
                        double durSec, int audioTrack) {
    stop();

    if (url.empty()) {
        AX_ERR("HW Player play called with empty URL");
        std::lock_guard<std::mutex> lk(statsMu_);
        stats_.lastError = "URL de reproducción vacía";
        stats_.stateName = "ERROR";
        return false;
    }

    baseUrl_ = url;
    isRelay_ = (!isLive && isSmooth);
    audioTrack_ = std::max(0, audioTrack);
    durSec_ = std::max(0.0, durSec);

    const char* wid = SDL_webOSCreateExportedWindow(0);
    if (wid && wid[0]) {
        windowId_ = wid;
        SDL_Rect src = { 0, 0, 1920, 1080 };
        SDL_Rect dst = { 0, 0, 1920, 1080 };
        SDL_bool wr = SDL_webOSSetExportedWindow(windowId_.c_str(), &src, &dst);
        AX_OK("SDL_webOS exported windowId=%s (setRect=%d)", windowId_.c_str(), wr ? 1 : 0);
    } else {
        windowId_.clear();
        AX_WARN("SDL_webOSCreateExportedWindow(0) returned empty");
    }

    std::string effectiveUrl = isRelay_
        ? buildRelayUrl(baseUrl_, startPosSec, audioTrack_)
        : baseUrl_;

    if (!loadStreamOnWindow(effectiveUrl, isLive)) {
        if (!windowId_.empty()) {
            SDL_webOSDestroyExportedWindow(windowId_.c_str());
            windowId_.clear();
        }
        std::lock_guard<std::mutex> lk(statsMu_);
        stats_.lastError = "uMediaClientCreate/Load falló en esta TV";
        stats_.stateName = "ERROR";
        return false;
    }

    active_.store(true, std::memory_order_release);
    paused_.store(false, std::memory_order_release);
    isLive_.store(isLive, std::memory_order_release);

    Uint32 now = SDL_GetTicks();
    playStartTick_ = now;
    lastTick_ = now;

    // For relay URLs, ?start= already jumped directly; only use deferred seek on Normal mode
    if (!isLive && !isRelay_ && startPosSec > 10.0) {
        pendingSeekSec_ = startPosSec;
        seekApplied_ = false;
    } else {
        pendingSeekSec_ = 0.0;
        seekApplied_ = true;
    }

    {
        std::lock_guard<std::mutex> lk(statsMu_);
        stats_.active = true;
        stats_.paused = false;
        stats_.isLive = isLive;
        stats_.isSmooth = isSmooth;
        stats_.eof = false;
        stats_.gstReady = true;
        stats_.audioReady = true;
        stats_.bufferingPercent = 100;
        stats_.videoW = 1920;
        stats_.videoH = 1080;
        stats_.videoFps = 60.0f;
        stats_.posSec = (!isLive && startPosSec > 0.0) ? startPosSec : 0.0;
        stats_.durSec = durSec_;
        stats_.audioTrack = audioTrack_;
        stats_.audioQueuedKb = 0;
        stats_.stateName = "HW_PLAYING";
        stats_.title = title;
        stats_.url = effectiveUrl;
        stats_.lastError.clear();
    }

    AX_OK("HW Player playing: %s (live=%d relay=%d start=%.0fs dur=%.0fs a=%d)",
          title.c_str(), isLive ? 1 : 0, isRelay_ ? 1 : 0, startPosSec, durSec_, audioTrack_);
    return true;
}

void NativePlayer::stop() {
    if (hdl_) {
        int uRc = uMediaClientUnload(static_cast<uMediaClientHandle>(hdl_));
        int dRc = uMediaClientDestroy(static_cast<uMediaClientHandle>(hdl_));
        AX_LOG("HW Player stopped (unload=%d destroy=%d)", uRc, dRc);
        hdl_ = nullptr;
    }

    if (!windowId_.empty()) {
        SDL_webOSDestroyExportedWindow(windowId_.c_str());
        windowId_.clear();
    }

    baseUrl_.clear();
    isRelay_ = false;
    durSec_ = 0.0;
    audioTrack_ = 0;

    active_.store(false, std::memory_order_release);
    paused_.store(false, std::memory_order_release);
    isLive_.store(false, std::memory_order_release);
    pendingSeekSec_ = 0.0;
    seekApplied_ = true;
    playStartTick_ = 0;
    lastTick_ = 0;

    {
        std::lock_guard<std::mutex> lk(statsMu_);
        stats_.active = false;
        stats_.paused = false;
        stats_.eof = false;
        stats_.bufferingPercent = 100;
        stats_.videoW = 0;
        stats_.videoH = 0;
        stats_.videoFps = 0.0f;
        stats_.posSec = 0.0;
        stats_.durSec = 0.0;
        stats_.stateName = "IDLE";
    }
}

void NativePlayer::setPaused(bool wantPause) {
    if (!active_.load(std::memory_order_acquire) || !hdl_) return;
    if (paused_.load(std::memory_order_acquire) == wantPause) return;

    int rc = wantPause
        ? uMediaClientPause(static_cast<uMediaClientHandle>(hdl_))
        : uMediaClientPlay(static_cast<uMediaClientHandle>(hdl_));
    AX_LOG("HW Player %s (rc=%d)", wantPause ? "pause" : "resume", rc);

    paused_.store(wantPause, std::memory_order_release);
    lastTick_ = SDL_GetTicks();

    std::lock_guard<std::mutex> lk(statsMu_);
    stats_.paused = wantPause;
    stats_.stateName = wantPause ? "PAUSED" : "HW_PLAYING";
}

void NativePlayer::togglePause() {
    setPaused(!paused_.load(std::memory_order_acquire));
}

void NativePlayer::seekTo(double targetSec) {
    if (!active_.load(std::memory_order_acquire) || isLive_.load(std::memory_order_acquire)) {
        return;
    }

    if (targetSec < 0.0) targetSec = 0.0;
    if (durSec_ > 1.0 && targetSec > durSec_ - 2.0) targetSec = durSec_ - 2.0;

    if (isRelay_) {
        // Real seeking on ffmpeg-relay MPEG-TS pipe: reload handle with ?start=<sec>&a=<track>
        // keeping the exact same SDL_webOS exported windowId for zero flicker!
        std::string newUrl = buildRelayUrl(baseUrl_, targetSec, audioTrack_);
        bool ok = loadStreamOnWindow(newUrl, false);
        paused_.store(false, std::memory_order_release);
        lastTick_ = SDL_GetTicks();
        {
            std::lock_guard<std::mutex> lk(statsMu_);
            stats_.posSec = targetSec;
            stats_.url = newUrl;
            stats_.paused = false;
            stats_.stateName = ok ? "HW_PLAYING" : "ERROR";
        }
        AX_OK("HW Relay seek -> %.0fs (a=%d) ok=%d", targetSec, audioTrack_, ok ? 1 : 0);
        return;
    }

    if (!hdl_) return;
    long targetMs = static_cast<long>(targetSec * 1000.0);
    int rc = uMediaClientSeek(static_cast<uMediaClientHandle>(hdl_), targetMs);
    {
        std::lock_guard<std::mutex> lk(statsMu_);
        stats_.posSec = targetSec;
    }
    AX_LOG("HW Direct seek -> %.0fs (%ld ms) rc=%d", targetSec, targetMs, rc);
}

void NativePlayer::seekRelative(int deltaSec) {
    double cur = 0.0;
    {
        std::lock_guard<std::mutex> lk(statsMu_);
        cur = stats_.posSec;
    }
    seekTo(cur + static_cast<double>(deltaSec));
}

void NativePlayer::setAudioTrack(int trackIdx) {
    audioTrack_ = std::max(0, trackIdx);
    double cur = 0.0;
    {
        std::lock_guard<std::mutex> lk(statsMu_);
        stats_.audioTrack = audioTrack_;
        cur = stats_.posSec;
    }
    if (active_.load(std::memory_order_acquire) && isRelay_) {
        std::string newUrl = buildRelayUrl(baseUrl_, cur, audioTrack_);
        bool ok = loadStreamOnWindow(newUrl, false);
        paused_.store(false, std::memory_order_release);
        lastTick_ = SDL_GetTicks();
        {
            std::lock_guard<std::mutex> lk(statsMu_);
            stats_.url = newUrl;
            stats_.paused = false;
        }
        AX_OK("HW Audio track -> %d at %.0fs (ok=%d)", audioTrack_ + 1, cur, ok ? 1 : 0);
    }
}

void NativePlayer::pollBus() {
    if (!active_.load(std::memory_order_acquire) || !hdl_) return;

    Uint32 now = SDL_GetTicks();
    if (!seekApplied_ && (now - playStartTick_ >= 1500u)) {
        seekApplied_ = true;
        long ms = static_cast<long>(pendingSeekSec_ * 1000.0);
        int rc = uMediaClientSeek(static_cast<uMediaClientHandle>(hdl_), ms);
        AX_OK("HW Player resume seek -> %.0fs (%ld ms) rc=%d", pendingSeekSec_, ms, rc);
    }

    if (!paused_.load(std::memory_order_acquire) && !isLive_.load(std::memory_order_acquire)) {
        double dt = static_cast<double>(now - lastTick_) / 1000.0;
        if (dt > 0.0 && dt < 2.0) {
            std::lock_guard<std::mutex> lk(statsMu_);
            stats_.posSec += dt;
            if (stats_.durSec > 1.0 && stats_.posSec > stats_.durSec) {
                stats_.posSec = stats_.durSec;
            }
        }
    }
    lastTick_ = now;
}

void NativePlayer::renderVideo(SDL_Renderer* renderer, int /*dstX*/, int /*dstY*/, int /*dstW*/, int /*dstH*/) {
    if (!renderer) return;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}

PlayerStats NativePlayer::getStats() const {
    std::lock_guard<std::mutex> lk(statsMu_);
    return stats_;
}

} // namespace ax
