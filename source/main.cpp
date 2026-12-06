#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <curl/curl.h>

#include "m3u.hpp"
#include "player.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 720;

// SaimoTV-inspired dark palette
const SDL_Color COL_BG          = {10, 13, 20, 255};
const SDL_Color COL_SURFACE     = {17, 22, 35, 255};
const SDL_Color COL_PANEL       = {20, 27, 43, 255};
const SDL_Color COL_CARD        = {24, 32, 51, 255};
const SDL_Color COL_CARD_FOCUS  = {35, 47, 74, 255};
const SDL_Color COL_BORDER      = {42, 54, 82, 255};
const SDL_Color COL_ACCENT      = {124, 92, 255, 255};
const SDL_Color COL_ACCENT_SOFT = {52, 41, 108, 255};
const SDL_Color COL_CYAN        = {0, 210, 211, 255};
const SDL_Color COL_LIVE_RED    = {239, 68, 68, 255};
const SDL_Color COL_GOLD        = {250, 204, 21, 255};
const SDL_Color COL_GREEN       = {34, 197, 94, 255};
const SDL_Color COL_TEXT        = {248, 250, 252, 255};
const SDL_Color COL_TEXT_MUTED  = {148, 163, 184, 255};
const SDL_Color COL_TEXT_DIM    = {100, 116, 139, 255};
const SDL_Color COL_BADGE_BG    = {28, 48, 76, 255};
const SDL_Color COL_BADGE_TXT   = {125, 211, 252, 255};

enum class AppTab {
    Live = 0,
    Movies = 1,
    Series = 2,
    Favorites = 3,
    Lists = 4
};

enum class AppMode {
    Browser,
    Player
};

enum class FocusPane {
    Groups = 0,
    Items = 1
};

struct CachedText {
    SDL_Texture* tex = nullptr;
    int w = 0;
    int h = 0;
};

class TextRenderer {
public:
    bool init(SDL_Renderer* renderer) {
        renderer_ = renderer;
        PlFontData fontData{};
        Result rc = plGetSharedFontByType(&fontData, PlSharedFontType_Standard);
        if (R_FAILED(rc) || !fontData.address || fontData.size == 0) {
            return false;
        }

        auto openSize = [&](int ptSize) -> TTF_Font* {
            SDL_RWops* rw = SDL_RWFromConstMem(fontData.address, static_cast<int>(fontData.size));
            if (!rw) return nullptr;
            return TTF_OpenFontRW(rw, 1, ptSize);
        };

        fontTitle_   = openSize(26);
        fontHeading_ = openSize(20);
        fontBody_    = openSize(17);
        fontSmall_   = openSize(14);
        return fontTitle_ && fontHeading_ && fontBody_ && fontSmall_;
    }

    void shutdown() {
        clearCache();
        if (fontTitle_) { TTF_CloseFont(fontTitle_); fontTitle_ = nullptr; }
        if (fontHeading_) { TTF_CloseFont(fontHeading_); fontHeading_ = nullptr; }
        if (fontBody_) { TTF_CloseFont(fontBody_); fontBody_ = nullptr; }
        if (fontSmall_) { TTF_CloseFont(fontSmall_); fontSmall_ = nullptr; }
    }

    TTF_Font* title() const { return fontTitle_; }
    TTF_Font* heading() const { return fontHeading_; }
    TTF_Font* body() const { return fontBody_; }
    TTF_Font* small() const { return fontSmall_; }

    void clearCache() {
        for (auto& kv : cache_) {
            if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
        }
        cache_.clear();
    }

    int draw(TTF_Font* font,
             const std::string& text,
             int x,
             int y,
             SDL_Color color,
             int maxWidth = 0,
             bool centerX = false) {
        if (!font || !renderer_ || text.empty()) return 0;

        std::string display = (maxWidth > 0) ? ellipsize(font, text, maxWidth) : text;
        if (display.empty()) return 0;

        if (cache_.size() > 380) {
            clearCache();
        }

        char keyPrefix[64];
        std::snprintf(keyPrefix, sizeof(keyPrefix), "%p:%02x%02x%02x%02x:",
                      static_cast<void*>(font), color.r, color.g, color.b, color.a);
        std::string key = std::string(keyPrefix) + display;

        auto it = cache_.find(key);
        CachedText entry;
        if (it == cache_.end()) {
            SDL_Surface* surf = TTF_RenderUTF8_Blended(font, display.c_str(), color);
            if (!surf) return 0;
            SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
            entry.tex = tex;
            entry.w = surf->w;
            entry.h = surf->h;
            SDL_FreeSurface(surf);
            if (!tex) return 0;
            cache_.emplace(std::move(key), entry);
        } else {
            entry = it->second;
        }

        SDL_Rect dst{centerX ? (x - entry.w / 2) : x, y, entry.w, entry.h};
        SDL_RenderCopy(renderer_, entry.tex, nullptr, &dst);
        return entry.w;
    }

    int measureWidth(TTF_Font* font, const std::string& text) const {
        if (!font || text.empty()) return 0;
        int w = 0, h = 0;
        if (TTF_SizeUTF8(font, text.c_str(), &w, &h) == 0) return w;
        return 0;
    }

private:
    static std::string ellipsize(TTF_Font* font, const std::string& text, int maxWidth) {
        int w = 0, h = 0;
        if (TTF_SizeUTF8(font, text.c_str(), &w, &h) == 0 && w <= maxWidth) {
            return text;
        }
        std::string s = text;
        while (s.size() > 3) {
            // Pop one full UTF-8 codepoint from the end
            do {
                s.pop_back();
            } while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80);
            std::string candidate = s + "...";
            if (TTF_SizeUTF8(font, candidate.c_str(), &w, &h) == 0 && w <= maxWidth) {
                return candidate;
            }
        }
        return "...";
    }

    SDL_Renderer* renderer_ = nullptr;
    TTF_Font* fontTitle_ = nullptr;
    TTF_Font* fontHeading_ = nullptr;
    TTF_Font* fontBody_ = nullptr;
    TTF_Font* fontSmall_ = nullptr;
    std::unordered_map<std::string, CachedText> cache_;
};

void fillRect(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rc{x, y, w, h};
    SDL_RenderFillRect(r, &rc);
}

void strokeRect(SDL_Renderer* r, int x, int y, int w, int h, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rc{x, y, w, h};
    SDL_RenderDrawRect(r, &rc);
}

void drawBadge(SDL_Renderer* r,
               TextRenderer& tr,
               const std::string& label,
               int x,
               int y,
               SDL_Color bg,
               SDL_Color fg,
               int& outNextX) {
    int tw = tr.measureWidth(tr.small(), label);
    int bw = tw + 14;
    int bh = 22;
    fillRect(r, x, y, bw, bh, bg);
    tr.draw(tr.small(), label, x + 7, y + 3, fg);
    outNextX = x + bw + 8;
}

std::string formatTimeSec(double sec) {
    if (sec < 0.0) sec = 0.0;
    int total = static_cast<int>(sec);
    int h = total / 3600;
    int m = (total % 3600) / 60;
    int s = total % 60;
    char buf[32];
    if (h > 0) {
        std::snprintf(buf, sizeof(buf), "%d:%02d:%02d", h, m, s);
    } else {
        std::snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
    }
    return buf;
}

bool openSwitchKeyboard(const std::string& header,
                        const std::string& guide,
                        const std::string& initial,
                        std::string& outText,
                        size_t maxLen = 512) {
    SwkbdConfig kbd;
    Result rc = swkbdCreate(&kbd, 0);
    if (R_FAILED(rc)) return false;

    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetHeaderText(&kbd, header.c_str());
    swkbdConfigSetGuideText(&kbd, guide.c_str());
    swkbdConfigSetInitialText(&kbd, initial.c_str());
    swkbdConfigSetStringLenMax(&kbd, static_cast<u32>(maxLen));

    std::vector<char> buf(maxLen + 1, '\0');
    rc = swkbdShow(&kbd, buf.data(), buf.size());
    swkbdClose(&kbd);

    if (R_SUCCEEDED(rc)) {
        outText = hajin::trim(std::string(buf.data()));
        return true;
    }
    return false;
}

struct AsyncPlaylistLoad {
    std::atomic<bool> active{false};
    std::atomic<bool> finished{false};
    bool success = false;
    std::string sourceName;
    std::string sourceLocation;
    std::string errorMsg;
    std::vector<hajin::Channel> channels;
    std::mutex mtx;
    std::thread worker;

    void joinIfNeeded() {
        if (worker.joinable()) worker.join();
    }
};

struct RepeatTimer {
    u64 lastDir = 0;
    Uint32 nextTick = 0;

    u64 filterHeld(u64 kDown, u64 kHeld, Uint32 now) {
        const u64 dirMask = HidNpadButton_AnyUp | HidNpadButton_AnyDown |
                            HidNpadButton_AnyLeft | HidNpadButton_AnyRight;
        u64 downDirs = kDown & dirMask;
        u64 heldDirs = kHeld & dirMask;

        if (downDirs) {
            lastDir = downDirs;
            nextTick = now + 310;
            return downDirs;
        }
        if (heldDirs && (heldDirs & lastDir)) {
            if (now >= nextTick) {
                nextTick = now + 62;
                return heldDirs & lastDir;
            }
            return 0;
        }
        lastDir = 0;
        return 0;
    }
};

const char* tabLabel(AppTab tab) {
    switch (tab) {
        case AppTab::Live:      return "Ao Vivo";
        case AppTab::Movies:    return "Filmes";
        case AppTab::Series:    return "Séries";
        case AppTab::Favorites: return "Favoritos";
        case AppTab::Lists:     return "Listas";
    }
    return "";
}

const char* aspectModeLabel(hajin::AspectMode mode) {
    switch (mode) {
        case hajin::AspectMode::Fit:       return "Ajustar";
        case hajin::AspectMode::Fill:      return "Preencher";
        case hajin::AspectMode::Force16x9: return "16:9";
    }
    return "Ajustar";
}

class HajinApp {
public:
    bool init() {
        hajin::ensureDirectories();
        config_ = hajin::loadConfig();
        favorites_ = hajin::loadFavorites();
        refreshAllPlaylists();

        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0) return false;
        if (TTF_Init() < 0) return false;

        window_ = SDL_CreateWindow(
            "HajinTV",
            SDL_WINDOWPOS_CENTERED,
            SDL_WINDOWPOS_CENTERED,
            SCREEN_W,
            SCREEN_H,
            SDL_WINDOW_FULLSCREEN);
        if (!window_) return false;

        renderer_ = SDL_CreateRenderer(
            window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!renderer_) {
            renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
        }
        if (!renderer_) return false;

        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_RenderSetLogicalSize(renderer_, SCREEN_W, SCREEN_H);

        if (!text_.init(renderer_)) return false;
        player_.init();

        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&pad_);

        // Auto-load last playlist or first available list; otherwise open Lists tab
        int autoIdx = findAutoStartPlaylist();
        if (autoIdx >= 0) {
            startLoadingPlaylist(playlists_[autoIdx]);
        } else {
            currentTab_ = AppTab::Lists;
            focusPane_ = FocusPane::Groups;
            setToast("Adicione um link M3U ou coloque ficheiros .m3u em sdmc:/switch/HajinTV/");
        }

        return true;
    }

    void run() {
        bool running = true;
        while (appletMainLoop() && running) {
            Uint32 now = SDL_GetTicks();

            // Check async playlist load completion
            pollPlaylistLoader();

            // Process SDL events (quit & touch)
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) {
                    running = false;
                } else if (ev.type == SDL_FINGERDOWN) {
                    int tx = static_cast<int>(ev.tfinger.x * SCREEN_W);
                    int ty = static_cast<int>(ev.tfinger.y * SCREEN_H);
                    handleTouch(tx, ty, now);
                }
            }

            // Read native Switch controller input
            padUpdate(&pad_);
            u64 kDown = padGetButtonsDown(&pad_);
            u64 kHeld = padGetButtons(&pad_);
            u64 kDir = repeat_.filterHeld(kDown, kHeld, now);

            if (!loader_.active.load()) {
                if (mode_ == AppMode::Browser) {
                    if (!handleBrowserInput(kDown, kDir, now)) {
                        running = false;
                    }
                } else {
                    handlePlayerInput(kDown, kDir, now);
                }
            }

            // Render frame
            SDL_SetRenderDrawColor(renderer_, COL_BG.r, COL_BG.g, COL_BG.b, 255);
            SDL_RenderClear(renderer_);

            if (mode_ == AppMode::Browser) {
                renderBrowser(now);
            } else {
                renderPlayer(now);
            }

            if (loader_.active.load()) {
                renderLoadingOverlay(now);
            }

            if (!toastMsg_.empty() && now < toastUntil_) {
                renderToast();
            }

            SDL_RenderPresent(renderer_);
        }
    }

    void shutdown() {
        loader_.joinIfNeeded();
        player_.shutdown();
        text_.shutdown();
        if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
        if (window_) { SDL_DestroyWindow(window_); window_ = nullptr; }
        TTF_Quit();
        SDL_Quit();
    }

private:
    void setToast(const std::string& msg, Uint32 durationMs = 3600) {
        toastMsg_ = msg;
        toastUntil_ = SDL_GetTicks() + durationMs;
    }

    void refreshAllPlaylists() {
        remotePlaylists_ = hajin::loadSavedRemotePlaylists();
        localPlaylists_ = hajin::scanLocalPlaylists();
        playlists_.clear();
        playlists_.insert(playlists_.end(), remotePlaylists_.begin(), remotePlaylists_.end());
        playlists_.insert(playlists_.end(), localPlaylists_.begin(), localPlaylists_.end());

        if (selectedListIdx_ >= static_cast<int>(playlists_.size())) {
            selectedListIdx_ = std::max(0, static_cast<int>(playlists_.size()) - 1);
        }
    }

    int findAutoStartPlaylist() const {
        if (!config_.lastPlaylist.empty()) {
            for (size_t i = 0; i < playlists_.size(); ++i) {
                if (playlists_[i].location == config_.lastPlaylist) {
                    return static_cast<int>(i);
                }
            }
        }
        return playlists_.empty() ? -1 : 0;
    }

    void startLoadingPlaylist(const hajin::PlaylistSource& src) {
        if (loader_.active.load()) return;
        loader_.joinIfNeeded();

        loader_.active.store(true);
        loader_.finished.store(false);
        loader_.success = false;
        loader_.sourceName = src.name;
        loader_.sourceLocation = src.location;
        loader_.errorMsg.clear();
        loader_.channels.clear();

        hajin::AppConfig cfgCopy = config_;
        std::unordered_set<std::string> favCopy = favorites_;

        loader_.worker = std::thread([this, src, cfgCopy, favCopy]() {
            std::vector<hajin::Channel> loaded;
            std::string err;
            bool ok = hajin::loadPlaylistChannels(src, cfgCopy, favCopy, loaded, err);
            {
                std::lock_guard<std::mutex> lock(loader_.mtx);
                loader_.success = ok;
                loader_.errorMsg = err;
                if (ok) loader_.channels = std::move(loaded);
            }
            loader_.finished.store(true);
            loader_.active.store(false);
        });
    }

    void pollPlaylistLoader() {
        if (!loader_.finished.exchange(false)) return;
        loader_.joinIfNeeded();

        bool ok = false;
        std::string err;
        {
            std::lock_guard<std::mutex> lock(loader_.mtx);
            ok = loader_.success;
            err = loader_.errorMsg;
            if (ok) {
                channels_ = std::move(loader_.channels);
            }
        }

        if (ok) {
            activePlaylistName_ = loader_.sourceName;
            activePlaylistLocation_ = loader_.sourceLocation;
            config_.lastPlaylist = activePlaylistLocation_;
            hajin::saveConfig(config_);
            recountCategories();

            if (currentTab_ == AppTab::Lists) {
                if (liveCount_ > 0) currentTab_ = AppTab::Live;
                else if (movieCount_ > 0) currentTab_ = AppTab::Movies;
                else if (seriesCount_ > 0) currentTab_ = AppTab::Series;
            }
            rebuildView(true);
            setToast("Lista carregada: " + activePlaylistName_ +
                     " (" + std::to_string(channels_.size()) + " itens)");
        } else {
            setToast("Erro ao carregar lista: " + err, 4500);
        }
    }

    void recountCategories() {
        liveCount_ = movieCount_ = seriesCount_ = favCount_ = 0;
        for (const auto& ch : channels_) {
            if (ch.category == hajin::MediaCategory::Live) ++liveCount_;
            else if (ch.category == hajin::MediaCategory::Movies) ++movieCount_;
            else ++seriesCount_;
            if (ch.isFavorite) ++favCount_;
        }
    }

    bool channelMatchesTab(const hajin::Channel& ch, AppTab tab) const {
        switch (tab) {
            case AppTab::Live:      return ch.category == hajin::MediaCategory::Live;
            case AppTab::Movies:    return ch.category == hajin::MediaCategory::Movies;
            case AppTab::Series:    return ch.category == hajin::MediaCategory::Series;
            case AppTab::Favorites: return ch.isFavorite;
            case AppTab::Lists:     return false;
        }
        return false;
    }

    void rebuildView(bool resetSelection) {
        if (currentTab_ == AppTab::Lists) return;

        std::string prevGroup = (selectedGroupIdx_ >= 0 && selectedGroupIdx_ < static_cast<int>(groups_.size()))
                                    ? groups_[selectedGroupIdx_].first
                                    : "";

        std::string normQuery = hajin::normalizeSearch(searchQuery_);

        // Build groups list with counts
        std::unordered_map<std::string, int> groupCounts;
        int totalMatching = 0;
        for (const auto& ch : channels_) {
            if (!channelMatchesTab(ch, currentTab_)) continue;
            if (!normQuery.empty()) {
                if (hajin::normalizeSearch(ch.title).find(normQuery) == std::string::npos &&
                    hajin::normalizeSearch(ch.group).find(normQuery) == std::string::npos) {
                    continue;
                }
            }
            ++totalMatching;
            groupCounts[ch.group]++;
        }

        groups_.clear();
        groups_.emplace_back("Todos", totalMatching);
        std::vector<std::pair<std::string, int>> sortedGroups(groupCounts.begin(), groupCounts.end());
        std::sort(sortedGroups.begin(), sortedGroups.end(), [](const auto& a, const auto& b) {
            return hajin::normalizeSearch(a.first) < hajin::normalizeSearch(b.first);
        });
        for (auto& g : sortedGroups) {
            groups_.push_back(std::move(g));
        }

        if (resetSelection) {
            selectedGroupIdx_ = 0;
            groupScroll_ = 0;
        } else {
            selectedGroupIdx_ = 0;
            for (size_t i = 0; i < groups_.size(); ++i) {
                if (groups_[i].first == prevGroup) {
                    selectedGroupIdx_ = static_cast<int>(i);
                    break;
                }
            }
        }

        rebuildFilteredItems(resetSelection);
    }

    void rebuildFilteredItems(bool resetItemCursor) {
        filteredIndices_.clear();
        if (currentTab_ == AppTab::Lists) return;

        std::string selectedGroup = (selectedGroupIdx_ > 0 && selectedGroupIdx_ < static_cast<int>(groups_.size()))
                                        ? groups_[selectedGroupIdx_].first
                                        : "";
        std::string normQuery = hajin::normalizeSearch(searchQuery_);

        for (size_t i = 0; i < channels_.size(); ++i) {
            const auto& ch = channels_[i];
            if (!channelMatchesTab(ch, currentTab_)) continue;
            if (!selectedGroup.empty() && ch.group != selectedGroup) continue;
            if (!normQuery.empty()) {
                if (hajin::normalizeSearch(ch.title).find(normQuery) == std::string::npos &&
                    hajin::normalizeSearch(ch.group).find(normQuery) == std::string::npos) {
                    continue;
                }
            }
            filteredIndices_.push_back(i);
        }

        if (resetItemCursor) {
            selectedItemIdx_ = 0;
            itemScroll_ = 0;
        } else if (selectedItemIdx_ >= static_cast<int>(filteredIndices_.size())) {
            selectedItemIdx_ = std::max(0, static_cast<int>(filteredIndices_.size()) - 1);
        }
        clampScrolls();
    }

    void clampScrolls() {
        constexpr int maxVisibleGroups = 11;
        constexpr int maxVisibleItems = 9;
        constexpr int maxVisibleLists = 8;

        if (selectedGroupIdx_ < groupScroll_) groupScroll_ = selectedGroupIdx_;
        if (selectedGroupIdx_ >= groupScroll_ + maxVisibleGroups) {
            groupScroll_ = selectedGroupIdx_ - maxVisibleGroups + 1;
        }
        if (groupScroll_ < 0) groupScroll_ = 0;

        if (selectedItemIdx_ < itemScroll_) itemScroll_ = selectedItemIdx_;
        if (selectedItemIdx_ >= itemScroll_ + maxVisibleItems) {
            itemScroll_ = selectedItemIdx_ - maxVisibleItems + 1;
        }
        if (itemScroll_ < 0) itemScroll_ = 0;

        if (selectedListIdx_ < listScroll_) listScroll_ = selectedListIdx_;
        if (selectedListIdx_ >= listScroll_ + maxVisibleLists) {
            listScroll_ = selectedListIdx_ - maxVisibleLists + 1;
        }
        if (listScroll_ < 0) listScroll_ = 0;
    }

    void toggleFavoriteAt(size_t channelIndex) {
        if (channelIndex >= channels_.size()) return;
        auto& ch = channels_[channelIndex];
        ch.isFavorite = !ch.isFavorite;
        if (ch.isFavorite) {
            favorites_.insert(ch.url);
            setToast("Adicionado aos Favoritos: " + ch.title, 2200);
        } else {
            favorites_.erase(ch.url);
            setToast("Removido dos Favoritos: " + ch.title, 2200);
        }
        hajin::saveFavorites(favorites_);
        recountCategories();
        if (currentTab_ == AppTab::Favorites) {
            rebuildView(false);
        }
    }

    void playChannelFromFiltered(int filteredPos) {
        if (filteredPos < 0 || filteredPos >= static_cast<int>(filteredIndices_.size())) return;
        playingFilteredPos_ = filteredPos;
        size_t chIdx = filteredIndices_[filteredPos];
        const auto& ch = channels_[chIdx];

        std::string effUa = !ch.userAgent.empty() ? ch.userAgent : config_.defaultUserAgent;
        std::string effRef = !ch.referer.empty() ? ch.referer : config_.defaultReferer;
        bool isLiveHint = (ch.category == hajin::MediaCategory::Live);

        player_.open(ch.url, effUa, effRef, ch.title, ch.group, isLiveHint);
        mode_ = AppMode::Player;
        showHudUntil_ = SDL_GetTicks() + 4500;
    }

    void triggerSearchKeyboard() {
        std::string result;
        if (openSwitchKeyboard("Pesquisar no HajinTV",
                               "Digite o nome do canal, filme, série ou grupo (vazio para limpar)",
                               searchQuery_,
                               result,
                               128)) {
            searchQuery_ = result;
            if (currentTab_ == AppTab::Lists) {
                currentTab_ = AppTab::Live;
            }
            rebuildView(true);
            focusPane_ = FocusPane::Items;
            if (searchQuery_.empty()) {
                setToast("Pesquisa limpa.");
            } else {
                setToast("Pesquisa: \"" + searchQuery_ + "\" (" +
                         std::to_string(filteredIndices_.size()) + " resultados)");
            }
        }
    }

    void executeListsAction(int actionIdx) {
        switch (actionIdx) {
            case 0: { // Add M3U URL
                std::string url;
                if (!openSwitchKeyboard("Adicionar Lista M3U por Link",
                                        "Cole ou digite o URL http:// ou https:// da lista M3U",
                                        "https://",
                                        url,
                                        512)) {
                    return;
                }
                if (!hajin::isHttpUrl(url)) {
                    setToast("Link invalido. Use um URL http:// ou https://", 3500);
                    return;
                }
                std::string name;
                std::string suggested = hajin::derivePlaylistName(url);
                if (!openSwitchKeyboard("Nome da Lista",
                                        "Opcional: escolha um nome para identificar esta lista",
                                        suggested,
                                        name,
                                        64) || name.empty()) {
                    name = suggested;
                }

                hajin::PlaylistSource src;
                src.name = name;
                src.location = url;
                src.isLocal = false;

                remotePlaylists_.push_back(src);
                hajin::saveRemotePlaylists(remotePlaylists_);
                refreshAllPlaylists();
                startLoadingPlaylist(src);
                break;
            }
            case 1: { // Rescan local SD card files
                refreshAllPlaylists();
                setToast("Pasta sdmc:/switch/HajinTV/ atualizada (" +
                         std::to_string(localPlaylists_.size()) + " ficheiros locais)");
                break;
            }
            case 2: { // Edit default User-Agent
                std::string ua;
                if (openSwitchKeyboard("User-Agent Padrao",
                                       "Cabecalho User-Agent enviado nas listas e streams (vazio = padrao)",
                                       config_.defaultUserAgent,
                                       ua,
                                       256)) {
                    config_.defaultUserAgent = ua.empty() ? hajin::DEFAULT_USER_AGENT : ua;
                    hajin::saveConfig(config_);
                    setToast("User-Agent atualizado.");
                }
                break;
            }
            case 3: { // Edit default Referer
                std::string ref;
                if (openSwitchKeyboard("Referer Padrao",
                                       "Cabecalho Referer enviado nas listas e streams (vazio para limpar)",
                                       config_.defaultReferer,
                                       ref,
                                       256)) {
                    config_.defaultReferer = ref;
                    hajin::saveConfig(config_);
                    setToast(ref.empty() ? "Referer padrao removido." : "Referer padrao atualizado.");
                }
                break;
            }
            case 4: { // Reload active playlist
                if (activePlaylistLocation_.empty()) {
                    setToast("Nenhuma lista ativa para recarregar.");
                    return;
                }
                for (const auto& p : playlists_) {
                    if (p.location == activePlaylistLocation_) {
                        startLoadingPlaylist(p);
                        return;
                    }
                }
                hajin::PlaylistSource tmp;
                tmp.name = activePlaylistName_;
                tmp.location = activePlaylistLocation_;
                tmp.isLocal = !hajin::isHttpUrl(tmp.location);
                startLoadingPlaylist(tmp);
                break;
            }
        }
    }

    void editSelectedPlaylistHeaders() {
        if (selectedListIdx_ < 0 || selectedListIdx_ >= static_cast<int>(playlists_.size())) return;
        auto& chosen = playlists_[selectedListIdx_];
        if (chosen.isLocal) {
            setToast("Ficheiros locais usam os cabecalhos do M3U ou os padroes globais.");
            return;
        }

        std::string ua = chosen.userAgent;
        if (openSwitchKeyboard("User-Agent da Lista: " + chosen.name,
                               "Deixe vazio para usar o User-Agent padrao",
                               ua,
                               ua,
                               256)) {
            chosen.userAgent = ua;
        }
        std::string ref = chosen.referer;
        if (openSwitchKeyboard("Referer da Lista: " + chosen.name,
                               "Deixe vazio para usar o Referer padrao",
                               ref,
                               ref,
                               256)) {
            chosen.referer = ref;
        }

        for (auto& r : remotePlaylists_) {
            if (r.location == chosen.location) {
                r.userAgent = chosen.userAgent;
                r.referer = chosen.referer;
                break;
            }
        }
        hajin::saveRemotePlaylists(remotePlaylists_);
        setToast("Cabecalhos guardados para " + chosen.name);
    }

    void deleteSelectedRemotePlaylist() {
        if (selectedListIdx_ < 0 || selectedListIdx_ >= static_cast<int>(playlists_.size())) return;
        const auto chosen = playlists_[selectedListIdx_];
        if (chosen.isLocal) {
            setToast("Ficheiros locais devem ser removidos diretamente do cartao SD.");
            return;
        }
        remotePlaylists_.erase(
            std::remove_if(remotePlaylists_.begin(), remotePlaylists_.end(),
                           [&](const hajin::PlaylistSource& p) { return p.location == chosen.location; }),
            remotePlaylists_.end());
        hajin::saveRemotePlaylists(remotePlaylists_);
        refreshAllPlaylists();
        setToast("Link removido: " + chosen.name);
    }

    void switchTab(AppTab newTab) {
        if (currentTab_ == newTab) return;
        currentTab_ = newTab;
        if (currentTab_ == AppTab::Lists) {
            focusPane_ = FocusPane::Groups;
            selectedListAction_ = 0;
        } else {
            rebuildView(true);
            focusPane_ = filteredIndices_.empty() ? FocusPane::Groups : FocusPane::Items;
        }
    }

    bool handleBrowserInput(u64 kDown, u64 kDir, Uint32 /*now*/) {
        if (kDown & HidNpadButton_Plus) {
            return false; // Exit homebrew cleanly
        }

        // Switch tabs with L / R
        if (kDown & HidNpadButton_L) {
            int idx = (static_cast<int>(currentTab_) + 4) % 5;
            switchTab(static_cast<AppTab>(idx));
            return true;
        }
        if (kDown & HidNpadButton_R) {
            int idx = (static_cast<int>(currentTab_) + 1) % 5;
            switchTab(static_cast<AppTab>(idx));
            return true;
        }

        // Open native Switch keyboard for search with X
        if (kDown & HidNpadButton_X) {
            triggerSearchKeyboard();
            return true;
        }

        // Lists tab controls
        if (currentTab_ == AppTab::Lists) {
            constexpr int numActions = 5;
            if (kDir & HidNpadButton_AnyLeft) {
                focusPane_ = FocusPane::Groups;
            } else if (kDir & HidNpadButton_AnyRight) {
                if (!playlists_.empty()) focusPane_ = FocusPane::Items;
            } else if (kDir & HidNpadButton_AnyUp) {
                if (focusPane_ == FocusPane::Groups) {
                    selectedListAction_ = (selectedListAction_ + numActions - 1) % numActions;
                } else if (!playlists_.empty()) {
                    selectedListIdx_ = std::max(0, selectedListIdx_ - 1);
                    clampScrolls();
                }
            } else if (kDir & HidNpadButton_AnyDown) {
                if (focusPane_ == FocusPane::Groups) {
                    selectedListAction_ = (selectedListAction_ + 1) % numActions;
                } else if (!playlists_.empty()) {
                    selectedListIdx_ = std::min(static_cast<int>(playlists_.size()) - 1, selectedListIdx_ + 1);
                    clampScrolls();
                }
            }

            if (kDown & HidNpadButton_A) {
                if (focusPane_ == FocusPane::Groups) {
                    executeListsAction(selectedListAction_);
                } else if (selectedListIdx_ >= 0 && selectedListIdx_ < static_cast<int>(playlists_.size())) {
                    startLoadingPlaylist(playlists_[selectedListIdx_]);
                }
            } else if (kDown & HidNpadButton_Y && focusPane_ == FocusPane::Items) {
                editSelectedPlaylistHeaders();
            } else if (kDown & HidNpadButton_Minus && focusPane_ == FocusPane::Items) {
                deleteSelectedRemotePlaylist();
            }
            return true;
        }

        // Media tabs controls (Ao Vivo / Filmes / Séries / Favoritos)
        if (kDown & HidNpadButton_Minus && !searchQuery_.empty()) {
            searchQuery_.clear();
            rebuildView(true);
            setToast("Filtro de pesquisa limpo.");
            return true;
        }

        if (kDir & HidNpadButton_AnyLeft) {
            focusPane_ = FocusPane::Groups;
        } else if (kDir & HidNpadButton_AnyRight) {
            if (!filteredIndices_.empty()) focusPane_ = FocusPane::Items;
        } else if (kDir & HidNpadButton_AnyUp) {
            if (focusPane_ == FocusPane::Groups && !groups_.empty()) {
                selectedGroupIdx_ = std::max(0, selectedGroupIdx_ - 1);
                rebuildFilteredItems(true);
            } else if (focusPane_ == FocusPane::Items && !filteredIndices_.empty()) {
                selectedItemIdx_ = std::max(0, selectedItemIdx_ - 1);
                clampScrolls();
            }
        } else if (kDir & HidNpadButton_AnyDown) {
            if (focusPane_ == FocusPane::Groups && !groups_.empty()) {
                selectedGroupIdx_ = std::min(static_cast<int>(groups_.size()) - 1, selectedGroupIdx_ + 1);
                rebuildFilteredItems(true);
            } else if (focusPane_ == FocusPane::Items && !filteredIndices_.empty()) {
                selectedItemIdx_ = std::min(static_cast<int>(filteredIndices_.size()) - 1, selectedItemIdx_ + 1);
                clampScrolls();
            }
        }

        // Fast page scroll with ZL / ZR
        if (kDown & HidNpadButton_ZL) {
            if (focusPane_ == FocusPane::Groups && !groups_.empty()) {
                selectedGroupIdx_ = std::max(0, selectedGroupIdx_ - 8);
                rebuildFilteredItems(true);
            } else if (!filteredIndices_.empty()) {
                selectedItemIdx_ = std::max(0, selectedItemIdx_ - 9);
                clampScrolls();
            }
        }
        if (kDown & HidNpadButton_ZR) {
            if (focusPane_ == FocusPane::Groups && !groups_.empty()) {
                selectedGroupIdx_ = std::min(static_cast<int>(groups_.size()) - 1, selectedGroupIdx_ + 8);
                rebuildFilteredItems(true);
            } else if (!filteredIndices_.empty()) {
                selectedItemIdx_ = std::min(static_cast<int>(filteredIndices_.size()) - 1, selectedItemIdx_ + 9);
                clampScrolls();
            }
        }

        if (kDown & HidNpadButton_A) {
            if (focusPane_ == FocusPane::Groups) {
                if (!filteredIndices_.empty()) focusPane_ = FocusPane::Items;
            } else if (selectedItemIdx_ >= 0 && selectedItemIdx_ < static_cast<int>(filteredIndices_.size())) {
                playChannelFromFiltered(selectedItemIdx_);
            }
        } else if (kDown & HidNpadButton_Y) {
            if (focusPane_ == FocusPane::Items &&
                selectedItemIdx_ >= 0 && selectedItemIdx_ < static_cast<int>(filteredIndices_.size())) {
                toggleFavoriteAt(filteredIndices_[selectedItemIdx_]);
            }
        } else if (kDown & HidNpadButton_B) {
            if (focusPane_ == FocusPane::Items) {
                focusPane_ = FocusPane::Groups;
            } else if (!searchQuery_.empty()) {
                searchQuery_.clear();
                rebuildView(true);
            }
        }

        return true;
    }

    void handlePlayerInput(u64 kDown, u64 kDir, Uint32 now) {
        if (kDown || kDir) {
            showHudUntil_ = now + 4500;
        }

        if (kDown & HidNpadButton_B) {
            player_.stop();
            mode_ = AppMode::Browser;
            return;
        }

        if (kDown & HidNpadButton_A) {
            if (player_.state() == hajin::PlayerState::Error ||
                player_.state() == hajin::PlayerState::Ended) {
                playChannelFromFiltered(playingFilteredPos_);
            } else {
                player_.togglePause();
            }
            return;
        }

        if (kDown & HidNpadButton_Plus) {
            player_.togglePause();
            return;
        }

        if (kDown & HidNpadButton_X) {
            int next = (static_cast<int>(aspectMode_) + 1) % 3;
            aspectMode_ = static_cast<hajin::AspectMode>(next);
            setToast(std::string("Proporcao: ") + aspectModeLabel(aspectMode_), 1800);
            return;
        }

        if (kDown & HidNpadButton_Y) {
            if (playingFilteredPos_ >= 0 &&
                playingFilteredPos_ < static_cast<int>(filteredIndices_.size())) {
                toggleFavoriteAt(filteredIndices_[playingFilteredPos_]);
            }
            return;
        }

        if (kDown & HidNpadButton_L) {
            player_.adjustVolume(-10);
            return;
        }
        if (kDown & HidNpadButton_R) {
            player_.adjustVolume(10);
            return;
        }
        if (kDown & HidNpadButton_Minus) {
            player_.toggleMute();
            return;
        }

        // Seek VOD left/right
        if (kDir & HidNpadButton_AnyLeft) {
            player_.seekRelative(-10.0);
        } else if (kDir & HidNpadButton_AnyRight) {
            player_.seekRelative(10.0);
        }

        // Previous / Next channel in current filtered list
        if ((kDown & HidNpadButton_ZL) || (kDown & HidNpadButton_AnyUp)) {
            if (!filteredIndices_.empty() && playingFilteredPos_ > 0) {
                selectedItemIdx_ = playingFilteredPos_ - 1;
                clampScrolls();
                playChannelFromFiltered(playingFilteredPos_ - 1);
            }
        } else if ((kDown & HidNpadButton_ZR) || (kDown & HidNpadButton_AnyDown)) {
            if (!filteredIndices_.empty() &&
                playingFilteredPos_ + 1 < static_cast<int>(filteredIndices_.size())) {
                selectedItemIdx_ = playingFilteredPos_ + 1;
                clampScrolls();
                playChannelFromFiltered(playingFilteredPos_ + 1);
            }
        }
    }

    void handleTouch(int tx, int ty, Uint32 now) {
        if (loader_.active.load()) return;

        if (mode_ == AppMode::Player) {
            if (now < showHudUntil_ && ty > SCREEN_H - 95 && tx < 220) {
                player_.stop();
                mode_ = AppMode::Browser;
            } else {
                showHudUntil_ = (now < showHudUntil_) ? 0 : (now + 4500);
            }
            return;
        }

        // Top tabs bar (y: 12..62)
        if (ty >= 12 && ty <= 64) {
            // Search box on right (x: 970..1256)
            if (tx >= 970 && tx <= 1256) {
                triggerSearchKeyboard();
                return;
            }
            // Tabs (x: 240..940)
            int tabX = 240;
            for (int i = 0; i < 5; ++i) {
                int tabW = 132;
                if (tx >= tabX && tx <= tabX + tabW) {
                    switchTab(static_cast<AppTab>(i));
                    return;
                }
                tabX += tabW + 8;
            }
        }

        // Touch in Lists tab
        if (currentTab_ == AppTab::Lists) {
            if (tx >= 24 && tx <= 350 && ty >= 116) {
                int idx = (ty - 116) / 62;
                if (idx >= 0 && idx < 5) {
                    focusPane_ = FocusPane::Groups;
                    selectedListAction_ = idx;
                    executeListsAction(idx);
                }
            } else if (tx >= 374 && tx <= 1256 && ty >= 116) {
                int rel = (ty - 116) / 66;
                int idx = listScroll_ + rel;
                if (idx >= 0 && idx < static_cast<int>(playlists_.size())) {
                    focusPane_ = FocusPane::Items;
                    selectedListIdx_ = idx;
                    startLoadingPlaylist(playlists_[idx]);
                }
            }
            return;
        }

        // Touch in Media tabs
        if (tx >= 24 && tx <= 316 && ty >= 112 && ty <= 660) {
            int rel = (ty - 112) / 48;
            int idx = groupScroll_ + rel;
            if (idx >= 0 && idx < static_cast<int>(groups_.size())) {
                focusPane_ = FocusPane::Groups;
                selectedGroupIdx_ = idx;
                rebuildFilteredItems(true);
            }
        } else if (tx >= 336 && tx <= 1256 && ty >= 112 && ty <= 660) {
            int rel = (ty - 112) / 60;
            int idx = itemScroll_ + rel;
            if (idx >= 0 && idx < static_cast<int>(filteredIndices_.size())) {
                focusPane_ = FocusPane::Items;
                selectedItemIdx_ = idx;
                playChannelFromFiltered(idx);
            }
        }
    }

    void renderTopBar() {
        fillRect(renderer_, 0, 0, SCREEN_W, 74, COL_SURFACE);
        fillRect(renderer_, 0, 73, SCREEN_W, 1, COL_BORDER);

        // HajinTV brand logo
        fillRect(renderer_, 24, 18, 8, 38, COL_ACCENT);
        fillRect(renderer_, 32, 18, 4, 38, COL_CYAN);
        text_.draw(text_.title(), "HAJIN", 46, 20, COL_TEXT);
        int tvX = 46 + text_.measureWidth(text_.title(), "HAJIN") + 4;
        text_.draw(text_.title(), "TV", tvX, 20, COL_ACCENT);

        // 5 Tabs
        int tabX = 240;
        for (int i = 0; i < 5; ++i) {
            AppTab t = static_cast<AppTab>(i);
            bool active = (currentTab_ == t);
            int tabW = 132;
            fillRect(renderer_, tabX, 16, tabW, 42, active ? COL_ACCENT_SOFT : COL_PANEL);
            if (active) {
                fillRect(renderer_, tabX, 55, tabW, 3, COL_ACCENT);
                strokeRect(renderer_, tabX, 16, tabW, 42, COL_ACCENT);
            } else {
                strokeRect(renderer_, tabX, 16, tabW, 42, COL_BORDER);
            }
            text_.draw(text_.body(), tabLabel(t), tabX + tabW / 2, 26,
                       active ? COL_TEXT : COL_TEXT_MUTED, 0, true);
            tabX += tabW + 8;
        }

        // Search pill on right
        int sx = 970, sy = 16, sw = 286, sh = 42;
        bool hasQuery = !searchQuery_.empty();
        fillRect(renderer_, sx, sy, sw, sh, hasQuery ? COL_ACCENT_SOFT : COL_PANEL);
        strokeRect(renderer_, sx, sy, sw, sh, hasQuery ? COL_CYAN : COL_BORDER);
        std::string searchLabel = hasQuery ? ("Pesquisa: " + searchQuery_) : "[X] Pesquisar...";
        text_.draw(text_.small(), searchLabel, sx + 14, sy + 12,
                   hasQuery ? COL_TEXT : COL_TEXT_MUTED, sw - 28);
    }

    void renderFooter(const std::string& leftHint, const std::string& rightHint) {
        fillRect(renderer_, 0, SCREEN_H - 42, SCREEN_W, 42, COL_SURFACE);
        fillRect(renderer_, 0, SCREEN_H - 42, SCREEN_W, 1, COL_BORDER);
        text_.draw(text_.small(), leftHint, 24, SCREEN_H - 30, COL_TEXT_MUTED, 860);
        int rw = text_.measureWidth(text_.small(), rightHint);
        text_.draw(text_.small(), rightHint, SCREEN_W - 24 - rw, SCREEN_H - 30, COL_TEXT_DIM);
    }

    void renderBrowser(Uint32 /*now*/) {
        renderTopBar();
        if (currentTab_ == AppTab::Lists) {
            renderListsTab();
        } else {
            renderMediaTab();
        }
    }

    void renderMediaTab() {
        // Left Sidebar: Categories / Groups
        const int sideX = 24, sideY = 86, sideW = 294, sideH = 578;
        fillRect(renderer_, sideX, sideY, sideW, sideH, COL_SURFACE);
        strokeRect(renderer_, sideX, sideY, sideW, sideH,
                   focusPane_ == FocusPane::Groups ? COL_ACCENT : COL_BORDER);

        text_.draw(text_.small(), "CATEGORIAS", sideX + 16, sideY + 10, COL_TEXT_DIM);

        constexpr int maxVisibleGroups = 11;
        int rowY = sideY + 34;
        for (int i = 0; i < maxVisibleGroups; ++i) {
            int idx = groupScroll_ + i;
            if (idx >= static_cast<int>(groups_.size())) break;

            bool isSelected = (idx == selectedGroupIdx_);
            bool isFocused = isSelected && (focusPane_ == FocusPane::Groups);

            SDL_Color bg = isFocused ? COL_CARD_FOCUS : (isSelected ? COL_ACCENT_SOFT : COL_SURFACE);
            fillRect(renderer_, sideX + 8, rowY, sideW - 16, 44, bg);
            if (isSelected) {
                fillRect(renderer_, sideX + 8, rowY, 4, 44, isFocused ? COL_CYAN : COL_ACCENT);
            }

            const auto& grp = groups_[idx];
            std::string cntStr = std::to_string(grp.second);
            int cntW = text_.measureWidth(text_.small(), cntStr);

            text_.draw(text_.body(), grp.first, sideX + 20, rowY + 11,
                       isSelected ? COL_TEXT : COL_TEXT_MUTED, sideW - 48 - cntW);
            text_.draw(text_.small(), cntStr, sideX + sideW - 18 - cntW, rowY + 13,
                       isSelected ? COL_CYAN : COL_TEXT_DIM);
            rowY += 48;
        }

        // Right Pane: Items List
        const int mainX = 334, mainY = 86, mainW = 922, mainH = 578;
        fillRect(renderer_, mainX, mainY, mainW, mainH, COL_SURFACE);
        strokeRect(renderer_, mainX, mainY, mainW, mainH,
                   focusPane_ == FocusPane::Items ? COL_ACCENT : COL_BORDER);

        std::string headerTitle = std::string(tabLabel(currentTab_));
        if (selectedGroupIdx_ > 0 && selectedGroupIdx_ < static_cast<int>(groups_.size())) {
            headerTitle += "  /  " + groups_[selectedGroupIdx_].first;
        }
        std::string countInfo = std::to_string(filteredIndices_.size()) + " itens";
        if (!activePlaylistName_.empty()) {
            countInfo = activePlaylistName_ + "  •  " + countInfo;
        }
        text_.draw(text_.small(), headerTitle, mainX + 18, mainY + 10, COL_CYAN, 520);
        int ciW = text_.measureWidth(text_.small(), countInfo);
        text_.draw(text_.small(), countInfo, mainX + mainW - 18 - ciW, mainY + 10, COL_TEXT_DIM);

        if (filteredIndices_.empty()) {
            std::string emptyTitle = channels_.empty()
                                         ? "Nenhuma lista M3U carregada"
                                         : "Nenhum item encontrado nesta aba";
            std::string emptySub = channels_.empty()
                                       ? "Use [R] para ir a aba Listas e adicionar um link ou ler do cartao SD."
                                       : (searchQuery_.empty()
                                              ? "Experimente outra aba ou adicione canais aos Favoritos com [Y]."
                                              : "Pressione [-] para limpar a pesquisa atual.");
            text_.draw(text_.heading(), emptyTitle, mainX + mainW / 2, mainY + 230, COL_TEXT_MUTED, 0, true);
            text_.draw(text_.small(), emptySub, mainX + mainW / 2, mainY + 266, COL_TEXT_DIM, 0, true);
        } else {
            constexpr int maxVisibleItems = 9;
            int iy = mainY + 34;
            for (int i = 0; i < maxVisibleItems; ++i) {
                int idx = itemScroll_ + i;
                if (idx >= static_cast<int>(filteredIndices_.size())) break;

                const auto& ch = channels_[filteredIndices_[idx]];
                bool isSel = (idx == selectedItemIdx_) && (focusPane_ == FocusPane::Items);

                fillRect(renderer_, mainX + 12, iy, mainW - 32, 54, isSel ? COL_CARD_FOCUS : COL_CARD);
                if (isSel) {
                    fillRect(renderer_, mainX + 12, iy, 5, 54, COL_ACCENT);
                    strokeRect(renderer_, mainX + 12, iy, mainW - 32, 54, COL_ACCENT);
                } else {
                    strokeRect(renderer_, mainX + 12, iy, mainW - 32, 54, COL_BORDER);
                }

                // Category dot
                SDL_Color dotCol = COL_LIVE_RED;
                if (ch.category == hajin::MediaCategory::Movies) dotCol = COL_ACCENT;
                else if (ch.category == hajin::MediaCategory::Series) dotCol = COL_CYAN;
                fillRect(renderer_, mainX + 26, iy + 22, 10, 10, dotCol);

                // Title & group
                text_.draw(text_.body(), ch.title, mainX + 48, iy + 7,
                           COL_TEXT, mainW - 260);
                text_.draw(text_.small(), ch.group, mainX + 48, iy + 30,
                           COL_TEXT_MUTED, mainW - 280);

                // Right-side badges (FAV, UA, REF)
                int badgeX = mainX + mainW - 205;
                if (ch.isFavorite) {
                    drawBadge(renderer_, text_, "FAV", badgeX, iy + 16, {66, 52, 14, 255}, COL_GOLD, badgeX);
                }
                if (!ch.userAgent.empty()) {
                    drawBadge(renderer_, text_, "UA", badgeX, iy + 16, COL_BADGE_BG, COL_BADGE_TXT, badgeX);
                }
                if (!ch.referer.empty()) {
                    drawBadge(renderer_, text_, "REF", badgeX, iy + 16, COL_BADGE_BG, COL_BADGE_TXT, badgeX);
                }

                iy += 60;
            }

            // Scrollbar
            if (static_cast<int>(filteredIndices_.size()) > maxVisibleItems) {
                int trackH = maxVisibleItems * 60 - 6;
                int thumbH = std::max(28, (trackH * maxVisibleItems) / static_cast<int>(filteredIndices_.size()));
                int maxScroll = static_cast<int>(filteredIndices_.size()) - maxVisibleItems;
                int thumbY = mainY + 34 + ((trackH - thumbH) * itemScroll_) / std::max(1, maxScroll);
                fillRect(renderer_, mainX + mainW - 12, mainY + 34, 5, trackH, COL_PANEL);
                fillRect(renderer_, mainX + mainW - 12, thumbY, 5, thumbH, COL_ACCENT);
            }
        }

        std::string hints = "[A] Reproduzir   [Y] Favorito   [X] Pesquisar   [L/R] Abas   [ZL/ZR] Pagina   [+] Sair";
        if (!searchQuery_.empty()) hints += "   [-] Limpar busca";
        renderFooter(hints, "Ao Vivo: " + std::to_string(liveCount_) +
                            " | Filmes: " + std::to_string(movieCount_) +
                            " | Series: " + std::to_string(seriesCount_));
    }

    void renderListsTab() {
        // Left Panel: Playlist Actions + Global Headers Info
        const int leftX = 24, leftY = 86, leftW = 330, leftH = 578;
        fillRect(renderer_, leftX, leftY, leftW, leftH, COL_SURFACE);
        strokeRect(renderer_, leftX, leftY, leftW, leftH,
                   focusPane_ == FocusPane::Groups ? COL_ACCENT : COL_BORDER);

        text_.draw(text_.small(), "GERIR LISTAS M3U", leftX + 16, leftY + 10, COL_TEXT_DIM);

        static const char* actions[5] = {
            "+ Adicionar link M3U (URL)",
            "Atualizar ficheiros do cartao SD",
            "Definir User-Agent padrao",
            "Definir Referer padrao",
            "Recarregar lista ativa"
        };

        int ay = leftY + 36;
        for (int i = 0; i < 5; ++i) {
            bool sel = (focusPane_ == FocusPane::Groups) && (selectedListAction_ == i);
            fillRect(renderer_, leftX + 12, ay, leftW - 24, 52, sel ? COL_CARD_FOCUS : COL_CARD);
            if (sel) {
                fillRect(renderer_, leftX + 12, ay, 5, 52, COL_CYAN);
                strokeRect(renderer_, leftX + 12, ay, leftW - 24, 52, COL_ACCENT);
            } else {
                strokeRect(renderer_, leftX + 12, ay, leftW - 24, 52, COL_BORDER);
            }
            text_.draw(text_.body(), actions[i], leftX + 26, ay + 15,
                       sel ? COL_TEXT : COL_TEXT_MUTED, leftW - 44);
            ay += 62;
        }

        // Global config & local directory card
        int infoY = ay + 14;
        fillRect(renderer_, leftX + 12, infoY, leftW - 24, leftY + leftH - infoY - 14, COL_PANEL);
        strokeRect(renderer_, leftX + 12, infoY, leftW - 24, leftY + leftH - infoY - 14, COL_BORDER);

        text_.draw(text_.small(), "Pasta local no SD:", leftX + 24, infoY + 12, COL_CYAN);
        text_.draw(text_.small(), "sdmc:/switch/HajinTV/", leftX + 24, infoY + 32, COL_TEXT, leftW - 48);

        text_.draw(text_.small(), "User-Agent padrao:", leftX + 24, infoY + 62, COL_TEXT_DIM);
        text_.draw(text_.small(), config_.defaultUserAgent, leftX + 24, infoY + 82, COL_TEXT_MUTED, leftW - 48);

        text_.draw(text_.small(), "Referer padrao:", leftX + 24, infoY + 112, COL_TEXT_DIM);
        text_.draw(text_.small(),
                   config_.defaultReferer.empty() ? "(nenhum)" : config_.defaultReferer,
                   leftX + 24, infoY + 132, COL_TEXT_MUTED, leftW - 48);

        text_.draw(text_.small(), "Sem login/palavra-passe — M3U direto",
                   leftX + 24, infoY + 164, COL_GREEN, leftW - 48);

        // Right Panel: Available Playlists (Links + Local SD files)
        const int rightX = 370, rightY = 86, rightW = 886, rightH = 578;
        fillRect(renderer_, rightX, rightY, rightW, rightH, COL_SURFACE);
        strokeRect(renderer_, rightX, rightY, rightW, rightH,
                   focusPane_ == FocusPane::Items ? COL_ACCENT : COL_BORDER);

        text_.draw(text_.small(), "LISTAS DISPONIVEIS (LINKS E SD)", rightX + 18, rightY + 10, COL_CYAN);
        std::string totalStr = std::to_string(playlists_.size()) + " lista(s)";
        int tw = text_.measureWidth(text_.small(), totalStr);
        text_.draw(text_.small(), totalStr, rightX + rightW - 18 - tw, rightY + 10, COL_TEXT_DIM);

        if (playlists_.empty()) {
            text_.draw(text_.heading(), "Nenhuma lista M3U encontrada",
                       rightX + rightW / 2, rightY + 215, COL_TEXT_MUTED, 0, true);
            text_.draw(text_.small(),
                       "Selecione '+ Adicionar link M3U' ou copie ficheiros .m3u / .m3u8 para sdmc:/switch/HajinTV/",
                       rightX + rightW / 2, rightY + 252, COL_TEXT_DIM, 0, true);
        } else {
            constexpr int maxVisibleLists = 8;
            int ly = rightY + 36;
            for (int i = 0; i < maxVisibleLists; ++i) {
                int idx = listScroll_ + i;
                if (idx >= static_cast<int>(playlists_.size())) break;

                const auto& p = playlists_[idx];
                bool isSel = (focusPane_ == FocusPane::Items) && (idx == selectedListIdx_);
                bool isActive = (!activePlaylistLocation_.empty() && p.location == activePlaylistLocation_);

                fillRect(renderer_, rightX + 14, ly, rightW - 28, 58, isSel ? COL_CARD_FOCUS : COL_CARD);
                if (isSel) {
                    fillRect(renderer_, rightX + 14, ly, 5, 58, COL_ACCENT);
                    strokeRect(renderer_, rightX + 14, ly, rightW - 28, 58, COL_ACCENT);
                } else {
                    strokeRect(renderer_, rightX + 14, ly, rightW - 28, 58, isActive ? COL_CYAN : COL_BORDER);
                }

                int bx = rightX + 28;
                drawBadge(renderer_, text_,
                          p.isLocal ? "LOCAL" : "LINK",
                          bx, ly + 8,
                          p.isLocal ? SDL_Color{22, 64, 52, 255} : COL_ACCENT_SOFT,
                          p.isLocal ? COL_GREEN : COL_TEXT,
                          bx);

                if (isActive) {
                    drawBadge(renderer_, text_, "ATIVA", bx, ly + 8, {14, 72, 86, 255}, COL_CYAN, bx);
                }
                if (!p.userAgent.empty()) {
                    drawBadge(renderer_, text_, "UA", bx, ly + 8, COL_BADGE_BG, COL_BADGE_TXT, bx);
                }
                if (!p.referer.empty()) {
                    drawBadge(renderer_, text_, "REF", bx, ly + 8, COL_BADGE_BG, COL_BADGE_TXT, bx);
                }

                text_.draw(text_.body(), p.name, bx + 4, ly + 8, COL_TEXT, rightX + rightW - bx - 30);
                text_.draw(text_.small(), p.location, rightX + 28, ly + 34, COL_TEXT_MUTED, rightW - 56);

                ly += 66;
            }
        }

        renderFooter("[A] Selecionar/Carregar   [Y] Editar UA/Referer da lista   [-] Apagar link   [L/R] Abas   [+] Sair",
                     "HajinTV v1.0.0");
    }

    void renderPlayer(Uint32 now) {
        SDL_Rect fullRect{0, 0, SCREEN_W, SCREEN_H};
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, {0, 0, 0, 255});

        bool renderedVideo = player_.render(renderer_, fullRect, aspectMode_);
        hajin::PlayerState st = player_.state();
        hajin::StreamInfo info = player_.getInfo();

        // Non-video or loading/error state backdrops
        if (!renderedVideo) {
            if (st == hajin::PlayerState::Opening) {
                fillRect(renderer_, 320, 260, 640, 190, {17, 22, 35, 240});
                strokeRect(renderer_, 320, 260, 640, 190, COL_ACCENT);
                int dots = (now / 350) % 4;
                std::string loading = "A ligar ao stream" + std::string(static_cast<size_t>(dots), '.');
                text_.draw(text_.heading(), loading, SCREEN_W / 2, 296, COL_CYAN, 0, true);
                text_.draw(text_.body(), info.title, SCREEN_W / 2, 340, COL_TEXT, 580, true);
                text_.draw(text_.small(), "Pressione [B] para cancelar e voltar",
                           SCREEN_W / 2, 396, COL_TEXT_MUTED, 0, true);
            } else if (st == hajin::PlayerState::Error) {
                fillRect(renderer_, 260, 240, 760, 225, {24, 17, 26, 245});
                strokeRect(renderer_, 260, 240, 760, 225, COL_LIVE_RED);
                text_.draw(text_.heading(), "Erro na reproducao", SCREEN_W / 2, 272, COL_LIVE_RED, 0, true);
                text_.draw(text_.body(), info.title, SCREEN_W / 2, 312, COL_TEXT, 700, true);
                text_.draw(text_.small(), info.errorMessage, SCREEN_W / 2, 354, COL_TEXT_MUTED, 700, true);
                text_.draw(text_.small(), "[A] Tentar novamente     [B] Voltar a lista",
                           SCREEN_W / 2, 412, COL_CYAN, 0, true);
            } else if (st == hajin::PlayerState::Playing || st == hajin::PlayerState::Paused) {
                // Audio-only / Radio stream screen
                fillRect(renderer_, 340, 250, 600, 200, COL_SURFACE);
                strokeRect(renderer_, 340, 250, 600, 200, COL_ACCENT);
                text_.draw(text_.heading(), info.hasAudio ? "A reproduzir audio" : "A aguardar fotogramas...",
                           SCREEN_W / 2, 290, COL_CYAN, 0, true);
                text_.draw(text_.title(), info.title, SCREEN_W / 2, 336, COL_TEXT, 540, true);
                text_.draw(text_.small(), info.group, SCREEN_W / 2, 388, COL_TEXT_MUTED, 540, true);
            } else if (st == hajin::PlayerState::Ended) {
                fillRect(renderer_, 340, 260, 600, 170, COL_SURFACE);
                strokeRect(renderer_, 340, 260, 600, 170, COL_BORDER);
                text_.draw(text_.heading(), "Reproducao terminada", SCREEN_W / 2, 298, COL_TEXT, 0, true);
                text_.draw(text_.small(), "[A] Reproduzir novamente     [B] Voltar",
                           SCREEN_W / 2, 360, COL_CYAN, 0, true);
            }
        }

        // Render SaimoTV-inspired HUD overlay when active, paused, or opening
        bool showHud = (now < showHudUntil_) || (st == hajin::PlayerState::Paused);
        if (showHud && st != hajin::PlayerState::Error) {
            // Top bar
            fillRect(renderer_, 0, 0, SCREEN_W, 86, {10, 13, 20, 210});
            fillRect(renderer_, 0, 85, SCREEN_W, 1, {124, 92, 255, 110});

            int bx = 28;
            if (info.isLive) {
                drawBadge(renderer_, text_, "AO VIVO", bx, 18, COL_LIVE_RED, COL_TEXT, bx);
            } else {
                drawBadge(renderer_, text_, "VOD", bx, 18, COL_ACCENT, COL_TEXT, bx);
            }
            if (st == hajin::PlayerState::Paused) {
                drawBadge(renderer_, text_, "PAUSA", bx, 18, {82, 62, 16, 255}, COL_GOLD, bx);
            }
            if (!info.userAgent.empty()) {
                drawBadge(renderer_, text_, "UA", bx, 18, COL_BADGE_BG, COL_BADGE_TXT, bx);
            }
            if (!info.referer.empty()) {
                drawBadge(renderer_, text_, "REF", bx, 18, COL_BADGE_BG, COL_BADGE_TXT, bx);
            }

            text_.draw(text_.heading(), info.title, bx + 6, 16, COL_TEXT, SCREEN_W - bx - 340);
            text_.draw(text_.small(), info.group, 28, 52, COL_TEXT_MUTED, 700);

            // Tech specs on top-right
            std::string specs;
            if (info.width > 0 && info.height > 0) {
                specs += std::to_string(info.width) + "x" + std::to_string(info.height);
            }
            if (!info.videoCodec.empty()) {
                if (!specs.empty()) specs += " • ";
                specs += info.videoCodec;
            }
            if (!info.audioCodec.empty()) {
                if (!specs.empty()) specs += " • ";
                specs += info.audioCodec;
            }
            if (!specs.empty()) {
                int sw = text_.measureWidth(text_.small(), specs);
                text_.draw(text_.small(), specs, SCREEN_W - 28 - sw, 22, COL_CYAN);
            }

            std::string volStr = player_.isMuted()
                                     ? "Som: Silenciado"
                                     : ("Som: " + std::to_string(player_.volumePercent()) + "%");
            std::string rightMeta = volStr + "  •  " + aspectModeLabel(aspectMode_);
            int rmw = text_.measureWidth(text_.small(), rightMeta);
            text_.draw(text_.small(), rightMeta, SCREEN_W - 28 - rmw, 50, COL_TEXT_MUTED);

            // Bottom bar
            fillRect(renderer_, 0, SCREEN_H - 96, SCREEN_W, 96, {10, 13, 20, 215});
            fillRect(renderer_, 0, SCREEN_H - 96, SCREEN_W, 1, {42, 54, 82, 180});

            int barX = 28, barY = SCREEN_H - 74, barW = SCREEN_W - 56, barH = 8;
            fillRect(renderer_, barX, barY, barW, barH, COL_PANEL);
            if (!info.isLive && info.durationSec > 0.0) {
                double frac = std::clamp(info.positionSec / info.durationSec, 0.0, 1.0);
                fillRect(renderer_, barX, barY, static_cast<int>(barW * frac), barH, COL_ACCENT);
                std::string timeStr = formatTimeSec(info.positionSec) + " / " + formatTimeSec(info.durationSec);
                text_.draw(text_.small(), timeStr, barX, barY + 16, COL_TEXT);
            } else {
                fillRect(renderer_, barX, barY, barW, barH, COL_LIVE_RED);
                text_.draw(text_.small(), "Transmissao em direto  •  " + formatTimeSec(info.positionSec),
                           barX, barY + 16, COL_TEXT);
            }

            std::string ctrlHint = "[A] Pausa  [B] Voltar  [Esq/Dir] +/-10s  [ZL/ZR] Canal  [L/R] Som  [X] Aspeto  [Y] Fav";
            int chw = text_.measureWidth(text_.small(), ctrlHint);
            text_.draw(text_.small(), ctrlHint, SCREEN_W - 28 - chw, SCREEN_H - 34, COL_TEXT_MUTED);
        }
    }

    void renderLoadingOverlay(Uint32 now) {
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, {6, 9, 15, 190});
        fillRect(renderer_, 370, 275, 540, 160, COL_SURFACE);
        strokeRect(renderer_, 370, 275, 540, 160, COL_ACCENT);

        int dots = (now / 300) % 4;
        std::string title = "A carregar lista M3U" + std::string(static_cast<size_t>(dots), '.');
        text_.draw(text_.heading(), title, SCREEN_W / 2, 312, COL_CYAN, 0, true);
        text_.draw(text_.body(), loader_.sourceName, SCREEN_W / 2, 358, COL_TEXT, 480, true);
        text_.draw(text_.small(), "A processar canais, filmes e series...",
                   SCREEN_W / 2, 396, COL_TEXT_MUTED, 0, true);
    }

    void renderToast() {
        int tw = text_.measureWidth(text_.small(), toastMsg_);
        int boxW = std::min(SCREEN_W - 80, tw + 44);
        int boxX = (SCREEN_W - boxW) / 2;
        int boxY = SCREEN_H - 102;
        fillRect(renderer_, boxX, boxY, boxW, 40, {22, 29, 46, 245});
        strokeRect(renderer_, boxX, boxY, boxW, 40, COL_CYAN);
        text_.draw(text_.small(), toastMsg_, boxX + boxW / 2, boxY + 11, COL_TEXT, boxW - 24, true);
    }

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    TextRenderer text_;
    hajin::MediaPlayer player_;
    PadState pad_{};
    RepeatTimer repeat_;

    hajin::AppConfig config_;
    std::unordered_set<std::string> favorites_;
    std::vector<hajin::PlaylistSource> remotePlaylists_;
    std::vector<hajin::PlaylistSource> localPlaylists_;
    std::vector<hajin::PlaylistSource> playlists_;

    std::string activePlaylistName_;
    std::string activePlaylistLocation_;
    std::vector<hajin::Channel> channels_;
    int liveCount_ = 0;
    int movieCount_ = 0;
    int seriesCount_ = 0;
    int favCount_ = 0;

    AppMode mode_ = AppMode::Browser;
    AppTab currentTab_ = AppTab::Live;
    FocusPane focusPane_ = FocusPane::Groups;

    std::string searchQuery_;
    std::vector<std::pair<std::string, int>> groups_;
    std::vector<size_t> filteredIndices_;

    int selectedGroupIdx_ = 0;
    int groupScroll_ = 0;
    int selectedItemIdx_ = 0;
    int itemScroll_ = 0;

    int selectedListAction_ = 0;
    int selectedListIdx_ = 0;
    int listScroll_ = 0;

    int playingFilteredPos_ = -1;
    hajin::AspectMode aspectMode_ = hajin::AspectMode::Fit;
    Uint32 showHudUntil_ = 0;

    AsyncPlaylistLoad loader_;
    std::string toastMsg_;
    Uint32 toastUntil_ = 0;
};

} // namespace

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    socketInitializeDefault();
    plInitialize(PlServiceType_User);
    curl_global_init(CURL_GLOBAL_DEFAULT);

    {
        HajinApp app;
        if (app.init()) {
            app.run();
        }
        app.shutdown();
    }

    curl_global_cleanup();
    plExit();
    socketExit();
    return 0;
}
