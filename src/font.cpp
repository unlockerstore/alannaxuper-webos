#include "font.hpp"
#include "log.hpp"

#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb_truetype.h"

#include <cstdio>
#include <cmath>
#include <cstring>
#include <algorithm>

namespace ax {

FontRenderer::FontRenderer() = default;

FontRenderer::~FontRenderer() {
    clearCache();
    if (fontInfo_) {
        delete static_cast<stbtt_fontinfo*>(fontInfo_);
        fontInfo_ = nullptr;
    }
}

void FontRenderer::clearCache() {
    for (auto& c : lru_) {
        if (c.tex) SDL_DestroyTexture(c.tex);
    }
    lru_.clear();
    map_.clear();
}

bool FontRenderer::load(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) {
        AX_LOG("Font load failed: cannot open %s", path.c_str());
        return false;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(f);
        return false;
    }
    ttfData_.resize(static_cast<size_t>(sz));
    size_t got = fread(ttfData_.data(), 1, ttfData_.size(), f);
    fclose(f);
    if (got != ttfData_.size()) {
        ttfData_.clear();
        return false;
    }

    auto* info = new stbtt_fontinfo();
    if (!stbtt_InitFont(info, ttfData_.data(), stbtt_GetFontOffsetForIndex(ttfData_.data(), 0))) {
        delete info;
        AX_LOG("Font init failed: %s", path.c_str());
        return false;
    }
    if (fontInfo_) delete static_cast<stbtt_fontinfo*>(fontInfo_);
    fontInfo_ = info;
    loaded_ = true;
    AX_LOG("Font loaded: %s (%ld bytes)", path.c_str(), sz);
    return true;
}

std::vector<uint32_t> FontRenderer::utf8ToCodepoints(const std::string& s) {
    std::vector<uint32_t> cps;
    size_t i = 0;
    while (i < s.size()) {
        uint8_t c = static_cast<uint8_t>(s[i]);
        if (c < 0x80) {
            cps.push_back(c);
            ++i;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            uint32_t cp = ((c & 0x1F) << 6) | (static_cast<uint8_t>(s[i + 1]) & 0x3F);
            cps.push_back(cp);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
            uint32_t cp = ((c & 0x0F) << 12) |
                          ((static_cast<uint8_t>(s[i + 1]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(s[i + 2]) & 0x3F);
            cps.push_back(cp);
            i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < s.size()) {
            uint32_t cp = ((c & 0x07) << 18) |
                          ((static_cast<uint8_t>(s[i + 1]) & 0x3F) << 12) |
                          ((static_cast<uint8_t>(s[i + 2]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(s[i + 3]) & 0x3F);
            cps.push_back(cp);
            i += 4;
        } else {
            ++i;
        }
    }
    return cps;
}

int FontRenderer::measureWidth(const std::string& text, int pixelSize) {
    if (!loaded_ || text.empty()) return 0;
    auto* info = static_cast<stbtt_fontinfo*>(fontInfo_);
    float scale = stbtt_ScaleForPixelHeight(info, static_cast<float>(pixelSize));
    auto cps = utf8ToCodepoints(text);
    float x = 0.0f;
    for (size_t i = 0; i < cps.size(); ++i) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(info, static_cast<int>(cps[i]), &adv, &lsb);
        x += adv * scale;
        if (i + 1 < cps.size()) {
            x += stbtt_GetCodepointKernAdvance(info, static_cast<int>(cps[i]), static_cast<int>(cps[i + 1])) * scale;
        }
    }
    return static_cast<int>(std::ceil(x));
}

static std::string codepointsToUtf8(const std::vector<uint32_t>& cps, size_t count) {
    std::string out;
    for (size_t i = 0; i < count && i < cps.size(); ++i) {
        uint32_t cp = cps[i];
        if (cp < 0x80) out.push_back(static_cast<char>(cp));
        else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

std::string FontRenderer::truncateToWidth(const std::string& text, int pixelSize, int maxWidth) {
    if (maxWidth <= 0 || measureWidth(text, pixelSize) <= maxWidth) return text;
    auto cps = utf8ToCodepoints(text);
    int ellW = measureWidth("...", pixelSize);
    auto* info = static_cast<stbtt_fontinfo*>(fontInfo_);
    float scale = stbtt_ScaleForPixelHeight(info, static_cast<float>(pixelSize));
    float w = 0.0f;
    size_t keep = 0;
    for (size_t i = 0; i < cps.size(); ++i) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(info, static_cast<int>(cps[i]), &adv, &lsb);
        float nw = w + adv * scale;
        if (nw + ellW > maxWidth) break;
        w = nw;
        keep = i + 1;
    }
    return codepointsToUtf8(cps, keep) + "...";
}

FontRenderer::CachedTex* FontRenderer::getOrCreate(
    SDL_Renderer* renderer, const std::string& text, int pixelSize, SDL_Color color) {
    if (!loaded_ || text.empty()) return nullptr;

    char hdr[64];
    snprintf(hdr, sizeof(hdr), "%d:%02x%02x%02x%02x:", pixelSize, color.r, color.g, color.b, color.a);
    std::string key = std::string(hdr) + text;

    auto it = map_.find(key);
    if (it != map_.end()) {
        lru_.splice(lru_.begin(), lru_, it->second);
        return &(*it->second);
    }

    // Evict LRU if full
    while (lru_.size() >= MAX_TEXT_CACHE) {
        auto& back = lru_.back();
        if (back.tex) SDL_DestroyTexture(back.tex);
        map_.erase(back.key);
        lru_.pop_back();
    }

    auto* info = static_cast<stbtt_fontinfo*>(fontInfo_);
    float scale = stbtt_ScaleForPixelHeight(info, static_cast<float>(pixelSize));
    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(info, &ascent, &descent, &lineGap);
    int baseline = static_cast<int>(std::ceil(ascent * scale));
    int h = static_cast<int>(std::ceil((ascent - descent) * scale)) + 4;
    if (h < pixelSize + 2) h = pixelSize + 2;

    int w = measureWidth(text, pixelSize) + 4;
    if (w < 4) w = 4;
    if (w > 1920) w = 1920;

    std::vector<uint8_t> alpha(static_cast<size_t>(w * h), 0);
    auto cps = utf8ToCodepoints(text);
    float xpos = 1.0f;

    for (size_t i = 0; i < cps.size(); ++i) {
        int cp = static_cast<int>(cps[i]);
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(info, cp, &adv, &lsb);
        int x0, y0, x1, y1;
        float xShift = xpos - std::floor(xpos);
        stbtt_GetCodepointBitmapBoxSubpixel(info, cp, scale, scale, xShift, 0.0f, &x0, &y0, &x1, &y1);
        int gw = x1 - x0;
        int gh = y1 - y0;
        if (gw > 0 && gh > 0) {
            int dx = static_cast<int>(std::floor(xpos)) + x0;
            int dy = baseline + y0 + 1;
            if (dx >= 0 && dx + gw <= w && dy >= 0 && dy + gh <= h) {
                std::vector<uint8_t> gbuf(static_cast<size_t>(gw * gh), 0);
                stbtt_MakeCodepointBitmapSubpixel(info, gbuf.data(), gw, gh, gw, scale, scale, xShift, 0.0f, cp);
                for (int py = 0; py < gh; ++py) {
                    for (int px = 0; px < gw; ++px) {
                        uint8_t v = gbuf[py * gw + px];
                        uint8_t& dst = alpha[(dy + py) * w + (dx + px)];
                        if (v > dst) dst = v;
                    }
                }
            }
        }
        xpos += adv * scale;
        if (i + 1 < cps.size()) {
            xpos += stbtt_GetCodepointKernAdvance(info, cp, static_cast<int>(cps[i + 1])) * scale;
        }
        if (xpos > w - 2) break;
    }

    // Convert alpha mask to RGBA32 (little-endian SDL_PIXELFORMAT_ABGR8888 matches R,G,B,A bytes)
    std::vector<uint8_t> rgba(static_cast<size_t>(w * h * 4), 0);
    for (int i = 0; i < w * h; ++i) {
        rgba[i * 4 + 0] = color.r;
        rgba[i * 4 + 1] = color.g;
        rgba[i * 4 + 2] = color.b;
        rgba[i * 4 + 3] = static_cast<uint8_t>((alpha[i] * color.a) / 255);
    }

    SDL_Texture* tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!tex) return nullptr;
    SDL_UpdateTexture(tex, nullptr, rgba.data(), w * 4);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

    CachedTex ct;
    ct.tex = tex;
    ct.w = w;
    ct.h = h;
    ct.key = key;
    lru_.push_front(std::move(ct));
    map_[key] = lru_.begin();
    return &(*lru_.begin());
}

int FontRenderer::drawText(SDL_Renderer* renderer, const std::string& text,
                           int x, int y, int pixelSize, SDL_Color color,
                           int maxWidth, bool centerX) {
    if (!loaded_ || text.empty()) return 0;
    std::string clipped = (maxWidth > 0) ? truncateToWidth(text, pixelSize, maxWidth) : text;
    CachedTex* ct = getOrCreate(renderer, clipped, pixelSize, color);
    if (!ct || !ct->tex) return 0;
    SDL_Rect dst;
    dst.x = centerX ? (x - ct->w / 2) : x;
    dst.y = y;
    dst.w = ct->w;
    dst.h = ct->h;
    SDL_RenderCopy(renderer, ct->tex, nullptr, &dst);
    return ct->w;
}

int FontRenderer::drawWrapped(SDL_Renderer* renderer, const std::string& text,
                              int x, int y, int pixelSize, SDL_Color color,
                              int maxWidth, int lineHeight, int maxLines) {
    if (!loaded_ || text.empty() || maxLines <= 0) return 0;
    int line = 0;
    size_t pos = 0;
    while (pos < text.size() && line < maxLines) {
        while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\n')) {
            if (text[pos] == '\n') { ++pos; break; }
            ++pos;
        }
        if (pos >= text.size()) break;

        size_t end = pos;
        size_t lastSpace = pos;
        while (end < text.size() && text[end] != '\n') {
            if (text[end] == ' ') lastSpace = end;
            std::string cand = text.substr(pos, end - pos + 1);
            if (measureWidth(cand, pixelSize) > maxWidth) {
                if (lastSpace > pos) end = lastSpace;
                break;
            }
            ++end;
        }
        std::string chunk = text.substr(pos, end - pos);
        if (end == pos) { end = pos + 1; chunk = text.substr(pos, 1); }
        if (line == maxLines - 1 && end < text.size()) {
            chunk = truncateToWidth(chunk + "...", pixelSize, maxWidth);
        }
        drawText(renderer, chunk, x, y + line * lineHeight, pixelSize, color, 0, false);
        pos = end;
        ++line;
    }
    return line;
}

} // namespace ax
