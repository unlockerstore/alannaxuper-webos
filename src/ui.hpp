#pragma once
#include "api.hpp"
#include "font.hpp"
#include "history.hpp"
#include "player.hpp"
#include "posters.hpp"
#include "watchlist.hpp"

#include <SDL2/SDL.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ax {

enum class TopTab {
    Home = 0,
    Live = 1,
    Movies = 2,
    Sports = 3,
    History = 4,
    MyList = 5,
    Search = 6,
    Count = 7
};

enum class FocusZone {
    TopNav = 0,
    HomeHero,
    HomeRows,
    MovieFilters,
    Grid,
    LiveCategories,
    LiveChannels,
    Detail,
    UpdateModal,
    SearchKeyboard,
    SearchResults,
    Player
};

enum class HitKind {
    Tab,
    HeroPlay,
    HeroList,
    HomeCard,
    MovieFilter,
    SortPill,
    GridCard,
    LiveCat,
    LiveCard,
    SearchKey,
    SearchCard,
    DetailBtn,
    UpdateOpen,
    UpdateBtn,
    PlayerControl,
    LiveDrawerItem
};

struct HitBox {
    SDL_Rect rect;
    HitKind kind;
    int a = 0;
    int b = 0;
};

struct HomeRow {
    std::string title;
    std::string subtitle;
    bool isLive = false;
    bool isLiveHistory = false;
    std::vector<MovieItem> movies;
    std::vector<LiveChannel> channels;
    int scrollIdx = 0;
    float scrollLerp = 0.0f;
};

class AppUI {
public:
    AppUI();
    ~AppUI();

    bool init(SDL_Renderer* renderer, const std::string& baseDir);
    void shutdown();

    void handleKeyDown(SDL_Keycode sym, SDL_Scancode scancode);
    void handlePointerMove(int x, int y);
    void handlePointerClick(int x, int y);
    void update(float dt);
    void render(SDL_Renderer* renderer);

    bool shouldQuit() const { return shouldQuit_; }

private:
    // Data & navigation
    void startInitialLoad();
    void rebuildActiveItems();
    void rebuildHomeRows();
    void selectTopTab(TopTab tab, bool moveFocusToContent);
    void selectSportsLiveCategory();
    void requestLoadMore();
    void triggerSearch(const std::string& query);
    void openDetail(const MovieItem& item);
    void prefetchVisiblePosters();

    // Live TV
    void ensureLiveLoaded();
    void loadLiveChannels(int catIdx);
    void startLiveChannel(int channelIdx, bool forceRefresh = false);
    void startLiveChannelDirect(const LiveChannel& ch, bool forceRefresh = false);

    // VOD Playback
    void startVodPlayback(const MovieItem& item, bool smoothMode, double startPosSec = 0.0,
                          const std::string& quality = "720", int audioTrack = 0);
    void stopPlayback();
    void refreshServicePing();
    void pollRelayStatusAsync();
    void openUpdateModal();
    void triggerCheckUpdate(bool silent);
    void triggerApplyUpdate();
    void pollUpdateProgressAsync();
    void toggleWatchlistItem(const MovieItem& item);
    void activatePlayerControl(int idx);
    void activateSearchKey(int row, int col);

    // Drawing helpers
    void initRoundedTextures(SDL_Renderer* r);
    void destroyRoundedTextures();
    void fillRect(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color c);
    void drawBorder(SDL_Renderer* r, int x, int y, int w, int h, int thickness, SDL_Color c);
    void fillRoundedRect(SDL_Renderer* r, int x, int y, int w, int h, int radius, SDL_Color c);
    void drawRoundedBorder(SDL_Renderer* r, int x, int y, int w, int h, int radius, int thickness, SDL_Color c);
    void fillGlassPanel(SDL_Renderer* r, int x, int y, int w, int h, int radius,
                        SDL_Color fill, SDL_Color border);
    void roundImageCorners(SDL_Renderer* r, int x, int y, int w, int h, int radius, SDL_Color bgColor);
    void drawImageCover(SDL_Renderer* r, SDL_Texture* tex, int x, int y, int w, int h);
    void drawImageContain(SDL_Renderer* r, SDL_Texture* tex, int x, int y, int w, int h);
    void drawBottomGradient(SDL_Renderer* r, int x, int y, int w, int h, uint8_t maxAlpha = 240);
    void drawLeftGradient(SDL_Renderer* r, int x, int y, int w, int h);
    void addHit(int x, int y, int w, int h, HitKind kind, int a = 0, int b = 0);

    // Render screens
    void renderTopNav(SDL_Renderer* r);
    void renderHome(SDL_Renderer* r);
    void renderMovies(SDL_Renderer* r);
    void renderHistory(SDL_Renderer* r);
    void renderMyList(SDL_Renderer* r);
    void renderGrid(SDL_Renderer* r, int startY, int cardH, int gapY);
    void renderLiveTv(SDL_Renderer* r);
    void renderSearch(SDL_Renderer* r);
    void renderDetail(SDL_Renderer* r);
    void renderUpdateModal(SDL_Renderer* r);
    void renderPlayer(SDL_Renderer* r);
    void renderDebugger(SDL_Renderer* r);
    void renderToast(SDL_Renderer* r);

    void cycleSort();
    void showToast(const std::string& msg, float seconds = 3.0f);
    std::string currentClockText() const;

    FontRenderer fontReg_;
    FontRenderer fontBold_;
    PosterCache posters_;
    HistoryManager history_;
    WatchlistManager watchlist_;
    NativePlayer player_;
    ApiClient api_;

    bool shouldQuit_ = false;
    bool showDebugger_ = false;
    int lastSym_ = 0;
    int lastScancode_ = 0;

    // Navigation
    TopTab activeTab_ = TopTab::Home;
    int topNavIdx_ = 0;
    FocusZone zone_ = FocusZone::HomeHero;
    FocusZone returnZone_ = FocusZone::HomeHero;
    FocusZone detailReturnZone_ = FocusZone::HomeHero;

    // Pointer hit-testing
    std::vector<HitBox> hitBoxes_;

    // Movie genre filter categories (for Movies tab)
    std::vector<CategoryDef> movieCats_;
    int movieCatIdx_ = 0; // Starts on Ciencia ficción
    int movieCatScroll_ = 0;
    SortMode sortMode_ = SortMode::Default;

    // Detected country (geo-IP fallback Colombia)
    std::string detectedCountry_ = "Colombia";

    // Pool & async catalog state
    std::mutex dataMu_;
    std::vector<MovieItem> pool_;
    int totalPool_ = 0;
    bool loadingInitial_ = true;
    bool loadingMore_ = false;
    ApiStatus apiStatus_;
    std::string statusText_ = "Conectando...";
    bool poolDirty_ = false;
    bool autoLiveTriggered_ = false;
    std::atomic<bool> alive_{true};

    // Home dashboard state
    MovieItem heroItem_;
    bool hasHero_ = false;
    int heroBtnIdx_ = 0; // 0 = Reproducir/Continuar, 1 = + Mi Lista
    std::vector<HomeRow> homeRows_;
    int homeRowIdx_ = 0;
    int homeColIdx_ = 0;
    float homeScrollY_ = 0.0f;
    float homeScrollLerp_ = 0.0f;
    float focusPulse_ = 0.0f;

    // Grid list (Movies / MyList / History)
    std::vector<MovieItem> activeItems_;
    int gridIdx_ = 0;
    int scrollRow_ = 0;
    float scrollRowLerp_ = 0.0f;

    // Smooth focus scale animation
    float cardFocusLerp_ = 1.0f;
    int lastFocusKey_ = -1;

    // Live TV state
    std::vector<LiveCategory> liveCats_;
    std::vector<LiveChannel> liveChannels_;
    bool liveCatsLoaded_ = false;
    bool liveLoading_ = false;
    bool liveCatsDirty_ = false;
    bool liveChDirty_ = false;
    bool pendingSportsSelect_ = false;
    std::vector<LiveCategory> pendingLiveCats_;
    std::vector<LiveChannel> pendingLiveChannels_;
    int liveCatIdx_ = 0;
    int liveCatScroll_ = 0;
    int liveChIdx_ = 0;
    int liveScrollRow_ = 0;
    float liveScrollLerp_ = 0.0f;
    std::string liveError_;

    // Player UI state
    std::atomic<int> resolveSeq_{0};
    bool resolvingStream_ = false;
    std::string resolvingTitle_;
    std::string resolveError_;
    bool playerDirty_ = false;
    struct PendingPlay {
        std::string url;
        std::string title;
        bool isLive = false;
        bool isSmooth = false;
        double startPosSec = 0.0;
        double durationSec = 0.0;
        int audioTrack = 0;
        std::string audioTracks;
        std::string error;
    };
    PendingPlay pendingPlay_;
    bool currentPlayIsLive_ = false;
    bool currentPlaySmooth_ = true;
    int currentLivePlayIdx_ = -1;
    MovieItem currentVodItem_;
    std::string currentQuality_ = "720";
    int currentAudioTrack_ = 0;
    std::string currentAudioTracks_;
    float osdTimer_ = 0.0f;

    // Live relay status polling (prevents black screen confusion during CDN 503/504)
    std::string relayPhase_;
    std::string relayDetail_;
    int relayElapsedMs_ = 0;
    float relayPollTimer_ = 0.0f;
    int relayAutoRetries_ = 0;
    float relayAutoRetryTimer_ = 0.0f;
    std::atomic<bool> relayPolling_{false};

    // Netflix-style VOD controls & debounced timeline scrub
    bool playerControlsFocused_ = false;
    int playerControlIdx_ = 0; // 0:Pausa 1:-30s 2:+30s 3:Modo 4:Audio 5:Calidad 6:Debug 7:Salir
    bool scrubPending_ = false;
    double scrubTargetSec_ = 0.0;
    float scrubTimer_ = 0.0f;

    // Live TV debounced zapping & translucent quick channel drawer
    bool liveDrawerOpen_ = false;
    int liveDrawerIdx_ = 0;
    bool zapPending_ = false;
    int zapPendingIdx_ = -1;
    float zapTimer_ = 0.0f;

    // Double-back exit guard in TopNav
    float backExitTimer_ = 0.0f;

    // Search state
    std::string searchQuery_;
    int kbRow_ = 0;
    int kbCol_ = 0;
    std::vector<MovieItem> searchResults_;
    bool searchLoading_ = false;
    bool searchDirty_ = false;
    std::vector<MovieItem> pendingSearchResults_;
    int searchResultIdx_ = 0;
    int searchScrollRow_ = 0;
    std::atomic<int> searchSeq_{0};

    // Detail modal state
    MovieItem detailItem_;
    double detailResumePos_ = 0.0;
    bool detailLoading_ = false;
    int detailBtnIdx_ = 0; // 0 = Fluido/Continuar, 1 = Normal/Inicio, 2 = + Mi Lista, 3 = Volver
    bool detailDirty_ = false;
    MovieItem pendingDetailItem_;

    // OTA GitHub Update modal state
    FocusZone updateReturnZone_ = FocusZone::HomeHero;
    UpdateInfo updateInfo_;
    UpdateProgress updateProg_;
    bool updateChecking_ = false;
    bool updateApplying_ = false;
    bool updateAutoChecked_ = false;
    bool updateToastPending_ = false;
    int updateBtnIdx_ = 0; // 0 = Instalar/Buscar, 1 = Cerrar
    float updatePollTimer_ = 0.0f;
    std::atomic<bool> updatePolling_{false};

    // Toast
    std::string toastMsg_;
    float toastTimer_ = 0.0f;

    // FPS / timers
    float fpsAccum_ = 0.0f;
    int fpsFrames_ = 0;
    float fpsValue_ = 0.0f;
    float cursorBlink_ = 0.0f;
    float autoMoreCooldown_ = 0.0f;
    float pingCooldown_ = 0.0f;
    float historySaveTimer_ = 0.0f;
    std::atomic<bool> pinging_{false};

    // Anti-aliased SDF textures for silky rounded corners & borders
    SDL_Texture* circleTex_ = nullptr;
    SDL_Texture* ringTex_ = nullptr;
    SDL_Texture* cornerCutTex_ = nullptr;

    std::thread loaderThread_;
};

} // namespace ax
