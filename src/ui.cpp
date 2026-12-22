#include "ui.hpp"
#include "log.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <unordered_set>

namespace ax {

namespace {
// =====================================================================
// Apple TV Dark Glass Palette
// =====================================================================
const SDL_Color COL_BG          = {   9,  12,  18, 255 }; // #090C12 base
const SDL_Color COL_GLASS       = {  16,  22,  34, 212 }; // Dark glass surface
const SDL_Color COL_GLASS_NAV   = {  14,  20,  32, 224 }; // Top pill glass
const SDL_Color COL_GLASS_CARD  = {  20,  27,  41, 240 }; // Card base
const SDL_Color COL_GLASS_PILL  = {  26,  35,  52, 215 }; // Unfocused pill
const SDL_Color COL_GLASS_BDR   = { 255, 255, 255,  34 }; // Subtle 1px rim
const SDL_Color COL_GLASS_BDR_H = { 255, 255, 255,  64 }; // Highlighted rim
const SDL_Color COL_CYAN        = {   0, 229, 255, 255 }; // #00E5FF Electric cyan
const SDL_Color COL_CYAN_MID    = {   0, 180, 216, 255 }; // #00B4D8 Cyan secondary
const SDL_Color COL_CYAN_SOFT   = {   0, 180, 216,  52 }; // Soft active tab fill
const SDL_Color COL_CYAN_HALO   = {   0, 229, 255,  90 }; // Outer focus glow
const SDL_Color COL_LIVE_RED    = { 255,  59,  48, 255 }; // #FF3B30 EXCLUSIVELY for EN VIVO
const SDL_Color COL_WHITE       = { 255, 255, 255, 255 };
const SDL_Color COL_TEXT        = { 245, 248, 252, 255 };
const SDL_Color COL_TEXT_MUTED  = { 155, 170, 192, 255 };
const SDL_Color COL_TEXT_SOFT   = { 205, 216, 232, 255 };
const SDL_Color COL_DARK_TEXT   = {   9,  12,  18, 255 };
const SDL_Color COL_GOLD        = { 255, 204,  64, 255 };
const SDL_Color COL_OK          = {  48, 209,  88, 255 };
const SDL_Color COL_WARN        = { 255, 214,  10, 255 };
const SDL_Color COL_ERR         = { 255,  92,  92, 255 };
const SDL_Color COL_BADGE_BG    = {   9,  12,  18, 210 };
const SDL_Color COL_DIVIDER     = { 255, 255, 255,  24 };

// LG webOS Safe Area (1920x1080)
constexpr int SAFE_X    = 72;
constexpr int SAFE_Y    = 44;
constexpr int CONTENT_W = 1920 - 2 * SAFE_X; // 1776

// Top Navigation Pill Bar
constexpr int NAV_Y = SAFE_Y;
constexpr int NAV_H = 60;
static const char* TOP_TAB_LABELS[static_cast<int>(TopTab::Count)] = {
    "Inicio", "TV en Vivo", "Películas", "Deportes", "Historial", "Mi Lista", "Buscar"
};

// Hero Banner
constexpr int HERO_H = 604;

// Home horizontal carousels (16:9 cards)
constexpr int HOME_START_Y = 576;
constexpr int HCARD_W      = 372;
constexpr int HCARD_H      = 210;
constexpr int HCARD_GX     = 24;
constexpr int HROW_STEP    = 298; // label (42) + card (210) + spacing (46)

// 3x3 Grids (Movies / Live TV / Deportes / My List / History)
constexpr int FILTER_Y      = 126;
constexpr int GRID_COLS     = 3;
constexpr int GRID_ROWS_VIS = 3;
constexpr int GRID_Y        = 198;
constexpr int CARD_W        = 572;
constexpr int CARD_GX       = 30;
constexpr int GRID_CARD_H   = 256;
constexpr int LIVE_CARD_H   = 250;
constexpr int GRID_GY       = 26;

// LG webOS remote keycodes & exact SDL_webOS.h scancodes
constexpr SDL_Keycode WEBOS_BACK        = static_cast<SDL_Keycode>(461);
constexpr SDL_Keycode WEBOS_RED         = static_cast<SDL_Keycode>(403);
constexpr SDL_Keycode WEBOS_GREEN       = static_cast<SDL_Keycode>(404);
constexpr SDL_Keycode WEBOS_YELLOW      = static_cast<SDL_Keycode>(405);
constexpr SDL_Keycode WEBOS_BLUE        = static_cast<SDL_Keycode>(406);
constexpr SDL_Scancode WEBOS_SC_CH_UP   = static_cast<SDL_Scancode>(480);
constexpr SDL_Scancode WEBOS_SC_CH_DOWN = static_cast<SDL_Scancode>(481);
constexpr SDL_Scancode WEBOS_SC_BACK    = static_cast<SDL_Scancode>(482);
constexpr SDL_Scancode WEBOS_SC_RED     = static_cast<SDL_Scancode>(486);
constexpr SDL_Scancode WEBOS_SC_GREEN   = static_cast<SDL_Scancode>(487);
constexpr SDL_Scancode WEBOS_SC_YELLOW  = static_cast<SDL_Scancode>(488);
constexpr SDL_Scancode WEBOS_SC_BLUE    = static_cast<SDL_Scancode>(489);
constexpr SDL_Scancode WEBOS_SC_EXIT    = static_cast<SDL_Scancode>(505);

static const char* KB_KEYS[7][6] = {
    { "A", "B", "C", "D", "E", "F" },
    { "G", "H", "I", "J", "K", "L" },
    { "M", "N", "Ñ", "O", "P", "Q" },
    { "R", "S", "T", "U", "V", "W" },
    { "X", "Y", "Z", "0", "1", "2" },
    { "3", "4", "5", "6", "7", "8" },
    { "9", "ESP", "BORR", "LIMP", "BUSC", "VOLV" }
};
constexpr int KB_ROWS = 7;
constexpr int KB_COLS = 6;

static std::string formatTimeSec(double sec) {
    if (sec < 0.0) sec = 0.0;
    int s = static_cast<int>(sec);
    int h = s / 3600;
    int m = (s % 3600) / 60;
    int ss = s % 60;
    char buf[32];
    if (h > 0) snprintf(buf, sizeof(buf), "%d:%02d:%02d", h, m, ss);
    else snprintf(buf, sizeof(buf), "%02d:%02d", m, ss);
    return buf;
}

static std::string formatDurationLabel(double sec) {
    if (sec < 60.0) return "";
    int mins = static_cast<int>(sec / 60.0);
    int h = mins / 60;
    int m = mins % 60;
    char buf[32];
    if (h > 0 && m > 0) snprintf(buf, sizeof(buf), "%dh %dm", h, m);
    else if (h > 0) snprintf(buf, sizeof(buf), "%dh", h);
    else snprintf(buf, sizeof(buf), "%d min", m);
    return buf;
}

static std::string toLowerAscii(const std::string& in) {
    std::string out = in;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

static std::string normalizeCountryLower(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(in[i]);
        if (c == 0xC3 && i + 1 < in.size()) {
            unsigned char n = static_cast<unsigned char>(in[i + 1]);
            if (n == 0xA1 || n == 0x81) { out.push_back('a'); ++i; continue; }
            if (n == 0xA9 || n == 0x89) { out.push_back('e'); ++i; continue; }
            if (n == 0xAD || n == 0x8D) { out.push_back('i'); ++i; continue; }
            if (n == 0xB3 || n == 0x93) { out.push_back('o'); ++i; continue; }
            if (n == 0xBA || n == 0x9A || n == 0xBC || n == 0x9C) { out.push_back('u'); ++i; continue; }
            if (n == 0xB1 || n == 0x91) { out.push_back('n'); ++i; continue; }
        }
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

static bool pointInRect(int x, int y, const SDL_Rect& rc) {
    return x >= rc.x && x < rc.x + rc.w && y >= rc.y && y < rc.y + rc.h;
}
} // namespace

AppUI::AppUI() {
    auto allCats = ApiClient::defaultCategories();
    for (const auto& c : allCats) {
        if (!c.isSearch && !c.isLive && !c.isHistory) {
            movieCats_.push_back(c);
        }
    }
    if (movieCats_.empty()) {
        movieCats_.push_back({ "scifi", "Ciencia ficción", false, false, false });
        movieCats_.push_back({ "all", "Todas las películas", false, false, false });
    }
}

AppUI::~AppUI() {
    shutdown();
}

bool AppUI::init(SDL_Renderer* renderer, const std::string& baseDir) {
    std::string regPath = baseDir + "/assets/font-regular.ttf";
    std::string boldPath = baseDir + "/assets/font-bold.ttf";
    if (!fontReg_.load(regPath)) return false;
    if (!fontBold_.load(boldPath)) {
        if (!fontBold_.load(regPath)) return false;
    }

    initRoundedTextures(renderer);

    if (!player_.init()) {
        AX_WARN("NativePlayer init partial or failed (continuing UI)");
    }

    history_.load();
    watchlist_.load();
    posters_.start();
    startInitialLoad();
    return true;
}

void AppUI::shutdown() {
    alive_.store(false);
    player_.shutdown();
    if (loaderThread_.joinable()) loaderThread_.join();
    posters_.stop();
    posters_.destroyAllTextures();
    destroyRoundedTextures();
    fontReg_.clearCache();
    fontBold_.clearCache();
}

// =====================================================================
// Rounded SDF & Glass Drawing Helpers
// =====================================================================
void AppUI::initRoundedTextures(SDL_Renderer* r) {
    destroyRoundedTextures();
    if (!r) return;

    // 1. 128x128 anti-aliased white disc for razor-sharp rounded rects
    constexpr int S = 128;
    std::vector<uint8_t> disc(S * S * 4, 255);
    std::vector<uint8_t> ring(S * S * 4, 255);
    const float c = (S - 1) * 0.5f;
    const float rad = S * 0.5f - 1.5f;
    const float ringThick = 10.0f; // crisp GPU-scaled corner arc stroke
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            float dx = x - c;
            float dy = y - c;
            float dist = std::sqrt(dx * dx + dy * dy);
            float tOut = std::max(0.0f, std::min(1.0f, rad + 1.0f - dist));
            float aOut = tOut * tOut * (3.0f - 2.0f * tOut);
            disc[(y * S + x) * 4 + 3] = static_cast<uint8_t>(aOut * 255.0f);

            float tIn = std::max(0.0f, std::min(1.0f, dist - (rad - ringThick)));
            float aIn = tIn * tIn * (3.0f - 2.0f * tIn);
            ring[(y * S + x) * 4 + 3] = static_cast<uint8_t>(aOut * aIn * 255.0f);
        }
    }
    circleTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, S, S);
    if (circleTex_) {
        SDL_UpdateTexture(circleTex_, nullptr, disc.data(), S * 4);
        SDL_SetTextureBlendMode(circleTex_, SDL_BLENDMODE_BLEND);
    }
    ringTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, S, S);
    if (ringTex_) {
        SDL_UpdateTexture(ringTex_, nullptr, ring.data(), S * 4);
        SDL_SetTextureBlendMode(ringTex_, SDL_BLENDMODE_BLEND);
    }

    // 2. 64x64 inverted quarter-circle cutout for smooth image corners
    constexpr int Q = 64;
    std::vector<uint8_t> cut(Q * Q * 4, 255);
    for (int y = 0; y < Q; ++y) {
        for (int x = 0; x < Q; ++x) {
            float dx = (Q - 0.5f) - x;
            float dy = (Q - 0.5f) - y;
            float dist = std::sqrt(dx * dx + dy * dy);
            float t = std::max(0.0f, std::min(1.0f, dist - (Q - 1.5f)));
            float a = t * t * (3.0f - 2.0f * t);
            cut[(y * Q + x) * 4 + 3] = static_cast<uint8_t>(a * 255.0f);
        }
    }
    cornerCutTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, Q, Q);
    if (cornerCutTex_) {
        SDL_UpdateTexture(cornerCutTex_, nullptr, cut.data(), Q * 4);
        SDL_SetTextureBlendMode(cornerCutTex_, SDL_BLENDMODE_BLEND);
    }
}

void AppUI::destroyRoundedTextures() {
    if (circleTex_) { SDL_DestroyTexture(circleTex_); circleTex_ = nullptr; }
    if (ringTex_) { SDL_DestroyTexture(ringTex_); ringTex_ = nullptr; }
    if (cornerCutTex_) { SDL_DestroyTexture(cornerCutTex_); cornerCutTex_ = nullptr; }
}

void AppUI::fillRect(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color c) {
    if (w <= 0 || h <= 0) return;
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rc = { x, y, w, h };
    SDL_RenderFillRect(r, &rc);
}

void AppUI::drawBorder(SDL_Renderer* r, int x, int y, int w, int h, int t, SDL_Color c) {
    fillRect(r, x, y, w, t, c);
    fillRect(r, x, y + h - t, w, t, c);
    fillRect(r, x, y, t, h, c);
    fillRect(r, x + w - t, y, t, h, c);
}

void AppUI::fillRoundedRect(SDL_Renderer* r, int x, int y, int w, int h, int radius, SDL_Color c) {
    if (w <= 0 || h <= 0) return;
    int rad = std::max(0, std::min(radius, std::min(w, h) / 2));
    if (rad == 0 || !circleTex_) {
        fillRect(r, x, y, w, h, c);
        return;
    }

    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect mid = { x, y + rad, w, h - rad * 2 };
    SDL_Rect top = { x + rad, y, w - rad * 2, rad };
    SDL_Rect bot = { x + rad, y + h - rad, w - rad * 2, rad };
    if (mid.h > 0) SDL_RenderFillRect(r, &mid);
    if (top.w > 0) {
        SDL_RenderFillRect(r, &top);
        SDL_RenderFillRect(r, &bot);
    }

    SDL_SetTextureColorMod(circleTex_, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(circleTex_, c.a);

    SDL_Rect srcTL = {  0,  0, 64, 64 };
    SDL_Rect srcTR = { 64,  0, 64, 64 };
    SDL_Rect srcBL = {  0, 64, 64, 64 };
    SDL_Rect srcBR = { 64, 64, 64, 64 };

    SDL_Rect dstTL = { x, y, rad, rad };
    SDL_Rect dstTR = { x + w - rad, y, rad, rad };
    SDL_Rect dstBL = { x, y + h - rad, rad, rad };
    SDL_Rect dstBR = { x + w - rad, y + h - rad, rad, rad };

    SDL_RenderCopy(r, circleTex_, &srcTL, &dstTL);
    SDL_RenderCopy(r, circleTex_, &srcTR, &dstTR);
    SDL_RenderCopy(r, circleTex_, &srcBL, &dstBL);
    SDL_RenderCopy(r, circleTex_, &srcBR, &dstBR);
}

void AppUI::drawRoundedBorder(SDL_Renderer* r, int x, int y, int w, int h, int radius, int t, SDL_Color c) {
    if (t <= 0 || w <= 0 || h <= 0) return;
    if (!ringTex_ || radius <= 0) {
        drawBorder(r, x, y, w, h, t, c);
        return;
    }
    int rad = std::max(t + 1, std::min(radius, std::min(w, h) / 2));
    fillRect(r, x + rad, y, w - rad * 2, t, c);
    fillRect(r, x + rad, y + h - t, w - rad * 2, t, c);
    fillRect(r, x, y + rad, t, h - rad * 2, c);
    fillRect(r, x + w - t, y + rad, t, h - rad * 2, c);

    // Anti-aliased GPU quarter-ring corners (zero jagged pixels!)
    SDL_SetTextureColorMod(ringTex_, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(ringTex_, c.a);

    SDL_Rect srcTL = {  0,  0, 64, 64 };
    SDL_Rect srcTR = { 64,  0, 64, 64 };
    SDL_Rect srcBL = {  0, 64, 64, 64 };
    SDL_Rect srcBR = { 64, 64, 64, 64 };

    SDL_Rect dstTL = { x, y, rad, rad };
    SDL_Rect dstTR = { x + w - rad, y, rad, rad };
    SDL_Rect dstBL = { x, y + h - rad, rad, rad };
    SDL_Rect dstBR = { x + w - rad, y + h - rad, rad, rad };

    SDL_RenderCopy(r, ringTex_, &srcTL, &dstTL);
    SDL_RenderCopy(r, ringTex_, &srcTR, &dstTR);
    SDL_RenderCopy(r, ringTex_, &srcBL, &dstBL);
    SDL_RenderCopy(r, ringTex_, &srcBR, &dstBR);
}

void AppUI::fillGlassPanel(SDL_Renderer* r, int x, int y, int w, int h, int radius,
                           SDL_Color fill, SDL_Color border) {
    fillRoundedRect(r, x, y, w, h, radius, fill);
    drawRoundedBorder(r, x, y, w, h, radius, 1, border);
}

void AppUI::roundImageCorners(SDL_Renderer* r, int x, int y, int w, int h, int radius, SDL_Color bgColor) {
    if (!cornerCutTex_ || radius <= 0) return;
    int rad = std::min(radius, std::min(w, h) / 2);
    SDL_SetTextureColorMod(cornerCutTex_, bgColor.r, bgColor.g, bgColor.b);
    SDL_SetTextureAlphaMod(cornerCutTex_, bgColor.a);

    SDL_Rect tl = { x, y, rad, rad };
    SDL_Rect tr = { x + w - rad, y, rad, rad };
    SDL_Rect bl = { x, y + h - rad, rad, rad };
    SDL_Rect br = { x + w - rad, y + h - rad, rad, rad };

    SDL_RenderCopyEx(r, cornerCutTex_, nullptr, &tl, 0.0, nullptr, SDL_FLIP_NONE);
    SDL_RenderCopyEx(r, cornerCutTex_, nullptr, &tr, 0.0, nullptr, SDL_FLIP_HORIZONTAL);
    SDL_RenderCopyEx(r, cornerCutTex_, nullptr, &bl, 0.0, nullptr, SDL_FLIP_VERTICAL);
    SDL_RenderCopyEx(r, cornerCutTex_, nullptr, &br, 0.0, nullptr,
                     static_cast<SDL_RendererFlip>(SDL_FLIP_HORIZONTAL | SDL_FLIP_VERTICAL));
}

void AppUI::drawImageCover(SDL_Renderer* r, SDL_Texture* tex, int x, int y, int w, int h) {
    if (!tex) return;
    int tw = 0, th = 0;
    SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
    if (tw <= 0 || th <= 0) return;

    float dstAspect = static_cast<float>(w) / static_cast<float>(h);
    float srcAspect = static_cast<float>(tw) / static_cast<float>(th);
    SDL_Rect src;
    if (srcAspect > dstAspect) {
        src.h = th;
        src.w = static_cast<int>(th * dstAspect);
        src.x = (tw - src.w) / 2;
        src.y = 0;
    } else {
        src.w = tw;
        src.h = static_cast<int>(tw / dstAspect);
        src.x = 0;
        src.y = (th - src.h) / 2;
    }
    SDL_Rect dst = { x, y, w, h };
    SDL_RenderCopy(r, tex, &src, &dst);
}

void AppUI::drawImageContain(SDL_Renderer* r, SDL_Texture* tex, int x, int y, int w, int h) {
    if (!tex) return;
    int tw = 0, th = 0;
    SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
    if (tw <= 0 || th <= 0) return;

    float scale = std::min(static_cast<float>(w) / tw, static_cast<float>(h) / th);
    int dw = std::max(1, static_cast<int>(tw * scale));
    int dh = std::max(1, static_cast<int>(th * scale));
    SDL_Rect dst = { x + (w - dw) / 2, y + (h - dh) / 2, dw, dh };
    SDL_RenderCopy(r, tex, nullptr, &dst);
}

void AppUI::drawBottomGradient(SDL_Renderer* r, int x, int y, int w, int h, uint8_t maxAlpha) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    int steps = 14;
    int sh = (h + steps - 1) / steps;
    for (int i = 0; i < steps; ++i) {
        float t = static_cast<float>(i + 1) / static_cast<float>(steps);
        uint8_t a = static_cast<uint8_t>(t * t * maxAlpha);
        SDL_SetRenderDrawColor(r, COL_BG.r, COL_BG.g, COL_BG.b, a);
        SDL_Rect band = { x, y + i * sh, w, sh + 1 };
        SDL_RenderFillRect(r, &band);
    }
}

void AppUI::drawLeftGradient(SDL_Renderer* r, int x, int y, int w, int h) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    int steps = 16;
    int sw = (w + steps - 1) / steps;
    for (int i = 0; i < steps; ++i) {
        float t = 1.0f - static_cast<float>(i) / static_cast<float>(steps);
        uint8_t a = static_cast<uint8_t>(t * t * 246.0f);
        SDL_SetRenderDrawColor(r, COL_BG.r, COL_BG.g, COL_BG.b, a);
        SDL_Rect band = { x + i * sw, y, sw + 1, h };
        SDL_RenderFillRect(r, &band);
    }
}

void AppUI::addHit(int x, int y, int w, int h, HitKind kind, int a, int b) {
    hitBoxes_.push_back({ { x, y, w, h }, kind, a, b });
}

std::string AppUI::currentClockText() const {
    time_t now = time(nullptr);
    struct tm* lt = localtime(&now);
    if (!lt) return "--:--";
    char buf[16];
    snprintf(buf, sizeof(buf), "%02d:%02d", lt->tm_hour, lt->tm_min);
    return buf;
}

// =====================================================================
// Service & Data Loading
// =====================================================================
void AppUI::refreshServicePing() {
    if (pinging_.exchange(true)) return;
    std::thread([this]() {
        ApiStatus st;
        bool ok = api_.ping(st);
        {
            std::lock_guard<std::mutex> lk(dataMu_);
            apiStatus_ = st;
            if (ok) {
                statusText_ = st.sessionReady ? "Conectado" : "Conectando...";
            }
        }
        pinging_.store(false);
    }).detach();
}

void AppUI::pollRelayStatusAsync() {
    if (relayPolling_.exchange(true)) return;
    std::thread([this]() {
        RelayStatus rs;
        bool ok = api_.fetchRelayStatus(rs);
        if (ok && alive_.load()) {
            std::lock_guard<std::mutex> lk(dataMu_);
            if (!rs.phase.empty() && rs.phase != "idle") {
                relayPhase_ = rs.phase;
                relayDetail_ = rs.detail;
                relayElapsedMs_ = rs.elapsedMs;
            }
        }
        relayPolling_.store(false);
    }).detach();
}

void AppUI::openUpdateModal() {
    if (zone_ != FocusZone::UpdateModal) {
        updateReturnZone_ = zone_;
        zone_ = FocusZone::UpdateModal;
    }
    updateBtnIdx_ = 0;
    triggerCheckUpdate(false);
}

void AppUI::triggerCheckUpdate(bool silent) {
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        if (updateChecking_ || updateApplying_) return;
        updateChecking_ = true;
        if (!silent) updateInfo_.errorText.clear();
    }
    std::thread([this, silent]() {
        UpdateInfo info;
        bool ok = api_.checkUpdate(info);
        if (!alive_.load()) return;
        std::lock_guard<std::mutex> lk(dataMu_);
        updateChecking_ = false;
        updateInfo_ = std::move(info);
        if (ok && silent && updateInfo_.updateAvailable) {
            updateToastPending_ = true;
        }
    }).detach();
}

void AppUI::triggerApplyUpdate() {
    std::string url, ver;
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        if (updateApplying_ || !updateInfo_.updateAvailable || updateInfo_.ipkUrl.empty()) return;
        url = updateInfo_.ipkUrl;
        ver = updateInfo_.latestVersion;
        updateApplying_ = true;
        updateProg_ = UpdateProgress{};
        updateProg_.state = "downloading";
        updateProg_.message = "Iniciando descarga desde GitHub...";
        updatePollTimer_ = 0.5f;
    }
    std::thread([this, url, ver]() {
        bool ok = api_.startApplyUpdate(url, ver);
        if (!alive_.load()) return;
        if (!ok) {
            std::lock_guard<std::mutex> lk(dataMu_);
            updateApplying_ = false;
            updateProg_.state = "error";
            updateProg_.error = "No se pudo iniciar la actualización";
        }
    }).detach();
}

void AppUI::pollUpdateProgressAsync() {
    if (updatePolling_.exchange(true)) return;
    std::thread([this]() {
        UpdateProgress p;
        bool ok = api_.fetchUpdateProgress(p);
        if (ok && alive_.load()) {
            std::lock_guard<std::mutex> lk(dataMu_);
            updateProg_ = std::move(p);
            if (updateProg_.state == "error" || updateProg_.state == "success") {
                updateApplying_ = false;
            }
        }
        updatePolling_.store(false);
    }).detach();
}

void AppUI::startInitialLoad() {
    loaderThread_ = std::thread([this]() {
        ApiStatus st;
        bool ok = api_.wakeServiceAndWait(90, st);
        {
            std::lock_guard<std::mutex> lk(dataMu_);
            apiStatus_ = st;
            statusText_ = ok ? "Cargando..." : "Sin servicio";
        }
        if (!ok || !alive_) {
            std::lock_guard<std::mutex> lk(dataMu_);
            loadingInitial_ = false;
            return;
        }

        std::vector<MovieItem> merged;
        std::unordered_set<std::string> seen;
        auto addUnique = [&](const std::vector<MovieItem>& list) {
            for (const auto& m : list) {
                if (m.id.empty() || seen.count(m.id)) continue;
                seen.insert(m.id);
                merged.push_back(m);
            }
        };

        std::vector<MovieItem> catItems;
        int totalPool = 0;
        if (api_.fetchCatalog(catItems, totalPool, false) && !catItems.empty()) {
            addUnique(catItems);
            std::lock_guard<std::mutex> lk(dataMu_);
            pool_ = merged;
            totalPool_ = std::max(totalPool, static_cast<int>(merged.size()));
            poolDirty_ = true;
            loadingInitial_ = false;
            apiStatus_.sessionReady = true;
            statusText_ = "Conectado";
        }

        if (!alive_) return;

        std::vector<MovieItem> homeItems;
        if (api_.fetchHomeMovies(homeItems) && !homeItems.empty()) {
            addUnique(homeItems);
            std::lock_guard<std::mutex> lk(dataMu_);
            pool_ = merged;
            totalPool_ = std::max(totalPool_, static_cast<int>(merged.size()));
            poolDirty_ = true;
            loadingInitial_ = false;
            apiStatus_.sessionReady = true;
            statusText_ = "Conectado";
        }

        if (!alive_) return;

        for (int tries = 0; tries < 3 && alive_ && merged.size() < 280; ++tries) {
            std::vector<MovieItem> more;
            int tp = 0;
            if (!api_.fetchCatalog(more, tp, true)) break;
            size_t before = merged.size();
            addUnique(more);
            if (merged.size() > before) {
                std::lock_guard<std::mutex> lk(dataMu_);
                pool_ = merged;
                totalPool_ = std::max(tp, static_cast<int>(merged.size()));
                poolDirty_ = true;
                loadingInitial_ = false;
                apiStatus_.sessionReady = true;
                statusText_ = "Conectado";
            } else {
                break;
            }
        }

        std::lock_guard<std::mutex> lk(dataMu_);
        loadingInitial_ = false;
        statusText_ = pool_.empty() ? "Sin catálogo" : "Conectado";
    });
}

void AppUI::requestLoadMore() {
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        if (loadingMore_ || loadingInitial_) return;
        loadingMore_ = true;
    }
    showToast("Cargando más películas...", 2.0f);
    std::thread([this]() {
        std::vector<MovieItem> more;
        int tp = 0;
        bool ok = api_.fetchCatalog(more, tp, true);
        std::lock_guard<std::mutex> lk(dataMu_);
        loadingMore_ = false;
        if (ok && !more.empty()) {
            std::unordered_set<std::string> seen;
            for (const auto& m : pool_) seen.insert(m.id);
            size_t added = 0;
            for (const auto& m : more) {
                if (!m.id.empty() && !seen.count(m.id)) {
                    seen.insert(m.id);
                    pool_.push_back(m);
                    ++added;
                }
            }
            if (added > 0) {
                totalPool_ = std::max(tp, static_cast<int>(pool_.size()));
                poolDirty_ = true;
                AX_OK("loadMore added %zu movies (total=%zu)", added, pool_.size());
            }
        }
    }).detach();
}

void AppUI::ensureLiveLoaded() {
    if (liveCatsLoaded_ || liveLoading_) return;
    liveLoading_ = true;
    liveError_.clear();
    std::thread([this]() {
        std::string countryName, countryCode;
        api_.detectCountry(countryName, countryCode);
        if (!alive_) return;

        std::vector<LiveCategory> cats;
        bool ok = api_.fetchLiveCategories(cats);
        if (!alive_) return;
        if (!ok || cats.empty()) {
            std::lock_guard<std::mutex> lk(dataMu_);
            liveLoading_ = false;
            liveError_ = "No se pudieron cargar las categorías de TV en vivo";
            return;
        }

        // Move detected country (fallback Colombia) to position 0
        std::string target = normalizeCountryLower(countryName);
        if (target.empty()) target = "colombia";
        int matchIdx = -1;
        for (int i = 0; i < static_cast<int>(cats.size()); ++i) {
            std::string cname = normalizeCountryLower(cats[i].name);
            if (cname == target || cname.find(target) != std::string::npos) {
                matchIdx = i;
                break;
            }
        }
        if (matchIdx < 0 && target != "colombia") {
            for (int i = 0; i < static_cast<int>(cats.size()); ++i) {
                if (normalizeCountryLower(cats[i].name).find("colombia") != std::string::npos) {
                    matchIdx = i;
                    countryName = "Colombia";
                    break;
                }
            }
        }
        if (matchIdx > 0) {
            LiveCategory matched = cats[matchIdx];
            cats.erase(cats.begin() + matchIdx);
            cats.insert(cats.begin(), matched);
            AX_OK("Live TV prioritized country category: %s (id=%d)", matched.name.c_str(), matched.id);
        }

        int firstId = cats[0].id;
        {
            std::lock_guard<std::mutex> lk(dataMu_);
            detectedCountry_ = countryName.empty() ? "Colombia" : countryName;
            pendingLiveCats_ = std::move(cats);
            liveCatsDirty_ = true;
        }
        std::vector<LiveChannel> chs;
        bool hasMore = false;
        bool okCh = api_.fetchLiveChannels(firstId, 1, 120, chs, hasMore);
        if (!alive_) return;
        std::lock_guard<std::mutex> lk(dataMu_);
        liveLoading_ = false;
        if (okCh) {
            pendingLiveChannels_ = std::move(chs);
            liveChDirty_ = true;
            liveError_.clear();
        } else {
            liveError_ = "Error cargando canales en vivo";
        }
    }).detach();
}

void AppUI::loadLiveChannels(int catIdx) {
    if (catIdx < 0 || catIdx >= static_cast<int>(liveCats_.size())) return;
    liveCatIdx_ = catIdx;
    int colId = liveCats_[catIdx].id;
    liveLoading_ = true;
    liveError_.clear();
    liveChIdx_ = 0;
    liveScrollRow_ = 0;
    liveScrollLerp_ = 0.0f;
    std::thread([this, colId]() {
        std::vector<LiveChannel> chs;
        bool hasMore = false;
        bool ok = api_.fetchLiveChannels(colId, 1, 120, chs, hasMore);
        if (!alive_) return;
        std::lock_guard<std::mutex> lk(dataMu_);
        liveLoading_ = false;
        if (ok) {
            pendingLiveChannels_ = std::move(chs);
            liveChDirty_ = true;
            liveError_.clear();
        } else {
            liveError_ = "No se pudieron cargar canales de esta categoría";
        }
    }).detach();
}

void AppUI::selectSportsLiveCategory() {
    if (!liveCatsLoaded_) {
        pendingSportsSelect_ = true;
        ensureLiveLoaded();
        return;
    }
    int found = -1;
    for (int i = 0; i < static_cast<int>(liveCats_.size()); ++i) {
        std::string nl = toLowerAscii(liveCats_[i].name);
        if (nl.find("deport") != std::string::npos || nl.find("sport") != std::string::npos) {
            found = i;
            break;
        }
    }
    if (found >= 0 && found != liveCatIdx_) {
        liveCatScroll_ = std::max(0, found - 2);
        loadLiveChannels(found);
    }
}

void AppUI::selectTopTab(TopTab tab, bool moveFocusToContent) {
    activeTab_ = tab;
    topNavIdx_ = static_cast<int>(tab);

    switch (tab) {
        case TopTab::Home:
            rebuildHomeRows();
            zone_ = moveFocusToContent ? FocusZone::HomeHero : FocusZone::TopNav;
            break;
        case TopTab::Live:
            ensureLiveLoaded();
            if (moveFocusToContent) {
                zone_ = liveChannels_.empty() ? FocusZone::LiveCategories : FocusZone::LiveChannels;
            } else {
                zone_ = FocusZone::TopNav;
            }
            break;
        case TopTab::Sports:
            selectSportsLiveCategory();
            if (moveFocusToContent) {
                zone_ = liveChannels_.empty() ? FocusZone::LiveCategories : FocusZone::LiveChannels;
            } else {
                zone_ = FocusZone::TopNav;
            }
            break;
        case TopTab::Movies:
            rebuildActiveItems();
            zone_ = moveFocusToContent ? FocusZone::Grid : FocusZone::TopNav;
            break;
        case TopTab::History:
            rebuildActiveItems();
            zone_ = moveFocusToContent ? FocusZone::Grid : FocusZone::TopNav;
            break;
        case TopTab::MyList:
            rebuildActiveItems();
            zone_ = moveFocusToContent ? FocusZone::Grid : FocusZone::TopNav;
            break;
        case TopTab::Search:
            zone_ = moveFocusToContent ? FocusZone::SearchKeyboard : FocusZone::TopNav;
            break;
        default:
            break;
    }
}

void AppUI::toggleWatchlistItem(const MovieItem& item) {
    if (item.id.empty()) return;
    bool added = watchlist_.toggle(item);
    showToast(added ? ("✓ Añadido a Mi Lista: " + item.title) : ("Quitado de Mi Lista: " + item.title), 2.4f);
    if (activeTab_ == TopTab::Home) rebuildHomeRows();
    if (activeTab_ == TopTab::MyList) rebuildActiveItems();
}

// =====================================================================
// Playback (100% preserved HW uMediaClient)
// =====================================================================
void AppUI::startLiveChannel(int channelIdx, bool forceRefresh) {
    if (channelIdx < 0 || channelIdx >= static_cast<int>(liveChannels_.size())) return;
    startLiveChannelDirect(liveChannels_[channelIdx], forceRefresh);
}

void AppUI::startLiveChannelDirect(const LiveChannel& ch, bool forceRefresh) {
    // Save to persistent Live TV watch history immediately
    history_.recordLive(ch);

    int matchedIdx = -1;
    for (int i = 0; i < static_cast<int>(liveChannels_.size()); ++i) {
        if ((!ch.channelCode.empty() && liveChannels_[i].channelCode == ch.channelCode) ||
            (ch.channelCode.empty() && liveChannels_[i].name == ch.name)) {
            matchedIdx = i;
            break;
        }
    }
    currentLivePlayIdx_ = matchedIdx;
    currentPlayIsLive_ = true;
    currentPlaySmooth_ = false;
    liveDrawerOpen_ = false;
    liveDrawerIdx_ = std::max(0, matchedIdx);
    zapPending_ = false;
    zapPendingIdx_ = -1;
    playerControlsFocused_ = false;
    scrubPending_ = false;
    resolvingStream_ = true;
    resolvingTitle_ = ch.name;
    resolveError_.clear();
    osdTimer_ = 5.0f;
    if (zone_ != FocusZone::Player) {
        returnZone_ = (activeTab_ == TopTab::Home) ? FocusZone::HomeRows : FocusZone::LiveChannels;
        zone_ = FocusZone::Player;
    } else {
        player_.stop();
    }

    int seq = ++resolveSeq_;
    AX_LOG("Resolving Live TV channel [%d]: %s (%s)", ch.index, ch.name.c_str(), ch.channelCode.c_str());
    std::thread([this, ch, forceRefresh, seq]() {
        StreamInfo info;
        bool ok = api_.resolveLive(ch.channelCode, ch.name, forceRefresh, info);
        if (!alive_ || seq != resolveSeq_.load()) return;
        std::lock_guard<std::mutex> lk(dataMu_);
        pendingPlay_ = PendingPlay{};
        pendingPlay_.title = ch.name;
        pendingPlay_.isLive = true;
        pendingPlay_.isSmooth = false;
        if (ok) {
            pendingPlay_.url = !info.proxyPath.empty() ? info.proxyPath : info.directUrl;
            if (pendingPlay_.url.empty()) {
                pendingPlay_.error = "El servidor no devolvió URL de streaming";
            }
        } else {
            pendingPlay_.error = !info.errorText.empty() ? info.errorText : "Canal no disponible";
        }
        playerDirty_ = true;
    }).detach();
}

void AppUI::startVodPlayback(const MovieItem& item, bool smoothMode, double startPosSec,
                             const std::string& quality, int audioTrack) {
    currentVodItem_ = item;
    currentPlayIsLive_ = false;
    currentPlaySmooth_ = smoothMode;
    currentQuality_ = quality.empty() ? "720" : quality;
    currentAudioTrack_ = std::max(0, audioTrack);
    currentLivePlayIdx_ = -1;
    liveDrawerOpen_ = false;
    zapPending_ = false;
    playerControlsFocused_ = false;
    scrubPending_ = false;
    scrubTargetSec_ = startPosSec;
    resolvingStream_ = true;
    resolvingTitle_ = item.title;
    resolveError_.clear();
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        if (smoothMode) {
            relayPhase_ = "connecting";
            relayDetail_ = "Cargando video...";
            relayElapsedMs_ = 0;
            relayPollTimer_ = 0.25f;
            relayAutoRetries_ = 0;
            relayAutoRetryTimer_ = 0.0f;
        } else {
            relayPhase_.clear();
            relayDetail_.clear();
            relayElapsedMs_ = 0;
            relayAutoRetries_ = 0;
            relayAutoRetryTimer_ = 0.0f;
        }
    }
    osdTimer_ = 5.0f;
    historySaveTimer_ = 10.0f;

    history_.record(item, startPosSec, item.durationSec);

    if (zone_ != FocusZone::Player) {
        if (zone_ == FocusZone::Detail) {
            returnZone_ = detailReturnZone_;
        } else if (activeTab_ == TopTab::Search) {
            returnZone_ = FocusZone::SearchResults;
        } else if (activeTab_ == TopTab::Home) {
            returnZone_ = zone_;
        } else {
            returnZone_ = FocusZone::Grid;
        }
        zone_ = FocusZone::Player;
    } else {
        player_.stop();
    }

    int seq = ++resolveSeq_;
    std::string qStr = currentQuality_;
    int aTrack = currentAudioTrack_;
    AX_LOG("Resolving VOD (%s/%s, start=%.0fs, a=%d): %s",
           smoothMode ? "Fluido MPEG-TS" : "Normal", qStr.c_str(), startPosSec, aTrack, item.title.c_str());
    std::thread([this, item, smoothMode, startPosSec, qStr, aTrack, seq]() {
        api_.abortMedia();
        if (!alive_ || seq != resolveSeq_.load()) return;

        StreamInfo info;
        bool ok = api_.resolveVod(item.id, item.title, smoothMode, qStr, info);
        if (!alive_ || seq != resolveSeq_.load()) return;
        std::lock_guard<std::mutex> lk(dataMu_);
        pendingPlay_ = PendingPlay{};
        pendingPlay_.title = item.title;
        pendingPlay_.isLive = false;
        pendingPlay_.isSmooth = smoothMode;
        pendingPlay_.startPosSec = startPosSec;
        pendingPlay_.durationSec = (info.durationSec > 1.0) ? info.durationSec : item.durationSec;
        pendingPlay_.audioTrack = aTrack;
        pendingPlay_.audioTracks = info.audioTracks;
        if (ok) {
            pendingPlay_.url = !info.proxyPath.empty() ? info.proxyPath : info.directUrl;
            if (pendingPlay_.url.empty()) {
                pendingPlay_.error = "No se obtuvo URL de reproducción";
            }
        } else {
            pendingPlay_.error = !info.errorText.empty() ? info.errorText : "Error resolviendo video";
        }
        playerDirty_ = true;
    }).detach();
}

void AppUI::stopPlayback() {
    if (!currentPlayIsLive_ && !currentVodItem_.id.empty()) {
        PlayerStats ps = player_.getStats();
        history_.record(currentVodItem_, ps.posSec, ps.durSec);
    }
    ++resolveSeq_;
    resolvingStream_ = false;
    resolveError_.clear();
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        relayPhase_.clear();
        relayDetail_.clear();
        relayElapsedMs_ = 0;
        relayAutoRetries_ = 0;
        relayAutoRetryTimer_ = 0.0f;
    }
    liveDrawerOpen_ = false;
    zapPending_ = false;
    scrubPending_ = false;
    playerControlsFocused_ = false;
    player_.stop();
    std::thread([this]() { api_.abortMedia(); }).detach();
    zone_ = returnZone_;
    if (activeTab_ == TopTab::Home) rebuildHomeRows();
    if (activeTab_ == TopTab::History) rebuildActiveItems();
    if (activeTab_ == TopTab::MyList) rebuildActiveItems();
}

void AppUI::activatePlayerControl(int idx) {
    PlayerStats ps = player_.getStats();
    switch (idx) {
        case 0:
            player_.togglePause();
            break;
        case 1:
            if (currentPlaySmooth_) {
                std::lock_guard<std::mutex> lk(dataMu_);
                relayPhase_ = "connecting";
                relayDetail_ = "Cargando video...";
                relayElapsedMs_ = 0;
                relayPollTimer_ = 0.25f;
            }
            player_.seekTo(ps.posSec - 30.0);
            showToast("◀ -30 seg", 1.5f);
            break;
        case 2:
            if (currentPlaySmooth_) {
                std::lock_guard<std::mutex> lk(dataMu_);
                relayPhase_ = "connecting";
                relayDetail_ = "Cargando video...";
                relayElapsedMs_ = 0;
                relayPollTimer_ = 0.25f;
            }
            player_.seekTo(ps.posSec + 30.0);
            showToast("+30 seg ▶", 1.5f);
            break;
        case 3: {
            bool nextSmooth = !currentPlaySmooth_;
            showToast(nextSmooth ? "Modo Fluido (TS)..." : "Modo Normal...", 2.5f);
            startVodPlayback(currentVodItem_, nextSmooth, ps.posSec, currentQuality_, currentAudioTrack_);
            break;
        }
        case 4: {
            int nextTrack = (currentAudioTrack_ + 1) % 3;
            currentAudioTrack_ = nextTrack;
            if (currentPlaySmooth_) {
                {
                    std::lock_guard<std::mutex> lk(dataMu_);
                    relayPhase_ = "connecting";
                    relayDetail_ = "Cargando video...";
                    relayElapsedMs_ = 0;
                    relayPollTimer_ = 0.25f;
                }
                player_.setAudioTrack(nextTrack);
                showToast("Audio: Pista " + std::to_string(nextTrack + 1), 2.2f);
            } else {
                showToast("Cambio de pista disponible en Modo Fluido", 2.5f);
            }
            break;
        }
        case 5: {
            std::string nextQ = "720";
            if (currentQuality_ == "720") nextQ = "1080";
            else if (currentQuality_ == "1080") nextQ = "2160";
            else nextQ = "720";
            showToast(nextQ == "2160" ? "Calidad: 4K UHD (si está disponible)..." : ("Calidad: " + nextQ + "p..."), 2.8f);
            startVodPlayback(currentVodItem_, currentPlaySmooth_, ps.posSec, nextQ, currentAudioTrack_);
            break;
        }
        case 6:
            showDebugger_ = !showDebugger_;
            if (showDebugger_) refreshServicePing();
            break;
        case 7:
            stopPlayback();
            break;
    }
}

void AppUI::triggerSearch(const std::string& query) {
    if (query.empty()) {
        searchResults_.clear();
        searchLoading_ = false;
        searchResultIdx_ = 0;
        searchScrollRow_ = 0;
        return;
    }

    std::string ql = toLowerAscii(query);
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        std::vector<MovieItem> local;
        for (const auto& m : pool_) {
            if (toLowerAscii(m.title).find(ql) != std::string::npos) local.push_back(m);
        }
        searchResults_ = std::move(local);
        searchResultIdx_ = 0;
        searchScrollRow_ = 0;
    }

    int seq = ++searchSeq_;
    searchLoading_ = true;
    std::thread([this, query, seq]() {
        std::vector<MovieItem> res;
        bool ok = api_.searchMovies(query, 1, res);
        if (!alive_ || seq != searchSeq_.load()) return;
        std::lock_guard<std::mutex> lk(dataMu_);
        if (ok && !res.empty()) {
            pendingSearchResults_ = std::move(res);
            searchDirty_ = true;
        }
        searchLoading_ = false;
    }).detach();
}

void AppUI::activateSearchKey(int row, int col) {
    if (row < 0 || row >= KB_ROWS || col < 0 || col >= KB_COLS) return;
    std::string key = KB_KEYS[row][col];
    if (key == "ESP") {
        searchQuery_ += " ";
        triggerSearch(searchQuery_);
    } else if (key == "BORR") {
        if (!searchQuery_.empty()) {
            while (!searchQuery_.empty() && (static_cast<unsigned char>(searchQuery_.back()) & 0xC0) == 0x80) {
                searchQuery_.pop_back();
            }
            if (!searchQuery_.empty()) searchQuery_.pop_back();
            triggerSearch(searchQuery_);
        }
    } else if (key == "LIMP") {
        searchQuery_.clear();
        triggerSearch("");
    } else if (key == "BUSC") {
        triggerSearch(searchQuery_);
        if (!searchResults_.empty()) zone_ = FocusZone::SearchResults;
    } else if (key == "VOLV") {
        zone_ = FocusZone::TopNav;
    } else {
        searchQuery_ += key;
        triggerSearch(searchQuery_);
    }
}

void AppUI::openDetail(const MovieItem& item) {
    detailReturnZone_ = (zone_ == FocusZone::Detail) ? detailReturnZone_ : zone_;
    detailItem_ = item;
    detailResumePos_ = history_.getResumePos(item.id);
    detailBtnIdx_ = 0;
    detailLoading_ = true;
    zone_ = FocusZone::Detail;

    std::string cid = item.id;
    std::thread([this, item, cid]() {
        MovieItem copy = item;
        bool ok = api_.fetchDetail(cid, copy);
        if (!alive_) return;
        std::lock_guard<std::mutex> lk(dataMu_);
        if (ok) {
            pendingDetailItem_ = std::move(copy);
            detailDirty_ = true;
        }
        detailLoading_ = false;
    }).detach();
}

void AppUI::rebuildHomeRows() {
    std::vector<MovieItem> snapshot;
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        snapshot = pool_;
    }

    // Preserve previous scroll offsets by title
    std::vector<std::pair<std::string, int>> oldScrolls;
    for (const auto& hr : homeRows_) {
        oldScrolls.push_back({ hr.title, hr.scrollIdx });
    }

    auto capList = [](std::vector<MovieItem> v, size_t maxN) {
        if (v.size() > maxN) v.resize(maxN);
        return v;
    };

    std::vector<MovieItem> scifi = ApiClient::filterAndSort(snapshot, "scifi", SortMode::ScoreDesc);
    std::vector<MovieItem> new26 = ApiClient::filterAndSort(snapshot, "new2026", SortMode::YearDesc);
    std::vector<MovieItem> topAll = ApiClient::filterAndSort(snapshot, "all", SortMode::ScoreDesc);
    std::vector<MovieItem> hist = history_.movies();
    std::vector<LiveChannel> liveHist = history_.liveChannels();
    std::vector<MovieItem> myList = watchlist_.movies();
    std::string countryLabel;
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        countryLabel = detectedCountry_.empty() ? "Colombia" : detectedCountry_;
    }

    // Pick Hero: top Ciencia ficción with backdrop, fallback to first movie
    hasHero_ = false;
    for (const auto& m : scifi) {
        if (!m.backdropUrl.empty()) { heroItem_ = m; hasHero_ = true; break; }
    }
    if (!hasHero_ && !scifi.empty()) { heroItem_ = scifi[0]; hasHero_ = true; }
    if (!hasHero_ && !new26.empty()) { heroItem_ = new26[0]; hasHero_ = true; }
    if (!hasHero_ && !snapshot.empty()) { heroItem_ = snapshot[0]; hasHero_ = true; }

    homeRows_.clear();

    // 1. TV en Vivo • <País detectado> (always first)
    {
        HomeRow r;
        r.title = "TV en Vivo  •  " + countryLabel;
        r.subtitle = liveChannels_.empty() ? "Cargando canales..." : (std::to_string(std::min<size_t>(16, liveChannels_.size())) + " canales");
        r.isLive = true;
        r.isLiveHistory = false;
        size_t lim = std::min<size_t>(16, liveChannels_.size());
        for (size_t i = 0; i < lim; ++i) r.channels.push_back(liveChannels_[i]);
        homeRows_.push_back(std::move(r));
    }

    // 2. Canales vistos recientemente (Live TV history on Main screen)
    if (!liveHist.empty()) {
        HomeRow r;
        r.title = "Canales vistos recientemente";
        r.subtitle = std::to_string(liveHist.size()) + " en historial";
        r.isLive = true;
        r.isLiveHistory = true;
        r.channels = std::move(liveHist);
        homeRows_.push_back(std::move(r));
    }

    // 3. Seguir viendo • Películas (Movie history on Main screen)
    if (!hist.empty()) {
        HomeRow r;
        r.title = "Seguir viendo  •  Películas";
        r.subtitle = std::to_string(hist.size()) + " en historial";
        r.movies = capList(hist, 16);
        homeRows_.push_back(std::move(r));
    }

    // 4. Ciencia ficción • Favorita
    if (!scifi.empty()) {
        HomeRow r;
        r.title = "Ciencia ficción  •  Favorita";
        r.subtitle = std::to_string(scifi.size()) + " títulos";
        r.movies = capList(scifi, 18);
        homeRows_.push_back(std::move(r));
    }

    // 5. Estrenos 2026
    if (!new26.empty()) {
        HomeRow r;
        r.title = "Estrenos 2026";
        r.subtitle = std::to_string(new26.size()) + " recientes";
        r.movies = capList(new26, 18);
        homeRows_.push_back(std::move(r));
    }

    // 6. Películas recomendadas
    if (!topAll.empty()) {
        HomeRow r;
        r.title = "Películas recomendadas";
        r.subtitle = "Mejor valoradas";
        r.movies = capList(topAll, 18);
        homeRows_.push_back(std::move(r));
    }

    // 7. Mi Lista (if saved items exist)
    if (!myList.empty()) {
        HomeRow r;
        r.title = "Mi Lista";
        r.subtitle = std::to_string(myList.size()) + " guardadas";
        r.movies = capList(myList, 18);
        homeRows_.push_back(std::move(r));
    }

    // Restore horizontal scroll state
    for (auto& hr : homeRows_) {
        for (const auto& os : oldScrolls) {
            if (os.first == hr.title) {
                hr.scrollIdx = os.second;
                hr.scrollLerp = static_cast<float>(os.second);
                break;
            }
        }
    }

    if (homeRowIdx_ >= static_cast<int>(homeRows_.size())) {
        homeRowIdx_ = std::max(0, static_cast<int>(homeRows_.size()) - 1);
    }
    if (!homeRows_.empty()) {
        const auto& cur = homeRows_[homeRowIdx_];
        int cnt = cur.isLive ? static_cast<int>(cur.channels.size()) : static_cast<int>(cur.movies.size());
        if (cnt == 0) homeColIdx_ = 0;
        else if (homeColIdx_ >= cnt) homeColIdx_ = cnt - 1;
    }
}

void AppUI::rebuildActiveItems() {
    if (activeTab_ == TopTab::MyList) {
        activeItems_ = watchlist_.movies();
    } else if (activeTab_ == TopTab::History) {
        activeItems_ = history_.movies();
    } else if (activeTab_ == TopTab::Movies) {
        std::vector<MovieItem> snapshot;
        {
            std::lock_guard<std::mutex> lk(dataMu_);
            snapshot = pool_;
        }
        std::string catId = movieCats_[movieCatIdx_].id;
        activeItems_ = ApiClient::filterAndSort(snapshot, catId, sortMode_);
    } else {
        return;
    }

    if (activeItems_.empty()) {
        gridIdx_ = 0;
        scrollRow_ = 0;
    } else if (gridIdx_ >= static_cast<int>(activeItems_.size())) {
        gridIdx_ = static_cast<int>(activeItems_.size()) - 1;
    }
    int curRow = gridIdx_ / GRID_COLS;
    if (curRow < scrollRow_) scrollRow_ = curRow;
    if (curRow >= scrollRow_ + GRID_ROWS_VIS) scrollRow_ = curRow - GRID_ROWS_VIS + 1;
    if (scrollRow_ < 0) scrollRow_ = 0;
}

void AppUI::cycleSort() {
    int next = (static_cast<int>(sortMode_) + 1) % static_cast<int>(SortMode::Count);
    sortMode_ = static_cast<SortMode>(next);
    if (activeTab_ == TopTab::Movies) rebuildActiveItems();
    showToast(std::string("Orden: ") + sortModeLabel(sortMode_), 2.2f);
}

void AppUI::showToast(const std::string& msg, float seconds) {
    toastMsg_ = msg;
    toastTimer_ = seconds;
}

void AppUI::prefetchVisiblePosters() {
    if (zone_ == FocusZone::Player) return;
    std::unordered_set<std::string> wanted;

    auto keepUrl = [&](const std::string& u) {
        if (!u.empty() && wanted.size() < PosterCache::MAX_GPU_TEXTURES) {
            wanted.insert(u);
            posters_.get(u);
        }
    };

    if (zone_ == FocusZone::Detail) {
        keepUrl(!detailItem_.posterUrl.empty() ? detailItem_.posterUrl : detailItem_.backdropUrl);
    }

    if (activeTab_ == TopTab::Home) {
        if (hasHero_) {
            keepUrl(!heroItem_.backdropUrl.empty() ? heroItem_.backdropUrl : heroItem_.posterUrl);
        }
        // Prioritize active row + immediate neighbors (5 cards visible per row)
        int rStart = std::max(0, (zone_ == FocusZone::HomeRows ? homeRowIdx_ - 1 : 0));
        int rEnd = std::min(static_cast<int>(homeRows_.size()), rStart + 3);
        for (int r = rStart; r < rEnd; ++r) {
            const auto& hr = homeRows_[r];
            int cStart = std::max(0, hr.scrollIdx);
            int maxC = cStart + 5;
            if (hr.isLive) {
                for (int c = cStart; c < static_cast<int>(hr.channels.size()) && c < maxC; ++c) {
                    keepUrl(hr.channels[c].logo);
                }
            } else {
                for (int c = cStart; c < static_cast<int>(hr.movies.size()) && c < maxC; ++c) {
                    const auto& m = hr.movies[c];
                    keepUrl(!m.backdropUrl.empty() ? m.backdropUrl : m.posterUrl);
                }
            }
        }
    } else if (activeTab_ == TopTab::Live || activeTab_ == TopTab::Sports) {
        int start = std::max(0, (liveScrollRow_ - 1) * GRID_COLS);
        int end = std::min(static_cast<int>(liveChannels_.size()), (liveScrollRow_ + GRID_ROWS_VIS + 1) * GRID_COLS);
        for (int i = start; i < end; ++i) keepUrl(liveChannels_[i].logo);
    } else if (activeTab_ == TopTab::Search) {
        int start = std::max(0, (searchScrollRow_ - 1) * 3);
        int end = std::min(static_cast<int>(searchResults_.size()), (searchScrollRow_ + 4) * 3);
        for (int i = start; i < end; ++i) {
            const auto& m = searchResults_[i];
            keepUrl(!m.backdropUrl.empty() ? m.backdropUrl : m.posterUrl);
        }
    } else {
        int start = std::max(0, (scrollRow_ - 1) * GRID_COLS);
        int end = std::min(static_cast<int>(activeItems_.size()), (scrollRow_ + GRID_ROWS_VIS + 1) * GRID_COLS);
        for (int i = start; i < end; ++i) {
            const auto& m = activeItems_[i];
            keepUrl(!m.backdropUrl.empty() ? m.backdropUrl : m.posterUrl);
        }
    }

    posters_.retainOnly(wanted);
}

// =====================================================================
// Magic Remote / Mouse Pointer Input
// =====================================================================
void AppUI::handlePointerMove(int x, int y) {
    if (zone_ == FocusZone::Player) {
        osdTimer_ = 4.5f;
    }
    for (int i = static_cast<int>(hitBoxes_.size()) - 1; i >= 0; --i) {
        const HitBox& hb = hitBoxes_[i];
        if (!pointInRect(x, y, hb.rect)) continue;

        switch (hb.kind) {
            case HitKind::Tab:
                if (zone_ != FocusZone::Player && zone_ != FocusZone::Detail) {
                    zone_ = FocusZone::TopNav;
                    topNavIdx_ = hb.a;
                }
                return;
            case HitKind::HeroPlay:
            case HitKind::HeroList:
                if (zone_ != FocusZone::Detail && zone_ != FocusZone::Player) {
                    zone_ = FocusZone::HomeHero;
                    heroBtnIdx_ = (hb.kind == HitKind::HeroPlay) ? 0 : 1;
                }
                return;
            case HitKind::HomeCard:
                if (zone_ != FocusZone::Detail && zone_ != FocusZone::Player) {
                    zone_ = FocusZone::HomeRows;
                    homeRowIdx_ = hb.a;
                    homeColIdx_ = hb.b;
                }
                return;
            case HitKind::MovieFilter:
                if (zone_ != FocusZone::Detail && zone_ != FocusZone::Player) {
                    zone_ = FocusZone::MovieFilters;
                    movieCatIdx_ = hb.a;
                }
                return;
            case HitKind::GridCard:
                if (zone_ != FocusZone::Detail && zone_ != FocusZone::Player) {
                    zone_ = FocusZone::Grid;
                    gridIdx_ = hb.a;
                }
                return;
            case HitKind::LiveCat:
                if (zone_ != FocusZone::Detail && zone_ != FocusZone::Player) {
                    zone_ = FocusZone::LiveCategories;
                    liveCatIdx_ = hb.a;
                }
                return;
            case HitKind::LiveCard:
                if (zone_ != FocusZone::Detail && zone_ != FocusZone::Player) {
                    zone_ = FocusZone::LiveChannels;
                    liveChIdx_ = hb.a;
                }
                return;
            case HitKind::SearchKey:
                if (zone_ != FocusZone::Detail && zone_ != FocusZone::Player) {
                    zone_ = FocusZone::SearchKeyboard;
                    kbRow_ = hb.a;
                    kbCol_ = hb.b;
                }
                return;
            case HitKind::SearchCard:
                if (zone_ != FocusZone::Detail && zone_ != FocusZone::Player) {
                    zone_ = FocusZone::SearchResults;
                    searchResultIdx_ = hb.a;
                }
                return;
            case HitKind::DetailBtn:
                if (zone_ == FocusZone::Detail) detailBtnIdx_ = hb.a;
                return;
            case HitKind::UpdateBtn:
                if (zone_ == FocusZone::UpdateModal) updateBtnIdx_ = hb.a;
                return;
            case HitKind::PlayerControl:
                if (zone_ == FocusZone::Player && !currentPlayIsLive_) {
                    playerControlsFocused_ = true;
                    playerControlIdx_ = hb.a;
                }
                return;
            case HitKind::LiveDrawerItem:
                if (zone_ == FocusZone::Player && currentPlayIsLive_ && liveDrawerOpen_) {
                    liveDrawerIdx_ = hb.a;
                }
                return;
            default:
                return;
        }
    }
}

void AppUI::handlePointerClick(int x, int y) {
    for (int i = static_cast<int>(hitBoxes_.size()) - 1; i >= 0; --i) {
        const HitBox& hb = hitBoxes_[i];
        if (!pointInRect(x, y, hb.rect)) continue;

        switch (hb.kind) {
            case HitKind::Tab:
                selectTopTab(static_cast<TopTab>(hb.a), true);
                return;
            case HitKind::HeroPlay:
                if (hasHero_) {
                    double rp = history_.getResumePos(heroItem_.id);
                    startVodPlayback(heroItem_, true, rp > 15.0 ? rp : 0.0);
                }
                return;
            case HitKind::HeroList:
                if (hasHero_) toggleWatchlistItem(heroItem_);
                return;
            case HitKind::HomeCard:
                if (hb.a >= 0 && hb.a < static_cast<int>(homeRows_.size())) {
                    const auto& row = homeRows_[hb.a];
                    if (row.isLive) {
                        if (hb.b >= 0 && hb.b < static_cast<int>(row.channels.size())) {
                            if (row.isLiveHistory) {
                                startLiveChannelDirect(row.channels[hb.b], false);
                            } else {
                                startLiveChannel(hb.b, false);
                            }
                        }
                    } else if (hb.b >= 0 && hb.b < static_cast<int>(row.movies.size())) {
                        openDetail(row.movies[hb.b]);
                    }
                }
                return;
            case HitKind::MovieFilter:
                movieCatIdx_ = hb.a;
                gridIdx_ = 0;
                scrollRow_ = 0;
                scrollRowLerp_ = 0.0f;
                rebuildActiveItems();
                zone_ = FocusZone::Grid;
                return;
            case HitKind::SortPill:
                cycleSort();
                return;
            case HitKind::GridCard:
                if (hb.a >= 0 && hb.a < static_cast<int>(activeItems_.size())) {
                    gridIdx_ = hb.a;
                    openDetail(activeItems_[hb.a]);
                }
                return;
            case HitKind::LiveCat:
                loadLiveChannels(hb.a);
                zone_ = FocusZone::LiveChannels;
                return;
            case HitKind::LiveCard:
                if (hb.a >= 0 && hb.a < static_cast<int>(liveChannels_.size())) {
                    liveChIdx_ = hb.a;
                    startLiveChannel(hb.a, false);
                }
                return;
            case HitKind::SearchKey:
                kbRow_ = hb.a;
                kbCol_ = hb.b;
                activateSearchKey(hb.a, hb.b);
                return;
            case HitKind::SearchCard:
                if (hb.a >= 0 && hb.a < static_cast<int>(searchResults_.size())) {
                    searchResultIdx_ = hb.a;
                    openDetail(searchResults_[hb.a]);
                }
                return;
            case HitKind::DetailBtn:
                detailBtnIdx_ = hb.a;
                if (hb.a == 0) {
                    startVodPlayback(detailItem_, true, detailResumePos_ > 15.0 ? detailResumePos_ : 0.0);
                } else if (hb.a == 1) {
                    startVodPlayback(detailItem_, false, 0.0);
                } else if (hb.a == 2) {
                    toggleWatchlistItem(detailItem_);
                } else {
                    zone_ = detailReturnZone_;
                }
                return;
            case HitKind::UpdateOpen:
                if (zone_ != FocusZone::Player) openUpdateModal();
                return;
            case HitKind::UpdateBtn:
                if (zone_ == FocusZone::UpdateModal) {
                    updateBtnIdx_ = hb.a;
                    if (hb.a == 0) {
                        bool avail = false;
                        {
                            std::lock_guard<std::mutex> lk(dataMu_);
                            avail = updateInfo_.updateAvailable && !updateInfo_.ipkUrl.empty();
                        }
                        if (avail) triggerApplyUpdate();
                        else triggerCheckUpdate(false);
                    } else {
                        zone_ = updateReturnZone_;
                    }
                }
                return;
            case HitKind::PlayerControl:
                osdTimer_ = 6.0f;
                playerControlsFocused_ = true;
                playerControlIdx_ = hb.a;
                activatePlayerControl(hb.a);
                return;
            case HitKind::LiveDrawerItem:
                startLiveChannel(hb.a, false);
                return;
            default:
                return;
        }
    }
}

// =====================================================================
// D-Pad & LG Remote Keyboard Handling
// =====================================================================
void AppUI::handleKeyDown(SDL_Keycode sym, SDL_Scancode scancode) {
    lastSym_ = static_cast<int>(sym);
    lastScancode_ = static_cast<int>(scancode);
    AX_LOG("KEY sym=%d sc=%d zone=%d", lastSym_, lastScancode_, static_cast<int>(zone_));

    bool isExit   = (scancode == WEBOS_SC_EXIT);
    bool isBack   = (scancode == WEBOS_SC_BACK || sym == SDLK_ESCAPE ||
                     sym == SDLK_AC_BACK || sym == WEBOS_BACK || sym == SDLK_BACKSPACE);
    bool isRed    = (scancode == WEBOS_SC_RED || sym == WEBOS_RED);
    bool isGreen  = (scancode == WEBOS_SC_GREEN || sym == WEBOS_GREEN || sym == SDLK_r);
    bool isYellow = (scancode == WEBOS_SC_YELLOW || sym == WEBOS_YELLOW);
    bool isBlue   = (scancode == WEBOS_SC_BLUE || sym == WEBOS_BLUE || sym == SDLK_F1 || sym == SDLK_d);
    bool isChUp    = (scancode == WEBOS_SC_CH_UP);
    bool isChDown  = (scancode == WEBOS_SC_CH_DOWN);
    bool isPlay    = (scancode == static_cast<SDL_Scancode>(450) || scancode == SDL_SCANCODE_AUDIOPLAY ||
                      sym == SDLK_AUDIOPLAY || sym == static_cast<SDL_Keycode>(415));
    bool isPause   = (scancode == SDL_SCANCODE_PAUSE || sym == SDLK_PAUSE || sym == static_cast<SDL_Keycode>(19));
    bool isStop    = (scancode == SDL_SCANCODE_STOP || scancode == SDL_SCANCODE_AUDIOSTOP ||
                      sym == SDLK_AUDIOSTOP || sym == static_cast<SDL_Keycode>(413));
    bool isRewind  = (scancode == SDL_SCANCODE_AUDIOREWIND || scancode == SDL_SCANCODE_AUDIOPREV ||
                      sym == SDLK_AUDIOREWIND || sym == SDLK_AUDIOPREV || sym == static_cast<SDL_Keycode>(412));
    bool isFastFwd = (scancode == SDL_SCANCODE_AUDIOFASTFORWARD || scancode == SDL_SCANCODE_AUDIONEXT ||
                      sym == SDLK_AUDIOFASTFORWARD || sym == SDLK_AUDIONEXT || sym == static_cast<SDL_Keycode>(417));
    bool isOk      = (sym == SDLK_RETURN || sym == SDLK_KP_ENTER || sym == SDLK_SPACE);
    bool isUp      = (sym == SDLK_UP);
    bool isDown    = (sym == SDLK_DOWN);
    bool isLeft    = (sym == SDLK_LEFT);
    bool isRight   = (sym == SDLK_RIGHT);
    (void)isRed;

    if (isExit) {
        AX_LOG("Physical EXIT key pressed -> shutting down");
        shouldQuit_ = true;
        return;
    }

    if (isBlue) {
        showDebugger_ = !showDebugger_;
        if (showDebugger_) refreshServicePing();
        return;
    }

    // -----------------------------------------------------------------
    // PLAYER MODE (100% preserved LG remote + Netflix controls)
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::Player) {
        osdTimer_ = 5.0f;

        if (isStop) {
            stopPlayback();
            return;
        }
        if (isPlay) {
            if (!resolvingStream_ && resolveError_.empty()) {
                bool wasFailed = false;
                {
                    std::lock_guard<std::mutex> lk(dataMu_);
                    if (relayPhase_ == "failed") {
                        wasFailed = true;
                        relayPhase_ = "retrying";
                        relayDetail_ = "Reintentando conexión...";
                        relayElapsedMs_ = 0;
                        relayPollTimer_ = 0.3f;
                        relayAutoRetries_ = 0;
                    }
                }
                if (wasFailed && !currentPlayIsLive_ && currentPlaySmooth_) {
                    PlayerStats ps = player_.getStats();
                    player_.seekTo(ps.posSec);
                    showToast("▶ Reintentando...", 2.0f);
                } else {
                    player_.setPaused(false);
                    showToast("▶ Reproduciendo", 1.4f);
                }
            }
            return;
        }
        if (isPause) {
            if (!resolvingStream_ && resolveError_.empty()) {
                player_.togglePause();
            }
            return;
        }
        if (!currentPlayIsLive_ && (isRewind || isFastFwd)) {
            double delta = isRewind ? -30.0 : 30.0;
            PlayerStats ps = player_.getStats();
            if (!scrubPending_) {
                scrubTargetSec_ = ps.posSec;
                scrubPending_ = true;
            }
            scrubTargetSec_ += delta;
            if (scrubTargetSec_ < 0.0) scrubTargetSec_ = 0.0;
            if (ps.durSec > 1.0 && scrubTargetSec_ > ps.durSec - 2.0) scrubTargetSec_ = ps.durSec - 2.0;
            scrubTimer_ = 0.65f;
            return;
        }

        if (currentPlayIsLive_) {
            if (liveDrawerOpen_) {
                int n = static_cast<int>(liveChannels_.size());
                if (isBack || isRight) liveDrawerOpen_ = false;
                else if (isUp && n > 0) liveDrawerIdx_ = (liveDrawerIdx_ - 1 + n) % n;
                else if (isDown && n > 0) liveDrawerIdx_ = (liveDrawerIdx_ + 1) % n;
                else if (isOk && n > 0) startLiveChannel(liveDrawerIdx_, false);
                return;
            }
            if (isBack) { stopPlayback(); return; }
            if (isOk || isLeft) {
                liveDrawerIdx_ = std::max(0, currentLivePlayIdx_);
                liveDrawerOpen_ = true;
                return;
            }
            if (isYellow && currentLivePlayIdx_ >= 0) {
                showToast("Reconectando señal en vivo...", 2.5f);
                startLiveChannel(currentLivePlayIdx_, true);
                return;
            }
            if ((isUp || isChUp || isRewind) && !liveChannels_.empty()) {
                int n = static_cast<int>(liveChannels_.size());
                int base = zapPending_ ? zapPendingIdx_ : std::max(0, currentLivePlayIdx_);
                zapPendingIdx_ = (base - 1 + n) % n;
                zapPending_ = true;
                zapTimer_ = 0.45f;
                return;
            }
            if ((isDown || isChDown || isFastFwd) && !liveChannels_.empty()) {
                int n = static_cast<int>(liveChannels_.size());
                int base = zapPending_ ? zapPendingIdx_ : std::max(0, currentLivePlayIdx_);
                zapPendingIdx_ = (base + 1) % n;
                zapPending_ = true;
                zapTimer_ = 0.45f;
                return;
            }
            return;
        }

        if (playerControlsFocused_) {
            constexpr int kNumControls = 8;
            if (isBack || isUp) { playerControlsFocused_ = false; return; }
            if (isLeft) { playerControlIdx_ = (playerControlIdx_ + kNumControls - 1) % kNumControls; return; }
            if (isRight) { playerControlIdx_ = (playerControlIdx_ + 1) % kNumControls; return; }
            if (isOk) activatePlayerControl(playerControlIdx_);
            return;
        }

        if (isBack) {
            stopPlayback();
        } else if (isDown || isUp) {
            playerControlsFocused_ = true;
            osdTimer_ = 7.0f;
        } else if (isOk) {
            if (!resolvingStream_ && resolveError_.empty()) {
                player_.togglePause();
            }
        } else if (isYellow && !currentVodItem_.id.empty()) {
            PlayerStats ps = player_.getStats();
            bool nextSmooth = !currentPlaySmooth_;
            showToast(nextSmooth ? "Cambiando a Modo Fluido (TS)..." : "Cambiando a Modo Normal...", 2.5f);
            startVodPlayback(currentVodItem_, nextSmooth, ps.posSec, currentQuality_, currentAudioTrack_);
        } else if (isLeft || isRight || isChUp || isChDown) {
            double delta = isLeft ? -15.0 : (isRight ? 15.0 : (isChUp ? 60.0 : -60.0));
            PlayerStats ps = player_.getStats();
            if (!scrubPending_) {
                scrubTargetSec_ = ps.posSec;
                scrubPending_ = true;
            }
            scrubTargetSec_ += delta;
            if (scrubTargetSec_ < 0.0) scrubTargetSec_ = 0.0;
            if (ps.durSec > 1.0 && scrubTargetSec_ > ps.durSec - 2.0) scrubTargetSec_ = ps.durSec - 2.0;
            scrubTimer_ = 0.65f;
        }
        return;
    }

    // Global color shortcuts outside Player / SearchKeyboard
    if (isRed && zone_ != FocusZone::SearchKeyboard && zone_ != FocusZone::UpdateModal) {
        openUpdateModal();
        return;
    }
    if (isYellow || sym == SDLK_s) {
        if (zone_ != FocusZone::SearchKeyboard && activeTab_ == TopTab::Movies) {
            cycleSort();
            return;
        }
    }
    if (isGreen && zone_ != FocusZone::SearchKeyboard) {
        if (activeTab_ == TopTab::Live || activeTab_ == TopTab::Sports ||
            (activeTab_ == TopTab::Home && zone_ == FocusZone::HomeRows && homeRowIdx_ == 0)) {
            liveCatsLoaded_ = false;
            ensureLiveLoaded();
            showToast("Recargando canales...", 2.0f);
        } else {
            requestLoadMore();
        }
        return;
    }

    // -----------------------------------------------------------------
    // OTA GITHUB UPDATE MODAL
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::UpdateModal) {
        bool applying = false;
        bool avail = false;
        {
            std::lock_guard<std::mutex> lk(dataMu_);
            applying = updateApplying_;
            avail = updateInfo_.updateAvailable && !updateInfo_.ipkUrl.empty();
        }
        if (isBack) {
            if (!applying) zone_ = updateReturnZone_;
        } else if (isLeft || isRight) {
            updateBtnIdx_ = (updateBtnIdx_ == 0) ? 1 : 0;
        } else if (isOk) {
            if (updateBtnIdx_ == 0 && !applying) {
                if (avail) triggerApplyUpdate();
                else triggerCheckUpdate(false);
            } else if (updateBtnIdx_ == 1 && !applying) {
                zone_ = updateReturnZone_;
            }
        }
        return;
    }

    // -----------------------------------------------------------------
    // DETAIL MODAL (4 rounded pills: Play/Resume, Normal/Restart, Mi Lista, Volver)
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::Detail) {
        if (isBack) {
            zone_ = detailReturnZone_;
        } else if (isLeft) {
            detailBtnIdx_ = (detailBtnIdx_ + 3) % 4;
        } else if (isRight) {
            detailBtnIdx_ = (detailBtnIdx_ + 1) % 4;
        } else if (isOk) {
            if (detailBtnIdx_ == 0) {
                startVodPlayback(detailItem_, true, detailResumePos_ > 15.0 ? detailResumePos_ : 0.0);
            } else if (detailBtnIdx_ == 1) {
                startVodPlayback(detailItem_, false, 0.0);
            } else if (detailBtnIdx_ == 2) {
                toggleWatchlistItem(detailItem_);
            } else {
                zone_ = detailReturnZone_;
            }
        }
        return;
    }

    // -----------------------------------------------------------------
    // TOP NAVIGATION BAR (double-Back exits)
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::TopNav) {
        int n = static_cast<int>(TopTab::Count);
        if (isLeft) {
            if (topNavIdx_ > 0) --topNavIdx_;
        } else if (isRight) {
            if (topNavIdx_ + 1 < n) ++topNavIdx_;
        } else if (isOk) {
            selectTopTab(static_cast<TopTab>(topNavIdx_), true);
        } else if (isDown) {
            selectTopTab(static_cast<TopTab>(topNavIdx_), true);
        } else if (isBack) {
            if (backExitTimer_ > 0.0f) {
                shouldQuit_ = true;
            } else {
                backExitTimer_ = 2.5f;
                showToast("Pulsa ATRÁS otra vez para salir", 2.5f);
            }
        }
        return;
    }

    // -----------------------------------------------------------------
    // HOME HERO BANNER
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::HomeHero) {
        if (isBack || isUp) {
            topNavIdx_ = static_cast<int>(TopTab::Home);
            zone_ = FocusZone::TopNav;
        } else if (isLeft) {
            if (heroBtnIdx_ > 0) --heroBtnIdx_;
        } else if (isRight) {
            if (heroBtnIdx_ < 1) ++heroBtnIdx_;
        } else if (isDown) {
            if (!homeRows_.empty()) {
                homeRowIdx_ = 0;
                homeColIdx_ = std::min(homeRows_[0].scrollIdx,
                                       std::max(0, (homeRows_[0].isLive
                                           ? static_cast<int>(homeRows_[0].channels.size())
                                           : static_cast<int>(homeRows_[0].movies.size())) - 1));
                zone_ = FocusZone::HomeRows;
            }
        } else if (isOk && hasHero_) {
            if (heroBtnIdx_ == 0) {
                double rp = history_.getResumePos(heroItem_.id);
                startVodPlayback(heroItem_, true, rp > 15.0 ? rp : 0.0);
            } else {
                toggleWatchlistItem(heroItem_);
            }
        }
        return;
    }

    // -----------------------------------------------------------------
    // HOME HORIZONTAL CAROUSELS
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::HomeRows) {
        if (isBack) {
            topNavIdx_ = static_cast<int>(TopTab::Home);
            zone_ = FocusZone::TopNav;
            return;
        }
        if (homeRows_.empty()) {
            if (isUp) zone_ = FocusZone::HomeHero;
            return;
        }
        HomeRow& row = homeRows_[homeRowIdx_];
        int n = row.isLive ? static_cast<int>(row.channels.size()) : static_cast<int>(row.movies.size());

        if (isLeft) {
            if (homeColIdx_ > 0) --homeColIdx_;
        } else if (isRight) {
            if (homeColIdx_ + 1 < n) ++homeColIdx_;
        } else if (isUp) {
            if (homeRowIdx_ == 0) {
                zone_ = FocusZone::HomeHero;
                return;
            }
            --homeRowIdx_;
            const HomeRow& nr = homeRows_[homeRowIdx_];
            int nn = nr.isLive ? static_cast<int>(nr.channels.size()) : static_cast<int>(nr.movies.size());
            homeColIdx_ = std::min(std::max(0, nn - 1), nr.scrollIdx);
        } else if (isDown) {
            if (homeRowIdx_ + 1 < static_cast<int>(homeRows_.size())) {
                ++homeRowIdx_;
                const HomeRow& nr = homeRows_[homeRowIdx_];
                int nn = nr.isLive ? static_cast<int>(nr.channels.size()) : static_cast<int>(nr.movies.size());
                homeColIdx_ = std::min(std::max(0, nn - 1), nr.scrollIdx);
            }
        } else if (isOk && n > 0) {
            if (row.isLive) {
                if (row.isLiveHistory) {
                    startLiveChannelDirect(row.channels[homeColIdx_], false);
                } else {
                    startLiveChannel(homeColIdx_, false);
                }
            } else {
                openDetail(row.movies[homeColIdx_]);
            }
        }

        // Keep focused card inside visible horizontal window (4 full + peek)
        HomeRow& cur = homeRows_[homeRowIdx_];
        if (homeColIdx_ < cur.scrollIdx) cur.scrollIdx = homeColIdx_;
        if (homeColIdx_ >= cur.scrollIdx + 4) cur.scrollIdx = homeColIdx_ - 3;
        if (cur.scrollIdx < 0) cur.scrollIdx = 0;

        // Smooth vertical scroll so focused row sits comfortably in view
        int desiredRowY = HOME_START_Y + homeRowIdx_ * HROW_STEP;
        float targetScroll = std::max(0.0f, static_cast<float>(desiredRowY - 340));
        if (homeRowIdx_ == 0) targetScroll = 140.0f;
        homeScrollY_ = targetScroll;
        return;
    }

    // -----------------------------------------------------------------
    // MOVIES GENRE FILTER PILLS
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::MovieFilters) {
        int n = static_cast<int>(movieCats_.size());
        if (isBack || isUp) {
            topNavIdx_ = static_cast<int>(TopTab::Movies);
            zone_ = FocusZone::TopNav;
        } else if (isLeft && movieCatIdx_ > 0) {
            --movieCatIdx_;
            if (movieCatIdx_ < movieCatScroll_) movieCatScroll_ = movieCatIdx_;
            gridIdx_ = 0; scrollRow_ = 0; scrollRowLerp_ = 0.0f;
            rebuildActiveItems();
        } else if (isRight && movieCatIdx_ + 1 < n) {
            ++movieCatIdx_;
            if (movieCatIdx_ >= movieCatScroll_ + 7) movieCatScroll_ = movieCatIdx_ - 6;
            gridIdx_ = 0; scrollRow_ = 0; scrollRowLerp_ = 0.0f;
            rebuildActiveItems();
        } else if (isOk) {
            gridIdx_ = 0; scrollRow_ = 0; scrollRowLerp_ = 0.0f;
            rebuildActiveItems();
            if (!activeItems_.empty()) zone_ = FocusZone::Grid;
        } else if (isDown && !activeItems_.empty()) {
            zone_ = FocusZone::Grid;
        }
        return;
    }

    // -----------------------------------------------------------------
    // LIVE TV / DEPORTES CATEGORY PILLS
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::LiveCategories) {
        int n = static_cast<int>(liveCats_.size());
        if (isBack || isUp) {
            topNavIdx_ = static_cast<int>(activeTab_);
            zone_ = FocusZone::TopNav;
        } else if (isLeft && liveCatIdx_ > 0) {
            --liveCatIdx_;
            if (liveCatIdx_ < liveCatScroll_) liveCatScroll_ = liveCatIdx_;
        } else if (isRight && liveCatIdx_ + 1 < n) {
            ++liveCatIdx_;
            if (liveCatIdx_ >= liveCatScroll_ + 6) liveCatScroll_ = liveCatIdx_ - 5;
        } else if (isOk && n > 0) {
            loadLiveChannels(liveCatIdx_);
        } else if (isDown && !liveChannels_.empty()) {
            zone_ = FocusZone::LiveChannels;
        }
        return;
    }

    // -----------------------------------------------------------------
    // LIVE TV / DEPORTES 3x3 CHANNEL GRID
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::LiveChannels) {
        int n = static_cast<int>(liveChannels_.size());
        if (isBack) {
            topNavIdx_ = static_cast<int>(activeTab_);
            zone_ = FocusZone::TopNav;
            return;
        }
        if (n == 0) {
            if (isUp) zone_ = FocusZone::LiveCategories;
            return;
        }
        if (isLeft && liveChIdx_ % GRID_COLS > 0) --liveChIdx_;
        else if (isRight && liveChIdx_ % GRID_COLS < GRID_COLS - 1 && liveChIdx_ + 1 < n) ++liveChIdx_;
        else if (isUp) {
            if (liveChIdx_ >= GRID_COLS) liveChIdx_ -= GRID_COLS;
            else zone_ = FocusZone::LiveCategories;
        } else if (isDown) {
            if (liveChIdx_ + GRID_COLS < n) liveChIdx_ += GRID_COLS;
            else if (liveChIdx_ / GRID_COLS < (n - 1) / GRID_COLS) liveChIdx_ = n - 1;
        } else if (isOk) {
            startLiveChannel(liveChIdx_, false);
        }

        int curRow = liveChIdx_ / GRID_COLS;
        if (curRow < liveScrollRow_) liveScrollRow_ = curRow;
        if (curRow >= liveScrollRow_ + GRID_ROWS_VIS) liveScrollRow_ = curRow - GRID_ROWS_VIS + 1;
        return;
    }

    // -----------------------------------------------------------------
    // MOVIES / MY LIST / HISTORY 3x3 GRID
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::Grid) {
        int n = static_cast<int>(activeItems_.size());
        if (isBack) {
            topNavIdx_ = static_cast<int>(activeTab_);
            zone_ = FocusZone::TopNav;
            return;
        }
        if (n == 0) {
            if (isUp) {
                if (activeTab_ == TopTab::MyList || activeTab_ == TopTab::History) {
                    topNavIdx_ = static_cast<int>(activeTab_);
                    zone_ = FocusZone::TopNav;
                } else {
                    zone_ = FocusZone::MovieFilters;
                }
            }
            return;
        }
        if (isLeft && gridIdx_ % GRID_COLS > 0) --gridIdx_;
        else if (isRight && gridIdx_ % GRID_COLS < GRID_COLS - 1 && gridIdx_ + 1 < n) ++gridIdx_;
        else if (isUp) {
            if (gridIdx_ >= GRID_COLS) gridIdx_ -= GRID_COLS;
            else if (activeTab_ == TopTab::MyList || activeTab_ == TopTab::History) {
                topNavIdx_ = static_cast<int>(activeTab_);
                zone_ = FocusZone::TopNav;
            } else {
                zone_ = FocusZone::MovieFilters;
            }
        } else if (isDown) {
            if (gridIdx_ + GRID_COLS < n) {
                gridIdx_ += GRID_COLS;
            } else if (gridIdx_ / GRID_COLS < (n - 1) / GRID_COLS) {
                gridIdx_ = n - 1;
            } else if (activeTab_ == TopTab::Movies && autoMoreCooldown_ <= 0.0f) {
                autoMoreCooldown_ = 4.0f;
                requestLoadMore();
            }
        } else if (isOk) {
            openDetail(activeItems_[gridIdx_]);
        }

        int curRow = gridIdx_ / GRID_COLS;
        if (curRow < scrollRow_) scrollRow_ = curRow;
        if (curRow >= scrollRow_ + GRID_ROWS_VIS) scrollRow_ = curRow - GRID_ROWS_VIS + 1;
        return;
    }

    // -----------------------------------------------------------------
    // SEARCH KEYBOARD & RESULTS
    // -----------------------------------------------------------------
    if (zone_ == FocusZone::SearchKeyboard) {
        if (isBack && sym != SDLK_BACKSPACE) {
            topNavIdx_ = static_cast<int>(TopTab::Search);
            zone_ = FocusZone::TopNav;
            return;
        }
        if (sym == SDLK_BACKSPACE) {
            if (!searchQuery_.empty()) {
                while (!searchQuery_.empty() && (static_cast<unsigned char>(searchQuery_.back()) & 0xC0) == 0x80) {
                    searchQuery_.pop_back();
                }
                if (!searchQuery_.empty()) searchQuery_.pop_back();
                triggerSearch(searchQuery_);
            } else {
                topNavIdx_ = static_cast<int>(TopTab::Search);
                zone_ = FocusZone::TopNav;
            }
            return;
        }
        if (isUp) {
            if (kbRow_ > 0) --kbRow_;
            else { topNavIdx_ = static_cast<int>(TopTab::Search); zone_ = FocusZone::TopNav; }
        } else if (isDown && kbRow_ + 1 < KB_ROWS) {
            ++kbRow_;
        } else if (isLeft && kbCol_ > 0) {
            --kbCol_;
        } else if (isRight) {
            if (kbCol_ + 1 < KB_COLS) ++kbCol_;
            else if (!searchResults_.empty()) zone_ = FocusZone::SearchResults;
        } else if (isOk) {
            activateSearchKey(kbRow_, kbCol_);
        }
        return;
    }

    if (zone_ == FocusZone::SearchResults) {
        int n = static_cast<int>(searchResults_.size());
        if (isBack) { zone_ = FocusZone::SearchKeyboard; return; }
        if (n == 0) { if (isLeft) zone_ = FocusZone::SearchKeyboard; return; }
        if (isLeft) {
            if (searchResultIdx_ % 3 == 0) zone_ = FocusZone::SearchKeyboard;
            else --searchResultIdx_;
        } else if (isRight && searchResultIdx_ % 3 < 2 && searchResultIdx_ + 1 < n) {
            ++searchResultIdx_;
        } else if (isUp) {
            if (searchResultIdx_ >= 3) searchResultIdx_ -= 3;
            else { topNavIdx_ = static_cast<int>(TopTab::Search); zone_ = FocusZone::TopNav; }
        } else if (isDown) {
            if (searchResultIdx_ + 3 < n) searchResultIdx_ += 3;
            else if (searchResultIdx_ / 3 < (n - 1) / 3) searchResultIdx_ = n - 1;
        } else if (isOk) {
            openDetail(searchResults_[searchResultIdx_]);
        }
        int sr = searchResultIdx_ / 3;
        if (sr < searchScrollRow_) searchScrollRow_ = sr;
        if (sr >= searchScrollRow_ + 3) searchScrollRow_ = sr - 2;
    }
}

// =====================================================================
// Update Loop
// =====================================================================
void AppUI::update(float dt) {
    cursorBlink_ += dt;
    focusPulse_ += dt;
    if (toastTimer_ > 0.0f) toastTimer_ -= dt;
    if (autoMoreCooldown_ > 0.0f) autoMoreCooldown_ -= dt;
    if (osdTimer_ > 0.0f) osdTimer_ -= dt;
    if (backExitTimer_ > 0.0f) backExitTimer_ -= dt;

    // Reset smooth focus scale animation when focus target changes
    int fk = static_cast<int>(zone_) * 10000 + homeRowIdx_ * 200 + homeColIdx_ +
             gridIdx_ * 3 + liveChIdx_ * 5 + heroBtnIdx_ * 7 + detailBtnIdx_ * 11;
    if (fk != lastFocusKey_) {
        lastFocusKey_ = fk;
        cardFocusLerp_ = 0.0f;
    }
    cardFocusLerp_ += (1.0f - cardFocusLerp_) * std::min(1.0f, dt * 14.0f);

    if (scrubPending_) {
        scrubTimer_ -= dt;
        if (scrubTimer_ <= 0.0f) {
            scrubPending_ = false;
            double tgt = scrubTargetSec_;
            if (currentPlaySmooth_) {
                std::lock_guard<std::mutex> lk(dataMu_);
                relayPhase_ = "connecting";
                relayDetail_ = "Cargando video...";
                relayElapsedMs_ = 0;
                relayPollTimer_ = 0.25f;
            }
            player_.seekTo(tgt);
            osdTimer_ = 4.0f;
        }
    }

    if (zapPending_) {
        zapTimer_ -= dt;
        if (zapTimer_ <= 0.0f) {
            zapPending_ = false;
            int idx = zapPendingIdx_;
            zapPendingIdx_ = -1;
            if (idx >= 0 && idx < static_cast<int>(liveChannels_.size())) {
                startLiveChannel(idx, false);
            }
        }
    }

    if (showDebugger_) {
        pingCooldown_ -= dt;
        if (pingCooldown_ <= 0.0f) {
            pingCooldown_ = 8.0f;
            refreshServicePing();
        }
    }

    fpsAccum_ += dt;
    ++fpsFrames_;
    if (fpsAccum_ >= 0.5f) {
        fpsValue_ = static_cast<float>(fpsFrames_) / fpsAccum_;
        fpsAccum_ = 0.0f;
        fpsFrames_ = 0;
    }

    if (zone_ == FocusZone::Player) {
        player_.pollBus();
        if (!currentPlayIsLive_ && currentPlaySmooth_ && !resolvingStream_ && resolveError_.empty()) {
            bool needPoll = false;
            bool triggerAutoRetry = false;
            int retryNum = 0;
            {
                std::lock_guard<std::mutex> lk(dataMu_);
                if (relayPhase_ == "streaming") {
                    relayAutoRetries_ = 0;
                    relayAutoRetryTimer_ = 0.0f;
                } else if (relayPhase_ == "failed") {
                    if (relayAutoRetries_ < 4) {
                        if (relayAutoRetryTimer_ <= 0.0f) {
                            relayAutoRetryTimer_ = 2.5f;
                        } else {
                            relayAutoRetryTimer_ -= dt;
                            if (relayAutoRetryTimer_ <= 0.0f) {
                                ++relayAutoRetries_;
                                retryNum = relayAutoRetries_;
                                relayPhase_ = "retrying";
                                relayDetail_ = "Reintentando conexión automáticamente (" +
                                               std::to_string(retryNum) + "/4)...";
                                relayElapsedMs_ = 0;
                                relayPollTimer_ = 0.4f;
                                triggerAutoRetry = true;
                            }
                        }
                    }
                } else {
                    relayPollTimer_ -= dt;
                    if (relayPollTimer_ <= 0.0f) {
                        relayPollTimer_ = 0.7f;
                        needPoll = true;
                    }
                }
            }
            if (needPoll) pollRelayStatusAsync();
            if (triggerAutoRetry) {
                PlayerStats ps = player_.getStats();
                AX_WARN("Relay failed -> auto-retrying (%d/4) at %.0fs", retryNum, ps.posSec);
                player_.seekTo(ps.posSec);
            }
        }
        if (!currentPlayIsLive_ && !currentVodItem_.id.empty()) {
            historySaveTimer_ -= dt;
            if (historySaveTimer_ <= 0.0f) {
                historySaveTimer_ = 10.0f;
                PlayerStats ps = player_.getStats();
                if (ps.active && ps.posSec > 5.0) {
                    history_.record(currentVodItem_, ps.posSec, ps.durSec);
                }
            }
        }
    }

    bool needRebuild = false;
    bool needLiveHomeRefresh = false;
    bool startPlayNow = false;
    PendingPlay playReq;
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        if (poolDirty_) { poolDirty_ = false; needRebuild = true; }
        if (searchDirty_) {
            searchDirty_ = false;
            searchResults_ = std::move(pendingSearchResults_);
            searchResultIdx_ = 0;
            searchScrollRow_ = 0;
        }
        if (detailDirty_) {
            detailDirty_ = false;
            detailItem_ = std::move(pendingDetailItem_);
        }
        if (liveCatsDirty_) {
            liveCatsDirty_ = false;
            liveCats_ = std::move(pendingLiveCats_);
            liveCatsLoaded_ = true;
            liveCatIdx_ = 0;
            liveCatScroll_ = 0;
            if (pendingSportsSelect_) {
                pendingSportsSelect_ = false;
                // Find Deportes category on main thread after unlocking
                needLiveHomeRefresh = true;
            }
        }
        if (liveChDirty_) {
            liveChDirty_ = false;
            liveChannels_ = std::move(pendingLiveChannels_);
            liveChIdx_ = 0;
            liveScrollRow_ = 0;
            liveScrollLerp_ = 0.0f;
            needLiveHomeRefresh = true;
            if (zone_ == FocusZone::LiveCategories && !liveChannels_.empty()) {
                zone_ = FocusZone::LiveChannels;
            }
        }
        if (playerDirty_) {
            playerDirty_ = false;
            playReq = std::move(pendingPlay_);
            startPlayNow = true;
        }
    }

    if (needRebuild) {
        rebuildHomeRows();
        rebuildActiveItems();
        if (!autoLiveTriggered_) {
            autoLiveTriggered_ = true;
            ensureLiveLoaded();
        }
        if (!updateAutoChecked_) {
            updateAutoChecked_ = true;
            triggerCheckUpdate(true);
        }
    }
    {
        bool showUpdToast = false;
        std::string upVer;
        bool needUpdPoll = false;
        {
            std::lock_guard<std::mutex> lk(dataMu_);
            if (updateToastPending_) {
                updateToastPending_ = false;
                showUpdToast = true;
                upVer = updateInfo_.latestVersion;
            }
            if (updateApplying_) {
                updatePollTimer_ -= dt;
                if (updatePollTimer_ <= 0.0f) {
                    updatePollTimer_ = 0.8f;
                    needUpdPoll = true;
                }
            }
        }
        if (showUpdToast) {
            showToast("Nueva versión v" + upVer + " en GitHub — Pulsa ROJO para actualizar", 5.0f);
        }
        if (needUpdPoll) {
            pollUpdateProgressAsync();
        }
    }
    if (needLiveHomeRefresh) {
        if (activeTab_ == TopTab::Sports && liveCatsLoaded_) {
            selectSportsLiveCategory();
        }
        rebuildHomeRows();
    }

    if (startPlayNow && zone_ == FocusZone::Player) {
        resolvingStream_ = false;
        if (!playReq.error.empty()) {
            resolveError_ = playReq.error;
            AX_ERR("Stream resolve error: %s", resolveError_.c_str());
            osdTimer_ = 8.0f;
        } else {
            resolveError_.clear();
            AX_OK("Starting playback: %s -> %s", playReq.title.c_str(), playReq.url.c_str());
            currentAudioTracks_ = playReq.audioTracks;
            if (!player_.play(playReq.url, playReq.title, playReq.isLive, playReq.isSmooth,
                              playReq.startPosSec, playReq.durationSec, playReq.audioTrack)) {
                resolveError_ = "No se pudo iniciar el reproductor hardware LG";
            }
            osdTimer_ = 5.0f;
        }
    }

    // Smooth scrolling lerps
    float hTarget = (zone_ == FocusZone::HomeHero || zone_ == FocusZone::TopNav) ? 0.0f : homeScrollY_;
    homeScrollLerp_ += (hTarget - homeScrollLerp_) * std::min(1.0f, dt * 10.0f);
    if (std::fabs(hTarget - homeScrollLerp_) < 0.5f) homeScrollLerp_ = hTarget;

    for (auto& hr : homeRows_) {
        float rt = static_cast<float>(hr.scrollIdx);
        hr.scrollLerp += (rt - hr.scrollLerp) * std::min(1.0f, dt * 12.0f);
        if (std::fabs(rt - hr.scrollLerp) < 0.004f) hr.scrollLerp = rt;
    }

    float gTarget = static_cast<float>(scrollRow_);
    scrollRowLerp_ += (gTarget - scrollRowLerp_) * std::min(1.0f, dt * 12.0f);
    if (std::fabs(gTarget - scrollRowLerp_) < 0.005f) scrollRowLerp_ = gTarget;

    float lTarget = static_cast<float>(liveScrollRow_);
    liveScrollLerp_ += (lTarget - liveScrollLerp_) * std::min(1.0f, dt * 12.0f);
    if (std::fabs(lTarget - liveScrollLerp_) < 0.005f) liveScrollLerp_ = lTarget;

    prefetchVisiblePosters();
}

// =====================================================================
// Main Render Entry
// =====================================================================
void AppUI::render(SDL_Renderer* r) {
    hitBoxes_.clear();
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    if (zone_ == FocusZone::Player) {
        renderPlayer(r);
        if (showDebugger_) renderDebugger(r);
        if (toastTimer_ > 0.0f && !toastMsg_.empty()) renderToast(r);
        return;
    }

    fillRect(r, 0, 0, 1920, 1080, COL_BG);
    posters_.pumpUploads(r, 2);

    switch (activeTab_) {
        case TopTab::Home:
            renderHome(r);
            break;
        case TopTab::Live:
        case TopTab::Sports:
            renderLiveTv(r);
            break;
        case TopTab::Movies:
            renderMovies(r);
            break;
        case TopTab::History:
            renderHistory(r);
            break;
        case TopTab::MyList:
            renderMyList(r);
            break;
        case TopTab::Search:
            renderSearch(r);
            break;
        default:
            renderHome(r);
            break;
    }

    // Floating Top Navigation Bar always on top of hero artwork
    renderTopNav(r);

    if (zone_ == FocusZone::Detail) renderDetail(r);
    if (zone_ == FocusZone::UpdateModal) renderUpdateModal(r);
    if (showDebugger_) renderDebugger(r);
    if (toastTimer_ > 0.0f && !toastMsg_.empty()) renderToast(r);
}

// =====================================================================
// Floating Top Pill Navigation Bar (Apple TV Dark Glass)
// =====================================================================
void AppUI::renderTopNav(SDL_Renderer* r) {
    // Subtle top ambient scrim for contrast over full-bleed hero
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < 6; ++i) {
        uint8_t a = static_cast<uint8_t>((6 - i) * 26);
        fillRect(r, 0, i * 24, 1920, 25, { 9, 12, 18, a });
    }

    // LEFT: Cyan AX logo badge + ALANNAXUPER TV
    int lx = SAFE_X;
    int ly = NAV_Y + 6;
    fillRoundedRect(r, lx, ly, 48, 48, 14, COL_CYAN);
    fontBold_.drawText(r, "AX", lx + 24, ly + 11, 22, COL_DARK_TEXT, 0, true);
    int wBrand = fontBold_.drawText(r, "ALANNAXUPER", lx + 62, NAV_Y + 14, 24, COL_TEXT);
    fontBold_.drawText(r, "TV", lx + 62 + wBrand + 7, NAV_Y + 14, 24, COL_CYAN);

    // CENTER: Translucent pill with 7 tabs
    constexpr int tabCount = static_cast<int>(TopTab::Count);
    int tabWs[tabCount];
    int totalPillW = 16;
    for (int i = 0; i < tabCount; ++i) {
        tabWs[i] = fontBold_.measureWidth(TOP_TAB_LABELS[i], 19) + 30;
        totalPillW += tabWs[i] + 4;
    }
    totalPillW += 4;
    int pillX = (1920 - totalPillW) / 2 + 16;
    fillGlassPanel(r, pillX, NAV_Y, totalPillW, NAV_H, 30, COL_GLASS_NAV, COL_GLASS_BDR);

    int tx = pillX + 8;
    for (int i = 0; i < tabCount; ++i) {
        bool isAct = (static_cast<int>(activeTab_) == i);
        bool isFoc = (zone_ == FocusZone::TopNav && topNavIdx_ == i);
        if (isFoc) {
            fillRoundedRect(r, tx, NAV_Y + 7, tabWs[i], NAV_H - 14, 23, COL_WHITE);
            drawRoundedBorder(r, tx - 2, NAV_Y + 5, tabWs[i] + 4, NAV_H - 10, 25, 2, COL_CYAN);
        } else if (isAct) {
            fillRoundedRect(r, tx, NAV_Y + 7, tabWs[i], NAV_H - 14, 23, COL_CYAN_SOFT);
            drawRoundedBorder(r, tx, NAV_Y + 7, tabWs[i], NAV_H - 14, 23, 1, COL_CYAN_MID);
        }
        SDL_Color fg = isFoc ? COL_DARK_TEXT : (isAct ? COL_CYAN : COL_TEXT_SOFT);
        fontBold_.drawText(r, TOP_TAB_LABELS[i], tx + tabWs[i] / 2, NAV_Y + 18, 19, fg, 0, true);
        addHit(tx, NAV_Y + 4, tabWs[i], NAV_H - 8, HitKind::Tab, i);
        tx += tabWs[i] + 4;
    }

    // RIGHT: Clock + Service dot + Alanna profile / OTA Update pill
    bool conn = false;
    bool hasUpd = false;
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        conn = apiStatus_.connected && apiStatus_.sessionReady;
        hasUpd = updateInfo_.updateAvailable;
    }
    int rx = 1920 - SAFE_X;
    int profW = 148;
    int profX = rx - profW;
    fillGlassPanel(r, profX, NAV_Y + 4, profW, NAV_H - 8, 26, COL_GLASS_NAV, hasUpd ? COL_CYAN : COL_GLASS_BDR);
    fillRoundedRect(r, profX + 8, NAV_Y + 10, 40, 40, 20, hasUpd ? COL_GOLD : COL_CYAN_MID);
    fontBold_.drawText(r, hasUpd ? "↑" : "A", profX + 28, NAV_Y + 18, 20, COL_DARK_TEXT, 0, true);
    fontBold_.drawText(r, hasUpd ? "Act." : "Alanna", profX + 58, NAV_Y + 18, 19, hasUpd ? COL_GOLD : COL_TEXT);
    addHit(profX, NAV_Y + 4, profW, NAV_H - 8, HitKind::UpdateOpen);

    // Service / Wi-Fi indicator dot
    int dotX = profX - 30;
    fillRoundedRect(r, dotX, NAV_Y + 23, 14, 14, 7, conn ? COL_OK : COL_WARN);
    drawRoundedBorder(r, dotX - 3, NAV_Y + 20, 20, 20, 10, 1, conn ? SDL_Color{48,209,88,90} : SDL_Color{255,214,10,90});

    // Live clock HH:MM
    std::string clk = currentClockText();
    int clkW = fontBold_.measureWidth(clk, 22);
    fontBold_.drawText(r, clk, dotX - 18 - clkW, NAV_Y + 17, 22, COL_TEXT_SOFT);
}

// =====================================================================
// HOME DASHBOARD (Hero Banner + Horizontal Carousels)
// =====================================================================
void AppUI::renderHome(SDL_Renderer* r) {
    int sy = static_cast<int>(homeScrollLerp_);

    // 1. FULL-BLEED HERO BANNER
    int heroY = -sy;
    if (heroY + HERO_H > 0) {
        if (hasHero_) {
            const std::string& hUrl = !heroItem_.backdropUrl.empty() ? heroItem_.backdropUrl : heroItem_.posterUrl;
            SDL_Texture* hTex = posters_.get(hUrl);
            if (hTex) {
                drawImageCover(r, hTex, 0, heroY, 1920, HERO_H);
            } else {
                fillRect(r, 0, heroY, 1920, HERO_H, { 14, 22, 38, 255 });
            }
        } else {
            fillRect(r, 0, heroY, 1920, HERO_H, { 14, 22, 38, 255 });
        }

        // Smooth Apple TV left & bottom cinematic gradients
        drawLeftGradient(r, 0, heroY, 1220, HERO_H);
        drawBottomGradient(r, 0, heroY + HERO_H - 280, 1920, 280, 255);

        int hx = SAFE_X;
        int hy = heroY + 168;

        if (!hasHero_) {
            bool loading = false;
            {
                std::lock_guard<std::mutex> lk(dataMu_);
                loading = loadingInitial_;
            }
            fontBold_.drawText(r, loading ? "Cargando AlannaXuper..." : "Bienvenido a AlannaXuper TV",
                               hx, hy + 40, 48, COL_TEXT);
            fontReg_.drawText(r, "Conectando al catálogo de películas y televisión en vivo...",
                              hx, hy + 110, 22, COL_TEXT_MUTED);
        } else {
            // Status badge pill (REAL metadata only!)
            std::string badge = "DESTACADO";
            if (!heroItem_.year.empty()) badge += "  •  " + heroItem_.year;
            if (heroItem_.score > 0.0) {
                char sb[24];
                snprintf(sb, sizeof(sb), "  •  ★ %.1f", heroItem_.score);
                badge += sb;
            }
            std::string durStr = formatDurationLabel(heroItem_.durationSec);
            if (!durStr.empty()) badge += "  •  " + durStr;
            int bw = fontBold_.measureWidth(badge, 17) + 34;
            fillGlassPanel(r, hx, hy, bw, 36, 18, { 0, 229, 255, 34 }, { 0, 229, 255, 130 });
            fontBold_.drawText(r, badge, hx + 17, hy + 8, 17, COL_CYAN);

            // Title (48px)
            fontBold_.drawText(r, heroItem_.title, hx, hy + 50, 48, COL_TEXT, 1080);

            // Genres line
            if (!heroItem_.genres.empty()) {
                fontBold_.drawText(r, heroItem_.genres, hx, hy + 114, 21, COL_TEXT_SOFT, 960);
            }

            // 2-line synopsis
            std::string syn = !heroItem_.overview.empty()
                ? heroItem_.overview
                : "Disfruta de reproducción nativa por hardware en tu televisor LG webOS.";
            fontReg_.drawWrapped(r, syn, hx, hy + 150, 21, COL_TEXT_MUTED, 860, 30, 2);

            // CTA Pills: Reproducir (solid white) + Mi Lista (glass)
            int by = hy + 234;
            double rpos = history_.getResumePos(heroItem_.id);
            std::string playLbl = (rpos > 15.0)
                ? ("▶  Continuar (" + formatTimeSec(rpos) + ")")
                : "▶  Reproducir";
            bool inList = watchlist_.contains(heroItem_.id);
            std::string listLbl = inList ? "✓  En Mi Lista" : "+  Mi Lista";

            int w0 = fontBold_.measureWidth(playLbl, 21) + 64;
            int w1 = fontBold_.measureWidth(listLbl, 21) + 56;
            bool foc0 = (zone_ == FocusZone::HomeHero && heroBtnIdx_ == 0);
            bool foc1 = (zone_ == FocusZone::HomeHero && heroBtnIdx_ == 1);

            // Button 0: Solid White
            fillRoundedRect(r, hx, by, w0, 58, 29, COL_WHITE);
            if (foc0) {
                drawRoundedBorder(r, hx - 4, by - 4, w0 + 8, 66, 33, 3, COL_CYAN);
            }
            fontBold_.drawText(r, playLbl, hx + w0 / 2, by + 16, 21, COL_DARK_TEXT, 0, true);
            addHit(hx, by, w0, 58, HitKind::HeroPlay);

            // Button 1: Translucent Glass
            int bx1 = hx + w0 + 20;
            SDL_Color lbg = foc1 ? COL_WHITE : (inList ? SDL_Color{0, 180, 216, 60} : COL_GLASS_PILL);
            SDL_Color lfg = foc1 ? COL_DARK_TEXT : (inList ? COL_CYAN : COL_TEXT);
            fillGlassPanel(r, bx1, by, w1, 58, 29, lbg, foc1 ? COL_CYAN : COL_GLASS_BDR_H);
            if (foc1) {
                drawRoundedBorder(r, bx1 - 4, by - 4, w1 + 8, 66, 33, 3, COL_CYAN);
            }
            fontBold_.drawText(r, listLbl, bx1 + w1 / 2, by + 16, 21, lfg, 0, true);
            addHit(bx1, by, w1, 58, HitKind::HeroList);
        }
    }

    // 2. HORIZONTAL CAROUSELS
    for (int rIdx = 0; rIdx < static_cast<int>(homeRows_.size()); ++rIdx) {
        const HomeRow& row = homeRows_[rIdx];
        int ry = HOME_START_Y + rIdx * HROW_STEP - sy;
        if (ry + HROW_STEP < 0 || ry > 1080) continue;

        // Row header
        bool rowActive = (zone_ == FocusZone::HomeRows && homeRowIdx_ == rIdx);
        fontBold_.drawText(r, row.title, SAFE_X, ry, 24, rowActive ? COL_CYAN : COL_TEXT);
        if (!row.subtitle.empty()) {
            int tw = fontBold_.measureWidth(row.title, 24);
            fontReg_.drawText(r, row.subtitle, SAFE_X + tw + 18, ry + 5, 18, COL_TEXT_MUTED);
        }

        int cy0 = ry + 42;
        if (row.isLive && row.channels.empty()) {
            fillGlassPanel(r, SAFE_X, cy0, 520, HCARD_H, 18, COL_GLASS_CARD, COL_GLASS_BDR);
            fontBold_.drawText(r, liveLoading_ ? "Cargando canales en vivo..." : "Pulsa VERDE para recargar canales",
                               SAFE_X + 260, cy0 + HCARD_H / 2 - 12, 20, COL_TEXT_MUTED, 460, true);
            continue;
        }

        int count = row.isLive ? static_cast<int>(row.channels.size()) : static_cast<int>(row.movies.size());
        int cStart = std::max(0, static_cast<int>(std::floor(row.scrollLerp)) - 1);
        int cEnd = std::min(count, cStart + 7);

        for (int c = cStart; c < cEnd; ++c) {
            bool foc = (zone_ == FocusZone::HomeRows && homeRowIdx_ == rIdx && homeColIdx_ == c);
            int baseX = SAFE_X + static_cast<int>((c - row.scrollLerp) * (HCARD_W + HCARD_GX));
            if (baseX + HCARD_W < 0 || baseX > 1920) continue;

            float scale = foc ? (1.0f + 0.05f * cardFocusLerp_) : 1.0f;
            int dw = static_cast<int>(HCARD_W * scale);
            int dh = static_cast<int>(HCARD_H * scale);
            int dx = baseX - (dw - HCARD_W) / 2;
            int dy = cy0 - (dh - HCARD_H) / 2;

            fillRoundedRect(r, dx, dy, dw, dh, 18, COL_GLASS_CARD);

            if (row.isLive) {
                const auto& ch = row.channels[c];
                if (!ch.logo.empty()) {
                    SDL_Texture* tex = posters_.get(ch.logo);
                    if (tex) drawImageContain(r, tex, dx + 56, dy + 28, dw - 112, dh - 92);
                    else fontBold_.drawText(r, ch.name, dx + dw / 2, dy + dh / 2 - 22, 20, COL_TEXT_MUTED, dw - 40, true);
                } else {
                    fontBold_.drawText(r, ch.name, dx + dw / 2, dy + dh / 2 - 22, 20, COL_TEXT_MUTED, dw - 40, true);
                }
                drawBottomGradient(r, dx, dy + dh - 76, dw, 76, 225);
                roundImageCorners(r, dx, dy, dw, dh, 18, COL_BG);

                // #index pill
                char nb[16];
                snprintf(nb, sizeof(nb), "#%d", ch.index);
                fillRoundedRect(r, dx + 12, dy + 12, 56, 26, 13, COL_BADGE_BG);
                fontBold_.drawText(r, nb, dx + 40, dy + 16, 14, COL_TEXT, 0, true);

                // Red EN VIVO badge (exclusively here!)
                fillRoundedRect(r, dx + dw - 96, dy + 12, 84, 26, 13, COL_LIVE_RED);
                fontBold_.drawText(r, "EN VIVO", dx + dw - 54, dy + 16, 13, COL_WHITE, 0, true);

                fontBold_.drawText(r, ch.name, dx + 16, dy + dh - 40, 18, COL_TEXT, dw - 32);
                // Thin cyan bottom live bar
                fillRoundedRect(r, dx + 16, dy + dh - 12, dw - 32, 4, 2, { 255, 255, 255, 40 });
                fillRoundedRect(r, dx + 16, dy + dh - 12, (dw - 32) * 3 / 5, 4, 2, COL_CYAN);
            } else {
                const auto& m = row.movies[c];
                const std::string& imgUrl = !m.backdropUrl.empty() ? m.backdropUrl : m.posterUrl;
                SDL_Texture* tex = posters_.get(imgUrl);
                if (tex) drawImageCover(r, tex, dx, dy, dw, dh);
                else fontBold_.drawText(r, m.title, dx + dw / 2, dy + dh / 2 - 12, 18, COL_TEXT_MUTED, dw - 32, true);

                drawBottomGradient(r, dx, dy + dh - 84, dw, 84, 235);
                roundImageCorners(r, dx, dy, dw, dh, 18, COL_BG);

                if (!m.year.empty()) {
                    fillRoundedRect(r, dx + 12, dy + 12, 58, 26, 13, COL_BADGE_BG);
                    fontBold_.drawText(r, m.year, dx + 41, dy + 16, 14, COL_TEXT, 0, true);
                }
                if (m.score > 0.0) {
                    char sb[16];
                    snprintf(sb, sizeof(sb), "%.1f", m.score);
                    fillRoundedRect(r, dx + dw - 58, dy + 12, 46, 26, 13, COL_BADGE_BG);
                    fontBold_.drawText(r, sb, dx + dw - 35, dy + 16, 14, COL_GOLD, 0, true);
                }
                if (watchlist_.contains(m.id)) {
                    fillRoundedRect(r, dx + 78, dy + 12, 26, 26, 13, COL_CYAN_MID);
                    fontBold_.drawText(r, "✓", dx + 91, dy + 15, 14, COL_DARK_TEXT, 0, true);
                }

                fontBold_.drawText(r, m.title, dx + 16, dy + dh - 40, 18, COL_TEXT, dw - 32);

                double rpos = history_.getResumePos(m.id);
                if (rpos > 10.0) {
                    fillRoundedRect(r, dx + 16, dy + dh - 12, dw - 32, 4, 2, { 255, 255, 255, 48 });
                    double pFrac = (m.durationSec > 1.0) ? std::min(1.0, rpos / m.durationSec) : 0.35;
                    fillRoundedRect(r, dx + 16, dy + dh - 12, std::max(10, static_cast<int>((dw - 32) * pFrac)), 4, 2, COL_CYAN);
                }
            }

            if (foc) {
                drawRoundedBorder(r, dx - 5, dy - 5, dw + 10, dh + 10, 22, 2, COL_CYAN_HALO);
                drawRoundedBorder(r, dx - 3, dy - 3, dw + 6, dh + 6, 20, 3, COL_CYAN);
            } else {
                drawRoundedBorder(r, dx, dy, dw, dh, 18, 1, COL_GLASS_BDR);
            }

            if (dx + dw > 0 && dx < 1920) {
                addHit(dx, dy, dw, dh, HitKind::HomeCard, rIdx, c);
            }
        }
    }
}

// =====================================================================
// PELÍCULAS TAB (Genre Filter Pills + Sort Pill + 3x3 Grid)
// =====================================================================
void AppUI::renderMovies(SDL_Renderer* r) {
    int x = SAFE_X;
    for (int i = movieCatScroll_; i < static_cast<int>(movieCats_.size()) && i < movieCatScroll_ + 7; ++i) {
        const auto& c = movieCats_[i];
        bool isAct = (i == movieCatIdx_);
        bool isFoc = (zone_ == FocusZone::MovieFilters && i == movieCatIdx_);
        int w = fontBold_.measureWidth(c.label, 19) + 38;
        if (x + w > 1580) break;

        SDL_Color bg = isFoc ? COL_WHITE : (isAct ? COL_CYAN_SOFT : COL_GLASS_PILL);
        SDL_Color fg = isFoc ? COL_DARK_TEXT : (isAct ? COL_CYAN : COL_TEXT_SOFT);
        SDL_Color bdr = isFoc ? COL_CYAN : (isAct ? COL_CYAN_MID : COL_GLASS_BDR);
        fillGlassPanel(r, x, FILTER_Y, w, 46, 23, bg, bdr);
        if (isFoc) drawRoundedBorder(r, x - 2, FILTER_Y - 2, w + 4, 50, 25, 2, COL_CYAN);
        fontBold_.drawText(r, c.label, x + w / 2, FILTER_Y + 12, 19, fg, 0, true);
        addHit(x, FILTER_Y, w, 46, HitKind::MovieFilter, i);
        x += w + 12;
    }

    // Sort pill (right-aligned)
    std::string sortTxt = std::string("Orden: ") + sortModeLabel(sortMode_);
    int sw = fontBold_.measureWidth(sortTxt, 18) + 40;
    int sx = 1920 - SAFE_X - sw;
    fillGlassPanel(r, sx, FILTER_Y, sw, 46, 23, COL_GLASS_PILL, COL_GLASS_BDR_H);
    fontBold_.drawText(r, sortTxt, sx + sw / 2, FILTER_Y + 12, 18, COL_TEXT, 0, true);
    addHit(sx, FILTER_Y, sw, 46, HitKind::SortPill);

    renderGrid(r, GRID_Y, GRID_CARD_H, GRID_GY);
}

// =====================================================================
// HISTORIAL TAB (Seguir viendo movies 3x3 Grid)
// =====================================================================
void AppUI::renderHistory(SDL_Renderer* r) {
    char b0[80];
    snprintf(b0, sizeof(b0), "Historial • Seguir viendo (%zu)", history_.count());
    int w = fontBold_.measureWidth(b0, 20) + 48;
    fillGlassPanel(r, SAFE_X, FILTER_Y, w, 46, 23, COL_CYAN_SOFT, COL_CYAN_MID);
    fontBold_.drawText(r, b0, SAFE_X + w / 2, FILTER_Y + 12, 20, COL_CYAN, 0, true);

    renderGrid(r, GRID_Y, GRID_CARD_H, GRID_GY);
}

// =====================================================================
// MI LISTA TAB (Watchlist 3x3 Grid)
// =====================================================================
void AppUI::renderMyList(SDL_Renderer* r) {
    char b0[64];
    snprintf(b0, sizeof(b0), "Mi Lista (%zu)", watchlist_.count());
    int w = fontBold_.measureWidth(b0, 20) + 48;
    fillGlassPanel(r, SAFE_X, FILTER_Y, w, 46, 23, COL_CYAN_SOFT, COL_CYAN_MID);
    fontBold_.drawText(r, b0, SAFE_X + w / 2, FILTER_Y + 12, 20, COL_CYAN, 0, true);

    renderGrid(r, GRID_Y, GRID_CARD_H, GRID_GY);
}

// =====================================================================
// SHARED 3x3 MOVIE GRID
// =====================================================================
void AppUI::renderGrid(SDL_Renderer* r, int startY, int cardH, int gapY) {
    bool isLoading = false;
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        isLoading = loadingInitial_;
    }

    if (activeItems_.empty()) {
        std::string msg;
        if (activeTab_ == TopTab::MyList) {
            msg = "Tu lista está vacía. Abre una película y pulsa '+ Mi Lista'.";
        } else if (activeTab_ == TopTab::History) {
            msg = "Aún no has visto películas. Cuando reproduzcas una aparecerá aquí para seguir viéndola.";
        } else {
            msg = isLoading
                ? "Cargando catálogo desde el televisor..."
                : "No hay películas en esta categoría. Pulsa VERDE para cargar más.";
        }
        fontBold_.drawText(r, msg, 960, 520, 24, COL_TEXT_MUTED, 0, true);
        return;
    }

    SDL_Rect clip = { 0, startY - 12, 1920, 1080 - (startY - 12) };
    SDL_RenderSetClipRect(r, &clip);

    int startRow = std::max(0, static_cast<int>(std::floor(scrollRowLerp_)));
    int endRow = startRow + GRID_ROWS_VIS + 1;

    for (int row = startRow; row <= endRow; ++row) {
        for (int col = 0; col < GRID_COLS; ++col) {
            int idx = row * GRID_COLS + col;
            if (idx >= static_cast<int>(activeItems_.size())) break;

            const auto& item = activeItems_[idx];
            int baseX = SAFE_X + col * (CARD_W + CARD_GX);
            int baseY = startY + static_cast<int>((row - scrollRowLerp_) * (cardH + gapY));
            if (baseY + cardH < startY - 16 || baseY > 1080) continue;

            bool foc = (zone_ == FocusZone::Grid && idx == gridIdx_);
            float scale = foc ? (1.0f + 0.035f * cardFocusLerp_) : 1.0f;
            int dw = static_cast<int>(CARD_W * scale);
            int dh = static_cast<int>(cardH * scale);
            int cx = baseX - (dw - CARD_W) / 2;
            int cy = baseY - (dh - cardH) / 2;

            fillRoundedRect(r, cx, cy, dw, dh, 18, COL_GLASS_CARD);

            const std::string& imgUrl = !item.backdropUrl.empty() ? item.backdropUrl : item.posterUrl;
            SDL_Texture* tex = posters_.get(imgUrl);
            if (tex) drawImageCover(r, tex, cx, cy, dw, dh);
            else fontBold_.drawText(r, item.title, cx + dw / 2, cy + dh / 2 - 14, 22, COL_TEXT_MUTED, dw - 48, true);

            drawBottomGradient(r, cx, cy + dh - 96, dw, 96, 235);
            roundImageCorners(r, cx, cy, dw, dh, 18, COL_BG);

            if (!item.year.empty()) {
                fillRoundedRect(r, cx + 14, cy + 14, 70, 30, 15, COL_BADGE_BG);
                fontBold_.drawText(r, item.year, cx + 49, cy + 18, 17, COL_TEXT, 0, true);
            }
            if (item.score > 0.0) {
                char sb[16];
                snprintf(sb, sizeof(sb), "%.1f", item.score);
                fillRoundedRect(r, cx + dw - 72, cy + 14, 58, 30, 15, COL_BADGE_BG);
                fontBold_.drawText(r, sb, cx + dw - 43, cy + 18, 17, COL_GOLD, 0, true);
            }
            if (watchlist_.contains(item.id)) {
                fillRoundedRect(r, cx + 94, cy + 14, 30, 30, 15, COL_CYAN_MID);
                fontBold_.drawText(r, "✓", cx + 109, cy + 18, 16, COL_DARK_TEXT, 0, true);
            }

            fontBold_.drawText(r, item.title, cx + 18, cy + dh - 44, 22, COL_TEXT, dw - 36);

            double rpos = history_.getResumePos(item.id);
            if (rpos > 10.0) {
                std::string rtxt = "▶ " + formatTimeSec(rpos);
                fillRoundedRect(r, cx + 14, cy + 52, 112, 28, 14, { 0, 180, 216, 230 });
                fontBold_.drawText(r, rtxt, cx + 70, cy + 57, 15, COL_DARK_TEXT, 0, true);
                fillRoundedRect(r, cx + 18, cy + dh - 14, dw - 36, 5, 3, { 255, 255, 255, 48 });
                double pFrac = (item.durationSec > 1.0) ? std::min(1.0, rpos / item.durationSec) : 0.35;
                fillRoundedRect(r, cx + 18, cy + dh - 14, std::max(12, static_cast<int>((dw - 36) * pFrac)), 5, 3, COL_CYAN);
            }

            if (foc) {
                drawRoundedBorder(r, cx - 5, cy - 5, dw + 10, dh + 10, 22, 2, COL_CYAN_HALO);
                drawRoundedBorder(r, cx - 3, cy - 3, dw + 6, dh + 6, 20, 3, COL_CYAN);
            } else {
                drawRoundedBorder(r, cx, cy, dw, dh, 18, 1, COL_GLASS_BDR);
            }

            addHit(cx, cy, dw, dh, HitKind::GridCard, idx);
        }
    }

    SDL_RenderSetClipRect(r, nullptr);

    // Subtle right-edge scrollbar
    int totalRows = (static_cast<int>(activeItems_.size()) + GRID_COLS - 1) / GRID_COLS;
    if (totalRows > GRID_ROWS_VIS) {
        int trackH = 820;
        int thumbH = std::max(40, (trackH * GRID_ROWS_VIS) / totalRows);
        int maxScroll = totalRows - GRID_ROWS_VIS;
        int thumbY = startY + static_cast<int>((scrollRowLerp_ / maxScroll) * (trackH - thumbH));
        fillRoundedRect(r, 1882, startY, 6, trackH, 3, { 255, 255, 255, 24 });
        fillRoundedRect(r, 1882, thumbY, 6, thumbH, 3, COL_CYAN);
    }
}

// =====================================================================
// TV EN VIVO & DEPORTES TAB
// =====================================================================
void AppUI::renderLiveTv(SDL_Renderer* r) {
    int x = SAFE_X;
    for (int i = liveCatScroll_; i < static_cast<int>(liveCats_.size()) && i < liveCatScroll_ + 7; ++i) {
        const auto& c = liveCats_[i];
        bool isAct = (i == liveCatIdx_);
        bool isFoc = (zone_ == FocusZone::LiveCategories && i == liveCatIdx_);
        int w = std::min(280, fontBold_.measureWidth(c.name, 19) + 40);
        if (x + w > 1920 - SAFE_X) break;

        SDL_Color bg = isFoc ? COL_WHITE : (isAct ? COL_CYAN_SOFT : COL_GLASS_PILL);
        SDL_Color fg = isFoc ? COL_DARK_TEXT : (isAct ? COL_CYAN : COL_TEXT_SOFT);
        SDL_Color bdr = isFoc ? COL_CYAN : (isAct ? COL_CYAN_MID : COL_GLASS_BDR);
        fillGlassPanel(r, x, FILTER_Y, w, 46, 23, bg, bdr);
        if (isFoc) drawRoundedBorder(r, x - 2, FILTER_Y - 2, w + 4, 50, 25, 2, COL_CYAN);
        fontBold_.drawText(r, c.name, x + w / 2, FILTER_Y + 12, 19, fg, w - 16, true);
        addHit(x, FILTER_Y, w, 46, HitKind::LiveCat, i);
        x += w + 12;
    }

    if (liveChannels_.empty()) {
        std::string msg = liveLoading_
            ? "Cargando canales de TV en vivo..."
            : (!liveError_.empty() ? liveError_ : "Sin canales en esta categoría (pulsa VERDE para recargar)");
        fontBold_.drawText(r, msg, 960, 520, 24, liveError_.empty() ? COL_TEXT_MUTED : COL_ERR, 0, true);
        return;
    }

    SDL_Rect clip = { 0, GRID_Y - 12, 1920, 1080 - (GRID_Y - 12) };
    SDL_RenderSetClipRect(r, &clip);

    int startRow = std::max(0, static_cast<int>(std::floor(liveScrollLerp_)));
    int endRow = startRow + GRID_ROWS_VIS + 1;

    for (int row = startRow; row <= endRow; ++row) {
        for (int col = 0; col < GRID_COLS; ++col) {
            int idx = row * GRID_COLS + col;
            if (idx >= static_cast<int>(liveChannels_.size())) break;

            const auto& ch = liveChannels_[idx];
            int baseX = SAFE_X + col * (CARD_W + CARD_GX);
            int baseY = GRID_Y + static_cast<int>((row - liveScrollLerp_) * (LIVE_CARD_H + GRID_GY));
            if (baseY + LIVE_CARD_H < GRID_Y - 16 || baseY > 1080) continue;

            bool foc = (zone_ == FocusZone::LiveChannels && idx == liveChIdx_);
            float scale = foc ? (1.0f + 0.035f * cardFocusLerp_) : 1.0f;
            int dw = static_cast<int>(CARD_W * scale);
            int dh = static_cast<int>(LIVE_CARD_H * scale);
            int cx = baseX - (dw - CARD_W) / 2;
            int cy = baseY - (dh - LIVE_CARD_H) / 2;

            fillRoundedRect(r, cx, cy, dw, dh, 18, COL_GLASS_CARD);

            if (!ch.logo.empty()) {
                SDL_Texture* tex = posters_.get(ch.logo);
                if (tex) drawImageContain(r, tex, cx + 68, cy + 38, dw - 136, dh - 112);
                else fontBold_.drawText(r, ch.name, cx + dw / 2, cy + 92, 24, COL_TEXT_MUTED, dw - 64, true);
            } else {
                fontBold_.drawText(r, ch.name, cx + dw / 2, cy + 92, 24, COL_TEXT_MUTED, dw - 64, true);
            }

            // Channel number badge
            char nb[16];
            snprintf(nb, sizeof(nb), "#%d", ch.index);
            fillRoundedRect(r, cx + 16, cy + 14, 68, 30, 15, COL_BADGE_BG);
            fontBold_.drawText(r, nb, cx + 50, cy + 18, 17, COL_TEXT, 0, true);

            // Red EN VIVO badge (or UHD gold)
            if (ch.uhd) {
                fillRoundedRect(r, cx + dw - 180, cy + 14, 66, 30, 15, COL_BADGE_BG);
                fontBold_.drawText(r, "UHD", cx + dw - 147, cy + 18, 15, COL_GOLD, 0, true);
            }
            fillRoundedRect(r, cx + dw - 104, cy + 14, 88, 30, 15, COL_LIVE_RED);
            fontBold_.drawText(r, "EN VIVO", cx + dw - 60, cy + 18, 15, COL_WHITE, 0, true);

            // Bottom glass bar + thin cyan live progress bar
            fillRoundedRect(r, cx + 10, cy + dh - 64, dw - 20, 54, 14, { 9, 12, 18, 224 });
            fontBold_.drawText(r, ch.name, cx + 26, cy + dh - 50, 21, COL_TEXT, dw - 52);
            fillRoundedRect(r, cx + 26, cy + dh - 20, dw - 52, 4, 2, { 255, 255, 255, 40 });
            fillRoundedRect(r, cx + 26, cy + dh - 20, (dw - 52) * 3 / 5, 4, 2, COL_CYAN);

            if (foc) {
                drawRoundedBorder(r, cx - 5, cy - 5, dw + 10, dh + 10, 22, 2, COL_CYAN_HALO);
                drawRoundedBorder(r, cx - 3, cy - 3, dw + 6, dh + 6, 20, 3, COL_CYAN);
            } else {
                drawRoundedBorder(r, cx, cy, dw, dh, 18, 1, COL_GLASS_BDR);
            }

            addHit(cx, cy, dw, dh, HitKind::LiveCard, idx);
        }
    }

    SDL_RenderSetClipRect(r, nullptr);
}

// =====================================================================
// BUSCAR TAB
// =====================================================================
void AppUI::renderSearch(SDL_Renderer* r) {
    int sx = SAFE_X;
    int sy = 138;
    fillGlassPanel(r, sx, sy, 520, 62, 18, COL_GLASS_CARD,
                   (zone_ == FocusZone::SearchKeyboard) ? COL_CYAN : COL_GLASS_BDR_H);
    if (searchQuery_.empty()) {
        fontReg_.drawText(r, "Escribe una película...", sx + 22, sy + 17, 24, COL_TEXT_MUTED);
    } else {
        bool showCur = (static_cast<int>(cursorBlink_ * 2.0f) % 2) == 0 && zone_ == FocusZone::SearchKeyboard;
        fontBold_.drawText(r, searchQuery_ + (showCur ? "|" : ""), sx + 22, sy + 17, 24, COL_TEXT, 476);
    }

    int kx0 = sx, ky0 = 222, kw = 80, kh = 70, kg = 8;
    for (int row = 0; row < KB_ROWS; ++row) {
        for (int col = 0; col < KB_COLS; ++col) {
            bool foc = (zone_ == FocusZone::SearchKeyboard && row == kbRow_ && col == kbCol_);
            int x = kx0 + col * (kw + kg);
            int y = ky0 + row * (kh + kg);
            fillGlassPanel(r, x, y, kw, kh, 16,
                           foc ? COL_WHITE : COL_GLASS_CARD,
                           foc ? COL_CYAN : COL_GLASS_BDR);
            if (foc) drawRoundedBorder(r, x - 2, y - 2, kw + 4, kh + 4, 18, 2, COL_CYAN);
            const char* lbl = KB_KEYS[row][col];
            int fsz = (std::strlen(lbl) > 2) ? 16 : 24;
            fontBold_.drawText(r, lbl, x + kw / 2, y + (kh - fsz) / 2 - 2, fsz,
                               foc ? COL_DARK_TEXT : COL_TEXT, 0, true);
            addHit(x, y, kw, kh, HitKind::SearchKey, row, col);
        }
    }

    int rx0 = 640, rw = 382, rh = 248, rg = 20;
    if (searchResults_.empty()) {
        std::string msg = searchLoading_
            ? "Buscando..."
            : (searchQuery_.empty() ? "Usa el teclado o el puntero para buscar" : "Sin resultados");
        fontBold_.drawText(r, msg, rx0 + 580, 480, 24, COL_TEXT_MUTED, 0, true);
        return;
    }

    for (int rIdx = 0; rIdx < 3; ++rIdx) {
        for (int cIdx = 0; cIdx < 3; ++cIdx) {
            int idx = (searchScrollRow_ + rIdx) * 3 + cIdx;
            if (idx >= static_cast<int>(searchResults_.size())) break;
            const auto& m = searchResults_[idx];
            int cx = rx0 + cIdx * (rw + rg);
            int cy = 138 + rIdx * (rh + rg);
            bool foc = (zone_ == FocusZone::SearchResults && idx == searchResultIdx_);

            fillRoundedRect(r, cx, cy, rw, rh, 16, COL_GLASS_CARD);
            const std::string& imgUrl = !m.backdropUrl.empty() ? m.backdropUrl : m.posterUrl;
            SDL_Texture* tex = posters_.get(imgUrl);
            if (tex) drawImageCover(r, tex, cx, cy, rw, rh);
            drawBottomGradient(r, cx, cy + rh - 80, rw, 80, 235);
            roundImageCorners(r, cx, cy, rw, rh, 16, COL_BG);
            fontBold_.drawText(r, m.title, cx + 14, cy + rh - 36, 19, COL_TEXT, rw - 28);
            if (foc) {
                drawRoundedBorder(r, cx - 3, cy - 3, rw + 6, rh + 6, 19, 3, COL_CYAN);
            } else {
                drawRoundedBorder(r, cx, cy, rw, rh, 16, 1, COL_GLASS_BDR);
            }
            addHit(cx, cy, rw, rh, HitKind::SearchCard, idx);
        }
    }
}

// =====================================================================
// DETAIL MODAL (Dark Glass + 4 Rounded Pills)
// =====================================================================
void AppUI::renderDetail(SDL_Renderer* r) {
    fillRect(r, 0, 0, 1920, 1080, { 5, 8, 14, 224 });

    int px = 210, py = 156, pw = 1500, ph = 768;
    SDL_Color modalBg = { 14, 20, 32, 245 };
    fillGlassPanel(r, px, py, pw, ph, 26, modalBg, COL_GLASS_BDR_H);

    int ix = px + 46, iy = py + 54, iw = 416, ih = 636;
    fillRoundedRect(r, ix, iy, iw, ih, 18, COL_GLASS_CARD);
    SDL_Texture* tex = posters_.get(!detailItem_.posterUrl.empty() ? detailItem_.posterUrl : detailItem_.backdropUrl);
    if (tex) drawImageCover(r, tex, ix, iy, iw, ih);
    roundImageCorners(r, ix, iy, iw, ih, 18, modalBg);
    drawRoundedBorder(r, ix, iy, iw, ih, 18, 1, COL_GLASS_BDR);

    int tx = ix + iw + 54;
    int tw = pw - (tx - px) - 48;
    fontBold_.drawText(r, detailItem_.title, tx, iy + 8, 42, COL_TEXT, tw);

    std::string meta;
    if (!detailItem_.year.empty()) meta += detailItem_.year;
    if (detailItem_.score > 0.0) {
        char sb[32];
        snprintf(sb, sizeof(sb), "   •   ★ %.1f", detailItem_.score);
        meta += sb;
    }
    std::string dStr = formatDurationLabel(detailItem_.durationSec);
    if (!dStr.empty()) meta += "   •   " + dStr;
    if (!meta.empty()) fontBold_.drawText(r, meta, tx, iy + 68, 22, COL_CYAN, tw);
    if (!detailItem_.genres.empty()) fontReg_.drawText(r, detailItem_.genres, tx, iy + 108, 21, COL_TEXT_SOFT, tw);

    fillRect(r, tx, iy + 154, tw, 1, COL_DIVIDER);

    std::string syn = detailItem_.overview;
    if (syn.empty()) syn = detailLoading_ ? "Cargando sinopsis..." : "Sin sinopsis disponible.";
    fontReg_.drawWrapped(r, syn, tx, iy + 184, 23, COL_TEXT, tw, 36, 9);

    int by = iy + ih - 72;
    std::string btn0 = (detailResumePos_ > 15.0)
        ? ("▶  Continuar (" + formatTimeSec(detailResumePos_) + ")")
        : "▶  Reproducir (Fluido)";
    const char* btn1 = (detailResumePos_ > 15.0) ? "Desde el inicio" : "Normal";
    bool inList = watchlist_.contains(detailItem_.id);
    std::string btn2 = inList ? "✓  En Mi Lista" : "+  Mi Lista";
    const char* labels[4] = { btn0.c_str(), btn1, btn2.c_str(), "Volver" };
    int widths[4] = { 292, 194, 212, 152 };

    int bx = tx;
    for (int i = 0; i < 4; ++i) {
        bool foc = (detailBtnIdx_ == i);
        SDL_Color bg = foc ? COL_WHITE : ((i == 0) ? COL_CYAN_SOFT : ((i == 2 && inList) ? COL_CYAN_SOFT : COL_GLASS_PILL));
        SDL_Color fg = foc ? COL_DARK_TEXT : ((i == 0 || (i == 2 && inList)) ? COL_CYAN : COL_TEXT);
        SDL_Color bdr = foc ? COL_CYAN : ((i == 0) ? COL_CYAN_MID : COL_GLASS_BDR);
        fillGlassPanel(r, bx, by, widths[i], 60, 30, bg, bdr);
        if (foc) drawRoundedBorder(r, bx - 3, by - 3, widths[i] + 6, 66, 33, 3, COL_CYAN);
        fontBold_.drawText(r, labels[i], bx + widths[i] / 2, by + 17, 19, fg, 0, true);
        addHit(bx, by, widths[i], 60, HitKind::DetailBtn, i);
        bx += widths[i] + 18;
    }
}

void AppUI::renderUpdateModal(SDL_Renderer* r) {
    fillRect(r, 0, 0, 1920, 1080, { 5, 8, 14, 224 });

    int px = 410, py = 230, pw = 1100, ph = 600;
    fillGlassPanel(r, px, py, pw, ph, 26, { 14, 20, 32, 248 }, COL_CYAN);

    UpdateInfo info;
    UpdateProgress prog;
    bool checking = false;
    bool applying = false;
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        info = updateInfo_;
        prog = updateProg_;
        checking = updateChecking_;
        applying = updateApplying_;
    }

    fontBold_.drawText(r, "Actualización desde GitHub", px + 48, py + 42, 36, COL_TEXT);
    fontReg_.drawText(r, "unlockerstore/alannaxuper-webos  ·  Botón ROJO", px + 48, py + 92, 19, COL_CYAN);
    fillRect(r, px + 48, py + 132, pw - 96, 1, COL_DIVIDER);

    std::string curVer = !info.currentVersion.empty() ? info.currentVersion : "2.0.0";
    std::string latVer = !info.latestVersion.empty() ? info.latestVersion : (checking ? "Consultando..." : curVer);
    std::string verLine = "Versión instalada: v" + curVer + "     ·     Última en GitHub: v" + latVer;
    fontBold_.drawText(r, verLine, px + 48, py + 156, 22, COL_TEXT_SOFT);

    if (applying || prog.state == "downloading" || prog.state == "installing" || prog.state == "success") {
        std::string msg = !prog.message.empty() ? prog.message : "Actualizando...";
        fontBold_.drawText(r, msg, px + 48, py + 224, 24, COL_CYAN, pw - 96);

        int bx = px + 48, by = py + 280, bw = pw - 96, bh = 18;
        fillRoundedRect(r, bx, by, bw, bh, 9, { 255, 255, 255, 36 });
        int pct = std::max(5, std::min(100, prog.percent));
        fillRoundedRect(r, bx, by, (bw * pct) / 100, bh, 9, COL_CYAN);

        char pb[32];
        snprintf(pb, sizeof(pb), "%d%%", prog.percent);
        fontBold_.drawText(r, pb, px + pw - 48 - fontBold_.measureWidth(pb, 22), py + 314, 22, COL_TEXT);
    } else if (!prog.error.empty()) {
        fontBold_.drawText(r, "Error instalando actualización:", px + 48, py + 220, 24, COL_ERR);
        fontReg_.drawWrapped(r, prog.error, px + 48, py + 264, 21, COL_TEXT, pw - 96, 32, 4);
    } else if (checking) {
        fontBold_.drawText(r, "Consultando última versión en GitHub...", px + 48, py + 240, 24, COL_TEXT_MUTED);
    } else if (!info.errorText.empty()) {
        fontBold_.drawText(r, "No se pudo consultar GitHub:", px + 48, py + 220, 24, COL_WARN);
        fontReg_.drawWrapped(r, info.errorText, px + 48, py + 264, 21, COL_TEXT_MUTED, pw - 96, 32, 4);
    } else if (info.updateAvailable) {
        fontBold_.drawText(r, "¡Nueva versión disponible!", px + 48, py + 216, 26, COL_OK);
        std::string notes = !info.changelog.empty() ? info.changelog : "Mejoras de rendimiento y estabilidad.";
        fontReg_.drawWrapped(r, notes, px + 48, py + 264, 21, COL_TEXT, pw - 96, 32, 5);
    } else {
        fontBold_.drawText(r, "Ya tienes la última versión instalada.", px + 48, py + 224, 26, COL_OK);
        if (!info.changelog.empty()) {
            fontReg_.drawWrapped(r, info.changelog, px + 48, py + 272, 20, COL_TEXT_MUTED, pw - 96, 30, 4);
        }
    }

    int by = py + ph - 98;
    std::string lbl0 = info.updateAvailable ? ("Instalar v" + info.latestVersion) : "Buscar de nuevo";
    const char* labels[2] = { lbl0.c_str(), "Cerrar" };
    int widths[2] = { 290, 190 };
    int bx = px + 48;
    for (int i = 0; i < 2; ++i) {
        bool foc = (updateBtnIdx_ == i);
        SDL_Color bg = foc ? COL_WHITE : ((i == 0 && info.updateAvailable) ? COL_CYAN_SOFT : COL_GLASS_PILL);
        SDL_Color fg = foc ? COL_DARK_TEXT : ((i == 0 && info.updateAvailable) ? COL_CYAN : COL_TEXT);
        SDL_Color bdr = foc ? COL_CYAN : COL_GLASS_BDR;
        fillGlassPanel(r, bx, by, widths[i], 58, 29, bg, bdr);
        if (foc) drawRoundedBorder(r, bx - 3, by - 3, widths[i] + 6, 64, 32, 3, COL_CYAN);
        fontBold_.drawText(r, labels[i], bx + widths[i] / 2, by + 16, 20, fg, 0, true);
        addHit(bx, by, widths[i], 58, HitKind::UpdateBtn, i);
        bx += widths[i] + 22;
    }
}

// =====================================================================
// HARDWARE PLAYER OSD (Transparent Punch-Through + Cyan Glass Controls)
// =====================================================================
void AppUI::renderPlayer(SDL_Renderer* r) {
    player_.renderVideo(r, 0, 0, 1920, 1080);

    PlayerStats ps = player_.getStats();
    std::string rPhase, rDetail;
    int rElapsedMs = 0;
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        rPhase = relayPhase_;
        rDetail = relayDetail_;
        rElapsedMs = relayElapsedMs_;
    }
    bool relayBusy = (!currentPlayIsLive_ && currentPlaySmooth_ &&
                      (rPhase == "connecting" || rPhase == "retrying"));
    bool relayFailed = (!currentPlayIsLive_ && currentPlaySmooth_ && rPhase == "failed");
    bool showOsd = (osdTimer_ > 0.0f) || resolvingStream_ || !resolveError_.empty() ||
                   !ps.lastError.empty() || ps.paused || playerControlsFocused_ ||
                   scrubPending_ || zapPending_ || liveDrawerOpen_ || relayBusy || relayFailed;

    // Debounced Live TV Zap Banner
    if (currentPlayIsLive_ && zapPending_ && zapPendingIdx_ >= 0 &&
        zapPendingIdx_ < static_cast<int>(liveChannels_.size())) {
        const auto& zch = liveChannels_[zapPendingIdx_];
        fillGlassPanel(r, 640, 128, 640, 82, 22, { 9, 12, 18, 235 }, COL_CYAN);
        char zb[160];
        snprintf(zb, sizeof(zb), "#%d   %s", zch.index, zch.name.c_str());
        fontBold_.drawText(r, zb, 960, 152, 28, COL_TEXT, 600, true);
    }

    // Center status overlays
    if (resolvingStream_) {
        fillGlassPanel(r, 560, 460, 800, 140, 24, { 9, 12, 18, 225 }, COL_CYAN);
        fontBold_.drawText(r, "Conectando señal...", 960, 488, 30, COL_TEXT, 0, true);
        fontReg_.drawText(r, resolvingTitle_, 960, 536, 22, COL_TEXT_MUTED, 740, true);
    } else if (!resolveError_.empty() || !ps.lastError.empty()) {
        std::string err = !resolveError_.empty() ? resolveError_ : ps.lastError;
        fillGlassPanel(r, 420, 430, 1080, 190, 24, { 22, 12, 16, 235 }, COL_ERR);
        fontBold_.drawText(r, "Error de reproducción", 960, 456, 30, COL_ERR, 0, true);
        fontReg_.drawText(r, err, 960, 506, 22, COL_TEXT, 1000, true);
        fontReg_.drawText(r, "AMARILLO: Reintentar otro modo   ·   AZUL: Ver Debugger   ·   ATRÁS: Volver",
                          960, 562, 19, COL_TEXT_MUTED, 0, true);
    } else if (relayFailed) {
        fillGlassPanel(r, 420, 430, 1080, 190, 24, { 22, 12, 16, 235 }, COL_ERR);
        fontBold_.drawText(r, "Servidor temporalmente saturado", 960, 456, 30, COL_ERR, 0, true);
        fontReg_.drawText(r, !rDetail.empty() ? rDetail : "El servidor del video no respondió (503/504)",
                          960, 506, 22, COL_TEXT, 1000, true);
        fontReg_.drawText(r, "AMARILLO: Probar Modo Normal   ·   ATRÁS: Volver",
                          960, 562, 19, COL_TEXT_MUTED, 0, true);
    } else if (relayBusy) {
        fillGlassPanel(r, 460, 436, 1000, 178, 24, { 9, 12, 18, 228 }, COL_CYAN);
        const char* title = (rPhase == "retrying") ? "Reintentando servidor..." : "Cargando video...";
        fontBold_.drawText(r, title, 960, 462, 30, COL_TEXT, 0, true);
        int secs = rElapsedMs / 1000;
        std::string sub = !rDetail.empty() ? rDetail : "Conectando con el servidor...";
        if (secs > 0) sub += "  (" + std::to_string(secs) + "s)";
        fontReg_.drawText(r, sub, 960, 512, 21, COL_CYAN, 940, true);
        fontReg_.drawText(r, "AMARILLO: Cambiar a Modo Normal   ·   ATRÁS: Volver",
                          960, 562, 18, COL_TEXT_MUTED, 0, true);
    } else if (ps.paused && !playerControlsFocused_) {
        fillGlassPanel(r, 820, 470, 280, 96, 26, { 9, 12, 18, 215 }, COL_CYAN);
        fontBold_.drawText(r, "PAUSADO", 960, 498, 32, COL_TEXT, 0, true);
    }

    // Translucent Live TV Quick Channel Drawer
    if (currentPlayIsLive_ && liveDrawerOpen_) {
        int dw = 500, dh = 1080;
        fillRect(r, 0, 0, dw, dh, { 9, 12, 18, 236 });
        fillRect(r, dw - 2, 0, 2, dh, COL_CYAN);
        fontBold_.drawText(r, "CANALES EN VIVO", 28, 32, 26, COL_TEXT);
        fontReg_.drawText(r, "▲/▼ Elegir · OK Sintonizar · ATRÁS Cerrar", 28, 68, 15, COL_TEXT_MUTED);
        fillRect(r, 24, 98, dw - 48, 1, COL_DIVIDER);

        int vis = 13;
        int start = std::max(0, liveDrawerIdx_ - vis / 2);
        if (start + vis > static_cast<int>(liveChannels_.size())) {
            start = std::max(0, static_cast<int>(liveChannels_.size()) - vis);
        }
        int cy = 114;
        for (int i = start; i < static_cast<int>(liveChannels_.size()) && i < start + vis; ++i) {
            const auto& ch = liveChannels_[i];
            bool foc = (i == liveDrawerIdx_);
            bool cur = (i == currentLivePlayIdx_);
            if (foc) {
                fillRoundedRect(r, 16, cy, dw - 32, 62, 16, COL_WHITE);
                drawRoundedBorder(r, 14, cy - 2, dw - 28, 66, 18, 2, COL_CYAN);
            } else if (cur) {
                fillGlassPanel(r, 16, cy, dw - 32, 62, 16, COL_CYAN_SOFT, COL_CYAN_MID);
            }
            char line[160];
            snprintf(line, sizeof(line), "#%d  %s", ch.index, ch.name.c_str());
            fontBold_.drawText(r, line, 32, cy + 17, 20, foc ? COL_DARK_TEXT : COL_TEXT, dw - 110);
            if (ch.uhd) {
                fontBold_.drawText(r, "UHD", dw - 62, cy + 20, 15, foc ? COL_CYAN_MID : COL_GOLD);
            }
            addHit(16, cy, dw - 32, 62, HitKind::LiveDrawerItem, i);
            cy += 70;
        }
        return;
    }

    if (!showOsd) return;

    // Top HUD bar
    fillRect(r, 0, 0, 1920, 112, { 9, 12, 18, 195 });
    std::string ttl = !ps.title.empty() ? ps.title : resolvingTitle_;
    fontBold_.drawText(r, ttl, SAFE_X, 30, 32, COL_TEXT, 1240);

    std::string qBadge = (currentQuality_ == "2160") ? "4K" : (currentQuality_ + "p");
    if (currentPlayIsLive_) {
        fillRoundedRect(r, 1920 - SAFE_X - 112, 34, 112, 38, 19, COL_LIVE_RED);
        fontBold_.drawText(r, "EN VIVO", 1920 - SAFE_X - 56, 42, 17, COL_WHITE, 0, true);
    } else {
        fillGlassPanel(r, 1410, 34, 184, 38, 19, currentPlaySmooth_ ? COL_CYAN_SOFT : COL_GLASS_PILL,
                       currentPlaySmooth_ ? COL_CYAN_MID : COL_GLASS_BDR);
        fontBold_.drawText(r, currentPlaySmooth_ ? "MODO FLUIDO" : "MODO NORMAL", 1502, 42, 16,
                           currentPlaySmooth_ ? COL_CYAN : COL_TEXT, 0, true);
        fillGlassPanel(r, 1608, 34, 96, 38, 19, COL_BADGE_BG, COL_GLASS_BDR);
        fontBold_.drawText(r, qBadge, 1656, 42, 17, COL_GOLD, 0, true);
        char ab[32];
        snprintf(ab, sizeof(ab), "AUDIO %d", currentAudioTrack_ + 1);
        fillGlassPanel(r, 1718, 34, 130, 38, 19, COL_BADGE_BG, COL_GLASS_BDR);
        fontReg_.drawText(r, ab, 1783, 42, 16, COL_TEXT, 0, true);
    }

    // Bottom HUD bar
    if (currentPlayIsLive_) {
        fillRect(r, 0, 968, 1920, 112, { 9, 12, 18, 208 });
        fontReg_.drawText(r,
            "OK / ◀: Lista de canales   ·   ▲/▼ / CH±: Zapping   ·   AMARILLO: Reconectar   ·   AZUL: Debugger   ·   ATRÁS: Salir",
            960, 1012, 20, COL_TEXT_SOFT, 0, true);
        return;
    }

    fillRect(r, 0, 876, 1920, 204, { 9, 12, 18, 218 });

    double displayPos = scrubPending_ ? scrubTargetSec_ : ps.posSec;
    int barX = SAFE_X, barY = 916, barW = CONTENT_W, barH = 12;
    fillRoundedRect(r, barX, barY, barW, barH, 6, { 255, 255, 255, 52 });
    double denom = (ps.durSec > 1.0) ? ps.durSec : std::max(7200.0, displayPos + 60.0);
    double frac = std::max(0.0, std::min(1.0, displayPos / denom));
    int fillW = std::max(12, static_cast<int>(barW * frac));
    fillRoundedRect(r, barX, barY, fillW, barH, 6, COL_CYAN);
    fillRoundedRect(r, barX + fillW - 12, barY - 6, 24, 24, 12, COL_WHITE);

    if (scrubPending_) {
        int px = std::max(120, std::min(1800, barX + fillW));
        fillRoundedRect(r, px - 68, barY - 54, 136, 40, 20, COL_CYAN);
        fontBold_.drawText(r, formatTimeSec(displayPos), px, barY - 44, 19, COL_DARK_TEXT, 0, true);
    }

    std::string ts = formatTimeSec(displayPos) + (ps.durSec > 1.0 ? ("  /  " + formatTimeSec(ps.durSec)) : "  /  --:--");
    fontBold_.drawText(r, ts, SAFE_X, 938, 21, COL_TEXT);
    const char* vodHint = playerControlsFocused_
        ? "◀/▶ Elegir · OK Aplicar · ▲ Ocultar · ■ Salir"
        : "◀/▶ ±15s · ⏪/⏩ ±30s · ▶/⏸/■ Control · ▼ Opciones · ATRÁS Salir";
    fontReg_.drawText(r, vodHint,
                      1920 - SAFE_X - fontReg_.measureWidth(vodHint, 17),
                      942, 17, COL_TEXT_MUTED);

    std::string p0 = ps.paused ? "Reanudar" : "Pausa";
    std::string p3 = currentPlaySmooth_ ? "Modo: Fluido" : "Modo: Normal";
    std::string p4 = "Audio: P" + std::to_string(currentAudioTrack_ + 1);
    std::string p5 = (currentQuality_ == "2160") ? "Calidad: 4K" : ("Calidad: " + currentQuality_ + "p");
    const char* labels[8] = { p0.c_str(), "-30s", "+30s", p3.c_str(), p4.c_str(), p5.c_str(), "Debugger", "Salir" };
    int widths[8]         = { 170,        110,    110,    200,        160,        200,        160,        120 };
    int totalW = 0;
    for (int i = 0; i < 8; ++i) totalW += widths[i] + 16;
    int px = (1920 - totalW) / 2;
    int py = 986;
    for (int i = 0; i < 8; ++i) {
        bool foc = (playerControlsFocused_ && playerControlIdx_ == i);
        SDL_Color bg = foc ? COL_WHITE : COL_GLASS_PILL;
        SDL_Color fg = foc ? COL_DARK_TEXT : COL_TEXT;
        fillGlassPanel(r, px, py, widths[i], 52, 26, bg, foc ? COL_CYAN : COL_GLASS_BDR);
        if (foc) drawRoundedBorder(r, px - 2, py - 2, widths[i] + 4, 56, 28, 2, COL_CYAN);
        fontBold_.drawText(r, labels[i], px + widths[i] / 2, py + 14, 18, fg, 0, true);
        addHit(px, py, widths[i], 52, HitKind::PlayerControl, i);
        px += widths[i] + 16;
    }
}

// =====================================================================
// LIVE DEBUGGER OVERLAY
// =====================================================================
void AppUI::renderDebugger(SDL_Renderer* r) {
    int x = 824, y = 122, w = 1024, h = 640;
    fillGlassPanel(r, x, y, w, h, 22, { 6, 9, 14, 242 }, COL_CYAN);

    fontBold_.drawText(r, "DEBUGGER EN VIVO  ·  ALANNAXUPER v2.0.0", x + 22, y + 16, 21, COL_CYAN);
    fontReg_.drawText(r, "[AZUL / F1 / D] Ocultar", x + w - 210, y + 18, 16, COL_TEXT_MUTED);

    ApiStatus st;
    size_t poolCnt = 0;
    size_t liveCnt = liveChannels_.size();
    {
        std::lock_guard<std::mutex> lk(dataMu_);
        st = apiStatus_;
        poolCnt = pool_.size();
    }
    PlayerStats ps = player_.getStats();

    auto drawBadge = [&](int bx, int by, const char* lbl, bool ok, bool warn = false) {
        SDL_Color col = ok ? COL_OK : (warn ? COL_WARN : COL_ERR);
        fillRoundedRect(r, bx, by, 188, 34, 10, { 18, 24, 36, 255 });
        fillRoundedRect(r, bx, by, 6, 34, 3, col);
        char txt[64];
        snprintf(txt, sizeof(txt), "%s: %s", lbl, ok ? "OK" : (warn ? "WAIT" : "ERR"));
        fontBold_.drawText(r, txt, bx + 14, by + 8, 15, col, 170);
    };
    int by = y + 52;
    drawBadge(x + 20,  by, "Node 8920",  st.connected, false);
    drawBadge(x + 216, by, "Sesión",     st.sessionReady, st.connected && !st.sessionReady);
    drawBadge(x + 412, by, "FFmpeg",     st.relayAvailable, !st.connected);
    drawBadge(x + 608, by, "HW Media",   ps.gstReady, false);
    drawBadge(x + 804, by, "HW Audio",   ps.audioReady, false);

    char m1[220], m2[220], m3[220];
    snprintf(m1, sizeof(m1), "UI: %.1f FPS  |  GPU Tex: %zu/%zu  |  Disco/Red: %zu/%zu (p:%zu)  |  Pool: %zu  |  TV: %zu  |  Lista: %zu",
             fpsValue_, posters_.gpuCount(), PosterCache::MAX_GPU_TEXTURES,
             posters_.diskHits(), posters_.netHits(), posters_.pendingCount(),
             poolCnt, liveCnt, watchlist_.count());
    snprintf(m2, sizeof(m2), "Player: %s  |  %dx%d %.1ffps  |  Buf:%d%%  |  Hist:%zu  |  Última tecla: sym=%d sc=%d",
             ps.stateName.c_str(), ps.videoW, ps.videoH, ps.videoFps,
             ps.bufferingPercent, history_.count(), lastSym_, lastScancode_);
    snprintf(m3, sizeof(m3), "Logs ->  OK:%d   WARN:%d   ERR:%d   |   Proxy reqs:%d errs:%d   |   Relay:%s",
             Logger::instance().okCount(), Logger::instance().warnCount(), Logger::instance().errCount(),
             st.proxyReqs, st.proxyErrors, st.relayState.empty() ? "-" : st.relayState.c_str());

    fontReg_.drawText(r, m1, x + 20, y + 98, 15, COL_TEXT, w - 40);
    fontReg_.drawText(r, m2, x + 20, y + 122, 15, COL_TEXT_MUTED, w - 40);
    fontReg_.drawText(r, m3, x + 20, y + 146, 15, COL_CYAN, w - 40);

    fillRect(r, x + 16, y + 176, w - 32, 1, COL_DIVIDER);
    fontBold_.drawText(r, "ÚLTIMOS EVENTOS EN VIVO (/tmp/alannaxuper-native.log)", x + 20, y + 186, 15, COL_TEXT_MUTED);

    auto entries = Logger::instance().recentEntries(16);
    int ly = y + 214;
    for (const auto& e : entries) {
        SDL_Color c = COL_TEXT_MUTED;
        const char* tag = "INFO";
        if (e.level == LogLevel::Ok)   { c = COL_OK;   tag = " OK "; }
        if (e.level == LogLevel::Warn) { c = COL_WARN; tag = "WARN"; }
        if (e.level == LogLevel::Err)  { c = COL_ERR;  tag = "ERR!"; }
        std::string line = "[" + e.ts + "] [" + tag + "] " + e.text;
        fontReg_.drawText(r, line, x + 20, ly, 15, c, w - 40);
        ly += 25;
        if (ly > y + h - 24) break;
    }
}

void AppUI::renderToast(SDL_Renderer* r) {
    int tw = fontBold_.measureWidth(toastMsg_, 21) + 64;
    int tx = (1920 - tw) / 2;
    int ty = 990;
    fillGlassPanel(r, tx, ty, tw, 54, 27, { 12, 18, 28, 245 }, COL_CYAN);
    fontBold_.drawText(r, toastMsg_, 960, ty + 14, 21, COL_TEXT, 0, true);
}

} // namespace ax
