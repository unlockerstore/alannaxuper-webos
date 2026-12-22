#pragma once
#include <SDL2/SDL.h>
#include <string>
#include <unordered_map>
#include <list>
#include <vector>
#include <cstdint>

namespace ax {

// Self-contained UTF-8 TrueType text renderer built on stb_truetype (zero SDL_ttf dep!)
class FontRenderer {
public:
    FontRenderer();
    ~FontRenderer();

    bool load(const std::string& path);
    void clearCache();

    // Draw single-line text clipped to maxWidth (with "..." ellipsis if needed).
    // Returns rendered width.
    int drawText(SDL_Renderer* renderer, const std::string& text,
                 int x, int y, int pixelSize, SDL_Color color,
                 int maxWidth = 0, bool centerX = false);

    // Draw wrapped multi-line text inside maxWidth / maxLines.
    int drawWrapped(SDL_Renderer* renderer, const std::string& text,
                    int x, int y, int pixelSize, SDL_Color color,
                    int maxWidth, int lineHeight, int maxLines);

    int measureWidth(const std::string& text, int pixelSize);

private:
    struct CachedTex {
        SDL_Texture* tex = nullptr;
        int w = 0;
        int h = 0;
        std::string key;
    };

    std::vector<uint8_t> ttfData_;
    void* fontInfo_ = nullptr;
    bool loaded_ = false;

    static constexpr size_t MAX_TEXT_CACHE = 160;
    std::list<CachedTex> lru_;
    std::unordered_map<std::string, std::list<CachedTex>::iterator> map_;

    static std::vector<uint32_t> utf8ToCodepoints(const std::string& s);
    std::string truncateToWidth(const std::string& text, int pixelSize, int maxWidth);
    CachedTex* getOrCreate(SDL_Renderer* renderer, const std::string& text, int pixelSize, SDL_Color color);
};

} // namespace ax
