#include "log.hpp"
#include "ui.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_webOS.h>
#include <cstdlib>
#include <cstring>
#include <string>
#include <libgen.h>
#include <unistd.h>

static std::string getExecutableDir(const char* argv0) {
    char buf[1024];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        buf[len] = '\0';
        char* dir = dirname(buf);
        if (dir) return std::string(dir);
    }
    if (argv0 && argv0[0]) {
        strncpy(buf, argv0, sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = '\0';
        char* dir = dirname(buf);
        if (dir) return std::string(dir);
    }
    return ".";
}

int main(int argc, char* argv[]) {
    (void)argc;
    std::string baseDir = getExecutableDir(argc > 0 ? argv[0] : nullptr);
    AX_LOG("=== AlannaXuper v2.0.0 starting (baseDir=%s) ===", baseDir.c_str());

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    SDL_SetHint(SDL_HINT_WEBOS_ACCESS_POLICY_KEYS_BACK, "true");
    SDL_SetHint(SDL_HINT_WEBOS_ACCESS_POLICY_KEYS_EXIT, "false");
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) {
        AX_WARN("SDL_Init(VIDEO|AUDIO|EVENTS) failed (%s), retrying without AUDIO...", SDL_GetError());
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
            AX_ERR("SDL_Init FATAL: %s", SDL_GetError());
            return 1;
        }
    } else {
        AX_OK("SDL initialized (VIDEO|AUDIO|EVENTS)");
    }

    const char* videoDriver = SDL_GetCurrentVideoDriver();
    const char* audioDriver = SDL_GetCurrentAudioDriver();
    AX_OK("SDL drivers: video=%s audio=%s",
          videoDriver ? videoDriver : "unknown",
          audioDriver ? audioDriver : "none");

    Uint32 winFlags = SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN;
    SDL_Window* window = SDL_CreateWindow("AlannaXuper", 0, 0, 1920, 1080, winFlags);
    if (!window) {
        AX_WARN("SDL_CreateWindow(FULLSCREEN) failed (%s), retrying...", SDL_GetError());
        window = SDL_CreateWindow("AlannaXuper", 0, 0, 1920, 1080, SDL_WINDOW_SHOWN);
    }
    if (!window) {
        AX_ERR("SDL_CreateWindow FATAL: %s", SDL_GetError());
        SDL_Quit();
        return 2;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        AX_WARN("SDL_CreateRenderer(ACCEL|VSYNC) failed (%s), retrying ACCEL...", SDL_GetError());
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    }
    if (!renderer) {
        AX_WARN("SDL_CreateRenderer(ACCEL) failed (%s), retrying SOFTWARE...", SDL_GetError());
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        AX_ERR("SDL_CreateRenderer FATAL: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 3;
    }

    SDL_RenderSetLogicalSize(renderer, 1920, 1080);
    int outW = 0, outH = 0, panelW = 0, panelH = 0;
    SDL_GetRendererOutputSize(renderer, &outW, &outH);
    SDL_webOSGetPanelResolution(&panelW, &panelH);
    SDL_RendererInfo rinfo;
    if (SDL_GetRendererInfo(renderer, &rinfo) == 0) {
        AX_OK("Renderer: %s (out=%dx%d panel=%dx%d flags=0x%x maxTex=%dx%d)",
              rinfo.name ? rinfo.name : "?", outW, outH, panelW, panelH, rinfo.flags,
              rinfo.max_texture_width, rinfo.max_texture_height);
    }

    SDL_ShowCursor(SDL_DISABLE);

    ax::AppUI app;
    if (!app.init(renderer, baseDir)) {
        AX_ERR("AppUI init failed!");
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 4;
    }

    Uint32 lastTick = SDL_GetTicks();
    bool running = true;
    int frameCount = 0;

    while (running && !app.shouldQuit()) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                AX_LOG("SDL_QUIT received");
                running = false;
            } else if (ev.type == SDL_KEYDOWN) {
                app.handleKeyDown(ev.key.keysym.sym, ev.key.keysym.scancode);
            } else if (ev.type == SDL_MOUSEMOTION) {
                app.handlePointerMove(ev.motion.x, ev.motion.y);
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                app.handlePointerClick(ev.button.x, ev.button.y);
            }
        }

        Uint32 now = SDL_GetTicks();
        float dt = static_cast<float>(now - lastTick) / 1000.0f;
        lastTick = now;
        if (dt > 0.1f) dt = 0.1f;

        app.update(dt);
        app.render(renderer);
        SDL_RenderPresent(renderer);

        if (++frameCount == 1) {
            AX_OK("First frame presented OK!");
        }
    }

    AX_LOG("Shutting down cleanly...");
    app.shutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    AX_LOG("=== AlannaXuper exited ===");
    return 0;
}
