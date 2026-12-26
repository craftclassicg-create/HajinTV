#include <switch.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <curl/curl.h>

#include "m3u.hpp"
#include "player.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 720;
constexpr double PI = 3.14159265358979323846;

// Dynamic UI palette (switches live between Switch OS Clean Light & Cinema Dark!)
SDL_Color COL_BG         = {235, 236, 238, 255};
SDL_Color COL_SURFACE    = {247, 248, 250, 255};
SDL_Color COL_PANEL      = {228, 231, 236, 255};
SDL_Color COL_CARD       = {255, 255, 255, 255};
SDL_Color COL_CARD_FOCUS = {232, 248, 250, 255};
SDL_Color COL_BORDER     = {208, 213, 221, 255};
const SDL_Color COL_LIVE_RED   = {235, 64, 64, 255};
const SDL_Color COL_GOLD       = {230, 168, 12, 255};
const SDL_Color COL_GREEN      = {22, 163, 74, 255};
const SDL_Color COL_WHITE      = {255, 255, 255, 255};
SDL_Color COL_TEXT       = {12, 14, 18, 255};
SDL_Color COL_TEXT_MUTED = {68, 76, 88, 255};
SDL_Color COL_TEXT_DIM   = {112, 120, 134, 255};
SDL_Color COL_BADGE_BG   = {218, 244, 247, 255};
SDL_Color COL_BADGE_TXT  = {9, 134, 148, 255};
bool g_lightTheme = true;
int g_themePreset = 0;    // 0=Switch Branco, 1=Preto OLED, 2=Neo-Apple, 3=Vidro Aurora, 4=Bento Pop, 5=Creme & Pink, 6=Sakura Rosa, 7=Nuvem Azul
int g_cornerStyle = 1;    // 0 = Suave, 1 = Arredondado (Padrão), 2 = Ultra Redondo
int g_effectsMode = 3;    // 0 = Desligados, 1 = Suaves, 2 = Completos, 3 = Chiclete (Elástico)
int g_focusStyle  = 0;    // 0 = Pulso Switch (Padrão), 1 = Borda Limpa, 2 = Sombra 3D
int g_displayProfile = 0; // 0 = Auto (V1/V2/Lite/OLED), 1 = Switch Lite, 2 = V1/V2, 3 = OLED
bool g_liveAnimeEnabled = true; // 60 FPS Live-Anime eye blink & hair breeze toggle

struct ThemePresetSpec {
    const char* namePt;
    const char* nameEn;
    const char* subPt;
    const char* subEn;
    bool isLight;
    SDL_Color bg;
    SDL_Color surface;
    SDL_Color panel;
    SDL_Color card;
    SDL_Color cardFocus;
    SDL_Color border;
    SDL_Color text;
    SDL_Color muted;
    SDL_Color dim;
    SDL_Color accent;
    SDL_Color accent2;
};

constexpr int NUM_THEME_PRESETS = 13;
constexpr ThemePresetSpec THEME_PRESETS[NUM_THEME_PRESETS] = {
    {"Neumórfico 3D ★", "Neumorphic 3D ★", "Argila 3D + Luz/Sombra", "Soft 3D Clay + Shadows", true,
     {232, 236, 242, 255}, {232, 236, 242, 255}, {225, 230, 238, 255}, {232, 236, 242, 255},
     {236, 241, 248, 255}, {214, 220, 230, 255}, {76, 86, 104, 255}, {110, 120, 138, 255}, {146, 156, 174, 255},
     {127, 168, 248, 255}, {104, 148, 242, 255}},
    {"Preto OLED", "OLED Black", "Modo Noturno Profundo", "Deep OLED Dark", false,
     {4, 5, 8, 255}, {10, 12, 16, 255}, {18, 21, 28, 255}, {14, 16, 22, 255},
     {22, 28, 42, 255}, {38, 44, 58, 255}, {250, 252, 255, 255}, {152, 164, 182, 255}, {108, 120, 138, 255},
     {16, 184, 200, 255}, {56, 130, 246, 255}},
    {"Neo-Apple", "Neo-Apple", "Vidro Lilás & Pêssego", "Soft Lilac Glass", true,
     {244, 242, 249, 255}, {255, 255, 255, 255}, {236, 232, 246, 255}, {255, 255, 255, 255},
     {242, 238, 255, 255}, {222, 216, 238, 255}, {22, 20, 34, 255}, {84, 78, 108, 255}, {128, 122, 150, 255},
     {139, 124, 255, 255}, {247, 178, 152, 255}},
    {"Vidro Aurora", "Aurora Glass", "Azul Índigo Translúcido", "Icy Aurora Indigo", true,
     {222, 232, 250, 255}, {244, 248, 255, 255}, {208, 222, 248, 255}, {248, 251, 255, 255},
     {232, 243, 255, 255}, {182, 202, 238, 255}, {20, 28, 58, 255}, {62, 78, 124, 255}, {102, 118, 162, 255},
     {46, 144, 250, 255}, {168, 85, 247, 255}},
    {"Bento Pop", "Bento Pop", "Branco Nítido + Coral", "Crisp White + Coral", true,
     {246, 248, 252, 255}, {255, 255, 255, 255}, {236, 240, 248, 255}, {255, 255, 255, 255},
     {255, 240, 244, 255}, {214, 220, 234, 255}, {11, 13, 20, 255}, {66, 74, 92, 255}, {114, 122, 140, 255},
     {244, 72, 106, 255}, {132, 204, 245, 255}},
    {"Creme & Pink", "Cream & Pink", "Creme Quente + Magenta", "Warm Cream + Pink", true,
     {244, 236, 228, 255}, {255, 253, 249, 255}, {234, 222, 211, 255}, {255, 253, 249, 255},
     {255, 240, 247, 255}, {218, 204, 192, 255}, {36, 25, 20, 255}, {104, 84, 74, 255}, {146, 126, 116, 255},
     {236, 59, 153, 255}, {212, 168, 134, 255}},
    {"Sakura Rosa", "Sakura Pink", "Nuvem Branca + Sakura", "Blush Cloud Pink", true,
     {255, 241, 246, 255}, {255, 255, 255, 255}, {252, 226, 236, 255}, {255, 255, 255, 255},
     {255, 234, 243, 255}, {245, 198, 218, 255}, {43, 22, 34, 255}, {118, 74, 98, 255}, {162, 118, 142, 255},
     {244, 114, 182, 255}, {251, 207, 232, 255}},
    {"Nuvem Azul", "Cloud Sky", "Céu Pastel Azul & Rosa", "Pastel Sky & Rose", true,
     {237, 245, 255, 255}, {255, 255, 255, 255}, {220, 235, 255, 255}, {255, 255, 255, 255},
     {232, 244, 255, 255}, {196, 220, 250, 255}, {21, 34, 56, 255}, {72, 96, 132, 255}, {116, 138, 172, 255},
     {84, 158, 255, 255}, {244, 143, 177, 255}},
    {"Vidro Iridescente ✦", "Iridescent Glass ✦", "Vidro Fosco + Orbe 3D", "Frosted Liquid Holo", true,
     {238, 236, 248, 255}, {255, 255, 255, 214}, {238, 234, 250, 198}, {255, 255, 255, 224},
     {246, 240, 255, 238}, {226, 218, 244, 255}, {22, 20, 38, 255}, {84, 78, 114, 255}, {132, 126, 162, 255},
     {124, 92, 255, 255}, {244, 86, 182, 255}},
    {"Futurista 3D ◈", "Futuristic 3D ◈", "Menu 3D + Grade Holo", "3D Spatial UI + Grid", false,
     {6, 9, 20, 255}, {12, 18, 36, 212}, {18, 27, 52, 196}, {15, 22, 44, 224},
     {22, 42, 74, 240}, {48, 128, 198, 255}, {242, 248, 255, 255}, {148, 182, 220, 255}, {92, 124, 168, 255},
     {0, 229, 255, 255}, {138, 76, 255, 255}},
    {"Matcha Aris ✿", "Matcha Aris ✿", "Personagem + Sunburst", "Anime Character + Rays", true,
     {247, 251, 234, 255}, {255, 255, 255, 240}, {236, 245, 214, 236}, {255, 255, 255, 244},
     {232, 246, 204, 255}, {142, 152, 108, 255}, {44, 52, 32, 255}, {96, 108, 74, 255}, {134, 144, 110, 255},
     {148, 174, 106, 255}, {210, 234, 172, 255}},
    {"Switch Branco", "Switch White", "Branco + Letras Pretas", "White + Black Text", true,
     {244, 246, 249, 255}, {255, 255, 255, 255}, {236, 239, 245, 255}, {255, 255, 255, 255},
     {234, 249, 251, 255}, {216, 221, 230, 255}, {10, 12, 16, 255}, {68, 76, 88, 255}, {112, 120, 134, 255},
     {16, 184, 200, 255}, {0, 152, 218, 255}},
    {"Veltrium Silk ◈", "Veltrium Silk ◈", "Seda Animada + Vidro Fosco", "Animated Silk + Frosted Glass", false,
     {8, 9, 13, 255}, {14, 16, 22, 198}, {22, 25, 34, 194}, {15, 17, 24, 192},
     {24, 28, 38, 218}, {68, 74, 90, 255}, {246, 248, 252, 255}, {168, 176, 194, 255}, {110, 118, 136, 255},
     {236, 240, 248, 255}, {0, 216, 255, 255}}
};

struct UiLayoutSpec {
    const char* namePt;
    const char* nameEn;
    const char* subPt;
    const char* subEn;
    SDL_Color colA;
    SDL_Color colB;
};

constexpr int NUM_UI_LAYOUTS = 10;
constexpr UiLayoutSpec UI_LAYOUTS[NUM_UI_LAYOUTS] = {
    {"Padrão Neumórfico ★", "Neumorphic Default ★", "Vitrine 3D + Argila 3D", "3D Showcase + Soft Clay", {232, 236, 242, 255}, {127, 168, 248, 255}},
    {"Vision AnimeHub",     "Vision AnimeHub",      "Vidro Vision Pro + Top 10", "Vision Pro Glass + Top 10", {52, 42, 38, 255}, {138, 92, 246, 255}},
    {"Spatial Cinema Pro",  "Spatial Cinema Pro",   "Janelas Duplas + Trending", "Dual Glass + Trending", {16, 18, 24, 255}, {229, 9, 20, 255}},
    {"ColorSplit 4-Cols",   "ColorSplit 4-Cols",    "4 Colunas Cor Expansíveis", "4 Bold Color Accordion", {11, 99, 184, 255}, {246, 198, 39, 255}},
    {"Horizonte Expedição", "Horizon Expedition",   "Aurora + Cards + Telemetria", "Aurora + Translucent Cards", {28, 38, 82, 255}, {246, 178, 122, 255}},
    {"Lâminas Anime Slash", "Anime Slash Blades",   "5 Lâminas Diagonais Anime", "5 Diagonal Anime Blades", {242, 243, 246, 255}, {36, 40, 56, 255}},
    {"Pastel Accordion",    "Pastel Accordion",     "4 Colunas Pastel Expansão", "4 Pastel Expand Columns", {141, 165, 196, 255}, {242, 172, 168, 255}},
    {"Poster Magazine",     "Poster Magazine",      "Palco Preto + Capas Bold", "Black Stage + Bold Covers", {8, 8, 12, 255}, {230, 36, 41, 255}},
    {"Cinema Glow 3D",      "Cinema Glow 3D",       "Brilho Ambiente + Nota ★", "Ambient Glow + Rating ★", {14, 10, 16, 255}, {214, 38, 52, 255}},
    {"Veltrium Silk Glass", "Veltrium Silk Glass",  "Seda Viva + Vidro Fosco",  "Live Silk + Frosted Glass", {10, 11, 16, 255}, {226, 232, 244, 255}}
};

struct WelcomeStyleSpec {
    const char* namePt;
    const char* nameEn;
    const char* subPt;
    const char* subEn;
    const char* romfsPath;
    bool textOnLeft;
    bool darkBg;
    SDL_Color bgTop;
    SDL_Color bgBot;
    SDL_Color fillCol;
    SDL_Color borderCol;
    SDL_Color userCol;
    SDL_Color userBorder;
    SDL_Color accent;
};

constexpr int NUM_WELCOME_STYLES = 10;
constexpr WelcomeStyleSpec WELCOME_STYLES[NUM_WELCOME_STYLES] = {
    {"Switch Branco Clean", "Switch White Clean", "Minimalista Switch OS", "Minimal Switch OS",
     nullptr, false, false,
     {244, 246, 249, 255}, {232, 244, 248, 255},
     {16, 184, 200, 255}, {12, 92, 118, 255},
     {24, 34, 48, 255}, {16, 184, 200, 255}, {16, 184, 200, 255}},
    {"Jardim Esmeralda ★", "Emerald Garden ★", "Anime Lírios & Sakura", "Anime Lilies & Sakura",
     "romfs:/welcome/welcome_1.jpg", false, false,
     {236, 250, 240, 255}, {255, 236, 244, 255},
     {122, 198, 98, 255}, {36, 106, 46, 255},
     {246, 120, 164, 255}, {178, 52, 98, 255}, {92, 182, 82, 255}},
    {"Idol Rosa & Estrela", "Starlight Idol Pink", "Pop Kawaii Rosa & Ouro", "Kawaii Pink & Gold Pop",
     "romfs:/welcome/welcome_2.jpg", false, false,
     {255, 238, 244, 255}, {255, 248, 224, 255},
     {252, 134, 182, 255}, {178, 42, 106, 255},
     {250, 184, 62, 255}, {172, 96, 18, 255}, {244, 102, 158, 255}},
    {"Fada Matcha", "Matcha Fairy", "Fada Pastel Verde-Chá", "Pastel Matcha Fairy",
     "romfs:/welcome/welcome_3.jpg", false, false,
     {238, 246, 228, 255}, {252, 252, 242, 255},
     {146, 182, 112, 255}, {62, 92, 48, 255},
     {222, 198, 116, 255}, {104, 112, 56, 255}, {132, 168, 98, 255}},
    {"Noite Gótica", "Gothic Night", "Editorial Dark & Marfim", "Editorial Dark & Ivory",
     "romfs:/welcome/welcome_4.jpg", false, true,
     {14, 15, 20, 255}, {24, 22, 30, 255},
     {248, 240, 212, 255}, {20, 18, 24, 255},
     {236, 196, 210, 255}, {38, 28, 36, 255}, {242, 230, 192, 255}},
    {"Chibi Vintage", "Vintage Chibi", "Chibi Retrô Prata & Flor", "Retro Silver Chibi",
     "romfs:/welcome/welcome_5.jpg", false, false,
     {226, 230, 236, 255}, {244, 246, 250, 255},
     {148, 162, 180, 255}, {52, 62, 76, 255},
     {114, 154, 198, 255}, {48, 68, 98, 255}, {112, 134, 164, 255}},
    {"Mangá Clássico", "Classic Manga", "Painel Mangá Preto & Branco", "Black & White Manga Panel",
     "romfs:/welcome/welcome_6.jpg", false, false,
     {250, 250, 250, 255}, {236, 236, 240, 255},
     {24, 26, 32, 255}, {10, 10, 14, 255},
     {232, 66, 94, 255}, {28, 22, 30, 255}, {232, 66, 94, 255}},
    {"Céu Estrelado", "Starry Sky Chibi", "Nuvens Azuis & Estrelas", "Blue Clouds & Stars",
     "romfs:/welcome/welcome_7.jpg", false, false,
     {184, 220, 255, 255}, {240, 248, 255, 255},
     {108, 174, 250, 255}, {42, 98, 188, 255},
     {76, 144, 238, 255}, {32, 78, 158, 255}, {84, 158, 255, 255}},
    {"Doce Mel & Laranja", "Sweet Honey Orange", "Anime Laranja Vibrante", "Vibrant Tangerine Anime",
     "romfs:/welcome/welcome_8.jpg", true, false,
     {255, 248, 236, 255}, {255, 226, 186, 255},
     {252, 156, 48, 255}, {174, 72, 12, 255},
     {246, 114, 44, 255}, {142, 52, 14, 255}, {248, 144, 38, 255}},
    {"Sol Amarelo & Pinguim", "Sunny Penguin", "Amarelo Solar & Pinguim", "Sunny Yellow & Penguin",
     "romfs:/welcome/welcome_9.jpg", true, false,
     {255, 253, 240, 255}, {255, 240, 184, 255},
     {255, 198, 52, 255}, {198, 114, 16, 255},
     {246, 144, 52, 255}, {166, 82, 14, 255}, {244, 178, 34, 255}}
};

std::string fetchSwitchUsername() {
    std::string nick;
    if (R_SUCCEEDED(accountInitialize(AccountServiceType_Application))) {
        AccountUid uid{};
        bool hasUid = R_SUCCEEDED(accountGetPreselectedUser(&uid)) && accountUidIsValid(&uid);
        if (!hasUid) {
            hasUid = R_SUCCEEDED(accountGetLastOpenedUser(&uid)) && accountUidIsValid(&uid);
        }
        if (!hasUid) {
            AccountUid uids[8]{};
            s32 total = 0;
            if (R_SUCCEEDED(accountListAllUsers(uids, 8, &total)) && total > 0 && accountUidIsValid(&uids[0])) {
                uid = uids[0];
                hasUid = true;
            }
        }
        if (hasUid) {
            AccountProfile profile{};
            if (R_SUCCEEDED(accountGetProfile(&profile, uid))) {
                AccountProfileBase base{};
                if (R_SUCCEEDED(accountProfileGet(&profile, nullptr, &base))) {
                    base.nickname[sizeof(base.nickname) - 1] = '\0';
                    nick = hajin::trim(std::string(base.nickname));
                }
                accountProfileClose(&profile);
            }
        }
        accountExit();
    }
    return nick;
}

SDL_Texture* loadImageTextureFFmpeg(SDL_Renderer* renderer, const char* path) {
    if (!renderer || !path || !path[0]) return nullptr;
    AVFormatContext* fmt = nullptr;
    if (avformat_open_input(&fmt, path, nullptr, nullptr) != 0 || !fmt) return nullptr;
    if (avformat_find_stream_info(fmt, nullptr) < 0) {
        avformat_close_input(&fmt);
        return nullptr;
    }
    int vStream = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (vStream < 0) {
        avformat_close_input(&fmt);
        return nullptr;
    }
    AVCodecParameters* par = fmt->streams[vStream]->codecpar;
    const AVCodec* codec = avcodec_find_decoder(par->codec_id);
    if (!codec) {
        avformat_close_input(&fmt);
        return nullptr;
    }
    AVCodecContext* ctx = avcodec_alloc_context3(codec);
    if (!ctx) {
        avformat_close_input(&fmt);
        return nullptr;
    }
    SDL_Texture* tex = nullptr;
    if (avcodec_parameters_to_context(ctx, par) >= 0 && avcodec_open2(ctx, codec, nullptr) >= 0) {
        AVPacket* pkt = av_packet_alloc();
        AVFrame* frame = av_frame_alloc();
        bool decoded = false;
        while (pkt && frame && av_read_frame(fmt, pkt) >= 0) {
            if (pkt->stream_index == vStream) {
                if (avcodec_send_packet(ctx, pkt) >= 0 && avcodec_receive_frame(ctx, frame) == 0) {
                    decoded = true;
                    av_packet_unref(pkt);
                    break;
                }
            }
            av_packet_unref(pkt);
        }
        if (!decoded && frame) {
            avcodec_send_packet(ctx, nullptr);
            if (avcodec_receive_frame(ctx, frame) == 0) decoded = true;
        }
        if (decoded && frame && frame->width > 0 && frame->height > 0) {
            int w = frame->width;
            int h = frame->height;
            SwsContext* sws = sws_getContext(
                w, h, static_cast<AVPixelFormat>(frame->format),
                w, h, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
            if (sws) {
                std::vector<uint8_t> rgba(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
                uint8_t* dstData[4] = {rgba.data(), nullptr, nullptr, nullptr};
                int dstLinesize[4] = {w * 4, 0, 0, 0};
                sws_scale(sws, frame->data, frame->linesize, 0, h, dstData, dstLinesize);
                tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
                if (tex) {
                    SDL_UpdateTexture(tex, nullptr, rgba.data(), w * 4);
                    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
                }
                sws_freeContext(sws);
            }
        }
        if (frame) av_frame_free(&frame);
        if (pkt) av_packet_free(&pkt);
    }
    avcodec_free_context(&ctx);
    avformat_close_input(&fmt);
    return tex;
}

bool decodeImageToRgbaFFmpeg(const char* path, int maxW, int maxH,
                             std::vector<uint8_t>& outRgba, int& outW, int& outH) {
    outRgba.clear();
    outW = 0;
    outH = 0;
    if (!path || !path[0]) return false;

    AVFormatContext* fmt = nullptr;
    if (avformat_open_input(&fmt, path, nullptr, nullptr) != 0 || !fmt) return false;
    if (avformat_find_stream_info(fmt, nullptr) < 0) {
        avformat_close_input(&fmt);
        return false;
    }
    int vStream = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (vStream < 0) {
        avformat_close_input(&fmt);
        return false;
    }
    AVCodecParameters* par = fmt->streams[vStream]->codecpar;
    const AVCodec* codec = avcodec_find_decoder(par->codec_id);
    if (!codec) {
        avformat_close_input(&fmt);
        return false;
    }
    AVCodecContext* ctx = avcodec_alloc_context3(codec);
    if (!ctx) {
        avformat_close_input(&fmt);
        return false;
    }

    bool ok = false;
    if (avcodec_parameters_to_context(ctx, par) >= 0 && avcodec_open2(ctx, codec, nullptr) >= 0) {
        AVPacket* pkt = av_packet_alloc();
        AVFrame* frame = av_frame_alloc();
        bool decoded = false;
        while (pkt && frame && av_read_frame(fmt, pkt) >= 0) {
            if (pkt->stream_index == vStream) {
                if (avcodec_send_packet(ctx, pkt) >= 0 && avcodec_receive_frame(ctx, frame) == 0) {
                    decoded = true;
                    av_packet_unref(pkt);
                    break;
                }
            }
            av_packet_unref(pkt);
        }
        if (!decoded && frame) {
            avcodec_send_packet(ctx, nullptr);
            if (avcodec_receive_frame(ctx, frame) == 0) decoded = true;
        }
        if (decoded && frame && frame->width > 0 && frame->height > 0 &&
            frame->width <= 4096 && frame->height <= 4096) {
            double scale = std::min(1.0, std::min(static_cast<double>(maxW) / frame->width,
                                                  static_cast<double>(maxH) / frame->height));
            int dw = std::max(16, static_cast<int>(std::round(frame->width * scale)));
            int dh = std::max(16, static_cast<int>(std::round(frame->height * scale)));
            SwsContext* sws = sws_getContext(
                frame->width, frame->height, static_cast<AVPixelFormat>(frame->format),
                dw, dh, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
            if (sws) {
                outRgba.resize(static_cast<size_t>(dw) * static_cast<size_t>(dh) * 4u);
                uint8_t* dstData[4] = {outRgba.data(), nullptr, nullptr, nullptr};
                int dstLinesize[4] = {dw * 4, 0, 0, 0};
                sws_scale(sws, frame->data, frame->linesize, 0, frame->height, dstData, dstLinesize);
                outW = dw;
                outH = dh;
                ok = true;
                sws_freeContext(sws);
            }
        }
        if (frame) av_frame_free(&frame);
        if (pkt) av_packet_free(&pkt);
    }
    avcodec_free_context(&ctx);
    avformat_close_input(&fmt);
    return ok;
}

// Decode an image with smooth anti-aliased circle (cornerRadius < 0) or rounded-rect alpha mask!
SDL_Texture* loadMaskedTextureFFmpeg(SDL_Renderer* r, const char* path, int maxW, int maxH, int cornerRadius) {
    if (!r || !path || !path[0]) return nullptr;
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    if (!decodeImageToRgbaFFmpeg(path, maxW, maxH, rgba, w, h) || w <= 0 || h <= 0) return nullptr;

    if (cornerRadius < 0) {
        double cx = (w - 1) * 0.5;
        double cy = (h - 1) * 0.5;
        double rad = std::min(w, h) * 0.5 - 0.8;
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                double dx = x - cx;
                double dy = y - cy;
                double dist = std::sqrt(dx * dx + dy * dy);
                double a = std::clamp(rad - dist + 0.75, 0.0, 1.0);
                rgba[(static_cast<size_t>(y) * w + x) * 4u + 3u] = static_cast<uint8_t>(a * 255.0);
            }
        }
    } else if (cornerRadius > 0) {
        double rad = std::min(static_cast<double>(cornerRadius), std::min(w, h) * 0.5);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                double dx = 0.0, dy = 0.0;
                if (x < rad) dx = rad - x;
                else if (x > w - 1 - rad) dx = x - (w - 1 - rad);
                if (y < rad) dy = rad - y;
                else if (y > h - 1 - rad) dy = y - (h - 1 - rad);
                if (dx > 0.0 && dy > 0.0) {
                    double dist = std::sqrt(dx * dx + dy * dy);
                    double a = std::clamp(rad - dist + 0.65, 0.0, 1.0);
                    rgba[(static_cast<size_t>(y) * w + x) * 4u + 3u] = static_cast<uint8_t>(a * 255.0);
                }
            }
        }
    }

    SDL_Texture* tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!tex) return nullptr;
    SDL_UpdateTexture(tex, nullptr, rgba.data(), w * 4);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    return tex;
}

void drawCoverPoster(SDL_Renderer* r, SDL_Texture* tex, int texW, int texH,
                     int x, int y, int w, int h, bool fitContain = false) {
    if (!r || !tex || texW <= 0 || texH <= 0 || w <= 0 || h <= 0) return;
    if (fitContain) {
        double sc = std::min(static_cast<double>(w) / texW, static_cast<double>(h) / texH);
        int dw = std::max(1, static_cast<int>(std::round(texW * sc)));
        int dh = std::max(1, static_cast<int>(std::round(texH * sc)));
        SDL_Rect dst{x + (w - dw) / 2, y + (h - dh) / 2, dw, dh};
        SDL_RenderCopy(r, tex, nullptr, &dst);
        return;
    }
    // Aspect-fill center-top crop so movie/series faces & titles at top are never clipped!
    double srcAspect = static_cast<double>(texW) / static_cast<double>(texH);
    double dstAspect = static_cast<double>(w) / static_cast<double>(h);
    SDL_Rect src{0, 0, texW, texH};
    if (srcAspect > dstAspect) {
        int cw = std::max(1, static_cast<int>(std::round(texH * dstAspect)));
        src.x = (texW - cw) / 2;
        src.w = cw;
    } else {
        int ch = std::max(1, static_cast<int>(std::round(texW / dstAspect)));
        src.y = std::max(0, (texH - ch) / 5); // Bias slightly toward top (20%) for poster heads/titles!
        src.h = std::min(texH - src.y, ch);
    }
    SDL_Rect dst{x, y, w, h};
    SDL_RenderCopy(r, tex, &src, &dst);
}

class PosterCache {
public:
    struct MediaMeta {
        std::string summary;
        std::string year;
        float rating = 0.0f;
    };

    void start() {
        if (running_.load()) return;
        hajin::ensureDirectories();
        stopFlag_.store(false);
        running_.store(true);
        worker_ = std::thread(&PosterCache::workerLoop, this);
    }

    void shutdown() {
        if (running_.load()) {
            stopFlag_.store(true);
            cv_.notify_all();
            if (worker_.joinable()) worker_.join();
            running_.store(false);
        }
        {
            std::lock_guard<std::mutex> lk(mtx_);
            pending_.clear();
            queuedKeys_.clear();
            ready_.clear();
            failedKeys_.clear();
        }
        for (auto& kv : textures_) {
            if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
        }
        textures_.clear();
    }

    void beginFrame() { ++frameCounter_; }

    void uploadReady(SDL_Renderer* renderer, int maxPerFrame = 2) {
        if (!renderer) return;
        for (int n = 0; n < maxPerFrame; ++n) {
            ReadyItem item;
            {
                std::lock_guard<std::mutex> lk(mtx_);
                if (ready_.empty()) break;
                item = std::move(ready_.front());
                ready_.pop_front();
            }
            if (item.w <= 0 || item.h <= 0 || item.rgba.empty()) continue;
            if (textures_.size() >= MAX_TEXTURES) {
                evictOldest(8);
            }
            SDL_Texture* tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888,
                                                 SDL_TEXTUREACCESS_STATIC, item.w, item.h);
            if (tex) {
                SDL_UpdateTexture(tex, nullptr, item.rgba.data(), item.w * 4);
                SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
                auto it = textures_.find(item.key);
                if (it != textures_.end() && it->second.tex) {
                    SDL_DestroyTexture(it->second.tex);
                }
                textures_[item.key] = TexEntry{tex, item.w, item.h, frameCounter_};
            }
        }
    }

    SDL_Texture* getOrRequest(const std::string& key,
                              const std::string& directUrl,
                              const std::string& fallbackSeriesTitle,
                              bool allowTvMazeFallback,
                              int& outW,
                              int& outH) {
        outW = 0;
        outH = 0;
        if (key.empty()) return nullptr;
        auto it = textures_.find(key);
        if (it != textures_.end()) {
            it->second.lastFrame = frameCounter_;
            outW = it->second.w;
            outH = it->second.h;
            return it->second.tex;
        }
        if (directUrl.empty() && (!allowTvMazeFallback || fallbackSeriesTitle.empty())) {
            return nullptr;
        }
        if (!running_.load()) return nullptr;

        std::lock_guard<std::mutex> lk(mtx_);
        if (failedKeys_.find(key) != failedKeys_.end() || queuedKeys_.find(key) != queuedKeys_.end()) {
            return nullptr;
        }
        if (pending_.size() >= 18) {
            // Drop oldest offscreen request so visible items always load first!
            queuedKeys_.erase(pending_.front().key);
            pending_.pop_front();
        }
        queuedKeys_.insert(key);
        pending_.push_back(ReqItem{key, directUrl, fallbackSeriesTitle, allowTvMazeFallback});
        cv_.notify_one();
        return nullptr;
    }

    bool getMeta(const std::string& key, MediaMeta& out) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = metaMap_.find(key);
        if (it == metaMap_.end()) return false;
        out = it->second;
        return true;
    }

private:
    static constexpr size_t MAX_TEXTURES = 48;

    struct TexEntry {
        SDL_Texture* tex = nullptr;
        int w = 0;
        int h = 0;
        uint64_t lastFrame = 0;
    };
    struct ReqItem {
        std::string key;
        std::string directUrl;
        std::string title;
        bool allowTvMaze = false;
    };
    struct ReadyItem {
        std::string key;
        int w = 0;
        int h = 0;
        std::vector<uint8_t> rgba;
    };

    static std::string hashKeyHex(const std::string& s) {
        uint64_t h = 14695981039346656037ull;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ull;
        }
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(h));
        return buf;
    }

    static std::string stripYearSuffix(const std::string& raw) {
        std::string s = hajin::trim(raw);
        if (s.size() > 7 && s.back() == ')') {
            size_t lp = s.rfind(" (");
            if (lp != std::string::npos && s.size() - lp == 7) {
                s = hajin::trim(s.substr(0, lp));
            }
        }
        return s;
    }

    static std::string urlEncodeSimple(const std::string& s) {
        static constexpr char hex[] = "0123456789ABCDEF";
        std::string out;
        out.reserve(s.size() * 2);
        for (unsigned char c : s) {
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                c == '-' || c == '_' || c == '.' || c == '~') {
                out.push_back(static_cast<char>(c));
            } else if (c == ' ') {
                out.push_back('+');
            } else {
                out.push_back('%');
                out.push_back(hex[(c >> 4) & 0xF]);
                out.push_back(hex[c & 0xF]);
            }
        }
        return out;
    }

    static size_t writeMemCb(void* ptr, size_t size, size_t nmemb, void* userdata) {
        auto* buf = static_cast<std::string*>(userdata);
        size_t bytes = size * nmemb;
        if (!buf || buf->size() + bytes > 1536u * 1024u) return 0;
        buf->append(static_cast<const char*>(ptr), bytes);
        return bytes;
    }

    static bool curlFetchSmall(CURL* curl, const std::string& url, std::string& out) {
        out.clear();
        if (!curl || !hajin::isHttpUrl(url)) return false;
        curl_easy_reset(curl);
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeMemCb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 4L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, hajin::DEFAULT_USER_AGENT);
        CURLcode res = curl_easy_perform(curl);
        long code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
        return (res == CURLE_OK && code >= 200 && code < 300 && !out.empty());
    }

    static std::string stripHtmlAndUnescape(const std::string& raw) {
        std::string out;
        out.reserve(raw.size());
        bool inTag = false;
        for (size_t i = 0; i < raw.size(); ++i) {
            char c = raw[i];
            if (c == '\\' && i + 1 < raw.size()) {
                char nxt = raw[++i];
                if (nxt == 'n' || nxt == 'r' || nxt == 't') out.push_back(' ');
                else if (nxt == '"' || nxt == '/' || nxt == '\\') out.push_back(nxt);
                continue;
            }
            if (c == '<') { inTag = true; continue; }
            if (c == '>') { inTag = false; continue; }
            if (!inTag) out.push_back(c);
        }
        return hajin::trim(out);
    }

    static std::string lookupTvMazePoster(CURL* curl, const std::string& title, MediaMeta& metaOut) {
        std::string clean = stripYearSuffix(title);
        if (clean.size() < 2) return "";
        std::string apiUrl = "https://api.tvmaze.com/singlesearch/shows?q=" + urlEncodeSimple(clean);
        std::string json;
        if (!curlFetchSmall(curl, apiUrl, json)) return "";

        // Extract premiered year ("premiered":"2024-10-10")
        size_t prPos = json.find("\"premiered\":\"");
        if (prPos != std::string::npos && prPos + 17 <= json.size()) {
            std::string yr = json.substr(prPos + 13, 4);
            if (yr.size() == 4 && std::isdigit(static_cast<unsigned char>(yr[0]))) metaOut.year = yr;
        }
        // Extract rating ("average":8.2)
        size_t rtPos = json.find("\"average\":");
        if (rtPos != std::string::npos) {
            size_t numPos = rtPos + 10;
            while (numPos < json.size() && json[numPos] == ' ') ++numPos;
            if (numPos < json.size() && std::isdigit(static_cast<unsigned char>(json[numPos]))) {
                metaOut.rating = static_cast<float>(std::atof(json.c_str() + numPos));
            }
        }
        // Extract summary ("summary":"<p>...</p>")
        size_t smPos = json.find("\"summary\":\"");
        if (smPos != std::string::npos) {
            size_t p = smPos + 11;
            std::string rawSum;
            while (p < json.size()) {
                if (json[p] == '"' && (p == 0 || json[p - 1] != '\\')) break;
                rawSum.push_back(json[p++]);
                if (rawSum.size() > 600) break;
            }
            metaOut.summary = stripHtmlAndUnescape(rawSum);
        }

        size_t imgPos = json.find("\"image\"");
        if (imgPos == std::string::npos) return "";
        size_t medPos = json.find("\"medium\"", imgPos);
        if (medPos == std::string::npos) return "";
        size_t q1 = json.find('"', medPos + 8);
        if (q1 == std::string::npos) return "";
        size_t q2 = json.find('"', q1 + 1);
        if (q2 == std::string::npos || q2 <= q1 + 1) return "";
        std::string rawUrl = json.substr(q1 + 1, q2 - q1 - 1);
        std::string unesc;
        unesc.reserve(rawUrl.size());
        for (size_t i = 0; i < rawUrl.size(); ++i) {
            if (rawUrl[i] == '\\' && i + 1 < rawUrl.size() && rawUrl[i + 1] == '/') {
                unesc.push_back('/');
                ++i;
            } else {
                unesc.push_back(rawUrl[i]);
            }
        }
        return hajin::isHttpUrl(unesc) ? unesc : "";
    }

    void workerLoop() {
        CURL* curl = curl_easy_init();
        while (!stopFlag_.load()) {
            ReqItem req;
            {
                std::unique_lock<std::mutex> lk(mtx_);
                cv_.wait(lk, [&]() { return stopFlag_.load() || !pending_.empty(); });
                if (stopFlag_.load()) break;
                // LIFO: most recently visible on-screen card gets decoded first!
                req = std::move(pending_.back());
                pending_.pop_back();
            }

            std::string cachePath = std::string(hajin::POSTER_CACHE_DIR) + "/" + hashKeyHex(req.key) + ".img";
            bool hasFile = false;
            {
                struct stat st{};
                if (stat(cachePath.c_str(), &st) == 0 && st.st_size > 128) {
                    hasFile = true;
                }
            }

            if (!hasFile && curl && !stopFlag_.load()) {
                std::string imgUrl = req.directUrl;
                MediaMeta fetchedMeta;
                if (imgUrl.empty() && req.allowTvMaze) {
                    imgUrl = lookupTvMazePoster(curl, req.title, fetchedMeta);
                    if (!fetchedMeta.summary.empty() || !fetchedMeta.year.empty() || fetchedMeta.rating > 0.0f) {
                        std::lock_guard<std::mutex> lk(mtx_);
                        if (metaMap_.size() > 128) metaMap_.clear();
                        metaMap_[req.key] = std::move(fetchedMeta);
                    }
                }
                if (!imgUrl.empty() && !stopFlag_.load()) {
                    std::string bytes;
                    if (curlFetchSmall(curl, imgUrl, bytes) && bytes.size() > 128) {
                        FILE* fp = std::fopen(cachePath.c_str(), "wb");
                        if (fp) {
                            std::fwrite(bytes.data(), 1, bytes.size(), fp);
                            std::fclose(fp);
                            hasFile = true;
                        }
                    }
                }
            }

            bool ok = false;
            ReadyItem out;
            out.key = req.key;
            if (hasFile && !stopFlag_.load()) {
                ok = decodeImageToRgbaFFmpeg(cachePath.c_str(), 200, 280, out.rgba, out.w, out.h);
                if (!ok) {
                    std::remove(cachePath.c_str()); // Remove corrupt/unsupported cache file
                }
            }

            std::lock_guard<std::mutex> lk(mtx_);
            queuedKeys_.erase(req.key);
            if (ok) {
                if (ready_.size() >= 8) ready_.pop_front();
                ready_.push_back(std::move(out));
            } else {
                if (failedKeys_.size() > 256) failedKeys_.clear();
                failedKeys_.insert(req.key);
            }
        }
        if (curl) curl_easy_cleanup(curl);
    }

    void evictOldest(size_t count) {
        if (textures_.empty()) return;
        std::vector<std::pair<uint64_t, std::string>> vec;
        vec.reserve(textures_.size());
        for (const auto& kv : textures_) vec.emplace_back(kv.second.lastFrame, kv.first);
        size_t n = std::min(count, vec.size());
        std::nth_element(vec.begin(), vec.begin() + static_cast<ptrdiff_t>(n), vec.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t i = 0; i < n; ++i) {
            auto it = textures_.find(vec[i].second);
            if (it != textures_.end()) {
                if (it->second.tex) SDL_DestroyTexture(it->second.tex);
                textures_.erase(it);
            }
        }
    }

    std::atomic<bool> running_{false};
    std::atomic<bool> stopFlag_{false};
    std::thread worker_;
    std::mutex mtx_;
    std::condition_variable cv_;
    std::deque<ReqItem> pending_;
    std::unordered_set<std::string> queuedKeys_;
    std::unordered_set<std::string> failedKeys_;
    std::deque<ReadyItem> ready_;
    std::unordered_map<std::string, TexEntry> textures_;
    std::unordered_map<std::string, MediaMeta> metaMap_;
    uint64_t frameCounter_ = 0;
};

double uiPulse(Uint32 now, double periodMs = 240.0) {
    if (g_effectsMode == 0) return 0.5;
    double p = (g_effectsMode == 3) ? (periodMs * 0.78) : periodMs;
    double wave = std::sin(static_cast<double>(now) / p);
    if (g_effectsMode == 1) return 0.5 + 0.22 * wave;
    return 0.5 + 0.5 * wave;
}

int uiLift(int px) {
    if (g_effectsMode == 0) return 0;
    if (g_effectsMode == 1) return px / 2;
    if (g_effectsMode == 3) return px + 3;
    return px;
}

// Bubblegum ("Chiclete") elastic squash-and-stretch wave (60 FPS zero-allocation spring!)
double chicleteElasticWave(Uint32 elapsedMs, double durationMs = 460.0) {
    if (g_effectsMode != 3 || elapsedMs >= static_cast<Uint32>(durationMs)) return 0.0;
    double u = static_cast<double>(elapsedMs) / durationMs;
    return std::exp(-5.4 * u) * std::sin(u * 3.0 * PI);
}

void applyChicleteSquash(Uint32 elapsedMs, int& x, int& y, int& w, int& h, double strength = 1.0) {
    if (g_effectsMode != 3) return;
    double wave = chicleteElasticWave(elapsedMs, 440.0);
    if (std::fabs(wave) < 0.002) return;
    int dw = static_cast<int>(std::round(static_cast<double>(w) * 0.065 * strength * wave));
    int dh = static_cast<int>(std::round(-static_cast<double>(h) * 0.095 * strength * wave));
    x -= dw / 2;
    w += dw;
    y -= dh / 2;
    h += dh;
}

void applyThemePalette(bool light) {
    int pIdx = std::clamp(g_themePreset, 0, NUM_THEME_PRESETS - 1);
    if (!light && THEME_PRESETS[pIdx].isLight) pIdx = 1;
    else if (light && !THEME_PRESETS[pIdx].isLight) pIdx = 0;
    const auto& pr = THEME_PRESETS[pIdx];
    g_lightTheme = pr.isLight;
    bool liteBoost = (g_displayProfile == 1);
    bool trueOled  = (g_displayProfile == 3 && pIdx == 1);

    COL_BG         = (!pr.isLight && trueOled) ? SDL_Color{0, 0, 0, 255} : pr.bg;
    COL_SURFACE    = (!pr.isLight && trueOled) ? SDL_Color{6, 8, 12, 255} : pr.surface;
    COL_PANEL      = (!pr.isLight && trueOled) ? SDL_Color{14, 17, 24, 255} : pr.panel;
    COL_CARD       = (!pr.isLight && trueOled) ? SDL_Color{10, 12, 18, 255} : pr.card;
    COL_CARD_FOCUS = pr.cardFocus;
    COL_BORDER     = liteBoost
                         ? (pr.isLight ? SDL_Color{184, 192, 208, 255} : SDL_Color{56, 66, 86, 255})
                         : pr.border;
    COL_TEXT       = pr.text;
    COL_TEXT_MUTED = liteBoost
                         ? (pr.isLight ? SDL_Color{44, 50, 62, 255} : SDL_Color{178, 190, 208, 255})
                         : pr.muted;
    COL_TEXT_DIM   = pr.dim;
    COL_BADGE_BG   = pr.isLight ? SDL_Color{218, 244, 247, 255} : SDL_Color{20, 34, 52, 255};
    COL_BADGE_TXT  = pr.isLight ? SDL_Color{9, 134, 148, 255} : SDL_Color{125, 211, 252, 255};
}

struct ColorPreset {
    const char* namePt;
    const char* nameEn;
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

constexpr ColorPreset COLOR_PRESETS[] = {
    {"Ciano Switch", "Switch Cyan",   16, 184, 200},
    {"Azul Prime",   "Prime Blue",     0, 152, 218},
    {"Roxo Cinema",  "Cinema Purple",124,  92, 255},
    {"Vermelho",     "Cinema Red",   229,   9,  20},
    {"Verde Neon",   "Neon Green",    22, 163,  74},
    {"Dourado",      "Gold",         235, 148,  11},
    {"Rosa",         "Hot Pink",     236,  72, 153},
    {"Laranja",      "Orange",       249, 115,  22}
};
constexpr int NUM_COLOR_PRESETS = static_cast<int>(sizeof(COLOR_PRESETS) / sizeof(COLOR_PRESETS[0]));

enum class AppTab {
    Search = 0,
    Catalog = 1,
    Live = 2,
    Events = 3,
    History = 4,
    Favorites = 5,
    Lists = 6,
    Visual = 7,
    Feedback = 8,
    Updates = 9,
    WhatsNew = 10,
    Account = 11,
    About = 12
};
constexpr int NUM_TABS = 13;

// Exact NX-Mod-Manager nested ContextMenu page hierarchy adapted for HajinTV Movies & Series
enum class MenuPageId {
    Root = 0,
    ManageLists = 1,
    SortCatalog = 2,
    AccountCommunity = 3,
    BasicSettings = 4,
    ThemePicker = 5,
    LayoutPicker = 6,
    LangPicker = 7,
    AdvancedSettings = 8,
    Utilities = 9
};

enum class MenuRowKind {
    Action = 0,
    Submenu = 1,
    Switch = 2,
    Radio = 3
};

struct ContextMenuRow {
    int id = 0;
    MenuRowKind kind = MenuRowKind::Action;
    std::string glyph;
    std::string title;
    std::string hint;
    std::string badge;
    bool stateOn = false;       // For Switch or Radio
    bool highlightBadge = true; // Accent highlight on badge
    MenuPageId targetSubmenu = MenuPageId::Root;
};

struct MenuStackEntry {
    MenuPageId page = MenuPageId::Root;
    int selectedIdx = 0;
    int scrollOffset = 0;
};

enum class UpdatePhase {
    Idle = 0,
    Checking = 1,
    UpToDate = 2,
    UpdateAvailable = 3,
    Downloading = 4,
    ReadyToRestart = 5,
    Error = 6
};

enum class SearchResultKind {
    Movie = 0,
    Series = 1,
    Channel = 2,
    Event = 3
};

struct SearchResultItem {
    SearchResultKind kind = SearchResultKind::Movie;
    size_t index = 0;
    int score = 0;
};

enum class CatalogSubView {
    Hub = 0,
    TopRanked = 1,
    Year2026 = 2,
    Series = 3,
    Movies = 4,
    Kids = 5,
    Horror = 6,
    Comedy = 7,
    Action = 8,
    Animes = 9,
    Doramas = 10,
    Novelas = 11
};
constexpr int NUM_CATALOG_SUBS = 12;

struct CatalogItem {
    bool isSeries = false;
    size_t index = 0; // Index into allSeries_ (if isSeries) or channels_ (if movie)
};

enum class AppMode {
    Browser,
    SeriesDetail,
    Player
};

enum class FocusPane {
    Groups = 0,
    Items = 1
};

enum class VisualFocus {
    ColorWheel = 0,
    Presets = 1,
    ThemeMode = 2,
    Language = 3
};

enum class PlayerControlBtn {
    Rewind = 0,
    PlayPause = 1,
    Forward = 2,
    Lock = 3,
    Episodes = 4,
    Next = 5,
    Audio = 6,
    Aspect = 7,
    Favorite = 8,
    Back = 9
};
constexpr int NUM_PLAYER_BTNS = 10;

struct SeriesGroup {
    std::string name;
    std::string year;
    std::string group;
    std::string poster;
    std::vector<int> seasons;
    std::vector<size_t> episodeIndices; // Sorted by season, episode, title
    bool isRemoteSaimo = false;
    bool episodesLoaded = true;
    uint32_t specialCatFlags = 0;
    float baseRating = 7.6f;
    int remoteEpisodeCount = 0;
    hajin::SaimoSeriesRef saimoRef;
};

struct FavoriteItem {
    bool isSeries = false;
    size_t index = 0; // Index into allSeries_ (if isSeries) or channels_ (otherwise)
};

struct CachedText {
    SDL_Texture* tex = nullptr;
    int w = 0;
    int h = 0;
    uint64_t lastUsedFrame = 0;
};

bool compareNormalizedNoAlloc(const std::string& a, const std::string& b) {
    size_t pa = 0, pb = 0;
    while (pa < a.size() && pb < b.size()) {
        unsigned char ca = hajin::nextNormalizedChar(a, pa);
        unsigned char cb = hajin::nextNormalizedChar(b, pb);
        if (ca != cb) return ca < cb;
    }
    return (pa >= a.size()) && (pb < b.size());
}

// HSV <-> RGB helpers for the color wheel picker
void hsvToRgb(double hDeg, double s, double v, uint8_t& outR, uint8_t& outG, uint8_t& outB) {
    while (hDeg < 0.0) hDeg += 360.0;
    while (hDeg >= 360.0) hDeg -= 360.0;
    s = std::clamp(s, 0.0, 1.0);
    v = std::clamp(v, 0.0, 1.0);

    double c = v * s;
    double x = c * (1.0 - std::fabs(std::fmod(hDeg / 60.0, 2.0) - 1.0));
    double m = v - c;
    double rf = 0.0, gf = 0.0, bf = 0.0;

    if (hDeg < 60.0)      { rf = c; gf = x; bf = 0; }
    else if (hDeg < 120.) { rf = x; gf = c; bf = 0; }
    else if (hDeg < 180.) { rf = 0; gf = c; bf = x; }
    else if (hDeg < 240.) { rf = 0; gf = x; bf = c; }
    else if (hDeg < 300.) { rf = x; gf = 0; bf = c; }
    else                  { rf = c; gf = 0; bf = x; }

    outR = static_cast<uint8_t>(std::clamp(std::round((rf + m) * 255.0), 0.0, 255.0));
    outG = static_cast<uint8_t>(std::clamp(std::round((gf + m) * 255.0), 0.0, 255.0));
    outB = static_cast<uint8_t>(std::clamp(std::round((bf + m) * 255.0), 0.0, 255.0));
}

void rgbToWheelPos(uint8_t r, uint8_t g, uint8_t b, double& outX, double& outY) {
    double rf = r / 255.0;
    double gf = g / 255.0;
    double bf = b / 255.0;
    double cmax = std::max({rf, gf, bf});
    double cmin = std::min({rf, gf, bf});
    double delta = cmax - cmin;

    double hDeg = 0.0;
    if (delta > 1e-6) {
        if (cmax == rf)      hDeg = 60.0 * std::fmod(((gf - bf) / delta), 6.0);
        else if (cmax == gf) hDeg = 60.0 * (((bf - rf) / delta) + 2.0);
        else                 hDeg = 60.0 * (((rf - gf) / delta) + 4.0);
    }
    if (hDeg < 0.0) hDeg += 360.0;
    double sat = (cmax > 1e-6) ? (delta / cmax) : 0.0;

    double rad = hDeg * PI / 180.0;
    outX = std::cos(rad) * sat;
    outY = std::sin(rad) * sat;
}

double easeOutCubic(double t) {
    t = std::clamp(t, 0.0, 1.0);
    double inv = 1.0 - t;
    return 1.0 - inv * inv * inv;
}

double easeOutBack(double t) {
    t = std::clamp(t, 0.0, 1.0);
    const double c1 = 1.70158;
    const double c3 = c1 + 1.0;
    double p = t - 1.0;
    return 1.0 + c3 * p * p * p + c1 * p * p;
}

SDL_Color mixColor(SDL_Color a, SDL_Color b, double t) {
    t = std::clamp(t, 0.0, 1.0);
    return SDL_Color{
        static_cast<Uint8>(a.r + (b.r - a.r) * t),
        static_cast<Uint8>(a.g + (b.g - a.g) * t),
        static_cast<Uint8>(a.b + (b.b - a.b) * t),
        255
    };
}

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

        fontSplashTitle_ = openSize(56);
        fontSplashSub_   = openSize(32);
        if (fontSplashTitle_) TTF_SetFontStyle(fontSplashTitle_, TTF_STYLE_BOLD);
        if (fontSplashSub_)   TTF_SetFontStyle(fontSplashSub_, TTF_STYLE_BOLD);
        fontHero_    = openSize(32);
        fontTitle_   = openSize(25);
        fontHeading_ = openSize(20);
        fontBody_    = openSize(17);
        fontSmall_   = openSize(14);
        return fontSplashTitle_ && fontSplashSub_ && fontHero_ && fontTitle_ && fontHeading_ && fontBody_ && fontSmall_;
    }

    void shutdown() {
        clearCache();
        if (fontSplashTitle_) { TTF_CloseFont(fontSplashTitle_); fontSplashTitle_ = nullptr; }
        if (fontSplashSub_)   { TTF_CloseFont(fontSplashSub_);   fontSplashSub_ = nullptr; }
        if (fontHero_)    { TTF_CloseFont(fontHero_);    fontHero_ = nullptr; }
        if (fontTitle_)   { TTF_CloseFont(fontTitle_);   fontTitle_ = nullptr; }
        if (fontHeading_) { TTF_CloseFont(fontHeading_); fontHeading_ = nullptr; }
        if (fontBody_)    { TTF_CloseFont(fontBody_);    fontBody_ = nullptr; }
        if (fontSmall_)   { TTF_CloseFont(fontSmall_);   fontSmall_ = nullptr; }
    }

    TTF_Font* splashTitle() const { return fontSplashTitle_; }
    TTF_Font* splashSub() const { return fontSplashSub_; }
    TTF_Font* hero() const { return fontHero_; }
    TTF_Font* title() const { return fontTitle_; }
    TTF_Font* heading() const { return fontHeading_; }
    TTF_Font* body() const { return fontBody_; }
    TTF_Font* small() const { return fontSmall_; }

    void beginFrame() {
        ++frameCounter_;
    }

    void clearCache() {
        for (auto& kv : cache_) {
            if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
        }
        cache_.clear();
        ellipsizeCache_.clear();
    }

    int draw(TTF_Font* font,
             const std::string& text,
             int x,
             int y,
             SDL_Color color,
             int maxWidth = 0,
             bool centerX = false) {
        if (!font || !renderer_ || text.empty()) return 0;

        const std::string* dispPtr = &text;
        std::string ellipStorage;
        if (maxWidth > 0) {
            ellipStorage = ellipsizeCached(font, text, maxWidth);
            if (ellipStorage.empty()) return 0;
            dispPtr = &ellipStorage;
        }
        const std::string& display = *dispPtr;

        if (cache_.size() > 320) {
            evictOldestTextures(64);
        }

        char keyPrefix[64];
        std::snprintf(keyPrefix, sizeof(keyPrefix), "%p:%02x%02x%02x%02x:",
                      static_cast<void*>(font), color.r, color.g, color.b, color.a);
        std::string key;
        key.reserve(std::strlen(keyPrefix) + display.size());
        key.append(keyPrefix);
        key.append(display);

        auto it = cache_.find(key);
        CachedText entry;
        if (it == cache_.end()) {
            SDL_Surface* surf = TTF_RenderUTF8_Blended(font, display.c_str(), color);
            if (!surf) return 0;
            SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
            entry.tex = tex;
            entry.w = surf->w;
            entry.h = surf->h;
            entry.lastUsedFrame = frameCounter_;
            SDL_FreeSurface(surf);
            if (!tex) return 0;
            cache_.emplace(std::move(key), entry);
        } else {
            it->second.lastUsedFrame = frameCounter_;
            entry = it->second;
        }

        SDL_Rect dst{centerX ? (x - entry.w / 2) : x, y, entry.w, entry.h};
        SDL_RenderCopy(renderer_, entry.tex, nullptr, &dst);
        return entry.w;
    }

    int drawAlpha(TTF_Font* font,
                  const std::string& text,
                  int x,
                  int y,
                  SDL_Color color,
                  Uint8 alpha,
                  int maxWidth = 0,
                  bool centerX = false) {
        if (!font || !renderer_ || text.empty() || alpha == 0) return 0;

        const std::string* dispPtr = &text;
        std::string ellipStorage;
        if (maxWidth > 0) {
            ellipStorage = ellipsizeCached(font, text, maxWidth);
            if (ellipStorage.empty()) return 0;
            dispPtr = &ellipStorage;
        }
        const std::string& display = *dispPtr;

        if (cache_.size() > 320) {
            evictOldestTextures(64);
        }

        SDL_Color solidCol{color.r, color.g, color.b, 255};
        char keyPrefix[64];
        std::snprintf(keyPrefix, sizeof(keyPrefix), "%p:%02x%02x%02x%02x:",
                      static_cast<void*>(font), solidCol.r, solidCol.g, solidCol.b, solidCol.a);
        std::string key;
        key.reserve(std::strlen(keyPrefix) + display.size());
        key.append(keyPrefix);
        key.append(display);

        auto it = cache_.find(key);
        CachedText entry;
        if (it == cache_.end()) {
            SDL_Surface* surf = TTF_RenderUTF8_Blended(font, display.c_str(), solidCol);
            if (!surf) return 0;
            SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surf);
            entry.tex = tex;
            entry.w = surf->w;
            entry.h = surf->h;
            entry.lastUsedFrame = frameCounter_;
            SDL_FreeSurface(surf);
            if (!tex) return 0;
            cache_.emplace(std::move(key), entry);
        } else {
            it->second.lastUsedFrame = frameCounter_;
            entry = it->second;
        }

        SDL_SetTextureAlphaMod(entry.tex, alpha);
        SDL_Rect dst{centerX ? (x - entry.w / 2) : x, y, entry.w, entry.h};
        SDL_RenderCopy(renderer_, entry.tex, nullptr, &dst);
        SDL_SetTextureAlphaMod(entry.tex, 255);
        return entry.w;
    }

    int drawStickerText(TTF_Font* font,
                        const std::string& text,
                        int cx,
                        int y,
                        SDL_Color fillCol,
                        SDL_Color borderCol,
                        SDL_Color outerPuffCol,
                        int maxWidth,
                        Uint8 alpha,
                        bool compact = false) {
        if (!font || !renderer_ || text.empty() || alpha == 0) return 0;
        const int rOuter = compact ? 4 : 7;
        const int rInner = compact ? 2 : 3;

        // 1) Soft drop shadow
        Uint8 shAlpha = static_cast<Uint8>((static_cast<int>(alpha) * 78) / 255);
        drawAlpha(font, text, cx + (compact ? 2 : 4), y + (compact ? 4 : 7),
                  SDL_Color{22, 26, 38, 255}, shAlpha, maxWidth, true);

        // 2) Chunky white/pastel anime sticker outer halo
        if (outerPuffCol.a > 0) {
            static constexpr int kOuter12[12][2] = {
                {100, 0}, {87, 50}, {50, 87}, {0, 100}, {-50, 87}, {-87, 50},
                {-100, 0}, {-87, -50}, {-50, -87}, {0, -100}, {50, -87}, {87, -50}
            };
            for (int i = 0; i < 12; ++i) {
                int ox = (kOuter12[i][0] * rOuter) / 100;
                int oy = (kOuter12[i][1] * rOuter) / 100;
                drawAlpha(font, text, cx + ox, y + oy, outerPuffCol, alpha, maxWidth, true);
            }
        }

        // 3) Bold colored inner sticker outline
        static constexpr int kInner8[8][2] = {
            {100, 0}, {71, 71}, {0, 100}, {-71, 71},
            {-100, 0}, {-71, -71}, {0, -100}, {71, -71}
        };
        for (int i = 0; i < 8; ++i) {
            int ox = (kInner8[i][0] * rInner) / 100;
            int oy = (kInner8[i][1] * rInner) / 100;
            drawAlpha(font, text, cx + ox, y + oy, borderCol, alpha, maxWidth, true);
        }

        // 4) Glossy anime bubble fill + subtle top highlight
        int w = drawAlpha(font, text, cx, y, fillCol, alpha, maxWidth, true);
        SDL_Color glossCol{
            static_cast<Uint8>(std::min(255, static_cast<int>(fillCol.r) + 52)),
            static_cast<Uint8>(std::min(255, static_cast<int>(fillCol.g) + 52)),
            static_cast<Uint8>(std::min(255, static_cast<int>(fillCol.b) + 52)),
            255
        };
        Uint8 glAlpha = static_cast<Uint8>((static_cast<int>(alpha) * 76) / 255);
        drawAlpha(font, text, cx, y - 1, glossCol, glAlpha, maxWidth, true);
        return w;
    }

    int measureWidth(TTF_Font* font, const std::string& text) const {
        if (!font || text.empty()) return 0;
        int w = 0, h = 0;
        if (TTF_SizeUTF8(font, text.c_str(), &w, &h) == 0) return w;
        return 0;
    }

private:
    void evictOldestTextures(size_t count) {
        if (cache_.empty()) return;
        std::vector<std::pair<uint64_t, std::string>> items;
        items.reserve(cache_.size());
        for (const auto& kv : cache_) {
            items.emplace_back(kv.second.lastUsedFrame, kv.first);
        }
        size_t toRemove = std::min(count, items.size());
        std::nth_element(items.begin(), items.begin() + static_cast<ptrdiff_t>(toRemove), items.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t i = 0; i < toRemove; ++i) {
            auto it = cache_.find(items[i].second);
            if (it != cache_.end()) {
                if (it->second.tex) SDL_DestroyTexture(it->second.tex);
                cache_.erase(it);
            }
        }
    }

    std::string ellipsizeCached(TTF_Font* font, const std::string& text, int maxWidth) {
        if (ellipsizeCache_.size() > 512) {
            ellipsizeCache_.clear();
        }
        char hdr[48];
        std::snprintf(hdr, sizeof(hdr), "%p:%d:", static_cast<void*>(font), maxWidth);
        std::string eKey;
        eKey.reserve(std::strlen(hdr) + text.size());
        eKey.append(hdr);
        eKey.append(text);

        auto it = ellipsizeCache_.find(eKey);
        if (it != ellipsizeCache_.end()) return it->second;

        std::string res = ellipsize(font, text, maxWidth);
        ellipsizeCache_.emplace(std::move(eKey), res);
        return res;
    }

    static std::string ellipsize(TTF_Font* font, const std::string& text, int maxWidth) {
        int w = 0, h = 0;
        if (TTF_SizeUTF8(font, text.c_str(), &w, &h) == 0 && w <= maxWidth) {
            return text;
        }
        // Binary search UTF-8 character boundaries instead of linear pop_back()!
        std::vector<size_t> cuts;
        cuts.reserve(text.size() / 2 + 1);
        for (size_t i = 0; i < text.size(); ++i) {
            if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) {
                cuts.push_back(i);
            }
        }
        if (cuts.empty()) return "...";
        size_t lo = 0, hi = cuts.size() - 1, best = 0;
        while (lo <= hi) {
            size_t mid = lo + (hi - lo) / 2;
            std::string cand = text.substr(0, cuts[mid]) + "...";
            if (TTF_SizeUTF8(font, cand.c_str(), &w, &h) == 0 && w <= maxWidth) {
                best = mid;
                lo = mid + 1;
            } else {
                if (mid == 0) break;
                hi = mid - 1;
            }
        }
        return text.substr(0, cuts[best]) + "...";
    }

    SDL_Renderer* renderer_ = nullptr;
    TTF_Font* fontSplashTitle_ = nullptr;
    TTF_Font* fontSplashSub_ = nullptr;
    TTF_Font* fontHero_ = nullptr;
    TTF_Font* fontTitle_ = nullptr;
    TTF_Font* fontHeading_ = nullptr;
    TTF_Font* fontBody_ = nullptr;
    TTF_Font* fontSmall_ = nullptr;
    uint64_t frameCounter_ = 0;
    std::unordered_map<std::string, CachedText> cache_;
    std::unordered_map<std::string, std::string> ellipsizeCache_;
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

int scaleUiRadius(int radius, int w, int h) {
    int maxR = std::min(w / 2, h / 2);
    if (radius <= 1) return std::clamp(radius, 0, maxR);
    // Preserve tiny icons and exact full-pill shapes (h <= 46 && radius >= h/2 - 2)
    if (w <= 24 && h <= 24) return std::clamp(radius, 0, maxR);
    bool isFullPill = (h <= 48 && radius >= (h / 2) - 2);
    if (g_cornerStyle == 0) {
        int scaled = isFullPill ? std::max(6, radius / 2) : std::max(4, (radius * 45) / 100);
        return std::clamp(scaled, 0, maxR);
    }
    if (g_cornerStyle == 2) {
        int scaled = isFullPill ? maxR : (radius * 145) / 100;
        return std::clamp(scaled, 0, maxR);
    }
    return std::clamp(radius, 0, maxR);
}

void fillRoundedRect(SDL_Renderer* r, int x, int y, int w, int h, int radius, SDL_Color c) {
    if (w <= 0 || h <= 0) return;
    int rad = scaleUiRadius(radius, w, h);
    if (rad <= 1) {
        fillRect(r, x, y, w, h, c);
        return;
    }
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    if (h > 2 * rad) {
        SDL_Rect mid{x, y + rad, w, h - 2 * rad};
        SDL_RenderFillRect(r, &mid);
    }
    double r2 = static_cast<double>(rad * rad);
    for (int i = 0; i < rad; ++i) {
        double dy = static_cast<double>(rad - i) - 0.5;
        double dx = std::sqrt(std::max(0.0, r2 - dy * dy));
        int inset = std::max(0, rad - static_cast<int>(std::floor(dx + 0.5)));
        int x0 = x + inset;
        int x1 = x + w - 1 - inset;
        if (x0 <= x1) {
            SDL_RenderDrawLine(r, x0, y + i, x1, y + i);
            SDL_RenderDrawLine(r, x0, y + h - 1 - i, x1, y + h - 1 - i);
        }
    }
    // Frosted spatial glass or 3D Neumorphic specular top-left rim bevel!
    if (g_themePreset == 0 && c.r >= 224 && c.g >= 228 && c.b >= 234 && c.a >= 240 && w >= 36 && h >= 22 && w > 2 * rad + 4) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 200);
        SDL_RenderDrawLine(r, x + rad + 1, y + 1, x + w - 2 - rad, y + 1);
        if (h > 2 * rad + 4) SDL_RenderDrawLine(r, x + 1, y + rad + 1, x + 1, y + h - 2 - rad);
    } else if (g_themePreset == 8 && c.a < 245 && c.a >= 165 && w >= 80 && h >= 32 && w > 2 * rad + 4) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 195);
        SDL_RenderDrawLine(r, x + rad + 2, y + 1, x + w - 3 - rad, y + 1);
    } else if (g_themePreset == 9 && c.a < 245 && c.a >= 165 && w >= 72 && h >= 30 && w > 2 * rad + 4) {
        SDL_SetRenderDrawColor(r, 0, 229, 255, 140);
        SDL_RenderDrawLine(r, x + rad + 2, y + 1, x + w - 3 - rad, y + 1);
    } else if (g_themePreset == 12 && c.a < 245 && c.a >= 150 && w >= 64 && h >= 28 && w > 2 * rad + 4) {
        // Veltrium Frosted Glass crisp specular top highlight edge!
        SDL_SetRenderDrawColor(r, 255, 255, 255, 44);
        SDL_RenderDrawLine(r, x + rad + 2, y + 1, x + w - 3 - rad, y + 1);
    }
}

void strokeRoundedRect(SDL_Renderer* r, int x, int y, int w, int h, int radius, SDL_Color c) {
    if (w <= 0 || h <= 0) return;
    int rad = scaleUiRadius(radius, w, h);
    if (rad <= 1) {
        strokeRect(r, x, y, w, h, c);
        return;
    }
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    // Straight edges
    if (w > 2 * rad) {
        SDL_RenderDrawLine(r, x + rad, y, x + w - 1 - rad, y);
        SDL_RenderDrawLine(r, x + rad, y + h - 1, x + w - 1 - rad, y + h - 1);
    }
    if (h > 2 * rad) {
        SDL_RenderDrawLine(r, x, y + rad, x, y + h - 1 - rad);
        SDL_RenderDrawLine(r, x + w - 1, y + rad, x + w - 1, y + h - 1 - rad);
    }
    // 4 smooth connected rounded corners
    double r2 = static_cast<double>(rad * rad);
    auto calcInset = [&](int row) -> int {
        if (row >= rad) return 0;
        double dy = static_cast<double>(rad - row) - 0.5;
        double dx = std::sqrt(std::max(0.0, r2 - dy * dy));
        return std::max(0, rad - static_cast<int>(std::floor(dx + 0.5)));
    };
    for (int i = 0; i < rad; ++i) {
        int ins = calcInset(i);
        int nxt = (i + 1 < rad) ? calcInset(i + 1) : 0;
        int segStart = std::min(ins, nxt);
        int segEnd = std::max(ins, nxt);
        if (segEnd > segStart) --segEnd;
        // Top-left & Top-right
        SDL_RenderDrawLine(r, x + segStart, y + i, x + segEnd, y + i);
        SDL_RenderDrawLine(r, x + w - 1 - segEnd, y + i, x + w - 1 - segStart, y + i);
        // Bottom-left & Bottom-right
        SDL_RenderDrawLine(r, x + segStart, y + h - 1 - i, x + segEnd, y + h - 1 - i);
        SDL_RenderDrawLine(r, x + w - 1 - segEnd, y + h - 1 - i, x + w - 1 - segStart, y + h - 1 - i);
    }
}

void drawFocusEffect(SDL_Renderer* r, int x, int y, int w, int h, int radius,
                     SDL_Color accent, SDL_Color accentBright, double pulse) {
    if (g_focusStyle == 2) {
        // Sombra 3D suave + borda limpa
        Uint8 shA = g_lightTheme ? Uint8(28) : Uint8(85);
        fillRoundedRect(r, x + 4, y + 6, w, h, radius, SDL_Color{0, 0, 0, shA});
        strokeRoundedRect(r, x, y, w, h, radius, accent);
        strokeRoundedRect(r, x + 1, y + 1, w - 2, h - 2, std::max(2, radius - 1), accentBright);
    } else if (g_focusStyle == 1) {
        // Borda limpa Switch
        strokeRoundedRect(r, x, y, w, h, radius, accent);
        strokeRoundedRect(r, x + 1, y + 1, w - 2, h - 2, std::max(2, radius - 1), accent);
    } else {
        // Brilho pulsante estilo Nintendo Switch OS
        Uint8 glowA = static_cast<Uint8>(65 + pulse * 105);
        strokeRoundedRect(r, x - 2, y - 2, w + 4, h + 4, radius + 2,
                          SDL_Color{accent.r, accent.g, accent.b, glowA});
        strokeRoundedRect(r, x - 1, y - 1, w + 2, h + 2, radius + 1,
                          mixColor(accent, accentBright, 0.35 + pulse * 0.45));
        strokeRoundedRect(r, x, y, w, h, radius, accent);
    }
}

// Dual-Light 3D Neumorphic + Pinterest/Glass/3D soft floating shadow (60 FPS zero-allocation!)
void drawSoftCardShadow(SDL_Renderer* r, int x, int y, int w, int h, int radius) {
    if (g_effectsMode == 0) return;
    if (g_themePreset == 0) {
        // Authentic 3D Neumorphism: Top-Left pure white light glow + Bottom-Right cool clay drop shadow!
        fillRoundedRect(r, x - 6, y - 6, w, h, radius + 1, SDL_Color{255, 255, 255, 105});
        fillRoundedRect(r, x - 3, y - 3, w, h, radius,     SDL_Color{255, 255, 255, 195});
        fillRoundedRect(r, x + 6, y + 6, w, h, radius + 1, SDL_Color{166, 178, 198, 46});
        fillRoundedRect(r, x + 3, y + 3, w, h, radius,     SDL_Color{166, 178, 198, 88});
        return;
    }
    if (g_themePreset == 8) {
        fillRoundedRect(r, x + 2, y + 5, w, h, radius, SDL_Color{104, 88, 168, 22});
        fillRoundedRect(r, x + 4, y + 10, w, h, radius + 1, SDL_Color{132, 92, 184, 11});
        return;
    }
    if (g_themePreset == 9) {
        // Futuristic 3D extruded bevel base + neon cyan/violet depth halo!
        fillRoundedRect(r, x + 3, y + 5, w, h, radius, SDL_Color{0, 180, 255, 36});
        fillRoundedRect(r, x + 6, y + 10, w, h, radius + 1, SDL_Color{124, 62, 255, 24});
        return;
    }
    Uint8 a1 = g_lightTheme ? Uint8(16) : Uint8(55);
    Uint8 a2 = g_lightTheme ? Uint8(9)  : Uint8(28);
    fillRoundedRect(r, x + 2, y + 4, w, h, radius, SDL_Color{0, 0, 0, a1});
    fillRoundedRect(r, x + 4, y + 8, w, h, radius + 1, SDL_Color{0, 0, 0, a2});
}

// =========================================================================
// AUTHENTIC 3D NEUMORPHIC UI ELEMENTS KIT (Raised, Inset, Knob, Toggle, Slider, Checkbox, Card!)
// =========================================================================
void fillCircle(SDL_Renderer* r, int cx, int cy, int radius, SDL_Color c);
void strokeCircle(SDL_Renderer* r, int cx, int cy, int radius, int thickness, SDL_Color c);

void drawNeuRaisedBox(SDL_Renderer* r, int x, int y, int w, int h, int radius, SDL_Color fill) {
    fillRoundedRect(r, x - 5, y - 5, w, h, radius + 1, SDL_Color{255, 255, 255, 115});
    fillRoundedRect(r, x - 2, y - 2, w, h, radius,     SDL_Color{255, 255, 255, 215});
    fillRoundedRect(r, x + 5, y + 5, w, h, radius + 1, SDL_Color{164, 176, 196, 52});
    fillRoundedRect(r, x + 2, y + 2, w, h, radius,     SDL_Color{164, 176, 196, 98});
    fillRoundedRect(r, x, y, w, h, radius, fill);
    strokeRoundedRect(r, x, y, w, h, radius, SDL_Color{255, 255, 255, 145});
}

void drawNeuInsetBox(SDL_Renderer* r, int x, int y, int w, int h, int radius, SDL_Color fill) {
    fillRoundedRect(r, x, y, w, h, radius, fill);
    // Top-left recessed concave inner shadow
    strokeRoundedRect(r, x, y, w, h, radius, SDL_Color{174, 184, 202, 170});
    if (w > 4 && h > 4) {
        strokeRoundedRect(r, x + 1, y + 1, w - 2, h - 2, std::max(2, radius - 1), SDL_Color{184, 194, 212, 115});
        SDL_SetRenderDrawColor(r, 174, 184, 202, 85);
        int rad = scaleUiRadius(radius, w, h);
        if (w > 2 * rad + 4) SDL_RenderDrawLine(r, x + rad, y + 2, x + w - 1 - rad, y + 2);
        // Bottom-right bright inner light bounce
        SDL_SetRenderDrawColor(r, 255, 255, 255, 225);
        if (w > 2 * rad + 4) SDL_RenderDrawLine(r, x + rad, y + h - 1, x + w - 1 - rad, y + h - 1);
        if (h > 2 * rad + 4) SDL_RenderDrawLine(r, x + w - 1, y + rad, x + w - 1, y + h - 1 - rad);
    }
}

void drawNeuCircleRaised(SDL_Renderer* r, int cx, int cy, int rad, SDL_Color fill) {
    fillCircle(r, cx - 4, cy - 4, rad, SDL_Color{255, 255, 255, 120});
    fillCircle(r, cx - 2, cy - 2, rad, SDL_Color{255, 255, 255, 215});
    fillCircle(r, cx + 4, cy + 4, rad, SDL_Color{164, 176, 196, 56});
    fillCircle(r, cx + 2, cy + 2, rad, SDL_Color{164, 176, 196, 102});
    fillCircle(r, cx, cy, rad, fill);
    strokeCircle(r, cx, cy, rad, 1, SDL_Color{255, 255, 255, 170});
}

void drawNeuKnob(SDL_Renderer* r, int cx, int cy, int rad, double val01, SDL_Color accent) {
    // Semi-circular dot arc around the 3D rotary dial (11 crisp dots; active dot glows accent blue!)
    int numDots = 11;
    int activeIdx = std::clamp(static_cast<int>(std::round(val01 * (numDots - 1))), 0, numDots - 1);
    for (int i = 0; i < numDots; ++i) {
        double frac = static_cast<double>(i) / static_cast<double>(numDots - 1);
        double ang = (-215.0 + frac * 250.0) * 3.1415926535 / 180.0;
        int dx = cx + static_cast<int>(std::cos(ang) * (rad + 10));
        int dy = cy + static_cast<int>(std::sin(ang) * (rad + 10));
        bool act = (i == activeIdx);
        fillCircle(r, dx, dy, act ? 3 : 2, act ? accent : SDL_Color{168, 178, 196, 220});
    }
    drawNeuCircleRaised(r, cx, cy, rad, SDL_Color{234, 238, 244, 255});
    // Inner subtle dial rim & recessed indicator notch
    strokeCircle(r, cx, cy, std::max(4, rad - 4), 1, SDL_Color{216, 222, 232, 160});
    double nAng = (-215.0 + val01 * 250.0) * 3.1415926535 / 180.0;
    int nx0 = cx + static_cast<int>(std::cos(nAng) * (rad * 0.42));
    int ny0 = cy + static_cast<int>(std::sin(nAng) * (rad * 0.42));
    int nx1 = cx + static_cast<int>(std::cos(nAng) * (rad * 0.72));
    int ny1 = cy + static_cast<int>(std::sin(nAng) * (rad * 0.72));
    SDL_SetRenderDrawColor(r, 132, 144, 164, 240);
    SDL_RenderDrawLine(r, nx0, ny0, nx1, ny1);
    SDL_RenderDrawLine(r, nx0 + 1, ny0, nx1 + 1, ny1);
}

void drawNeuToggle(SDL_Renderer* r, int x, int y, int w, int h, bool on, SDL_Color accent) {
    int rad = h / 2;
    SDL_Color trackCol = on ? accent : SDL_Color{224, 230, 238, 255};
    drawNeuInsetBox(r, x, y, w, h, rad, trackCol);
    if (on) {
        // Soft inner luminous top sheen inside ON blue track
        strokeRoundedRect(r, x + 1, y + 1, w - 2, h - 2, std::max(2, rad - 1),
                          SDL_Color{255, 255, 255, 90});
    }
    int knobR = std::max(6, h / 2 - 4);
    int kx = on ? (x + w - rad) : (x + rad);
    int ky = y + rad;
    drawNeuCircleRaised(r, kx, ky, knobR, SDL_Color{238, 242, 248, 255});
}

void drawNeuSlider(SDL_Renderer* r, int x, int y, int w, int h, double val01, SDL_Color accent) {
    val01 = std::clamp(val01, 0.0, 1.0);
    int rad = std::max(3, h / 2);
    drawNeuInsetBox(r, x, y, w, h, rad, SDL_Color{222, 228, 238, 255});
    int fillW = static_cast<int>(w * val01);
    if (fillW > 4) {
        fillRoundedRect(r, x + 1, y + 1, std::max(h, fillW) - 2, h - 2, std::max(2, rad - 1), accent);
    }
    int knobR = std::max(8, h + 2);
    int kx = x + std::clamp(fillW, knobR / 2, w - knobR / 2);
    int ky = y + h / 2;
    drawNeuCircleRaised(r, kx, ky, knobR, SDL_Color{238, 242, 248, 255});
}

void drawNeuCheckbox(SDL_Renderer* r, int x, int y, int sz, bool checked, SDL_Color accent) {
    drawNeuRaisedBox(r, x, y, sz, sz, std::max(8, sz / 4), SDL_Color{234, 238, 244, 255});
    if (checked) {
        int cx = x + sz / 2;
        int cy = y + sz / 2;
        SDL_SetRenderDrawColor(r, accent.r, accent.g, accent.b, 255);
        for (int t = -1; t <= 1; ++t) {
            SDL_RenderDrawLine(r, cx - 7, cy + t, cx - 2, cy + 5 + t);
            SDL_RenderDrawLine(r, cx - 2, cy + 5 + t, cx + 8, cy - 6 + t);
        }
    }
}

void drawNeuCardBarsIcon(SDL_Renderer* r, int cx, int cy, SDL_Color col) {
    fillRoundedRect(r, cx - 12, cy + 2, 5, 10, 2, col);
    fillRoundedRect(r, cx - 3,  cy - 4, 5, 16, 2, col);
    fillRoundedRect(r, cx + 6,  cy - 10, 5, 22, 2, col);
}

// Natural periodic anime eye-blink curve (0.0 = open, 1.0 = softly closed, 180ms blink every ~4.4s!)
double animeBlinkAmount(Uint32 now, Uint32 phaseMs) {
    if (g_effectsMode == 0 || !g_liveAnimeEnabled) return 0.0;
    const Uint32 period = 4400;
    Uint32 t = (now + phaseMs) % period;
    if (t < 180) {
        return std::sin(static_cast<double>(t) / 180.0 * PI);
    }
    if (((now + phaseMs) / period) % 2 == 1 && t >= 260 && t < 420) {
        return std::sin(static_cast<double>(t - 260) / 160.0 * PI) * 0.92;
    }
    return 0.0;
}

// Soft 60 FPS Live2D-style Anime Character Renderer:
// Gentle breathing + soft traveling hair-breeze wave + natural eye blink!
void drawLiveAnimeCharacter(SDL_Renderer* r, SDL_Texture* tex, SDL_Rect dst, Uint32 now,
                            Uint32 phaseMs = 0, double eyeBandY = 0.42, double hairAmp = 2.6,
                            SDL_Color lidCol = {245, 224, 214, 255}) {
    if (!tex || dst.w <= 4 || dst.h <= 4) return;
    if (g_effectsMode == 0 || !g_liveAnimeEnabled) {
        SDL_RenderCopy(r, tex, nullptr, &dst);
        return;
    }
    int texW = 0, texH = 0;
    SDL_QueryTexture(tex, nullptr, nullptr, &texW, &texH);
    if (texW <= 0 || texH <= 0) {
        SDL_RenderCopy(r, tex, nullptr, &dst);
        return;
    }

    double ph = static_cast<double>(phaseMs) * 0.0017;
    double breath = std::sin(static_cast<double>(now) * 0.0018 + ph);
    double breathScale = 1.0 + (g_effectsMode == 1 ? 0.006 : 0.012) * (0.5 + 0.5 * breath);
    int breathLift = static_cast<int>(std::round(-breath * (g_effectsMode == 1 ? 1.2 : 2.2)));
    double amp = (g_effectsMode == 1) ? (hairAmp * 0.45) : hairAmp;
    double blink = animeBlinkAmount(now, phaseMs);

    SDL_Rect prevClip{};
    bool hadClip = (SDL_RenderIsClipEnabled(r) == SDL_TRUE);
    if (hadClip) SDL_RenderGetClipRect(r, &prevClip);
    SDL_RenderSetClipRect(r, &dst);

    const int strips = 20;
    int scaledW = static_cast<int>(std::round(static_cast<double>(dst.w) * breathScale));
    int scaledH = static_cast<int>(std::round(static_cast<double>(dst.h) * breathScale));
    int baseX = dst.x - (scaledW - dst.w) / 2;
    int baseY = dst.y + (dst.h - scaledH) + breathLift;

    for (int s = 0; s < strips; ++s) {
        double r0 = static_cast<double>(s) / strips;
        double r1 = static_cast<double>(s + 1) / strips;
        double rMid = 0.5 * (r0 + r1);

        double eyeDist = std::fabs(rMid - eyeBandY);
        double swayWeight = (eyeDist < 0.09) ? 0.28 : (0.65 + 0.45 * std::sin(rMid * PI));
        int dx = static_cast<int>(std::round(
            std::sin(static_cast<double>(now) * 0.0023 + rMid * 4.6 + ph) * amp * swayWeight));

        int sy0 = static_cast<int>(std::round(r0 * texH));
        int sy1 = static_cast<int>(std::round(r1 * texH));
        int dy0 = baseY + static_cast<int>(std::round(r0 * scaledH));
        int dy1 = baseY + static_cast<int>(std::round(r1 * scaledH));

        if (blink > 0.05 && eyeDist < 0.06) {
            int pinch = static_cast<int>(std::round(blink * 2.2));
            if (rMid < eyeBandY) dy1 += pinch;
            else dy0 -= pinch;
        }

        SDL_Rect src{0, sy0, texW, std::max(1, sy1 - sy0)};
        SDL_Rect stripDst{baseX + dx, dy0, scaledW, std::max(1, dy1 - dy0)};
        SDL_RenderCopy(r, tex, &src, &stripDst);
    }

    if (blink > 0.08 && eyeBandY > 0.05 && eyeBandY < 0.90) {
        int eyeY = baseY + static_cast<int>(std::round(eyeBandY * scaledH));
        int eyeHalfSpan = std::max(10, static_cast<int>(scaledW * 0.14));
        int eyeW = std::max(12, static_cast<int>(scaledW * 0.15));
        int lidH = std::max(2, static_cast<int>(std::round(scaledH * 0.042 * blink)));
        int cx = baseX + scaledW / 2;
        Uint8 lidA = static_cast<Uint8>(std::clamp(blink * 215.0, 0.0, 225.0));
        Uint8 lashA = static_cast<Uint8>(std::clamp(blink * 220.0, 0.0, 230.0));
        for (int side = -1; side <= 1; side += 2) {
            int ex = cx + side * eyeHalfSpan - eyeW / 2;
            fillRoundedRect(r, ex, eyeY - lidH / 2, eyeW, lidH, std::max(2, lidH / 2),
                            SDL_Color{lidCol.r, lidCol.g, lidCol.b, lidA});
            SDL_SetRenderDrawColor(r, 72, 54, 58, lashA);
            SDL_RenderDrawLine(r, ex + 2, eyeY + lidH / 2, ex + eyeW - 2, eyeY + lidH / 2);
        }
    }

    if (hadClip) SDL_RenderSetClipRect(r, &prevClip);
    else SDL_RenderSetClipRect(r, nullptr);
}

// Fast 60 FPS Diagonal Slanted Blade Renderer with Live-Anime Hair Sway, Breathing & Soft Eye Blink!
void drawSlantedBlade(SDL_Renderer* r, SDL_Texture* tex, int xTop, int y, int w, int h,
                      int slantPx, SDL_Color fallbackCol, SDL_Color borderCol,
                      Uint32 now = 0, Uint32 phaseMs = 0) {
    if (w <= 2 || h <= 2) return;
    int texW = 0, texH = 0;
    if (tex) SDL_QueryTexture(tex, nullptr, nullptr, &texW, &texH);
    bool anim = (g_effectsMode > 0 && g_liveAnimeEnabled && now > 0);
    double ph = static_cast<double>(phaseMs) * 0.0019;
    double breath = anim ? std::sin(static_cast<double>(now) * 0.0019 + ph) : 0.0;
    double amp = (g_effectsMode == 1) ? 1.1 : 2.4;
    double blink = anim ? animeBlinkAmount(now, phaseMs) : 0.0;

    const int bands = 32;
    for (int b = 0; b < bands; ++b) {
        double ratio = static_cast<double>(b) / bands;
        int by0 = y + (b * h) / bands;
        int by1 = y + ((b + 1) * h) / bands;
        int bh = std::max(1, by1 - by0);
        int bx = xTop - (b * slantPx) / bands;
        SDL_Rect dst{bx, by0, w, bh};
        if (tex && texW > 0 && texH > 0) {
            int sy0 = (b * texH) / bands;
            int sy1 = ((b + 1) * texH) / bands;
            int srcShiftX = 0;
            int srcShiftY = 0;
            if (anim) {
                double hairMask = (std::fabs(ratio - 0.30) < 0.07) ? 0.25 : (0.7 + 0.3 * std::sin(ratio * PI));
                srcShiftX = static_cast<int>(std::round(
                    std::sin(static_cast<double>(now) * 0.0024 + ratio * 4.8 + ph) * amp * hairMask));
                srcShiftY = static_cast<int>(std::round(breath * 2.2));
            }
            int sx = std::clamp(srcShiftX, 0, std::max(0, texW - 8));
            int sw = std::max(4, texW - std::abs(srcShiftX));
            int sy = std::clamp(sy0 + srcShiftY, 0, std::max(0, texH - 2));
            int sh = std::max(1, std::min(texH - sy, std::max(1, sy1 - sy0)));
            SDL_Rect src{sx, sy, sw, sh};
            SDL_RenderCopy(r, tex, &src, &dst);

            if (blink > 0.14 && b == 9 && w >= 180) {
                int eyeCx = bx + w / 2;
                int ew = std::max(14, w / 9);
                int eh = std::max(2, static_cast<int>(std::round(6.0 * blink)));
                Uint8 la = static_cast<Uint8>(std::clamp(blink * 190.0, 0.0, 200.0));
                fillRoundedRect(r, eyeCx - ew - 10, by0 + 2, ew, eh, 2, SDL_Color{240, 224, 218, la});
                fillRoundedRect(r, eyeCx + 10,      by0 + 2, ew, eh, 2, SDL_Color{240, 224, 218, la});
            }
        } else {
            SDL_SetRenderDrawColor(r, fallbackCol.r, fallbackCol.g, fallbackCol.b, fallbackCol.a);
            SDL_RenderFillRect(r, &dst);
        }
    }
    SDL_SetRenderDrawColor(r, borderCol.r, borderCol.g, borderCol.b, borderCol.a);
    SDL_RenderDrawLine(r, xTop, y, xTop - slantPx, y + h);
    SDL_RenderDrawLine(r, xTop + w, y, xTop + w - slantPx, y + h);
    SDL_RenderDrawLine(r, xTop, y, xTop + w, y);
    SDL_RenderDrawLine(r, xTop - slantPx, y + h, xTop + w - slantPx, y + h);
}

// Vibrant rounded gradient fill for Nano Banana Category Tiles & Pinterest Day/Night headers
void fillGradientRoundedRect(SDL_Renderer* r, int x, int y, int w, int h, int radius,
                             SDL_Color cTop, SDL_Color cBot) {
    if (w <= 0 || h <= 0) return;
    int rad = scaleUiRadius(radius, w, h);
    double r2 = static_cast<double>(rad * rad);
    for (int row = 0; row < h; ++row) {
        double t = (h > 1) ? (static_cast<double>(row) / static_cast<double>(h - 1)) : 0.0;
        SDL_Color rc = mixColor(cTop, cBot, t);
        int inset = 0;
        if (rad > 1) {
            int cornerRow = (row < rad) ? row : ((row >= h - rad) ? (h - 1 - row) : -1);
            if (cornerRow >= 0) {
                double dy = static_cast<double>(rad - cornerRow) - 0.5;
                double dx = std::sqrt(std::max(0.0, r2 - dy * dy));
                inset = std::max(0, rad - static_cast<int>(std::floor(dx + 0.5)));
            }
        }
        int x0 = x + inset;
        int x1 = x + w - 1 - inset;
        if (x0 <= x1) {
            SDL_SetRenderDrawColor(r, rc.r, rc.g, rc.b, rc.a);
            SDL_RenderDrawLine(r, x0, y + row, x1, y + row);
        }
    }
}

void fillCircle(SDL_Renderer* r, int cx, int cy, int radius, SDL_Color c);

// Ambient slow-drifting particles (inspired by Pinterest KAMUI & Day/Night videos!)
void drawFloatingParticles(SDL_Renderer* r, int x, int y, int w, int h, Uint32 now, SDL_Color accent) {
    if (g_effectsMode == 0 || w <= 40 || h <= 40) return;
    int count = (g_effectsMode == 1) ? 5 : 9;
    double ts = static_cast<double>(now) * 0.00055;
    for (int i = 0; i < count; ++i) {
        double phase = static_cast<double>(i) * 1.37;
        double nx = std::fmod(0.11 * i + 0.17 * std::sin(ts + phase) + 10.0, 1.0);
        double ny = std::fmod(1.0 - std::fmod(ts * (0.18 + (i % 3) * 0.06) + i * 0.19, 1.0), 1.0);
        int px = x + 16 + static_cast<int>(nx * (w - 32));
        int py = y + 12 + static_cast<int>(ny * (h - 24));
        int rad = 2 + (i % 3);
        Uint8 alpha = static_cast<Uint8>((g_lightTheme ? 42 : 70) + 28 * std::sin(ts * 2.0 + phase));
        fillCircle(r, px, py, rad, SDL_Color{accent.r, accent.g, accent.b, alpha});
    }
}

// QClay-inspired Iridescent Holographic Liquid Sphere (pink / electric violet / holo cyan)
void drawIridescentLiquidOrb(SDL_Renderer* r, int cx, int cy, int rad, Uint32 now) {
    if (rad <= 4) return;
    double ts = (g_effectsMode == 0) ? 0.0 : static_cast<double>(now) * 0.0011;
    int ox1 = static_cast<int>(std::cos(ts) * rad * 0.24);
    int oy1 = static_cast<int>(std::sin(ts * 1.15) * rad * 0.20);
    int ox2 = static_cast<int>(std::cos(ts * 0.85 + 2.1) * rad * 0.26);
    int oy2 = static_cast<int>(std::sin(ts * 0.95 + 1.4) * rad * 0.22);
    int ox3 = static_cast<int>(std::cos(ts * 1.2 + 4.2) * rad * 0.20);
    int oy3 = static_cast<int>(std::sin(ts * 0.8 + 3.6) * rad * 0.24);

    // Outer dreamy aurora halo
    fillCircle(r, cx, cy, (rad * 136) / 100, SDL_Color{146, 118, 255, 22});
    fillCircle(r, cx + ox1 / 2, cy + oy1 / 2, (rad * 116) / 100, SDL_Color{244, 102, 196, 28});

    // Core deep electric violet sphere
    fillCircle(r, cx, cy, rad, SDL_Color{108, 72, 246, 220});
    // Swirling magenta-pink liquid lobe
    fillCircle(r, cx + ox1, cy + oy1, (rad * 78) / 100, SDL_Color{252, 86, 178, 190});
    // Holographic liquid cyan lobe
    fillCircle(r, cx + ox2, cy + oy2, (rad * 68) / 100, SDL_Color{56, 198, 255, 175});
    // Soft lavender-peach iridescent sheen
    fillCircle(r, cx + ox3, cy + oy3, (rad * 54) / 100, SDL_Color{255, 174, 214, 155});
    // Pearl specular highlight
    fillCircle(r, cx - (rad * 28) / 100, cy - (rad * 30) / 100, (rad * 26) / 100, SDL_Color{255, 255, 255, 150});
}

// QClay Spatial Frosted-Glass Ambient Iridescent Backdrop (Vidro Iridescente theme!)
void drawIridescentGlassBackdrop(SDL_Renderer* r, Uint32 now) {
    fillGradientRoundedRect(r, 0, 0, SCREEN_W, SCREEN_H, 0,
                            SDL_Color{242, 240, 251, 255}, SDL_Color{234, 232, 247, 255});
    double ts = (g_effectsMode == 0) ? 0.0 : static_cast<double>(now) * 0.00045;
    auto drawSoftGlow = [&](int cx, int cy, int maxR, SDL_Color col) {
        for (int k = 4; k >= 1; --k) {
            int rr = (maxR * k) / 4;
            Uint8 a = static_cast<Uint8>((static_cast<int>(col.a) * (5 - k)) / 10);
            fillCircle(r, cx, cy, rr, SDL_Color{col.r, col.g, col.b, a});
        }
    };
    int gx1 = 220 + static_cast<int>(std::sin(ts) * 34.0);
    int gy1 = 175 + static_cast<int>(std::cos(ts * 0.8) * 24.0);
    int gx2 = 1040 + static_cast<int>(std::cos(ts * 0.9) * 36.0);
    int gy2 = 210 + static_cast<int>(std::sin(ts * 1.1) * 26.0);
    int gx3 = 660 + static_cast<int>(std::sin(ts * 0.7 + 1.8) * 42.0);
    int gy3 = 560 + static_cast<int>(std::cos(ts * 0.85 + 1.0) * 22.0);
    int gx4 = 160 + static_cast<int>(std::cos(ts * 0.65 + 2.4) * 26.0);
    int gy4 = 590 + static_cast<int>(std::sin(ts * 0.75 + 2.0) * 20.0);

    drawSoftGlow(gx1, gy1, 270, SDL_Color{128, 102, 255, 72});  // Electric Lavender-Violet
    drawSoftGlow(gx2, gy2, 290, SDL_Color{255, 136, 198, 72});  // Holographic Pink-Peach
    drawSoftGlow(gx3, gy3, 310, SDL_Color{72, 198, 255, 64});   // Liquid Aqua Cyan
    drawSoftGlow(gx4, gy4, 240, SDL_Color{255, 182, 148, 62});  // Warm Sunrise Peach
}

// Real 3D Rotating Holographic Wireframe Octahedron / Crystal (Futurista 3D UI!)
void drawFuturistic3DWireframe(SDL_Renderer* r, int cx, int cy, int rad, Uint32 now,
                               SDL_Color cA, SDL_Color cB) {
    if (rad <= 4) return;
    double angY = (g_effectsMode == 0) ? 0.45 : (static_cast<double>(now) * 0.0012);
    double angX = 0.48 + ((g_effectsMode == 0) ? 0.0 : (0.18 * std::sin(static_cast<double>(now) * 0.0007)));
    double cY = std::cos(angY), sY = std::sin(angY);
    double cX = std::cos(angX), sX = std::sin(angX);

    static constexpr double kVerts[6][3] = {
        { 0.0, -1.15,  0.0},
        { 0.0,  1.15,  0.0},
        { 1.0,  0.0,   0.0},
        {-1.0,  0.0,   0.0},
        { 0.0,  0.0,   1.0},
        { 0.0,  0.0,  -1.0}
    };
    static constexpr int kEdges[12][2] = {
        {0,2},{0,3},{0,4},{0,5},
        {1,2},{1,3},{1,4},{1,5},
        {2,4},{4,3},{3,5},{5,2}
    };

    int px[6], py[6];
    for (int i = 0; i < 6; ++i) {
        double x = kVerts[i][0], y = kVerts[i][1], z = kVerts[i][2];
        double rx = x * cY - z * sY;
        double rz = x * sY + z * cY;
        double ry = y * cX - rz * sX;
        double fz = y * sX + rz * cX;
        double persp = 2.8 / (fz + 3.4);
        px[i] = cx + static_cast<int>(rx * rad * persp);
        py[i] = cy + static_cast<int>(ry * rad * persp);
    }

    // Soft holo glow behind crystal
    fillCircle(r, cx, cy, (rad * 115) / 100, SDL_Color{cB.r, cB.g, cB.b, 26});
    fillCircle(r, cx, cy, (rad * 75) / 100, SDL_Color{cA.r, cA.g, cA.b, 32});

    // Glowing 3D edges
    for (int e = 0; e < 12; ++e) {
        int a = kEdges[e][0], b = kEdges[e][1];
        SDL_Color ec = (e < 4) ? cA : ((e < 8) ? cB : mixColor(cA, cB, 0.5));
        SDL_SetRenderDrawColor(r, ec.r, ec.g, ec.b, 215);
        SDL_RenderDrawLine(r, px[a], py[a], px[b], py[b]);
        SDL_SetRenderDrawColor(r, ec.r, ec.g, ec.b, 95);
        SDL_RenderDrawLine(r, px[a] + 1, py[a], px[b] + 1, py[b]);
    }
    for (int i = 0; i < 6; ++i) {
        fillCircle(r, px[i], py[i], 3, COL_WHITE);
    }
}

// Futuristic 3D Spatial Perspective Floor Grid + Sci-Fi HUD Backdrop (themePreset == 9)
void drawFuturistic3DBackdrop(SDL_Renderer* r, Uint32 now) {
    fillGradientRoundedRect(r, 0, 0, SCREEN_W, SCREEN_H, 0,
                            SDL_Color{5, 8, 19, 255}, SDL_Color{12, 16, 36, 255});

    // Cosmic plasma violet & neon cyan ambient horizon glow
    for (int k = 4; k >= 1; --k) {
        fillCircle(r, 240, 160, 68 * k, SDL_Color{138, 76, 255, static_cast<Uint8>(18 - k * 3)});
        fillCircle(r, 1060, 190, 74 * k, SDL_Color{0, 229, 255, static_cast<Uint8>(18 - k * 3)});
        fillCircle(r, 640, 440, 96 * k, SDL_Color{56, 118, 255, static_cast<Uint8>(16 - k * 3)});
    }

    // 3D Vanishing-Point Perspective Holographic Floor Grid
    const int horizonY = 420;
    const int vanishX = SCREEN_W / 2;
    SDL_SetRenderDrawColor(r, 0, 229, 255, 36);
    SDL_RenderDrawLine(r, 0, horizonY, SCREEN_W, horizonY);

    // Converging perspective depth rays
    for (int i = -7; i <= 7; ++i) {
        int bottomX = vanishX + i * 190;
        SDL_SetRenderDrawColor(r, 0, 229, 255, (i == 0) ? 54 : 30);
        SDL_RenderDrawLine(r, vanishX + i * 26, horizonY, bottomX, SCREEN_H);
    }

    // Smoothly scrolling horizontal depth bands with exponential perspective spacing
    double scroll = (g_effectsMode == 0) ? 0.0 : std::fmod(static_cast<double>(now) * 0.00035, 1.0);
    for (int row = 0; row < 8; ++row) {
        double p = (static_cast<double>(row) + scroll) / 8.0;
        double depth = p * p; // true foreshortening near horizon!
        int gy = horizonY + static_cast<int>(depth * (SCREEN_H - horizonY));
        Uint8 ga = static_cast<Uint8>(16 + depth * 46);
        SDL_SetRenderDrawColor(r, 110, 185, 255, ga);
        SDL_RenderDrawLine(r, 0, gy, SCREEN_W, gy);
    }

    // Sci-Fi corner HUD reticles
    SDL_SetRenderDrawColor(r, 0, 229, 255, 120);
    SDL_RenderDrawLine(r, 12, 82, 34, 82); SDL_RenderDrawLine(r, 12, 82, 12, 104);
    SDL_RenderDrawLine(r, SCREEN_W - 34, 82, SCREEN_W - 12, 82); SDL_RenderDrawLine(r, SCREEN_W - 12, 82, SCREEN_W - 12, 104);
    SDL_RenderDrawLine(r, 12, SCREEN_H - 52, 34, SCREEN_H - 52); SDL_RenderDrawLine(r, 12, SCREEN_H - 74, 12, SCREEN_H - 52);
    SDL_RenderDrawLine(r, SCREEN_W - 34, SCREEN_H - 52, SCREEN_W - 12, SCREEN_H - 52); SDL_RenderDrawLine(r, SCREEN_W - 12, SCREEN_H - 74, SCREEN_W - 12, SCREEN_H - 52);
}

// Veltrium Silk Glass Live Animated Backdrop (Theme #12 & Layout #9 — exact match to Veltrium Glass Showcase!)
// Uses Nano Banana monochrome liquid silk texture (romfs/themes/veltrium_silk.jpg) tinted LIVE by accent color at 60 FPS!
void drawVeltriumSilkBackdrop(SDL_Renderer* r, SDL_Texture* silkTex, SDL_Color accent, Uint32 now) {
    fillRect(r, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{7, 8, 12, 255});

    // Live accent tint (supports Pure White Chrome, Electric Cyan, Royal Violet, Crimson, or ANY custom HSV color!)
    Uint8 tr = static_cast<Uint8>(std::clamp(static_cast<int>(accent.r) * 88 / 100 + 30, 0, 255));
    Uint8 tg = static_cast<Uint8>(std::clamp(static_cast<int>(accent.g) * 88 / 100 + 30, 0, 255));
    Uint8 tb = static_cast<Uint8>(std::clamp(static_cast<int>(accent.b) * 88 / 100 + 30, 0, 255));

    double phase = (g_effectsMode == 0) ? 0.0 : (static_cast<double>(now) * 0.00055);
    int driftX = static_cast<int>(std::round(std::sin(phase) * 34.0));
    int driftY = static_cast<int>(std::round(std::cos(phase * 0.82) * 22.0));
    int zoom = 48 + static_cast<int>(std::round((0.5 + 0.5 * std::sin(phase * 0.65)) * 22.0));

    if (silkTex) {
        SDL_SetTextureBlendMode(silkTex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorMod(silkTex, tr, tg, tb);
        SDL_SetTextureAlphaMod(silkTex, 238);
        SDL_Rect dst{-zoom + driftX, -zoom + driftY, SCREEN_W + zoom * 2, SCREEN_H + zoom * 2};
        SDL_RenderCopy(r, silkTex, nullptr, &dst);

        // Secondary counter-drifting translucent silk wave layer for liquid ribbon shimmer!
        if (g_effectsMode > 0) {
            int drift2X = static_cast<int>(std::round(std::cos(phase * 1.15) * 44.0));
            int drift2Y = static_cast<int>(std::round(std::sin(phase * 0.95) * 28.0));
            SDL_SetTextureBlendMode(silkTex, SDL_BLENDMODE_ADD);
            SDL_SetTextureColorMod(silkTex, accent.r, accent.g, accent.b);
            SDL_SetTextureAlphaMod(silkTex, 62);
            SDL_Rect dst2{-64 + drift2X, -48 + drift2Y, SCREEN_W + 128, SCREEN_H + 96};
            SDL_RenderCopyEx(r, silkTex, nullptr, &dst2, 0.0, nullptr, SDL_FLIP_HORIZONTAL);
            SDL_SetTextureBlendMode(silkTex, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(silkTex, 255);
            SDL_SetTextureColorMod(silkTex, 255, 255, 255);
        }
    } else {
        for (int b = 0; b < 5; ++b) {
            int bx = -120 + b * 290 + driftX;
            fillCircle(r, bx, 180 + b * 85 + driftY, 180, SDL_Color{accent.r, accent.g, accent.b, 30});
        }
    }

    // Subtle dark vignette to keep frosted glass cards & white typography ultra-legible!
    fillRect(r, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{6, 7, 11, 52});
}

// Pre-baked anti-aliased Pastel Matcha Sunburst Rays Texture (640x640 -> 60 FPS GPU rotation!)
SDL_Texture* createMatchaSunburstTexture(SDL_Renderer* r) {
    if (!r) return nullptr;
    const int S = 512;
    std::vector<uint8_t> rgba(static_cast<size_t>(S) * S * 4u, 255);
    const double cx = (S - 1) * 0.5;
    const double cy = (S - 1) * 0.5;
    const double numPairs = 12.0; // 24 crisp alternating matcha & cream rays!
    const double twoPi = 6.283185307179586;

    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            double dx = x - cx;
            double dy = y - cy;
            double ang = std::atan2(dy, dx);
            if (ang < 0.0) ang += twoPi;
            double phase = std::fmod(ang / twoPi * numPairs, 1.0);
            // Smooth edge anti-aliasing around 0.0 / 0.5 ray boundaries
            double dist = std::sqrt(dx * dx + dy * dy);
            double edgeW = (dist > 6.0) ? (0.45 / dist * numPairs / twoPi) : 0.08;
            double t = 0.0;
            if (phase < 0.5) {
                double d0 = std::min(phase, 0.5 - phase);
                t = std::clamp(d0 / std::max(0.004, edgeW), 0.0, 1.0);
            } else {
                double d1 = std::min(phase - 0.5, 1.0 - phase);
                t = 1.0 - std::clamp(d1 / std::max(0.004, edgeW), 0.0, 1.0);
            }
            // Cream off-white (#FAFDF4) <-> Pastel Matcha Lime (#CFEAA8)
            uint8_t rr = static_cast<uint8_t>(250.0 * (1.0 - t) + 207.0 * t);
            uint8_t gg = static_cast<uint8_t>(253.0 * (1.0 - t) + 234.0 * t);
            uint8_t bb = static_cast<uint8_t>(244.0 * (1.0 - t) + 168.0 * t);
            size_t idx = (static_cast<size_t>(y) * S + x) * 4u;
            rgba[idx + 0] = rr;
            rgba[idx + 1] = gg;
            rgba[idx + 2] = bb;
            rgba[idx + 3] = 255;
        }
    }
    SDL_Texture* tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, S, S);
    if (!tex) return nullptr;
    SDL_UpdateTexture(tex, nullptr, rgba.data(), S * 4);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
    return tex;
}

void drawMatchaArisBackdrop(SDL_Renderer* r, SDL_Texture* sunburstTex, Uint32 now) {
    if (sunburstTex) {
        double angle = (g_effectsMode == 0) ? 0.0 : std::fmod(static_cast<double>(now) * 0.0032, 360.0);
        const int sz = 1520;
        SDL_Rect dst{(SCREEN_W - sz) / 2, (SCREEN_H - sz) / 2, sz, sz};
        SDL_RenderCopyEx(r, sunburstTex, nullptr, &dst, angle, nullptr, SDL_FLIP_NONE);
    } else {
        fillRect(r, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{247, 251, 234, 255});
    }
    // Soft luminous matcha halo behind center for cozy readability
    fillCircle(r, SCREEN_W / 2, SCREEN_H / 2, 260, SDL_Color{255, 255, 255, 58});
}

// KAMUI-style carousel pagination indicator ("━━ • • •")
void drawCarouselDots(SDL_Renderer* r, int cx, int y, int total, int current, SDL_Color accent) {
    if (total <= 1) return;
    int shown = std::min(total, 6);
    int activeDot = (total <= shown) ? current : ((current * shown) / std::max(1, total));
    activeDot = std::clamp(activeDot, 0, shown - 1);
    int totalW = (shown - 1) * 14 + 26;
    int sx = cx - totalW / 2;
    for (int i = 0; i < shown; ++i) {
        if (i == activeDot) {
            fillRoundedRect(r, sx, y, 22, 6, 3, accent);
            sx += 28;
        } else {
            fillRoundedRect(r, sx, y, 6, 6, 3, COL_BORDER);
            sx += 12;
        }
    }
}

void fillCircle(SDL_Renderer* r, int cx, int cy, int radius, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    for (int dy = -radius; dy <= radius; ++dy) {
        int dx = static_cast<int>(std::sqrt(static_cast<double>(radius * radius - dy * dy)));
        SDL_RenderDrawLine(r, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

void strokeCircle(SDL_Renderer* r, int cx, int cy, int radius, int thickness, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    int rOuter = radius;
    int rInner = std::max(0, radius - thickness);
    int rOut2 = rOuter * rOuter;
    int rIn2 = rInner * rInner;
    for (int dy = -rOuter; dy <= rOuter; ++dy) {
        for (int dx = -rOuter; dx <= rOuter; ++dx) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= rOut2 && d2 >= rIn2) {
                SDL_RenderDrawPoint(r, cx + dx, cy + dy);
            }
        }
    }
}

void drawPlayIcon(SDL_Renderer* r, int cx, int cy, int size, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    int left = cx - size / 2 + 2;
    for (int i = 0; i < size; ++i) {
        int halfH = ((size - i) * (size / 2)) / std::max(1, size);
        SDL_RenderDrawLine(r, left + i, cy - halfH, left + i, cy + halfH);
    }
}

void drawPauseIcon(SDL_Renderer* r, int cx, int cy, int size, SDL_Color c) {
    int barW = std::max(4, size / 4);
    int gap = std::max(4, size / 4);
    fillRect(r, cx - gap / 2 - barW, cy - size / 2, barW, size, c);
    fillRect(r, cx + gap / 2, cy - size / 2, barW, size, c);
}

void drawLockIcon(SDL_Renderer* r, int cx, int cy, bool locked, SDL_Color c) {
    // Shackle
    int sw = 10, sh = 8;
    int sx = cx - sw / 2 + (locked ? 0 : 2);
    int sy = cy - 10;
    strokeRect(r, sx, sy, sw, sh, c);
    strokeRect(r, sx + 1, sy + 1, sw - 2, sh - 2, c);
    if (!locked) {
        fillRect(r, sx + sw - 2, sy + 4, 3, 5, {16, 21, 33, 255});
    }
    // Body
    fillRect(r, cx - 8, cy - 2, 16, 12, c);
}

void drawSearchIcon(SDL_Renderer* r, int cx, int cy, int radius, SDL_Color c) {
    strokeCircle(r, cx, cy, radius, 2, c);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    int x0 = cx + static_cast<int>(radius * 0.68);
    int y0 = cy + static_cast<int>(radius * 0.68);
    int x1 = cx + radius + 5;
    int y1 = cy + radius + 5;
    SDL_RenderDrawLine(r, x0, y0, x1, y1);
    SDL_RenderDrawLine(r, x0 + 1, y0, x1 + 1, y1);
    SDL_RenderDrawLine(r, x0, y0 + 1, x1, y1 + 1);
}

void drawGridIcon(SDL_Renderer* r, int cx, int cy, SDL_Color c) {
    fillRoundedRect(r, cx - 8, cy - 8, 7, 7, 2, c);
    fillRoundedRect(r, cx + 1, cy - 8, 7, 7, 2, c);
    fillRoundedRect(r, cx - 8, cy + 1, 7, 7, 2, c);
    fillRoundedRect(r, cx + 1, cy + 1, 7, 7, 2, c);
}

void drawTvIcon(SDL_Renderer* r, int cx, int cy, SDL_Color c) {
    strokeRoundedRect(r, cx - 9, cy - 6, 18, 13, 3, c);
    strokeRoundedRect(r, cx - 8, cy - 5, 16, 11, 2, c);
    fillRect(r, cx - 4, cy + 8, 8, 2, c);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLine(r, cx - 4, cy - 10, cx, cy - 6);
    SDL_RenderDrawLine(r, cx + 4, cy - 10, cx, cy - 6);
}

void drawEventsIcon(SDL_Renderer* r, int cx, int cy, SDL_Color c) {
    strokeRoundedRect(r, cx - 7, cy - 8, 14, 10, 4, c);
    strokeRoundedRect(r, cx - 6, cy - 7, 12, 8, 3, c);
    fillRect(r, cx - 1, cy + 2, 2, 5, c);
    fillRect(r, cx - 5, cy + 7, 10, 2, c);
}

void drawHeartIcon(SDL_Renderer* r, int cx, int cy, SDL_Color c) {
    fillCircle(r, cx - 4, cy - 2, 4, c);
    fillCircle(r, cx + 4, cy - 2, 4, c);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    for (int i = 0; i <= 8; ++i) {
        SDL_RenderDrawLine(r, cx - 8 + i, cy + i, cx + 8 - i, cy + i);
    }
}

void drawMenuLinesIcon(SDL_Renderer* r, int cx, int cy, SDL_Color c) {
    fillRoundedRect(r, cx - 8, cy - 6, 16, 2, 1, c);
    fillRoundedRect(r, cx - 8, cy - 1, 16, 2, 1, c);
    fillRoundedRect(r, cx - 8, cy + 4, 16, 2, 1, c);
}

void drawWifiIcon(SDL_Renderer* r, int cx, int cy, bool connected, int strength,
                  SDL_Color colOk, SDL_Color colDim) {
    auto drawArc = [&](int rad, SDL_Color c) {
        SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
        for (int a = -135; a <= -45; a += 4) {
            double rd = static_cast<double>(a) * PI / 180.0;
            int px = cx + static_cast<int>(std::round(std::cos(rd) * rad));
            int py = cy + 6 + static_cast<int>(std::round(std::sin(rd) * rad));
            SDL_RenderDrawPoint(r, px, py);
            SDL_RenderDrawPoint(r, px, py + 1);
        }
    };
    SDL_Color weakCol = {colDim.r, colDim.g, colDim.b, 80};
    if (connected) {
        int s = std::clamp(strength, 1, 3);
        fillCircle(r, cx, cy + 6, 2, colOk);
        drawArc(6,  s >= 1 ? colOk : weakCol);
        drawArc(11, s >= 2 ? colOk : weakCol);
        drawArc(16, s >= 3 ? colOk : weakCol);
    } else {
        // Disconnected: dimmed Wi-Fi arcs + crisp RED 'X' showing no network!
        fillCircle(r, cx, cy + 6, 2, weakCol);
        drawArc(6,  weakCol);
        drawArc(11, weakCol);
        drawArc(16, weakCol);
        SDL_SetRenderDrawColor(r, COL_LIVE_RED.r, COL_LIVE_RED.g, COL_LIVE_RED.b, 255);
        int x0 = cx + 2, y0 = cy - 2;
        int x1 = cx + 11, y1 = cy + 7;
        for (int d = -1; d <= 1; ++d) {
            SDL_RenderDrawLine(r, x0 + d, y0, x1 + d, y1);
            SDL_RenderDrawLine(r, x1 + d, y0, x0 + d, y1);
        }
    }
}

void drawBatteryIcon(SDL_Renderer* r, int x, int y, int pct, bool charging, SDL_Color borderCol) {
    int bw = 26, bh = 14;
    strokeRoundedRect(r, x, y, bw, bh, 3, charging ? COL_GREEN : borderCol);
    fillRect(r, x + bw, y + 4, 3, 6, charging ? COL_GREEN : borderCol);
    int fillW = static_cast<int>((bw - 6) * std::clamp(pct, 0, 100) / 100);
    SDL_Color fillCol = charging ? COL_GREEN : ((pct <= 15) ? COL_LIVE_RED : (pct <= 30 ? COL_GOLD : COL_GREEN));
    if (fillW > 0) {
        fillRoundedRect(r, x + 3, y + 3, fillW, bh - 6, 1, fillCol);
    }
    if (charging) {
        // Small white lightning bolt inside the battery bar when plugged in / docked
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        int bx = x + bw / 2;
        int by = y + bh / 2;
        SDL_RenderDrawLine(r, bx + 1, by - 4, bx - 2, by);
        SDL_RenderDrawLine(r, bx - 2, by, bx + 2, by);
        SDL_RenderDrawLine(r, bx + 2, by, bx - 1, by + 4);
    }
}

// Exact NX-Mod-Manager CapsuleHints rounded button pill!
int drawSwitchBtnHintRight(SDL_Renderer* r,
                           TextRenderer& tr,
                           const char* btnGlyph,
                           const std::string& label,
                           int rightX,
                           int centerY) {
    int lw = tr.measureWidth(tr.small(), label);
    int pillH = 34;
    int pillW = 14 + 22 + 8 + lw + 14;
    int pillX = rightX - pillW;
    int pillY = centerY - pillH / 2;
    fillRoundedRect(r, pillX, pillY, pillW, pillH, pillH / 2, COL_SURFACE);
    strokeRoundedRect(r, pillX, pillY, pillW, pillH, pillH / 2, COL_BORDER);
    int cx = pillX + 21;
    fillCircle(r, cx, centerY, 10, COL_TEXT);
    tr.draw(tr.small(), btnGlyph, cx, centerY - 9, COL_SURFACE, 0, true);
    tr.draw(tr.small(), label, cx + 16, centerY - 9, COL_TEXT);
    return pillX - 8;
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
    int bw = tw + 16;
    int bh = 22;
    fillRoundedRect(r, x, y, bw, bh, bh / 2, bg);
    // Auto-ensure crisp contrast on saturated/dark badges even in Switch Light Mode!
    int lum = (bg.r * 299 + bg.g * 587 + bg.b * 114) / 1000;
    SDL_Color effFg = fg;
    if (lum < 155 && effFg.r == COL_TEXT.r && effFg.g == COL_TEXT.g && effFg.b == COL_TEXT.b) {
        effFg = COL_WHITE;
    }
    tr.draw(tr.small(), label, x + 8, y + 3, effFg);
    outNextX = x + bw + 8;
}

SDL_Texture* createColorWheelTexture(SDL_Renderer* renderer, int diameter) {
    SDL_Texture* tex = SDL_CreateTexture(
        renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, diameter, diameter);
    if (!tex) return nullptr;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

    std::vector<uint32_t> pixels(static_cast<size_t>(diameter) * static_cast<size_t>(diameter), 0);
    double radius = diameter / 2.0 - 2.0;
    double cx = diameter / 2.0;
    double cy = diameter / 2.0;

    for (int y = 0; y < diameter; ++y) {
        for (int x = 0; x < diameter; ++x) {
            double dx = (x + 0.5) - cx;
            double dy = (y + 0.5) - cy;
            double dist = std::sqrt(dx * dx + dy * dy);
            if (dist <= radius + 1.0) {
                double sat = std::min(1.0, dist / radius);
                double hue = std::atan2(dy, dx) * 180.0 / PI;
                if (hue < 0.0) hue += 360.0;
                uint8_t r = 0, g = 0, b = 0;
                hsvToRgb(hue, sat, 1.0, r, g, b);
                uint8_t a = 255;
                if (dist > radius - 1.0) {
                    double frac = std::clamp((radius + 1.0 - dist) / 2.0, 0.0, 1.0);
                    a = static_cast<uint8_t>(frac * 255.0);
                }
                pixels[static_cast<size_t>(y) * static_cast<size_t>(diameter) + static_cast<size_t>(x)] =
                    (static_cast<uint32_t>(a) << 24) |
                    (static_cast<uint32_t>(r) << 16) |
                    (static_cast<uint32_t>(g) << 8) |
                    static_cast<uint32_t>(b);
            }
        }
    }

    SDL_UpdateTexture(tex, nullptr, pixels.data(), diameter * static_cast<int>(sizeof(uint32_t)));
    return tex;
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

std::string colorToHex(SDL_Color c) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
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
    std::atomic<bool> cancelRequested{false};
    bool success = false;
    bool isConfiguredCatalog = false;
    bool isSeriesEpisodeLoad = false;
    int targetSeriesIdx = -1;
    std::string sourceName;
    std::string sourceLocation;
    std::string progressText;
    std::string errorMsg;
    std::vector<hajin::Channel> channels;
    hajin::SaimoVodIndex vodIndex;
    std::mutex mtx;
    std::thread worker;

    void cancelAndJoin() {
        cancelRequested.store(true);
        if (worker.joinable()) worker.join();
        cancelRequested.store(false);
    }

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
            nextTick = now + 290;
            return downDirs;
        }
        if (heldDirs && (heldDirs & lastDir)) {
            if (now >= nextTick) {
                nextTick = now + 60;
                return heldDirs & lastDir;
            }
            return 0;
        }
        lastDir = 0;
        return 0;
    }
};

class HajinApp {
public:
    bool init(const std::string& selfNroPath = "") {
        if (!selfNroPath.empty() && selfNroPath.size() > 4) {
            std::string lo = hajin::toLowerAscii(selfNroPath);
            if (lo.size() >= 4 && lo.compare(lo.size() - 4, 4, ".nro") == 0) {
                selfNroPath_ = selfNroPath;
            }
        }
        releaseHistory_ = hajin::getBuiltInReleaseHistory();
        hajin::ensureDirectories();
        config_ = hajin::loadConfig();
        favorites_ = hajin::loadFavorites();
        recentSearches_ = hajin::loadRecentSearches();
        feedbacks_ = hajin::loadFeedbackEntries();
        history_ = hajin::loadWatchHistory();
        rebuildHistoryLookup();
        applyAccentFromConfig();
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

        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
        renderer_ = SDL_CreateRenderer(
            window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!renderer_) {
            renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
        }
        if (!renderer_) return false;

        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_RenderSetLogicalSize(renderer_, SCREEN_W, SCREEN_H);

        if (!text_.init(renderer_)) return false;
        colorWheelTex_ = createColorWheelTexture(renderer_, WHEEL_DIAMETER);
        posterCache_.start();
        player_.init();

        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&pad_);
        if (R_SUCCEEDED(psmInitialize())) {
            psmReady_ = true;
            u32 pct = 100;
            if (R_SUCCEEDED(psmGetBatteryChargePercentage(&pct))) {
                batteryPct_ = static_cast<int>(pct);
            }
            PsmChargerType ct = PsmChargerType_Unconnected;
            if (R_SUCCEEDED(psmGetChargerType(&ct))) {
                batteryCharging_ = (ct != PsmChargerType_Unconnected);
            }
        }
        if (R_SUCCEEDED(nifmInitialize(NifmServiceType_User))) {
            nifmReady_ = true;
            pollSwitchNetwork();
        }
        if (R_SUCCEEDED(timeInitialize())) {
            timeReady_ = true;
        }
        pollSwitchClock();

        // Auto-load configured Channels + Movies/Series sources first; otherwise fallback to saved/local M3U
        if (!config_.channelsSourceUrl.empty() || !config_.vodSourceUrl.empty()) {
            startLoadingConfiguredSources();
        } else {
            int autoIdx = findAutoStartPlaylist();
            if (autoIdx >= 0) {
                startLoadingPlaylist(playlists_[autoIdx]);
            } else {
                currentTab_ = AppTab::Lists;
                focusPane_ = FocusPane::Groups;
                setToast(tr("Configure os endereços em Config ou adicione uma lista M3U",
                            "Configure source URLs in Config or add an M3U playlist"));
            }
        }

        // Load saved community user accounts & series comments from SD card
        users_ = hajin::loadUserAccounts();
        comments_ = hajin::loadSeriesComments();
        for (const auto& c : comments_) {
            if (c.id >= nextCommentId_) nextCommentId_ = c.id + 1;
        }

        // Read active Nintendo Switch user profile nickname for personalized Welcome opening!
        switchUsername_ = fetchSwitchUsername();
        designSplashCursor_ = std::clamp(config_.splashStyle, 0, NUM_WELCOME_STYLES - 1);
        ensureSplashBgLoaded(config_.splashStyle);

        // Start personalized Welcome opening splash animation
        splashActive_ = true;
        splashStartTick_ = SDL_GetTicks();
        tabIndicatorX_ = tabPosX(static_cast<int>(currentTab_));
        tabAnimStartTick_ = splashStartTick_;

        // Automatic background update check on every app startup!
        startUpdateCheck(false);

        return true;
    }

    void run() {
        bool running = true;
        while (appletMainLoop() && running) {
            Uint32 now = SDL_GetTicks();
            text_.beginFrame();
            posterCache_.beginFrame();
            posterCache_.uploadReady(renderer_, 2);
            pollPlaylistLoader();
            pollUpdateWorker(now);
            if (updateRequestQuit_) {
                running = false;
                break;
            }
            if (mode_ == AppMode::Player) {
                tickWatchHistoryAutoSave(now);
            }

            // Live FPS counter (every 500ms), Switch Battery/Charger (every 3s), Wi-Fi/Network (every 2s), Clock (every 1s)
            ++fpsFrames_;
            if (fpsLastTick_ == 0) fpsLastTick_ = now;
            if (now - fpsLastTick_ >= 500) {
                fpsDisplay_ = static_cast<int>(std::round(
                    static_cast<double>(fpsFrames_) * 1000.0 / static_cast<double>(now - fpsLastTick_)));
                fpsFrames_ = 0;
                fpsLastTick_ = now;
            }
            if (psmReady_ && now >= nextBatteryTick_) {
                nextBatteryTick_ = now + 3000;
                u32 pct = 100;
                if (R_SUCCEEDED(psmGetBatteryChargePercentage(&pct))) {
                    batteryPct_ = static_cast<int>(pct);
                }
                PsmChargerType ct = PsmChargerType_Unconnected;
                if (R_SUCCEEDED(psmGetChargerType(&ct))) {
                    batteryCharging_ = (ct != PsmChargerType_Unconnected);
                }
            }
            if (nifmReady_ && now >= nextNetTick_) {
                nextNetTick_ = now + 2000;
                pollSwitchNetwork();
            }
            if (now >= nextClockTick_) {
                nextClockTick_ = now + 1000;
                pollSwitchClock();
            }
            if (config_.showMem && now >= nextMemTick_) {
                nextMemTick_ = now + 1500;
                pollSwitchMemory();
            }

            // Smooth NX-Mod-Manager GlobalHeader sliding navigation highlight pill (cubic-out glide!)
            {
                int navIdx = topIconIndexForTab(currentTab_);
                double targetNavX = (navIdx >= 0) ? static_cast<double>(navIdx) * 52.0 : navPillX_;
                if (g_effectsMode == 0) {
                    navPillX_ = targetNavX;
                } else {
                    navPillX_ += (targetNavX - navPillX_) * 0.28;
                    if (std::fabs(targetNavX - navPillX_) < 0.25) navPillX_ = targetNavX;
                }
            }

            // Smooth spring animation for hidden slide-out Menu drawer (supports Bubblegum "Chiclete" spring physics!)
            double menuTarget = menuOpen_ ? 1.0 : 0.0;
            if (g_effectsMode == 0) {
                menuAnim_ = menuTarget;
                menuVel_ = 0.0;
            } else if (g_effectsMode == 3) {
                // Real spring-damper bubblegum overshoot & rubbery settle!
                double force = (menuTarget - menuAnim_) * 0.22;
                menuVel_ = (menuVel_ + force) * 0.68;
                menuAnim_ += menuVel_;
                if (menuAnim_ < 0.0) { menuAnim_ = 0.0; menuVel_ = 0.0; }
                if (std::fabs(menuTarget - menuAnim_) < 0.002 && std::fabs(menuVel_) < 0.002) {
                    menuAnim_ = menuTarget;
                    menuVel_ = 0.0;
                }
            } else {
                menuVel_ = 0.0;
                double speed = (g_effectsMode == 1) ? 0.34 : 0.24;
                menuAnim_ += (menuTarget - menuAnim_) * speed;
                if (std::fabs(menuTarget - menuAnim_) < 0.005) menuAnim_ = menuTarget;
            }

            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) {
                    running = false;
                } else if (ev.type == SDL_FINGERDOWN || ev.type == SDL_FINGERMOTION) {
                    int tx = static_cast<int>(ev.tfinger.x * SCREEN_W);
                    int ty = static_cast<int>(ev.tfinger.y * SCREEN_H);
                    handleTouch(tx, ty, ev.type == SDL_FINGERMOTION, now);
                }
            }

            padUpdate(&pad_);
            u64 kDown = padGetButtonsDown(&pad_);
            u64 kHeld = padGetButtons(&pad_);
            u64 kDir = repeat_.filterHeld(kDown, kHeld, now);

            if (updateModalOpen_) {
                if (!handleUpdateModalInput(kDown, kDir)) {
                    running = false;
                }
            } else if (spoilerConfirmCommentId_ != 0) {
                handleSpoilerConfirmInput(kDown);
            } else if (authModalOpen_) {
                handleAuthModalInput(kDown, kDir);
            } else if (splashActive_) {
                Uint32 elapsed = now - splashStartTick_;
                if (elapsed >= SPLASH_DURATION_MS || kDown != 0) {
                    splashActive_ = false;
                    tabAnimStartTick_ = now;
                    if (!(currentTab_ == AppTab::Visual && designSection_ == 3)) {
                        releaseSplashBg();
                    }
                }
            } else if (!loader_.active.load()) {
                if (mode_ == AppMode::Browser) {
                    if (!handleBrowserInput(kDown, kHeld, kDir, now)) {
                        running = false;
                    }
                } else if (mode_ == AppMode::SeriesDetail) {
                    handleSeriesDetailInput(kDown, kDir, now);
                } else {
                    handlePlayerInput(kDown, kHeld, kDir, now);
                }
            }

            if (updateRequestQuit_) {
                running = false;
            }

            // Smooth spring interpolation for the active tab underline and hover glow
            double targetTabX = static_cast<double>(tabPosX(static_cast<int>(currentTab_)));
            tabIndicatorX_ += (targetTabX - tabIndicatorX_) * 0.28;
            if (std::fabs(targetTabX - tabIndicatorX_) < 0.5) tabIndicatorX_ = targetTabX;

            SDL_SetRenderDrawColor(renderer_, COL_BG.r, COL_BG.g, COL_BG.b, 255);
            SDL_RenderClear(renderer_);

            if (splashActive_) {
                renderSplashIntro(now);
            } else {
                if (!(currentTab_ == AppTab::Visual && designSection_ == 3) && splashBgTex_) {
                    releaseSplashBg();
                }
                if (mode_ == AppMode::Browser) {
                    renderBrowser(now);
                } else if (mode_ == AppMode::SeriesDetail) {
                    renderSeriesDetail(now);
                } else {
                    renderPlayer(now);
                }

                if (loader_.active.load()) {
                    renderLoadingOverlay(now);
                }

                if (updateModalOpen_) {
                    renderUpdateModal(now);
                }
                if (authModalOpen_) {
                    renderAuthModal(now);
                }
                if (spoilerConfirmCommentId_ != 0) {
                    renderSpoilerConfirmModal(now);
                }

                // Smooth Pinterest Day <-> Night Theme Morph crossfade curtain
                if (themeMorphActive_ && g_effectsMode > 0) {
                    Uint32 mel = now - themeMorphStartTick_;
                    if (mel < 260) {
                        double mt = 1.0 - easeOutCubic(static_cast<double>(mel) / 260.0);
                        Uint8 ma = static_cast<Uint8>(mt * 190.0);
                        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H,
                                 SDL_Color{themeMorphPrevBg_.r, themeMorphPrevBg_.g, themeMorphPrevBg_.b, ma});
                    } else {
                        themeMorphActive_ = false;
                    }
                }

                if (!toastMsg_.empty() && now < toastUntil_) {
                    renderToast();
                }
            }

            SDL_RenderPresent(renderer_);
        }

        // If user just installed a new HajinTV.nro, ask Switch Homebrew Loader to relaunch into it!
        if (updateRelaunchRequested_ && envHasNextLoad()) {
            envSetNextLoad(selfNroPath_.c_str(), selfNroPath_.c_str());
        }
    }

    void shutdown() {
        if (mode_ == AppMode::Player || liveInlinePlaying_) {
            saveCurrentPlaybackProgress(false);
        }
        updateWorker_.cancelAndJoin();
        loader_.cancelAndJoin();
        if (feedbackWorker_.joinable()) feedbackWorker_.join();
        player_.shutdown();
        posterCache_.shutdown();
        releaseSplashBg();
        releaseArisAssets();
        releaseLayoutAssets();
        if (colorWheelTex_) { SDL_DestroyTexture(colorWheelTex_); colorWheelTex_ = nullptr; }
        text_.shutdown();
        if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
        if (window_) { SDL_DestroyWindow(window_); window_ = nullptr; }
        if (timeReady_) {
            timeExit();
            timeReady_ = false;
        }
        if (nifmReady_) {
            nifmExit();
            nifmReady_ = false;
        }
        if (psmReady_) {
            psmExit();
            psmReady_ = false;
        }
        TTF_Quit();
        SDL_Quit();
    }

private:
    static constexpr int WHEEL_DIAMETER = 216;
    static constexpr int WHEEL_CX = 480;
    static constexpr int WHEEL_CY = 286;
    static constexpr int WHEEL_RADIUS = 102;
    static constexpr Uint32 SPLASH_DURATION_MS = 2650;

    static constexpr int TAB_W = 98;
    static int tabPosX(int tabIdx) {
        return 154 + tabIdx * (TAB_W + 4);
    }

    bool isEn() const { return config_.language == "en"; }

    const char* tr(const char* ptBr, const char* en) const {
        return isEn() ? en : ptBr;
    }

    const char* tabLabel(AppTab tab) const {
        switch (tab) {
            case AppTab::Search:    return tr("Buscar", "Search");
            case AppTab::Catalog:   return tr("Catálogo", "Catalog");
            case AppTab::Live:      return tr("Ao Vivo", "Live TV");
            case AppTab::Events:    return tr("Eventos", "Events");
            case AppTab::History:   return tr("Histórico", "History");
            case AppTab::Favorites: return tr("Favoritos", "Favorites");
            case AppTab::Lists:     return tr("Config", "Config");
            case AppTab::Visual:    return tr("Tema & Cores", "Theme & Colors");
            case AppTab::Feedback:  return tr("Avaliar", "Feedback");
            case AppTab::Updates:   return tr("Histórico de Versões", "Version History");
            case AppTab::WhatsNew:  return tr("Histórico de Versões", "Version History");
            case AppTab::Account:   return tr("Conta / Admin", "Account / Admin");
            case AppTab::About:     return tr("Sobre o HajinTV", "About HajinTV");
        }
        return "";
    }

    const char* catalogSubLabel(CatalogSubView sub) const {
        switch (sub) {
            case CatalogSubView::Hub:       return tr("Destaques", "Featured");
            case CatalogSubView::TopRanked: return tr("★ Melhores", "★ Top");
            case CatalogSubView::Year2026:  return "2026";
            case CatalogSubView::Series:    return tr("Séries", "Series");
            case CatalogSubView::Movies:    return tr("Filmes", "Movies");
            case CatalogSubView::Kids:      return tr("Desenho", "Cartoons");
            case CatalogSubView::Horror:    return tr("Terror", "Horror");
            case CatalogSubView::Comedy:    return tr("Comédia", "Comedy");
            case CatalogSubView::Action:    return tr("Ação", "Action");
            case CatalogSubView::Animes:    return "Animes";
            case CatalogSubView::Doramas:   return "Doramas";
            case CatalogSubView::Novelas:   return tr("Novelas", "Novelas");
        }
        return "";
    }

    const char* aspectModeLabel(hajin::AspectMode mode) const {
        switch (mode) {
            case hajin::AspectMode::Fit:       return tr("Ajustar", "Fit");
            case hajin::AspectMode::Fill:      return tr("Preencher", "Fill");
            case hajin::AspectMode::Force16x9: return "16:9";
        }
        return "Fit";
    }

    void applyAccentFromConfig() {
        g_themePreset    = std::clamp(config_.themePreset, 0, NUM_THEME_PRESETS - 1);
        g_cornerStyle    = std::clamp(config_.cornerStyle, 0, 2);
        g_effectsMode    = std::clamp(config_.effectsMode, 0, 3);
        g_focusStyle     = std::clamp(config_.focusStyle, 0, 2);
        g_displayProfile = std::clamp(config_.displayProfile, 0, 3);
        g_liveAnimeEnabled = config_.liveAnimeEnabled;
        applyThemePalette(config_.lightTheme);
        accent_ = SDL_Color{config_.accentR, config_.accentG, config_.accentB, 255};
        accentSoft_ = mixColor(COL_SURFACE, accent_, g_lightTheme ? 0.16 : 0.30);
        accentBright_ = g_lightTheme
                            ? mixColor(accent_, {0, 0, 0, 255}, 0.14)
                            : mixColor(accent_, COL_WHITE, 0.28);
        rgbToWheelPos(config_.accentR, config_.accentG, config_.accentB, wheelNormX_, wheelNormY_);
    }

    void setThemePreset(int preset) {
        int clamped = std::clamp(preset, 0, NUM_THEME_PRESETS - 1);
        themeMorphPrevBg_ = COL_BG;
        themeMorphStartTick_ = SDL_GetTicks();
        themeMorphActive_ = (g_effectsMode > 0);
        const auto& pr = THEME_PRESETS[clamped];
        config_.themePreset = clamped;
        config_.lightTheme = pr.isLight;
        config_.accentR = pr.accent.r;
        config_.accentG = pr.accent.g;
        config_.accentB = pr.accent.b;
        designThemeCursor_ = clamped;
        applyAccentFromConfig();
        hajin::saveConfig(config_);
        text_.clearCache();
        setToast(std::string(tr("Estilo aplicado: ", "Style applied: ")) +
                     (isEn() ? pr.nameEn : pr.namePt),
                 2200);
    }

    void setDisplayProfile(int prof) {
        int clamped = std::clamp(prof, 0, 3);
        if (config_.displayProfile == clamped) return;
        config_.displayProfile = clamped;
        g_displayProfile = clamped;
        applyAccentFromConfig();
        hajin::saveConfig(config_);
        text_.clearCache();
        const char* namesPt[4] = {"Auto (Todos Switch)", "Switch Lite (5.5\")", "Switch V1 / V2", "Switch OLED (Preto Puro)"};
        const char* namesEn[4] = {"Auto (All Switch)", "Switch Lite (5.5\")", "Switch V1 / V2", "Switch OLED (True Black)"};
        setToast(std::string(tr("Tela Switch: ", "Switch Display: ")) + (isEn() ? namesEn[clamped] : namesPt[clamped]), 2200);
    }

    void setCornerStyle(int style) {
        int clamped = std::clamp(style, 0, 2);
        if (config_.cornerStyle == clamped) return;
        config_.cornerStyle = clamped;
        g_cornerStyle = clamped;
        hajin::saveConfig(config_);
        const char* namesPt[3] = {"Suave", "Arredondado (Padrão)", "Ultra Redondo"};
        const char* namesEn[3] = {"Subtle", "Rounded (Default)", "Ultra Round"};
        setToast(std::string(tr("Cantos: ", "Corners: ")) + (isEn() ? namesEn[clamped] : namesPt[clamped]), 2000);
    }

    void setEffectsMode(int mode) {
        int clamped = std::clamp(mode, 0, 3);
        if (config_.effectsMode == clamped) return;
        config_.effectsMode = clamped;
        g_effectsMode = clamped;
        hajin::saveConfig(config_);
        const char* namesPt[4] = {"Desligados", "Suaves", "Completos", "Chiclete (Elástico) ★"};
        const char* namesEn[4] = {"Off", "Subtle", "Full", "Bubblegum (Elastic) ★"};
        setToast(std::string(tr("Efeitos: ", "Effects: ")) + (isEn() ? namesEn[clamped] : namesPt[clamped]), 2000);
    }

    void setFocusStyle(int style) {
        int clamped = std::clamp(style, 0, 2);
        if (config_.focusStyle == clamped) return;
        config_.focusStyle = clamped;
        g_focusStyle = clamped;
        hajin::saveConfig(config_);
        const char* namesPt[3] = {"Pulso Switch (Padrão)", "Borda Limpa", "Sombra 3D"};
        const char* namesEn[3] = {"Switch Pulse (Default)", "Clean Border", "3D Shadow"};
        setToast(std::string(tr("Brilho de foco: ", "Focus glow: ")) + (isEn() ? namesEn[clamped] : namesPt[clamped]), 2000);
    }

    void resetDesignDefaults() {
        config_.lightTheme = true;
        config_.themePreset = 0;
        config_.uiLayout = 0;
        config_.cornerStyle = 1;
        config_.effectsMode = 3;
        config_.focusStyle = 0;
        config_.displayProfile = 0;
        config_.splashStyle = 0;
        config_.accentR = 127;
        config_.accentG = 168;
        config_.accentB = 248;
        config_.showFps = true;
        config_.showMem = false;
        config_.showMenuHintCard = true;
        config_.liveAnimeEnabled = true;
        config_.catalogSortMode = 0;
        selectedPresetIdx_ = 0;
        designThemeCursor_ = 0;
        designSplashCursor_ = 0;
        applyAccentFromConfig();
        hajin::saveConfig(config_);
        text_.clearCache();
        setToast(tr("Padrão restaurado: Neumórfico 3D (#E8ECF2 + Azul Periwinkle #7FA8F8)!",
                    "Defaults restored: 3D Neumorphic (#E8ECF2 + Periwinkle Blue #7FA8F8)!"), 2600);
    }

    std::string displaySwitchUsername() const {
        if (!switchUsername_.empty()) return switchUsername_;
        return tr("Jogador", "Player");
    }

    void releaseSplashBg() {
        if (splashBgTex_) {
            SDL_DestroyTexture(splashBgTex_);
            splashBgTex_ = nullptr;
        }
        splashBgLoadedStyle_ = -1;
    }

    void releaseArisAssets() {
        auto kill = [](SDL_Texture*& t) { if (t) { SDL_DestroyTexture(t); t = nullptr; } };
        kill(arisSunburstTex_);
        kill(arisHeroTex_);
        kill(arisAvatarTex_);
        kill(arisEyeZoomTex_);
        kill(arisEyesStripTex_);
        kill(arisMini1Tex_);
        kill(arisMini2Tex_);
        arisAssetsLoaded_ = false;
    }

    void releaseLayoutAssets() {
        auto kill = [](SDL_Texture*& t) { if (t) { SDL_DestroyTexture(t); t = nullptr; } };
        for (int i = 0; i < 5; ++i) kill(layoutBladeTex_[i]);
        kill(layoutHorizonTex_);
        kill(layoutVisionHeroTex_);
        kill(layoutSpatialHeroTex_);
        kill(veltriumSilkTex_);
        layoutAssetsLoaded_ = false;
        veltriumSilkLoaded_ = false;
    }

    void ensureVeltriumSilkLoaded() {
        if (veltriumSilkLoaded_ || !renderer_) return;
        veltriumSilkLoaded_ = true;
        veltriumSilkTex_ = loadImageTextureFFmpeg(renderer_, "romfs:/themes/veltrium_silk.jpg");
    }

    void ensureLayoutAssetsLoaded() {
        if (layoutAssetsLoaded_ || !renderer_) return;
        layoutAssetsLoaded_ = true;
        const char* paths[5] = {
            "romfs:/layouts/blade_1.jpg", "romfs:/layouts/blade_2.jpg", "romfs:/layouts/blade_3.jpg",
            "romfs:/layouts/blade_4.jpg", "romfs:/layouts/blade_5.jpg"
        };
        for (int i = 0; i < 5; ++i) {
            layoutBladeTex_[i] = loadImageTextureFFmpeg(renderer_, paths[i]);
        }
        layoutHorizonTex_     = loadImageTextureFFmpeg(renderer_, "romfs:/layouts/horizon_bg.jpg");
        layoutVisionHeroTex_  = loadImageTextureFFmpeg(renderer_, "romfs:/layouts/vision_hero.jpg");
        layoutSpatialHeroTex_ = loadImageTextureFFmpeg(renderer_, "romfs:/layouts/spatial_hero.jpg");
    }

    void setUiLayout(int idx) {
        int clamped = std::clamp(idx, 0, NUM_UI_LAYOUTS - 1);
        config_.uiLayout = clamped;
        designLayoutCursor_ = clamped;
        if (clamped > 0) ensureLayoutAssetsLoaded();
        hajin::saveConfig(config_);
        const auto& sp = UI_LAYOUTS[clamped];
        setToast(std::string(tr("Layout UI ativado: ", "UI Layout applied: ")) +
                     (isEn() ? sp.nameEn : sp.namePt),
                 2200);
    }

    void ensureArisAssetsLoaded() {
        if (arisAssetsLoaded_ || !renderer_) return;
        arisAssetsLoaded_ = true;
        arisSunburstTex_  = createMatchaSunburstTexture(renderer_);
        arisHeroTex_      = loadMaskedTextureFFmpeg(renderer_, "romfs:/themes/matcha_aris/hero.jpg", 460, 460, 26);
        arisAvatarTex_    = loadMaskedTextureFFmpeg(renderer_, "romfs:/themes/matcha_aris/avatar.jpg", 140, 140, -1);
        arisEyeZoomTex_   = loadMaskedTextureFFmpeg(renderer_, "romfs:/themes/matcha_aris/eye_zoom.jpg", 96, 96, -1);
        arisEyesStripTex_ = loadMaskedTextureFFmpeg(renderer_, "romfs:/themes/matcha_aris/eyes_strip.jpg", 220, 66, 33);
        arisMini1Tex_     = loadMaskedTextureFFmpeg(renderer_, "romfs:/themes/matcha_aris/mini1.jpg", 128, 128, 12);
        arisMini2Tex_     = loadMaskedTextureFFmpeg(renderer_, "romfs:/themes/matcha_aris/mini2.jpg", 128, 128, 12);
    }

    // Renders the FULL Matcha Aris Kawaii Character UI Board (exact recreation of the reference design!)
    void renderArisCharacterBoard(int bx, int by, int bSize, Uint32 now, bool showDock) {
        ensureArisAssetsLoaded();
        const SDL_Color oliveDark  = {128, 138, 96, 255};
        const SDL_Color oliveMid   = {148, 166, 106, 255};
        const SDL_Color sagePill   = {164, 186, 124, 255};
        const SDL_Color creamSage  = {212, 218, 182, 255};
        const SDL_Color mintMatcha = {206, 226, 188, 255};

        double bob = (g_effectsMode == 0) ? 0.0 : std::sin(static_cast<double>(now) / 480.0) * 3.0;
        int iy = by + static_cast<int>(bob);

        // 1. Main Sage-Olive Rounded Border Frame + Full Matcha Aris Anime Portrait!
        int frameX = bx + static_cast<int>(bSize * 0.09);
        int frameY = iy + static_cast<int>(bSize * 0.08);
        int frameW = static_cast<int>(bSize * 0.80);
        int frameH = static_cast<int>(bSize * 0.82);

        drawSoftCardShadow(renderer_, frameX, frameY, frameW, frameH, 24);
        fillRoundedRect(renderer_, frameX - 4, frameY - 4, frameW + 8, frameH + 8, 26, oliveDark);
        fillRoundedRect(renderer_, frameX, frameY, frameW, frameH, 22, COL_WHITE);
        if (arisHeroTex_) {
            SDL_Rect heroDst{frameX + 3, frameY + 3, frameW - 6, frameH - 6};
            drawLiveAnimeCharacter(renderer_, arisHeroTex_, heroDst, now, 0, 0.50, 2.8, SDL_Color{250, 230, 218, 255});
        } else {
            fillRoundedRect(renderer_, frameX + 3, frameY + 3, frameW - 6, frameH - 6, 20, mintMatcha);
        }

        // 2. Top-Left Circular Character Avatar + Overlapping Olive (+) Button!
        int avR = std::max(26, bSize / 9);
        int avCx = frameX + avR + 10;
        int avCy = frameY + avR + 8;
        fillCircle(renderer_, avCx, avCy, avR + 4, COL_WHITE);
        strokeCircle(renderer_, avCx, avCy, avR + 4, 2, oliveDark);
        if (arisAvatarTex_) {
            SDL_Rect avDst{avCx - avR, avCy - avR, avR * 2, avR * 2};
            SDL_RenderCopy(renderer_, arisAvatarTex_, nullptr, &avDst);
        }
        int plusR = std::max(11, avR / 3);
        int plusX = avCx + static_cast<int>(avR * 0.72);
        int plusY = avCy - static_cast<int>(avR * 0.72);
        fillCircle(renderer_, plusX, plusY, plusR + 2, COL_WHITE);
        fillCircle(renderer_, plusX, plusY, plusR, oliveDark);
        text_.draw(text_.small(), "+", plusX, plusY - 8, COL_WHITE, 0, true);

        // 3. Left Floating White Vertical Kawaii Icon Pill Dock (with speech-bubble tip!)
        if (showDock && bSize >= 280) {
            int dkW = 36;
            int dkH = 164;
            int dkX = frameX - 14;
            int dkY = avCy + avR + 14;
            drawSoftCardShadow(renderer_, dkX, dkY, dkW, dkH, 18);
            fillRoundedRect(renderer_, dkX, dkY, dkW, dkH, 18, COL_WHITE);
            strokeRoundedRect(renderer_, dkX, dkY, dkW, dkH, 18, creamSage);
            // Tiny downward bubble tip
            fillCircle(renderer_, dkX + dkW / 2, dkY + dkH + 2, 5, COL_WHITE);
            const char* dockIcons[5] = {"♡", "Q", "●", "∞", "✿"};
            for (int k = 0; k < 5; ++k) {
                int icy = dkY + 14 + k * 30;
                SDL_Color ic = (k == 0) ? SDL_Color{216, 134, 158, 255} : oliveDark;
                text_.draw(text_.small(), dockIcons[k], dkX + dkW / 2, icy, ic, 0, true);
            }
        }

        // 4. Top-Right Sage "Search..." Pill + 3 Staggered Horizontal Accent Bars!
        int srW = static_cast<int>(bSize * 0.44);
        int srH = 30;
        int srX = frameX + frameW - srW + 10;
        int srY = frameY - 12;
        fillRoundedRect(renderer_, srX - 2, srY - 2, srW + 4, srH + 4, 17, COL_WHITE);
        fillRoundedRect(renderer_, srX, srY, srW, srH, 15, sagePill);
        text_.draw(text_.small(), "Search...", srX + 14, srY + 6, COL_WHITE);
        strokeCircle(renderer_, srX + srW - 18, srY + 13, 5, 2, COL_WHITE);
        SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 255);
        SDL_RenderDrawLine(renderer_, srX + srW - 14, srY + 17, srX + srW - 10, srY + 21);

        // 3 Staggered Horizontal Bars right beneath Search pill
        int barX = srX + srW / 4;
        fillRoundedRect(renderer_, barX + 18, srY + srH + 7,  srW - 14, 7, 3, mintMatcha);
        fillRoundedRect(renderer_, barX - 6,  srY + srH + 17, srW + 8,  8, 4, oliveDark);
        fillRoundedRect(renderer_, barX + 10, srY + srH + 28, srW - 4,  7, 3, creamSage);

        // 5. Right Chunky Bubble Stickers: "LOVELY" (olive) & "CUTE" (white)!
        int stX = frameX + frameW - 92;
        int stY = srY + srH + 46;
        fillRoundedRect(renderer_, stX, stY, 102, 28, 14, oliveMid);
        strokeRoundedRect(renderer_, stX, stY, 102, 28, 14, COL_WHITE);
        text_.draw(text_.small(), "LOVELY", stX + 51, stY + 5, COL_WHITE, 0, true);

        fillRoundedRect(renderer_, stX - 10, stY + 34, 88, 28, 14, COL_WHITE);
        strokeRoundedRect(renderer_, stX - 10, stY + 34, 88, 28, 14, oliveMid);
        text_.draw(text_.small(), "CUTE", stX + 34, stY + 39, oliveDark, 0, true);

        // 6. Right Vertical 3-Color Matcha Swatch Capsule + Circular White Heart Button!
        int capW = 36, capH = 110;
        int capX = frameX + frameW - 16;
        int capY = stY + 70;
        drawSoftCardShadow(renderer_, capX, capY, capW, capH, 18);
        fillRoundedRect(renderer_, capX, capY, capW, capH, 18, COL_WHITE);
        strokeRoundedRect(renderer_, capX, capY, capW, capH, 18, oliveDark);
        fillCircle(renderer_, capX + capW / 2, capY + 22, 13, creamSage);
        fillCircle(renderer_, capX + capW / 2, capY + 55, 13, oliveDark);
        fillCircle(renderer_, capX + capW / 2, capY + 88, 13, mintMatcha);

        int hCx = capX + capW / 2;
        int hCy = capY + capH + 22;
        fillCircle(renderer_, hCx, hCy, 16, COL_WHITE);
        strokeCircle(renderer_, hCx, hCy, 16, 1, creamSage);
        text_.draw(text_.small(), "♥", hCx, hCy - 8, oliveMid, 0, true);

        // 7. Left Overlapping Circular Eye-Zoom Bubble + Horizontal Eye-Strip Pill!
        int ezR = std::max(18, bSize / 16);
        int ezCx = frameX + ezR + 24;
        int ezCy = frameY + frameH - 134;
        fillCircle(renderer_, ezCx, ezCy, ezR + 3, COL_WHITE);
        if (arisEyeZoomTex_) {
            SDL_Rect ezDst{ezCx - ezR, ezCy - ezR, ezR * 2, ezR * 2};
            SDL_RenderCopy(renderer_, arisEyeZoomTex_, nullptr, &ezDst);
            double blink = animeBlinkAmount(now, 0);
            if (blink > 0.1) {
                int bh = std::max(2, static_cast<int>(ezR * 1.15 * blink));
                fillRoundedRect(renderer_, ezCx - ezR + 4, ezCy - bh / 2, ezR * 2 - 8, bh, bh / 2,
                                SDL_Color{250, 230, 218, static_cast<Uint8>(blink * 225.0)});
            }
        }
        int esW = std::max(88, bSize / 4);
        int esH = 30;
        int esX = frameX - 10;
        int esY = ezCy + ezR + 6;
        fillRoundedRect(renderer_, esX - 3, esY - 3, esW + 6, esH + 6, 18, COL_WHITE);
        if (arisEyesStripTex_) {
            SDL_Rect esDst{esX, esY, esW, esH};
            SDL_RenderCopy(renderer_, arisEyesStripTex_, nullptr, &esDst);
            double blink = animeBlinkAmount(now, 0);
            if (blink > 0.1) {
                int bh = std::max(2, static_cast<int>(esH * 0.72 * blink));
                fillRoundedRect(renderer_, esX + 6, esY + (esH - bh) / 2, esW - 12, bh, bh / 2,
                                SDL_Color{250, 230, 218, static_cast<Uint8>(blink * 225.0)});
            }
        }

        // 8. Bottom-Left Olive Double-Photo Frame (mini1 happy smile + mini2 sweet portrait!)
        int mpW = std::max(60, bSize / 6);
        int dpW = mpW * 2 + 18;
        int dpH = mpW + 14;
        int dpX = frameX - 16;
        int dpY = frameY + frameH - dpH + 14;
        drawSoftCardShadow(renderer_, dpX, dpY, dpW, dpH, 14);
        fillRoundedRect(renderer_, dpX, dpY, dpW, dpH, 14, oliveDark);
        strokeRoundedRect(renderer_, dpX, dpY, dpW, dpH, 14, COL_WHITE);
        fillRoundedRect(renderer_, dpX + 5, dpY + 5, mpW + 2, mpW + 2, 10, COL_WHITE);
        fillRoundedRect(renderer_, dpX + mpW + 11, dpY + 5, mpW + 2, mpW + 2, 10, COL_WHITE);
        if (arisMini1Tex_) {
            SDL_Rect m1{dpX + 6, dpY + 6, mpW, mpW};
            SDL_RenderCopy(renderer_, arisMini1Tex_, nullptr, &m1);
        }
        if (arisMini2Tex_) {
            SDL_Rect m2{dpX + mpW + 12, dpY + 6, mpW, mpW};
            SDL_RenderCopy(renderer_, arisMini2Tex_, nullptr, &m2);
        }

        // 9. Bottom-Right Chunky White-Outlined "Aris" Signature + "06." White Square Tag!
        int sigCx = frameX + frameW - 106;
        int sigCy = frameY + frameH - 42;
        text_.drawStickerText(text_.splashSub(), "Aris", sigCx, sigCy,
                              sagePill, oliveDark, COL_WHITE, 180, 255, true);

        int tagS = 54;
        int tagX = frameX + frameW - 34;
        int tagY = frameY + frameH - 36;
        drawSoftCardShadow(renderer_, tagX, tagY, tagS, tagS, 14);
        fillRoundedRect(renderer_, tagX, tagY, tagS, tagS, 14, COL_WHITE);
        strokeRoundedRect(renderer_, tagX, tagY, tagS, tagS, 14, creamSage);
        text_.draw(text_.heading(), "06.", tagX + tagS / 2, tagY + 14, oliveMid, 0, true);
    }

    void ensureSplashBgLoaded(int styleIdx) {
        int clamped = std::clamp(styleIdx, 0, NUM_WELCOME_STYLES - 1);
        if (splashBgLoadedStyle_ == clamped) return;
        releaseSplashBg();
        splashBgLoadedStyle_ = clamped;
        const char* path = WELCOME_STYLES[clamped].romfsPath;
        if (path && renderer_) {
            splashBgTex_ = loadImageTextureFFmpeg(renderer_, path);
        }
    }

    void setSplashStyle(int styleIdx) {
        int clamped = std::clamp(styleIdx, 0, NUM_WELCOME_STYLES - 1);
        config_.splashStyle = clamped;
        designSplashCursor_ = clamped;
        ensureSplashBgLoaded(clamped);
        hajin::saveConfig(config_);
        const auto& ws = WELCOME_STYLES[clamped];
        setToast(std::string(tr("Abertura selecionada: ", "Welcome style: ")) +
                     (isEn() ? ws.nameEn : ws.namePt),
                 2200);
    }

    void replayWelcomeSplash() {
        ensureSplashBgLoaded(config_.splashStyle);
        splashActive_ = true;
        splashStartTick_ = SDL_GetTicks();
    }

    void setAccentRgb(uint8_t r, uint8_t g, uint8_t b, bool saveNow) {
        config_.accentR = r;
        config_.accentG = g;
        config_.accentB = b;
        accent_ = SDL_Color{r, g, b, 255};
        accentSoft_ = mixColor(COL_SURFACE, accent_, g_lightTheme ? 0.16 : 0.30);
        accentBright_ = g_lightTheme
                            ? mixColor(accent_, {0, 0, 0, 255}, 0.14)
                            : mixColor(accent_, COL_WHITE, 0.28);
        if (saveNow) {
            hajin::saveConfig(config_);
        }
    }

    void setLightThemeMode(bool light) {
        if (config_.lightTheme == light && ((light && config_.themePreset != 1) || (!light && config_.themePreset == 1))) return;
        themeMorphPrevBg_ = COL_BG;
        themeMorphStartTick_ = SDL_GetTicks();
        themeMorphActive_ = (g_effectsMode > 0);
        config_.lightTheme = light;
        config_.themePreset = light ? 0 : 1;
        designThemeCursor_ = config_.themePreset;
        applyAccentFromConfig();
        hajin::saveConfig(config_);
        text_.clearCache();
        setToast(light ? tr("Tema alterado: Switch Branco com Letras Pretas (Padrão)", "Theme: Switch White with Black Text (Default)")
                       : tr("Tema alterado: Versão Preto (OLED)", "Theme: Black Mode (OLED)"),
                 2200);
    }

    void updateAccentFromWheel(bool saveNow) {
        double dist = std::sqrt(wheelNormX_ * wheelNormX_ + wheelNormY_ * wheelNormY_);
        if (dist > 1.0) {
            wheelNormX_ /= dist;
            wheelNormY_ /= dist;
            dist = 1.0;
        }
        double hue = std::atan2(wheelNormY_, wheelNormX_) * 180.0 / PI;
        if (hue < 0.0) hue += 360.0;
        uint8_t r = 0, g = 0, b = 0;
        hsvToRgb(hue, dist, 1.0, r, g, b);
        setAccentRgb(r, g, b, saveNow);
    }

    void setToast(const std::string& msg, Uint32 durationMs = 3400) {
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
        loader_.isConfiguredCatalog = false;
        loader_.isSeriesEpisodeLoad = false;
        loader_.targetSeriesIdx = -1;
        loader_.sourceName = src.name;
        loader_.sourceLocation = src.location;
        {
            std::lock_guard<std::mutex> lock(loader_.mtx);
            loader_.progressText = tr("Baixando e processando lista M3U...", "Downloading and parsing M3U...");
            loader_.errorMsg.clear();
            loader_.channels.clear();
        }

        hajin::AppConfig cfgCopy = config_;
        std::unordered_set<std::string> favCopy = favorites_;

        loader_.cancelRequested.store(false);
        loader_.worker = std::thread([this, src, cfgCopy, favCopy]() {
            std::vector<hajin::Channel> loaded;
            std::string err;
            bool ok = hajin::loadPlaylistChannels(src, cfgCopy, favCopy, loaded, err, &loader_.cancelRequested);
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

    void startLoadingConfiguredSources() {
        if (loader_.active.load()) return;
        loader_.joinIfNeeded();

        loader_.cancelRequested.store(false);
        loader_.active.store(true);
        loader_.finished.store(false);
        loader_.success = false;
        loader_.isConfiguredCatalog = true;
        loader_.isSeriesEpisodeLoad = false;
        loader_.targetSeriesIdx = -1;
        loader_.sourceName = tr("Fontes HajinTV (Canais + Filmes e Séries)",
                                "HajinTV Sources (Live + Movies & Series)");
        loader_.sourceLocation = "configured_sources";
        {
            std::lock_guard<std::mutex> lock(loader_.mtx);
            loader_.progressText = tr("Conectando aos servidores...", "Connecting to servers...");
            loader_.errorMsg.clear();
            loader_.channels.clear();
            loader_.vodIndex = hajin::SaimoVodIndex{};
        }

        hajin::AppConfig cfgCopy = config_;
        std::unordered_set<std::string> favCopy = favorites_;

        loader_.worker = std::thread([this, cfgCopy, favCopy]() {
            std::vector<hajin::Channel> loaded;
            hajin::SaimoVodIndex idx;
            std::string err;
            auto prog = [this](const std::string& msg) {
                std::lock_guard<std::mutex> lock(loader_.mtx);
                loader_.progressText = msg;
            };
            bool ok = hajin::loadConfiguredSources(cfgCopy, favCopy, loaded, idx, err, prog, &loader_.cancelRequested);
            {
                std::lock_guard<std::mutex> lock(loader_.mtx);
                loader_.success = ok;
                loader_.errorMsg = err;
                if (ok) {
                    loader_.channels = std::move(loaded);
                    loader_.vodIndex = std::move(idx);
                }
            }
            loader_.finished.store(true);
            loader_.active.store(false);
        });
    }

    void startLoadingSeriesEpisodes(int seriesIdx) {
        if (loader_.active.load()) return;
        if (seriesIdx < 0 || seriesIdx >= static_cast<int>(allSeries_.size())) return;
        loader_.joinIfNeeded();

        const auto& sg = allSeries_[seriesIdx];
        loader_.cancelRequested.store(false);
        loader_.active.store(true);
        loader_.finished.store(false);
        loader_.success = false;
        loader_.isConfiguredCatalog = false;
        loader_.isSeriesEpisodeLoad = true;
        loader_.targetSeriesIdx = seriesIdx;
        loader_.sourceName = sg.name;
        {
            std::lock_guard<std::mutex> lock(loader_.mtx);
            loader_.progressText = tr("Carregando temporadas e episódios...", "Loading seasons and episodes...");
            loader_.errorMsg.clear();
            loader_.channels.clear();
        }

        // Copy ONLY lightweight URL routing (~500 bytes) instead of the entire 20 MB vodIndex_!
        hajin::SaimoVodRouting routingCopy{vodIndex_.baseUrl, vodIndex_.baseUrls};
        hajin::SaimoSeriesRef refCopy = sg.saimoRef;
        hajin::AppConfig cfgCopy = config_;
        std::unordered_set<std::string> favCopy = favorites_;

        loader_.worker = std::thread([this, routingCopy, refCopy, cfgCopy, favCopy]() {
            std::vector<hajin::Channel> eps;
            std::string err;
            bool ok = hajin::loadSaimoSeriesEpisodes(routingCopy, refCopy, cfgCopy, favCopy, eps, err, &loader_.cancelRequested);
            {
                std::lock_guard<std::mutex> lock(loader_.mtx);
                loader_.success = ok;
                loader_.errorMsg = err;
                if (ok) loader_.channels = std::move(eps);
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
        bool wasSeriesLoad = loader_.isSeriesEpisodeLoad;
        bool wasConfigured = loader_.isConfiguredCatalog;
        int targetSeries = loader_.targetSeriesIdx;

        if (wasSeriesLoad) {
            std::vector<hajin::Channel> eps;
            {
                std::lock_guard<std::mutex> lock(loader_.mtx);
                ok = loader_.success;
                err = loader_.errorMsg;
                if (ok) eps = std::move(loader_.channels);
            }
            if (ok && targetSeries >= 0 && targetSeries < static_cast<int>(allSeries_.size())) {
                auto& sg = allSeries_[targetSeries];
                sg.episodeIndices.clear();
                sg.seasons.clear();
                std::map<int, bool> sMap;
                for (auto& ep : eps) {
                    size_t newIdx = channels_.size();
                    sMap[std::max(1, ep.season)] = true;
                    channels_.push_back(std::move(ep));
                    channelEpgPtr_.push_back(nullptr);
                    sg.episodeIndices.push_back(newIdx);
                }
                std::sort(sg.episodeIndices.begin(), sg.episodeIndices.end(), [&](size_t a, size_t b) {
                    const auto& ca = channels_[a];
                    const auto& cb = channels_[b];
                    if (ca.season != cb.season) return ca.season < cb.season;
                    if (ca.episode != cb.episode) return ca.episode < cb.episode;
                    return ca.episodeTitle < cb.episodeTitle;
                });
                for (const auto& kv : sMap) sg.seasons.push_back(kv.first);
                sg.episodesLoaded = true;
                openSeriesDetail(static_cast<size_t>(targetSeries));
            } else {
                setToast(std::string(tr("Erro ao carregar episódios: ", "Failed to load episodes: ")) + err, 3500);
            }
            return;
        }

        {
            std::lock_guard<std::mutex> lock(loader_.mtx);
            ok = loader_.success;
            err = loader_.errorMsg;
            if (ok) {
                channels_ = std::move(loader_.channels);
                if (wasConfigured) {
                    vodIndex_ = std::move(loader_.vodIndex);
                } else {
                    vodIndex_ = hajin::SaimoVodIndex{};
                }
            }
        }

        if (ok) {
            activePlaylistName_ = loader_.sourceName;
            activePlaylistLocation_ = loader_.sourceLocation;
            if (!wasConfigured) {
                config_.lastPlaylist = activePlaylistLocation_;
                hajin::saveConfig(config_);
            }
            recountCategories();
            buildAllSeriesGroups();
            rebuildChannelEpgIndex();
            catalogStatsDirty_ = true;
            rebuildCatalogStatsAndTrending();
            rebuildFavoritesView();
            rebuildLiveView(true);
            rebuildEventsView();
            rebuildGlobalSearch(false);

            if (currentTab_ == AppTab::Catalog) {
                catalogFocusTick_ = tabAnimStartTick_;
            } else if (currentTab_ == AppTab::Lists) {
                if (movieCount_ > 0 || !allSeries_.empty()) currentTab_ = AppTab::Catalog;
                else currentTab_ = AppTab::Live;
            }
            rebuildView(true);
            setToast(std::string(tr("Catálogo carregado: ", "Catalog loaded: ")) +
                     std::to_string(movieCount_) + tr(" filmes • ", " movies • ") +
                     std::to_string(allSeries_.size()) + tr(" séries • ", " series • ") +
                     std::to_string(liveCount_) + tr(" canais", " channels"), 4000);
        } else {
            setToast(std::string(tr("Erro ao carregar lista: ", "Failed to load playlist: ")) + err, 4500);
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

    void buildAllSeriesGroups() {
        allSeries_.clear();
        allSeries_.reserve(vodIndex_.seriesRefs.size() + 64);
        std::unordered_map<std::string, size_t> keyToIndex;
        keyToIndex.reserve(vodIndex_.seriesRefs.size() + 64);

        for (size_t i = 0; i < channels_.size(); ++i) {
            const auto& ch = channels_[i];
            if (ch.category != hajin::MediaCategory::Series) continue;

            std::string sName = ch.seriesName.empty() ? ch.title : ch.seriesName;
            std::string key = hajin::normalizeSearch(sName);
            auto it = keyToIndex.find(key);
            if (it == keyToIndex.end()) {
                size_t idx = allSeries_.size();
                keyToIndex[key] = idx;
                SeriesGroup sg;
                sg.name = std::move(sName);
                sg.year = hajin::extractYearFromTitle(sg.name);
                sg.group = ch.group;
                sg.poster = ch.logo;
                sg.baseRating = ch.baseRating;
                sg.specialCatFlags = ch.specialCatFlags ? ch.specialCatFlags
                                                        : hajin::computeThemeFlags(sg.group, sg.name, sg.year);
                sg.episodeIndices.push_back(i);
                allSeries_.push_back(std::move(sg));
            } else {
                if (allSeries_[it->second].poster.empty() && !ch.logo.empty()) {
                    allSeries_[it->second].poster = ch.logo;
                }
                allSeries_[it->second].episodeIndices.push_back(i);
            }
        }

        for (auto& sg : allSeries_) {
            std::sort(sg.episodeIndices.begin(), sg.episodeIndices.end(), [&](size_t a, size_t b) {
                const auto& ca = channels_[a];
                const auto& cb = channels_[b];
                if (ca.season != cb.season) return ca.season < cb.season;
                if (ca.episode != cb.episode) return ca.episode < cb.episode;
                return compareNormalizedNoAlloc(ca.title, cb.title);
            });

            std::map<int, bool> seasonSet;
            for (size_t idx : sg.episodeIndices) {
                int s = std::max(1, channels_[idx].season);
                seasonSet[s] = true;
            }
            for (const auto& kv : seasonSet) {
                sg.seasons.push_back(kv.first);
            }
        }

        // Move on-demand remote Series from Saimo VOD catalog into allSeries_ (avoids duplicate RAM!)
        for (auto& ref : vodIndex_.seriesRefs) {
            std::string key = hajin::normalizeSearch(ref.name) + "|" + ref.year;
            if (keyToIndex.find(key) != keyToIndex.end()) continue;
            keyToIndex[key] = allSeries_.size();

            SeriesGroup sg;
            sg.name = ref.year.empty() ? ref.name : (ref.name + " (" + ref.year + ")");
            sg.year = ref.year.empty() ? hajin::extractYearFromTitle(ref.name) : ref.year;
            sg.group = ref.group.empty() ? "Séries" : ref.group;
            sg.poster = ref.poster;
            sg.baseRating = ref.baseRating;
            sg.specialCatFlags = hajin::computeThemeFlags(sg.group, ref.name, sg.year);
            sg.isRemoteSaimo = true;
            sg.episodesLoaded = false;
            sg.remoteEpisodeCount = ref.episodeCount;
            sg.saimoRef = std::move(ref);
            allSeries_.push_back(std::move(sg));
        }
        // Release vodIndex_.seriesRefs immediately — no longer needed once moved to allSeries_!
        std::vector<hajin::SaimoSeriesRef>().swap(vodIndex_.seriesRefs);
        allSeries_.shrink_to_fit();

        std::sort(allSeries_.begin(), allSeries_.end(), [](const SeriesGroup& a, const SeriesGroup& b) {
            return compareNormalizedNoAlloc(a.name, b.name);
        });
    }

    void rebuildChannelEpgIndex() {
        channelEpgPtr_.assign(channels_.size(), nullptr);
        if (vodIndex_.epgBySlug.empty()) return;
        for (size_t i = 0; i < channels_.size(); ++i) {
            if (channels_[i].category == hajin::MediaCategory::Live) {
                channelEpgPtr_[i] = hajin::findChannelEpg(channels_[i].title, vodIndex_.epgBySlug);
            }
        }
    }

    void rebuildHistoryLookup() {
        historyByUrl_.clear();
        continueWatchingCache_.clear();
        for (size_t i = 0; i < history_.size(); ++i) {
            const auto& e = history_[i];
            historyByUrl_[e.url] = i;
            // Catalog top History strip: ONLY Movies & Series (VOD — never Live TV channels!),
            // showing both where you stopped AND titles you already finished watching!
            if (continueWatchingCache_.size() < 12 &&
                e.category != hajin::MediaCategory::Live &&
                (e.positionSec >= 5.0 || e.completed)) {
                continueWatchingCache_.push_back(i);
            }
        }
        rebuildFilteredHistory();
    }

    const hajin::WatchHistoryEntry* findHistoryByUrl(const std::string& url) const {
        auto it = historyByUrl_.find(url);
        if (it == historyByUrl_.end() || it->second >= history_.size()) return nullptr;
        return &history_[it->second];
    }

    void rebuildFilteredHistory() {
        filteredHistoryIndices_.clear();
        std::string normQuery = hajin::normalizeSearch(searchQuery_);
        for (size_t i = 0; i < history_.size(); ++i) {
            const auto& e = history_[i];
            if (selectedHistoryFilter_ == 0) {
                // Continue Watching: VOD items with progress and not completed
                if (e.category == hajin::MediaCategory::Live || e.completed || e.positionSec < 5.0) {
                    continue;
                }
            } else if (selectedHistoryFilter_ == 2) {
                // Watched / Completed
                if (!e.completed) continue;
            }
            if (!normQuery.empty()) {
                if (hajin::normalizeSearch(e.title).find(normQuery) == std::string::npos &&
                    hajin::normalizeSearch(e.seriesName).find(normQuery) == std::string::npos &&
                    hajin::normalizeSearch(e.group).find(normQuery) == std::string::npos) {
                    continue;
                }
            }
            filteredHistoryIndices_.push_back(i);
        }
        if (selectedHistoryIdx_ >= static_cast<int>(filteredHistoryIndices_.size())) {
            selectedHistoryIdx_ = std::max(0, static_cast<int>(filteredHistoryIndices_.size()) - 1);
        }
        clampHistoryScroll();
    }

    void clampHistoryScroll() {
        constexpr int maxVisible = 7;
        if (selectedHistoryIdx_ < historyScroll_) historyScroll_ = selectedHistoryIdx_;
        if (selectedHistoryIdx_ >= historyScroll_ + maxVisible) {
            historyScroll_ = selectedHistoryIdx_ - maxVisible + 1;
        }
        if (historyScroll_ < 0) historyScroll_ = 0;
    }

    void saveCurrentPlaybackProgress(bool forceEnded) {
        if (playingChannelSnapshot_.url.empty()) return;
        hajin::PlayerState st = player_.state();
        if (!forceEnded && st != hajin::PlayerState::Playing &&
            st != hajin::PlayerState::Paused && st != hajin::PlayerState::Ended) {
            return;
        }

        hajin::StreamInfo info = player_.getInfo();
        double pos = info.positionSec;
        double dur = info.durationSec;

        if (forceEnded || st == hajin::PlayerState::Ended) {
            if (dur > 0.0) pos = dur;
        }

        if (playingChannelSnapshot_.category == hajin::MediaCategory::Live) {
            hajin::upsertWatchHistory(history_, playingChannelSnapshot_, pos, 0.0);
            rebuildHistoryLookup();
            return;
        }

        if (pos >= 5.0 || forceEnded || st == hajin::PlayerState::Ended) {
            hajin::upsertWatchHistory(history_, playingChannelSnapshot_, pos, dur);
            rebuildHistoryLookup();
        }
    }

    void tickWatchHistoryAutoSave(Uint32 now) {
        hajin::PlayerState st = player_.state();
        if (st == hajin::PlayerState::Ended && !endedHistorySaved_) {
            endedHistorySaved_ = true;
            saveCurrentPlaybackProgress(true);
            return;
        }
        if (st == hajin::PlayerState::Playing && now >= nextHistorySaveTick_) {
            nextHistorySaveTick_ = now + 10000; // Auto-save every 10s
            saveCurrentPlaybackProgress(false);
        }
    }

    float computeItemRating(bool isSeries, size_t idx) {
        if (isSeries && idx < allSeries_.size()) {
            const auto& sg = allSeries_[idx];
            float score = sg.baseRating;
            PosterCache::MediaMeta meta;
            if (posterCache_.getMeta("s:" + sg.name, meta) && meta.rating > 1.0f) {
                score = (score + meta.rating) * 0.5f;
            }
            if (isSeriesFavorite(sg)) score += 1.5f;
            if (sg.year == "2026") score += 0.3f;
            if (!sg.poster.empty()) score += 0.2f;
            return std::clamp(score, 1.0f, 10.0f);
        }
        if (!isSeries && idx < channels_.size()) {
            const auto& ch = channels_[idx];
            float score = ch.baseRating;
            if (ch.isFavorite) score += 1.5f;
            if (const auto* h = findHistoryByUrl(ch.url)) {
                if (h->completed || h->positionSec > 30.0) score += 0.4f;
            }
            if (!ch.logo.empty()) score += 0.2f;
            return std::clamp(score, 1.0f, 10.0f);
        }
        return 7.5f;
    }

    int drawWrappedText(TTF_Font* font, const std::string& text, int x, int y,
                        int maxWidth, int lineHeight, int maxLines, SDL_Color col) {
        if (!font || text.empty() || maxLines <= 0) return 0;
        std::vector<std::string> words;
        size_t pos = 0;
        while (pos < text.size()) {
            while (pos < text.size() && text[pos] == ' ') ++pos;
            if (pos >= text.size()) break;
            size_t end = text.find(' ', pos);
            if (end == std::string::npos) end = text.size();
            words.push_back(text.substr(pos, end - pos));
            pos = end;
        }
        std::string cur;
        int drawn = 0;
        for (size_t i = 0; i < words.size(); ++i) {
            std::string cand = cur.empty() ? words[i] : (cur + " " + words[i]);
            if (text_.measureWidth(font, cand) <= maxWidth || cur.empty()) {
                cur = std::move(cand);
            } else {
                if (drawn + 1 == maxLines) {
                    text_.draw(font, cur + "...", x, y + drawn * lineHeight, col, maxWidth);
                    return drawn + 1;
                }
                text_.draw(font, cur, x, y + drawn * lineHeight, col, maxWidth);
                ++drawn;
                cur = words[i];
            }
        }
        if (!cur.empty() && drawn < maxLines) {
            text_.draw(font, cur, x, y + drawn * lineHeight, col, maxWidth);
            ++drawn;
        }
        return drawn;
    }

    void rebuildCatalogStatsAndTrending() {
        // 6 Hub Theme Card counts: 0=Melhores, 1=2026, 2=Séries, 3=Desenho, 4=Terror, 5=Comédia
        for (int i = 0; i < 6; ++i) catCounts_[i] = 0;
        catCounts_[2] = static_cast<int>(allSeries_.size());

        auto countTheme = [&](uint32_t fl, float rating) {
            if (rating >= 8.3f) ++catCounts_[0];
            if (fl & hajin::CAT_FLAG_2026)   ++catCounts_[1];
            if (fl & hajin::CAT_FLAG_KIDS)   ++catCounts_[3];
            if (fl & hajin::CAT_FLAG_HORROR) ++catCounts_[4];
            if (fl & hajin::CAT_FLAG_COMEDY) ++catCounts_[5];
        };
        for (size_t i = 0; i < channels_.size(); ++i) {
            if (channels_[i].category == hajin::MediaCategory::Movies) {
                countTheme(channels_[i].specialCatFlags, computeItemRating(false, i));
            }
        }
        for (size_t i = 0; i < allSeries_.size(); ++i) {
            countTheme(allSeries_[i].specialCatFlags, computeItemRating(true, i));
        }
        if (catCounts_[0] == 0) catCounts_[0] = std::min(100, static_cast<int>(allSeries_.size()) + movieCount_);

        // Build "Em alta" (Trending): prioritize featured Movies & Series that have real covers first!
        catalogTrending_.clear();
        for (size_t i = 0; i < channels_.size() && catalogTrending_.size() < 12; ++i) {
            if (channels_[i].category == hajin::MediaCategory::Movies && !channels_[i].logo.empty()) {
                catalogTrending_.push_back(CatalogItem{false, i});
            }
        }
        size_t mStep = std::max<size_t>(1, channels_.size() / 24);
        for (size_t i = 0; i < channels_.size() && catalogTrending_.size() < 12; i += mStep) {
            if (channels_[i].category == hajin::MediaCategory::Movies && channels_[i].logo.empty()) {
                catalogTrending_.push_back(CatalogItem{false, i});
            }
        }
        for (size_t i = 0; i < allSeries_.size() && catalogTrending_.size() < 24; ++i) {
            if (!allSeries_[i].poster.empty()) {
                catalogTrending_.push_back(CatalogItem{true, i});
            }
        }
        size_t sStep = std::max<size_t>(1, allSeries_.size() / 24);
        for (size_t i = 0; i < allSeries_.size() && catalogTrending_.size() < 24; i += sStep) {
            if (allSeries_[i].poster.empty()) {
                catalogTrending_.push_back(CatalogItem{true, i});
            }
        }
        if (catalogTrendIdx_ >= static_cast<int>(catalogTrending_.size())) {
            catalogTrendIdx_ = 0;
            catalogTrendScroll_ = 0;
        }
        catalogStatsDirty_ = false;
        rebuildCatalogSubList(false);
    }

    void rebuildCatalogSubList(bool resetCursor) {
        catalogSubItems_.clear();
        if (catalogSubView_ == CatalogSubView::Hub && searchQuery_.empty()) return;

        std::string normQuery = hajin::normalizeSearch(searchQuery_);
        uint32_t reqFlag = 0;
        switch (catalogSubView_) {
            case CatalogSubView::Year2026: reqFlag = hajin::CAT_FLAG_2026;   break;
            case CatalogSubView::Kids:     reqFlag = hajin::CAT_FLAG_KIDS;   break;
            case CatalogSubView::Horror:   reqFlag = hajin::CAT_FLAG_HORROR; break;
            case CatalogSubView::Comedy:   reqFlag = hajin::CAT_FLAG_COMEDY; break;
            case CatalogSubView::Action:   reqFlag = hajin::CAT_FLAG_ACTION; break;
            case CatalogSubView::Animes:   reqFlag = hajin::CAT_FLAG_ANIME;  break;
            case CatalogSubView::Doramas:  reqFlag = hajin::CAT_FLAG_DORAMA; break;
            case CatalogSubView::Novelas:  reqFlag = hajin::CAT_FLAG_NOVELA; break;
            default: break;
        }

        bool isTopMode = (catalogSubView_ == CatalogSubView::TopRanked);
        bool includeSeries = (catalogSubView_ != CatalogSubView::Movies);
        bool includeMovies = (catalogSubView_ != CatalogSubView::Series);

        if (isTopMode) {
            // Collect top-ranked Series & Movies (Favorites + Destaques + highest ratings!)
            std::vector<std::pair<float, CatalogItem>> ranked;
            ranked.reserve(allSeries_.size() / 4 + 128);
            for (size_t i = 0; i < allSeries_.size(); ++i) {
                const auto& sg = allSeries_[i];
                if (!normQuery.empty() && !hajin::containsNormalizedNoAlloc(sg.name, normQuery) &&
                    !hajin::containsNormalizedNoAlloc(sg.group, normQuery)) continue;
                float r = computeItemRating(true, i);
                if (r >= 8.0f || isSeriesFavorite(sg) || ranked.size() < 80) {
                    ranked.push_back({r, CatalogItem{true, i}});
                }
            }
            for (size_t i = 0; i < channels_.size(); ++i) {
                const auto& ch = channels_[i];
                if (ch.category != hajin::MediaCategory::Movies) continue;
                if (!normQuery.empty() && !hajin::containsNormalizedNoAlloc(ch.title, normQuery) &&
                    !hajin::containsNormalizedNoAlloc(ch.group, normQuery)) continue;
                float r = computeItemRating(false, i);
                if (r >= 8.2f || ch.isFavorite) {
                    ranked.push_back({r, CatalogItem{false, i}});
                }
            }
            std::stable_sort(ranked.begin(), ranked.end(),
                             [](const auto& a, const auto& b) { return a.first > b.first; });
            if (ranked.size() > 200) ranked.resize(200);
            catalogSubItems_.reserve(ranked.size());
            for (auto& p : ranked) catalogSubItems_.push_back(p.second);
        } else {
            if (includeSeries) {
                for (size_t i = 0; i < allSeries_.size(); ++i) {
                    const auto& sg = allSeries_[i];
                    if (reqFlag && (sg.specialCatFlags & reqFlag) == 0) continue;
                    if (!normQuery.empty() &&
                        !hajin::containsNormalizedNoAlloc(sg.name, normQuery) &&
                        !hajin::containsNormalizedNoAlloc(sg.group, normQuery)) {
                        continue;
                    }
                    catalogSubItems_.push_back(CatalogItem{true, i});
                }
            }
            if (includeMovies) {
                for (size_t i = 0; i < channels_.size(); ++i) {
                    const auto& ch = channels_[i];
                    if (ch.category != hajin::MediaCategory::Movies) continue;
                    if (reqFlag && (ch.specialCatFlags & reqFlag) == 0) continue;
                    if (!normQuery.empty() &&
                        !hajin::containsNormalizedNoAlloc(ch.title, normQuery) &&
                        !hajin::containsNormalizedNoAlloc(ch.group, normQuery)) {
                        continue;
                    }
                    catalogSubItems_.push_back(CatalogItem{false, i});
                }
            }
            // Float items with real covers & favorites gently to the top of themed shelves!
            if (catalogSubItems_.size() > 1 && catalogSubItems_.size() <= 4000) {
                std::stable_sort(catalogSubItems_.begin(), catalogSubItems_.end(),
                                 [&](const CatalogItem& a, const CatalogItem& b) {
                                     return computeItemRating(a.isSeries, a.index) >
                                            computeItemRating(b.isSeries, b.index);
                                 });
            }
        }

        if (resetCursor) {
            catalogListIdx_ = 0;
            catalogListScroll_ = 0;
        } else if (catalogListIdx_ >= static_cast<int>(catalogSubItems_.size())) {
            catalogListIdx_ = std::max(0, static_cast<int>(catalogSubItems_.size()) - 1);
        }
        clampCatalogScrolls();
    }

    void clampCatalogScrolls() {
        constexpr int maxListRows = 8;
        if (catalogListIdx_ < catalogListScroll_) catalogListScroll_ = catalogListIdx_;
        if (catalogListIdx_ >= catalogListScroll_ + maxListRows) {
            catalogListScroll_ = catalogListIdx_ - maxListRows + 1;
        }
        if (catalogListScroll_ < 0) catalogListScroll_ = 0;

        constexpr int visPosters = 6;
        if (catalogTrendIdx_ < catalogTrendScroll_) catalogTrendScroll_ = catalogTrendIdx_;
        if (catalogTrendIdx_ >= catalogTrendScroll_ + visPosters) {
            catalogTrendScroll_ = catalogTrendIdx_ - visPosters + 1;
        }
        if (catalogTrendScroll_ < 0) catalogTrendScroll_ = 0;

        if (catalogContIdx_ < catalogContScroll_) catalogContScroll_ = catalogContIdx_;
        if (catalogContIdx_ >= catalogContScroll_ + visPosters) {
            catalogContScroll_ = catalogContIdx_ - visPosters + 1;
        }
        if (catalogContScroll_ < 0) catalogContScroll_ = 0;
    }

    const std::vector<size_t>& getContinueWatchingIndices() const {
        return continueWatchingCache_;
    }

    const hajin::EpgProgram* getCurrentEpgProgramForChannel(size_t chIdx, int64_t nowTs) const {
        if (chIdx >= channelEpgPtr_.size() || !channelEpgPtr_[chIdx]) return nullptr;
        return hajin::findCurrentEpgProgramBinary(*channelEpgPtr_[chIdx], nowTs);
    }

    const hajin::EpgProgram* getCurrentEpgProgram(const std::string& channelTitle) const {
        const auto* progs = hajin::findChannelEpg(channelTitle, vodIndex_.epgBySlug);
        if (!progs) return nullptr;
        return hajin::findCurrentEpgProgramBinary(*progs, static_cast<int64_t>(std::time(nullptr)));
    }

    static std::string formatClockHHMM(int64_t unixSec) {
        std::time_t tt = static_cast<std::time_t>(unixSec);
        struct std::tm lt{};
#ifdef _WIN32
        if (localtime_s(&lt, &tt) != 0) return "--:--";
#else
        if (!localtime_r(&tt, &lt)) return "--:--";
#endif
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%02d:%02d", lt.tm_hour, lt.tm_min);
        return buf;
    }

    void rebuildEventsView() {
        allEvents_ = hajin::extractSportEvents(channels_, vodIndex_.epgBySlug);
        eventsLive_.clear();
        eventsToday_.clear();
        eventsTomorrow_.clear();

        int64_t nowTs = static_cast<int64_t>(std::time(nullptr));
        std::time_t nowTt = static_cast<std::time_t>(nowTs);
        struct std::tm nowTm{};
#ifdef _WIN32
        localtime_s(&nowTm, &nowTt);
#else
        localtime_r(&nowTt, &nowTm);
#endif

        std::string normQuery = hajin::normalizeSearch(searchQuery_);

        for (size_t i = 0; i < allEvents_.size(); ++i) {
            const auto& ev = allEvents_[i];
            if (!normQuery.empty() &&
                !hajin::containsNormalizedNoAlloc(ev.title, normQuery) &&
                !hajin::containsNormalizedNoAlloc(ev.league, normQuery) &&
                !hajin::containsNormalizedNoAlloc(ev.channelName, normQuery)) {
                continue;
            }
            if (ev.startUnix <= nowTs && nowTs < ev.endUnix) {
                eventsLive_.push_back(i);
            } else if (ev.startUnix > nowTs) {
                std::time_t stTt = static_cast<std::time_t>(ev.startUnix);
                struct std::tm stTm{};
#ifdef _WIN32
                localtime_s(&stTm, &stTt);
#else
                localtime_r(&stTt, &stTm);
#endif
                if (stTm.tm_year == nowTm.tm_year && stTm.tm_yday == nowTm.tm_yday) {
                    eventsToday_.push_back(i);
                } else {
                    eventsTomorrow_.push_back(i);
                }
            }
        }

        // Default row to first non-empty bucket
        if (!eventsLive_.empty()) eventsRow_ = 0;
        else if (!eventsToday_.empty()) eventsRow_ = 1;
        else if (!eventsTomorrow_.empty()) eventsRow_ = 2;
        else eventsRow_ = 0;

        for (int r = 0; r < 3; ++r) {
            eventsCursor_[r] = 0;
            eventsScroll_[r] = 0;
        }
    }

    const std::vector<size_t>& eventsBucket(int row) const {
        if (row == 0) return eventsLive_;
        if (row == 1) return eventsToday_;
        return eventsTomorrow_;
    }

    void clampEventsScroll(int row) {
        constexpr int visCards = 4;
        const auto& b = eventsBucket(row);
        int cnt = static_cast<int>(b.size());
        if (eventsCursor_[row] >= cnt) eventsCursor_[row] = std::max(0, cnt - 1);
        if (eventsCursor_[row] < eventsScroll_[row]) eventsScroll_[row] = eventsCursor_[row];
        if (eventsCursor_[row] >= eventsScroll_[row] + visCards) {
            eventsScroll_[row] = eventsCursor_[row] - visCards + 1;
        }
        if (eventsScroll_[row] < 0) eventsScroll_[row] = 0;
    }

    // Jump straight from an Event card into the EXACT Live TV channel (just like screenshot #2!)
    void openLiveChannelFromEvent(size_t targetChannelIndex) {
        if (targetChannelIndex >= channels_.size()) return;

        searchQuery_.clear();
        currentTab_ = AppTab::Live;
        tabAnimStartTick_ = SDL_GetTicks();
        liveSidebarOpen_ = true;
        liveFullscreen_ = false;
        liveCatIdx_ = 0; // "Todos" so channel is guaranteed visible
        liveCatScroll_ = 0;
        rebuildLiveView(false);

        int foundPos = -1;
        for (size_t i = 0; i < liveFilteredIndices_.size(); ++i) {
            if (liveFilteredIndices_[i] == targetChannelIndex) {
                foundPos = static_cast<int>(i);
                break;
            }
        }

        if (foundPos >= 0) {
            liveSelectedIdx_ = foundPos;
            // Center the selected channel nicely inside the Canais sidebar!
            liveScroll_ = std::max(0, foundPos - 4);
            startLiveInlineChannel(foundPos, 0);
            setToast(std::string(tr("Sintonizando: ", "Tuning: ")) + channels_[targetChannelIndex].title, 2200);
        }
    }

    void rebuildGlobalSearch(bool resetCursor) {
        searchAllResults_.clear();
        searchFilteredResults_.clear();
        for (int i = 0; i < 6; ++i) searchCounts_[i] = 0;

        std::string trimmed = hajin::trim(globalSearchQuery_);
        if (trimmed.empty()) {
            searchSelectedIdx_ = 0;
            searchScrollRow_ = 0;
            return;
        }

        std::string nq = hajin::normalizeSearch(trimmed);
        if (nq.empty()) return;

        // Special smart ranking search ("melhores", "top", "ranking", "best") -> Top Ranked Series!
        bool isBestSeriesQuery = (nq.find("melhor") != std::string::npos || nq == "top" ||
                                  nq.find("top serie") != std::string::npos || nq.find("ranking") != std::string::npos ||
                                  nq.find("best") != std::string::npos);
        if (isBestSeriesQuery) {
            for (size_t i = 0; i < allSeries_.size(); ++i) {
                float r = computeItemRating(true, i);
                int sc = static_cast<int>(std::round(r * 100.0f));
                if (sc >= 780 || isSeriesFavorite(allSeries_[i]) || searchAllResults_.size() < 120) {
                    searchAllResults_.push_back({SearchResultKind::Series, i, sc});
                }
            }
            for (size_t i = 0; i < channels_.size(); ++i) {
                if (channels_[i].category != hajin::MediaCategory::Movies) continue;
                float r = computeItemRating(false, i);
                int sc = static_cast<int>(std::round(r * 100.0f));
                if (sc >= 830 || channels_[i].isFavorite) {
                    searchAllResults_.push_back({SearchResultKind::Movie, i, sc - 5});
                }
            }
            std::stable_sort(searchAllResults_.begin(), searchAllResults_.end(),
                             [](const SearchResultItem& a, const SearchResultItem& b) { return a.score > b.score; });
            if (searchAllResults_.size() > 200) searchAllResults_.resize(200);
            for (const auto& item : searchAllResults_) {
                searchCounts_[0]++;
                if (item.kind == SearchResultKind::Movie) searchCounts_[1]++;
                else if (item.kind == SearchResultKind::Series) { searchCounts_[2]++; searchCounts_[5]++; }
            }
            if (resetCursor) searchFilter_ = 5; // Jump straight into "★ Melhores Séries"!
            applySearchFilter(resetCursor);
            return;
        }

        // Theme shortcut detection in Search (e.g., "2026", "terror", "comedia", "desenho", "acao")
        uint32_t themeQueryFlag = 0;
        if (nq == "2026" || nq == "series 2026") themeQueryFlag = hajin::CAT_FLAG_2026;
        else if (nq == "terror" || nq == "horror") themeQueryFlag = hajin::CAT_FLAG_HORROR;
        else if (nq == "comedia" || nq == "comedy") themeQueryFlag = hajin::CAT_FLAG_COMEDY;
        else if (nq == "desenho" || nq == "desenhos" || nq == "kids") themeQueryFlag = hajin::CAT_FLAG_KIDS;
        else if (nq == "acao" || nq == "action") themeQueryFlag = hajin::CAT_FLAG_ACTION;

        // 1. Movies (zero-allocation match across 32,000+ titles!)
        for (size_t i = 0; i < channels_.size(); ++i) {
            const auto& ch = channels_[i];
            if (ch.category != hajin::MediaCategory::Movies) continue;
            int sc = hajin::scoreSearchMatchNoAlloc(ch.title, nq);
            if (sc == 0 && hajin::containsNormalizedNoAlloc(ch.group, nq)) sc = 10;
            if (sc == 0 && themeQueryFlag && (ch.specialCatFlags & themeQueryFlag)) sc = 18;
            if (sc > 0) {
                sc += static_cast<int>(computeItemRating(false, i) * 2.0f);
                searchAllResults_.push_back({SearchResultKind::Movie, i, sc});
            }
        }

        // 2. Series (includes Animes, Doramas, Novelas, Kids & Themes)
        for (size_t i = 0; i < allSeries_.size(); ++i) {
            const auto& sg = allSeries_[i];
            int sc = hajin::scoreSearchMatchNoAlloc(sg.name, nq);
            if (sc == 0 && hajin::containsNormalizedNoAlloc(sg.group, nq)) sc = 10;
            if (sc == 0 && themeQueryFlag && (sg.specialCatFlags & themeQueryFlag)) sc = 20;
            if (sc > 0) {
                sc += static_cast<int>(computeItemRating(true, i) * 2.5f);
                searchAllResults_.push_back({SearchResultKind::Series, i, sc + 2});
            }
        }

        // 3. Live TV channels (also matches currently airing EPG title via O(1)+O(logN) lookup!)
        int64_t nowUnix = static_cast<int64_t>(std::time(nullptr));
        for (size_t i = 0; i < channels_.size(); ++i) {
            const auto& ch = channels_[i];
            if (ch.category != hajin::MediaCategory::Live) continue;
            int sc = hajin::scoreSearchMatchNoAlloc(ch.title, nq);
            if (sc == 0 && hajin::containsNormalizedNoAlloc(ch.group, nq)) sc = 10;
            if (sc == 0) {
                const auto* curProg = getCurrentEpgProgramForChannel(i, nowUnix);
                if (curProg && hajin::containsNormalizedNoAlloc(curProg->title, nq)) {
                    sc = 18;
                }
            }
            if (sc > 0) {
                searchAllResults_.push_back({SearchResultKind::Channel, i, sc + 4});
            }
        }

        // 4. Live / upcoming sports events
        for (size_t i = 0; i < allEvents_.size(); ++i) {
            const auto& ev = allEvents_[i];
            int sc = std::max({
                hajin::scoreSearchMatchNoAlloc(ev.title, nq),
                hajin::scoreSearchMatchNoAlloc(ev.teamA, nq),
                hajin::scoreSearchMatchNoAlloc(ev.teamB, nq),
                hajin::scoreSearchMatchNoAlloc(ev.league, nq) / 2,
                hajin::scoreSearchMatchNoAlloc(ev.channelName, nq) / 2
            });
            if (sc > 0) {
                if (nowUnix >= ev.startUnix && nowUnix < ev.endUnix) sc += 15;
                searchAllResults_.push_back({SearchResultKind::Event, i, sc});
            }
        }

        std::stable_sort(searchAllResults_.begin(), searchAllResults_.end(),
                         [](const SearchResultItem& a, const SearchResultItem& b) {
                             return a.score > b.score;
                         });

        if (searchAllResults_.size() > 500) {
            searchAllResults_.resize(500);
        }

        for (const auto& item : searchAllResults_) {
            searchCounts_[0]++;
            if (item.kind == SearchResultKind::Movie) searchCounts_[1]++;
            else if (item.kind == SearchResultKind::Series) { searchCounts_[2]++; searchCounts_[5]++; }
            else if (item.kind == SearchResultKind::Channel) searchCounts_[3]++;
            else if (item.kind == SearchResultKind::Event) searchCounts_[4]++;
        }

        applySearchFilter(resetCursor);
    }

    void applySearchFilter(bool resetCursor) {
        searchFilteredResults_.clear();
        for (const auto& item : searchAllResults_) {
            if (searchFilter_ == 0 ||
                (searchFilter_ == 1 && item.kind == SearchResultKind::Movie) ||
                ((searchFilter_ == 2 || searchFilter_ == 5) && item.kind == SearchResultKind::Series) ||
                (searchFilter_ == 3 && item.kind == SearchResultKind::Channel) ||
                (searchFilter_ == 4 && item.kind == SearchResultKind::Event)) {
                searchFilteredResults_.push_back(item);
            }
        }
        if (searchFilter_ == 5) {
            std::stable_sort(searchFilteredResults_.begin(), searchFilteredResults_.end(),
                             [&](const SearchResultItem& a, const SearchResultItem& b) {
                                 return computeItemRating(true, a.index) > computeItemRating(true, b.index);
                             });
        }
        if (resetCursor) {
            searchSelectedIdx_ = 0;
            searchScrollRow_ = 0;
        } else if (searchSelectedIdx_ >= static_cast<int>(searchFilteredResults_.size())) {
            searchSelectedIdx_ = std::max(0, static_cast<int>(searchFilteredResults_.size()) - 1);
        }
        clampSearchScroll();
    }

    void clampSearchScroll() {
        constexpr int cols = 5;
        constexpr int visRows = 2;
        if (searchFilteredResults_.empty()) {
            searchSelectedIdx_ = 0;
            searchScrollRow_ = 0;
            return;
        }
        if (searchSelectedIdx_ < 0) searchSelectedIdx_ = 0;
        if (searchSelectedIdx_ >= static_cast<int>(searchFilteredResults_.size())) {
            searchSelectedIdx_ = static_cast<int>(searchFilteredResults_.size()) - 1;
        }
        int curRow = searchSelectedIdx_ / cols;
        if (curRow < searchScrollRow_) searchScrollRow_ = curRow;
        if (curRow >= searchScrollRow_ + visRows) searchScrollRow_ = curRow - visRows + 1;
        if (searchScrollRow_ < 0) searchScrollRow_ = 0;
    }

    int visibleRecentChipsCount() {
        int cx = 240;
        int shown = 0;
        int maxChips = std::min(static_cast<int>(recentSearches_.size()), 6);
        for (int i = 0; i < maxChips; ++i) {
            if (cx > 950) break;
            int cw = std::clamp(text_.measureWidth(text_.small(), recentSearches_[i]) + 28, 64, 170);
            cx += cw + 10;
            ++shown;
        }
        return shown;
    }

    void executeGlobalSearch(const std::string& rawQuery, bool saveToRecent) {
        globalSearchQuery_ = hajin::trim(rawQuery);
        if (!globalSearchQuery_.empty() && saveToRecent) {
            hajin::addRecentSearch(recentSearches_, globalSearchQuery_);
        }
        searchFilter_ = 0;
        rebuildGlobalSearch(true);
        searchFocusZone_ = searchFilteredResults_.empty() ? 0 : 2;
        searchFocusTick_ = SDL_GetTicks();
    }

    void openGlobalSearchKeyboard() {
        std::string result;
        if (openSwitchKeyboard(tr("Buscar no HajinTV", "Search HajinTV"),
                               tr("Filmes, séries, animes, doramas e canais",
                                  "Movies, series, anime, dramas and channels"),
                               globalSearchQuery_,
                               result,
                               128)) {
            executeGlobalSearch(result, true);
            if (globalSearchQuery_.empty()) {
                setToast(tr("Busca limpa.", "Search cleared."));
            } else {
                setToast(std::string(tr("Busca: \"", "Search: \"")) + globalSearchQuery_ + "\" (" +
                         std::to_string(searchAllResults_.size()) + ")");
            }
        }
    }

    void openSearchResult(const SearchResultItem& item) {
        if (item.kind == SearchResultKind::Movie) {
            if (item.index < channels_.size()) {
                std::vector<size_t> q = {item.index};
                startPlayback(item.index, q, 0, -1, AppMode::Browser);
            }
        } else if (item.kind == SearchResultKind::Series) {
            if (item.index < allSeries_.size()) {
                openSeriesDetail(item.index);
            }
        } else if (item.kind == SearchResultKind::Channel) {
            if (item.index < channels_.size()) {
                openLiveChannelFromEvent(item.index);
            }
        } else if (item.kind == SearchResultKind::Event) {
            if (item.index < allEvents_.size()) {
                openLiveChannelFromEvent(allEvents_[item.index].channelIndex);
            }
        }
    }

    void toggleSearchResultFavorite(const SearchResultItem& item) {
        if (item.kind == SearchResultKind::Movie || item.kind == SearchResultKind::Channel) {
            if (item.index < channels_.size()) toggleFavoriteAt(item.index);
        } else if (item.kind == SearchResultKind::Series) {
            if (item.index < allSeries_.size()) toggleSeriesFavorite(allSeries_[item.index]);
        } else if (item.kind == SearchResultKind::Event) {
            if (item.index < allEvents_.size()) toggleFavoriteAt(allEvents_[item.index].channelIndex);
        }
    }

    bool channelMatchesTab(const hajin::Channel& ch, AppTab tab) const {
        switch (tab) {
            case AppTab::Live:      return ch.category == hajin::MediaCategory::Live;
            case AppTab::Favorites: return ch.isFavorite;
            case AppTab::Search:
            case AppTab::Catalog:
            case AppTab::Events:
            case AppTab::History:
            case AppTab::Lists:
            case AppTab::Visual:
            case AppTab::Feedback:
            case AppTab::Updates:
            case AppTab::WhatsNew:
            case AppTab::Account:
            case AppTab::About:     return false;
        }
        return false;
    }

    static std::string formatShortDate(int64_t unixSec) {
        if (unixSec <= 0) return "--/--";
        std::time_t tt = static_cast<std::time_t>(unixSec);
        struct std::tm lt{};
#ifdef _WIN32
        if (localtime_s(&lt, &tt) != 0) return "--/--";
#else
        if (!localtime_r(&tt, &lt)) return "--/--";
#endif
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%02d/%02d %02d:%02d",
                      lt.tm_mday, lt.tm_mon + 1, lt.tm_hour, lt.tm_min);
        return buf;
    }

    const char* feedbackRatingMood(int rating) const {
        switch (std::clamp(rating, 1, 5)) {
            case 1: return tr("Precisa melhorar muito", "Needs major work");
            case 2: return tr("Pode ficar melhor", "Could be better");
            case 3: return tr("Está bom!", "It's good!");
            case 4: return tr("Muito bom!", "Very good!");
            default: return tr("Excelente! Adorei!", "Excellent! Loved it!");
        }
    }

    static const char* feedbackKindKey(int idx) {
        static const char* keys[4] = {"good", "tip", "bug", "feature"};
        return keys[std::clamp(idx, 0, 3)];
    }

    const char* feedbackKindLabel(const std::string& key) const {
        if (key == "good")    return tr("Está ótimo!", "It's great!");
        if (key == "tip")     return tr("Dica de melhoria", "Improvement tip");
        if (key == "bug")     return tr("Reportar erro", "Report bug");
        if (key == "feature") return tr("Pedir recurso", "Feature request");
        return tr("Opinião", "Feedback");
    }

    const char* feedbackAreaLabel(int idx) const {
        switch (std::clamp(idx, 0, 4)) {
            case 0: return tr("Geral", "General");
            case 1: return "Player";
            case 2: return tr("Catálogo", "Catalog");
            case 3: return tr("Ao Vivo", "Live TV");
            default: return tr("Visual", "Theme");
        }
    }

    void clampFeedbackScroll() {
        constexpr int maxVisible = 3;
        int total = static_cast<int>(feedbacks_.size());
        if (total <= 0) {
            feedbackSelectedIdx_ = 0;
            feedbackScroll_ = 0;
            return;
        }
        feedbackSelectedIdx_ = std::clamp(feedbackSelectedIdx_, 0, total - 1);
        if (feedbackSelectedIdx_ < feedbackScroll_) feedbackScroll_ = feedbackSelectedIdx_;
        if (feedbackSelectedIdx_ >= feedbackScroll_ + maxVisible) {
            feedbackScroll_ = feedbackSelectedIdx_ - maxVisible + 1;
        }
        if (feedbackScroll_ < 0) feedbackScroll_ = 0;
    }

    void openFeedbackCommentKeyboard() {
        std::string result;
        if (openSwitchKeyboard(tr("Sua dica ou comentário sobre o HajinTV", "Your tip or comment about HajinTV"),
                               tr("Escreva elogios, ideias de melhoria ou erros encontrados...",
                                  "Write praise, improvement ideas or bugs found..."),
                               feedbackDraftMessage_,
                               result,
                               360)) {
            feedbackDraftMessage_ = result;
            feedbackFocusTick_ = SDL_GetTicks();
        }
    }

    void openFeedbackWebhookKeyboard() {
        std::string result;
        if (openSwitchKeyboard(tr("Webhook opcional (Discord / API)", "Optional Webhook (Discord / API)"),
                               tr("Cole o link do webhook para receber avaliações online (vazio = só local)",
                                  "Paste webhook URL to receive reviews online (empty = local only)"),
                               config_.feedbackWebhookUrl,
                               result,
                               512)) {
            config_.feedbackWebhookUrl = result;
            hajin::saveConfig(config_);
            setToast(result.empty()
                         ? tr("Webhook limpo — avaliações salvas apenas no cartão SD.",
                              "Webhook cleared — feedback saved locally on SD card.")
                         : tr("Webhook salvo! Próximas avaliações serão enviadas também online.",
                              "Webhook saved! Future reviews will also be sent online."),
                     2800);
        }
    }

    void submitCurrentFeedback() {
        if (loggedInUserIdx_ < 0 || loggedInUserIdx_ >= static_cast<int>(users_.size())) {
            openAuthModal(0);
            setToast(tr("Faça login ou cadastre-se para enviar feedback e melhorias!",
                        "Please sign in or register to submit feedback!"), 2800);
            return;
        }
        int daysLeft = 0;
        if (hajin::isUserBlockedFromComments(users_[loggedInUserIdx_], static_cast<int64_t>(std::time(nullptr)), daysLeft)) {
            if (users_[loggedInUserIdx_].commentBanned) {
                setToast(tr("Sua conta está banida de comentários/feedback (você pode continuar assistindo).",
                            "Your account is banned from comments/feedback (you can still watch)."), 3200);
            } else {
                setToast(std::string(tr("Suspenso dos comentários por ", "Muted from comments for ")) +
                             std::to_string(daysLeft) + tr(" dia(s) (você pode assistir normalmente).", " day(s) (watching allowed)."),
                         3200);
            }
            return;
        }
        std::string kindKey = feedbackKindKey(feedbackKindIdx_);
        std::string areaName = feedbackAreaLabel(feedbackAreaIdx_);
        std::string msg = hajin::trim(feedbackDraftMessage_);
        if (msg.empty()) {
            msg = feedbackRatingMood(feedbackRating_);
        }
        std::string badWord;
        if (hajin::detectProfanity(msg, badWord)) {
            hajin::SeriesComment flagged;
            flagged.id = nextCommentId_++;
            flagged.seriesKey = "[Feedback & Melhorias]";
            flagged.author = users_[loggedInUserIdx_].username;
            flagged.text = msg;
            flagged.flaggedProfanity = true;
            flagged.flaggedWord = badWord;
            flagged.pendingReview = true;
            flagged.createdAt = static_cast<int64_t>(std::time(nullptr));
            comments_.insert(comments_.begin(), std::move(flagged));
            hajin::saveSeriesComments(comments_);
            feedbackDraftMessage_.clear();
            setToast(tr("Palavrão detectado! Enviado para verificação do Administrador.",
                        "Profanity detected! Sent to Admin verification queue."), 3200);
            return;
        }
        msg = "[" + users_[loggedInUserIdx_].username + "] " + msg;

        bool hasWebhook = hajin::isHttpUrl(config_.feedbackWebhookUrl);
        hajin::addFeedbackEntry(feedbacks_, feedbackRating_, kindKey, areaName, msg, false);
        feedbackSelectedIdx_ = 0;
        feedbackScroll_ = 0;

        if (hasWebhook && !feedbacks_.empty()) {
            if (feedbackWorker_.joinable()) feedbackWorker_.join();
            std::string urlCopy = config_.feedbackWebhookUrl;
            std::string uaCopy = config_.defaultUserAgent;
            hajin::FeedbackEntry entryCopy = feedbacks_.front();
            feedbackWorker_ = std::thread([urlCopy, entryCopy, uaCopy]() {
                hajin::postFeedbackWebhook(urlCopy, entryCopy, uaCopy);
            });
        }

        int savedRating = feedbackRating_;
        feedbackDraftMessage_.clear();
        feedbackFocusTick_ = SDL_GetTicks();

        std::string toast = std::string(tr("Obrigado! Avaliação (", "Thank you! Review (")) +
                            std::to_string(savedRating) + "★) " +
                            (hasWebhook ? tr("salva e enviada!", "saved and sent!")
                                        : tr("salva no HajinTV!", "saved in HajinTV!"));
        setToast(toast, 3000);
    }

    void drawWrappedLines(TTF_Font* font,
                          const std::string& text,
                          int x,
                          int y,
                          int maxWidth,
                          int lineHeight,
                          int maxLines,
                          SDL_Color color) {
        if (!font || text.empty() || maxLines <= 0) return;
        std::string remaining = text;
        int curY = y;
        for (int line = 0; line < maxLines && !remaining.empty(); ++line) {
            if (line == maxLines - 1) {
                text_.draw(font, remaining, x, curY, color, maxWidth);
                break;
            }
            if (text_.measureWidth(font, remaining) <= maxWidth) {
                text_.draw(font, remaining, x, curY, color);
                break;
            }
            // Find best word split fitting inside maxWidth
            size_t bestCut = 0;
            size_t pos = 0;
            while (pos < remaining.size()) {
                size_t sp = remaining.find(' ', pos);
                size_t end = (sp == std::string::npos) ? remaining.size() : sp;
                if (text_.measureWidth(font, remaining.substr(0, end)) <= maxWidth) {
                    bestCut = end;
                    if (sp == std::string::npos) break;
                    pos = sp + 1;
                } else {
                    break;
                }
            }
            if (bestCut == 0) {
                // Single long word: hard cut safely on UTF-8 boundary
                bestCut = std::min<size_t>(remaining.size(), 36);
                while (bestCut > 1 && (static_cast<unsigned char>(remaining[bestCut]) & 0xC0) == 0x80) {
                    --bestCut;
                }
            }
            text_.draw(font, remaining.substr(0, bestCut), x, curY, color, maxWidth);
            size_t nextStart = bestCut;
            while (nextStart < remaining.size() && remaining[nextStart] == ' ') ++nextStart;
            remaining = remaining.substr(nextStart);
            curY += lineHeight;
        }
    }

    void rebuildLiveView(bool resetCursor) {
        std::string prevCat = (liveCatIdx_ >= 0 && liveCatIdx_ < static_cast<int>(liveCategories_.size()))
                                  ? liveCategories_[liveCatIdx_]
                                  : "";

        std::map<std::string, int> grpMap;
        for (const auto& ch : channels_) {
            if (ch.category != hajin::MediaCategory::Live) continue;
            grpMap[ch.group]++;
        }

        liveCategories_.clear();
        liveCategories_.push_back(tr("Todos", "All"));
        liveCategories_.push_back(tr("Favoritos", "Favorites"));
        for (const auto& kv : grpMap) {
            liveCategories_.push_back(kv.first);
        }

        if (resetCursor) {
            liveCatIdx_ = 0;
            liveCatScroll_ = 0;
        } else {
            liveCatIdx_ = 0;
            for (size_t i = 0; i < liveCategories_.size(); ++i) {
                if (liveCategories_[i] == prevCat) {
                    liveCatIdx_ = static_cast<int>(i);
                    break;
                }
            }
        }
        rebuildLiveFilteredChannels(resetCursor);
    }

    void rebuildLiveFilteredChannels(bool resetCursor) {
        liveFilteredIndices_.clear();
        std::string normQuery = hajin::normalizeSearch(searchQuery_);
        bool onlyFavs = (liveCatIdx_ == 1);
        std::string targetGrp = (liveCatIdx_ >= 2 && liveCatIdx_ < static_cast<int>(liveCategories_.size()))
                                    ? liveCategories_[liveCatIdx_]
                                    : "";

        for (size_t i = 0; i < channels_.size(); ++i) {
            const auto& ch = channels_[i];
            if (ch.category != hajin::MediaCategory::Live) continue;
            if (onlyFavs && !ch.isFavorite) continue;
            if (!targetGrp.empty() && ch.group != targetGrp) continue;
            if (!normQuery.empty() &&
                hajin::normalizeSearch(ch.title).find(normQuery) == std::string::npos &&
                hajin::normalizeSearch(ch.group).find(normQuery) == std::string::npos) {
                continue;
            }
            liveFilteredIndices_.push_back(i);
        }

        if (resetCursor) {
            liveSelectedIdx_ = 0;
            liveScroll_ = 0;
        } else if (liveSelectedIdx_ >= static_cast<int>(liveFilteredIndices_.size())) {
            liveSelectedIdx_ = std::max(0, static_cast<int>(liveFilteredIndices_.size()) - 1);
        }
        clampLiveScroll();
    }

    void clampLiveScroll() {
        constexpr int maxVisible = 9;
        if (liveSelectedIdx_ < liveScroll_) liveScroll_ = liveSelectedIdx_;
        if (liveSelectedIdx_ >= liveScroll_ + maxVisible) {
            liveScroll_ = liveSelectedIdx_ - maxVisible + 1;
        }
        if (liveScroll_ < 0) liveScroll_ = 0;
        if (liveCatIdx_ < liveCatScroll_) liveCatScroll_ = liveCatIdx_;
        if (liveCatIdx_ >= liveCatScroll_ + 3) liveCatScroll_ = liveCatIdx_ - 2;
        if (liveCatScroll_ < 0) liveCatScroll_ = 0;
    }

    void startLiveInlineChannel(int filteredPos, int sourceIndex) {
        if (filteredPos < 0 || filteredPos >= static_cast<int>(liveFilteredIndices_.size())) return;
        size_t chIdx = liveFilteredIndices_[filteredPos];
        const auto& ch = channels_[chIdx];

        liveSelectedIdx_ = filteredPos;
        clampLiveScroll();
        livePlayingChannelIdx_ = static_cast<int>(chIdx);
        liveInlinePlaying_ = true;
        playingChannelSnapshot_ = ch;
        liveHudUntil_ = SDL_GetTicks() + 4500;

        std::vector<std::string> allUrls;
        allUrls.push_back(ch.url);
        for (const auto& fb : ch.fallbackUrls) {
            if (!fb.empty() && fb != ch.url) allUrls.push_back(fb);
        }
        int totalSrc = static_cast<int>(allUrls.size());
        if (totalSrc <= 0) return;
        liveActiveSourceIdx_ = ((sourceIndex % totalSrc) + totalSrc) % totalSrc;
        liveTotalSources_ = totalSrc;

        std::string primary = allUrls[liveActiveSourceIdx_];
        std::vector<std::string> fallbacks;
        for (int i = 1; i < totalSrc; ++i) {
            fallbacks.push_back(allUrls[(liveActiveSourceIdx_ + i) % totalSrc]);
        }

        std::string effUa = !ch.userAgent.empty() ? ch.userAgent : config_.defaultUserAgent;
        std::string effRef = !ch.referer.empty() ? ch.referer : config_.defaultReferer;
        player_.open(primary, effUa, effRef, ch.title, ch.group, true, false, 0.0, fallbacks);
        hajin::upsertWatchHistory(history_, ch, 0.0, 0.0);
        rebuildHistoryLookup();
    }

    void rebuildView(bool resetSelection) {
        if (currentTab_ == AppTab::Search) {
            rebuildGlobalSearch(resetSelection);
            return;
        }
        if (currentTab_ == AppTab::Catalog) {
            rebuildCatalogSubList(resetSelection);
            return;
        }
        if (currentTab_ == AppTab::Events) {
            rebuildEventsView();
            return;
        }
        if (currentTab_ == AppTab::Live) {
            rebuildLiveView(resetSelection);
            return;
        }
        if (currentTab_ == AppTab::History) {
            rebuildFilteredHistory();
            return;
        }
        if (currentTab_ == AppTab::Favorites) {
            rebuildFavoritesView();
            return;
        }
        if (currentTab_ == AppTab::Lists || currentTab_ == AppTab::Visual ||
            currentTab_ == AppTab::Feedback || currentTab_ == AppTab::Updates ||
            currentTab_ == AppTab::WhatsNew) return;

        std::string prevGroup = (selectedGroupIdx_ >= 0 && selectedGroupIdx_ < static_cast<int>(groups_.size()))
                                    ? groups_[selectedGroupIdx_].first
                                    : "";
        std::string normQuery = hajin::normalizeSearch(searchQuery_);
        std::unordered_map<std::string, int> groupCounts;
        int totalMatching = 0;

        if ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series)) {
            for (const auto& sg : allSeries_) {
                if (!normQuery.empty()) {
                    if (hajin::normalizeSearch(sg.name).find(normQuery) == std::string::npos &&
                        hajin::normalizeSearch(sg.group).find(normQuery) == std::string::npos) {
                        continue;
                    }
                }
                ++totalMatching;
                groupCounts[sg.group]++;
            }
        } else {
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
        }

        groups_.clear();
        groups_.emplace_back(tr("Todos", "All"), totalMatching);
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
        filteredSeriesIndices_.clear();
        if (currentTab_ == AppTab::Lists || currentTab_ == AppTab::Visual ||
            currentTab_ == AppTab::Feedback || currentTab_ == AppTab::Updates ||
            currentTab_ == AppTab::WhatsNew) return;

        std::string selectedGroup = (selectedGroupIdx_ > 0 && selectedGroupIdx_ < static_cast<int>(groups_.size()))
                                        ? groups_[selectedGroupIdx_].first
                                        : "";
        std::string normQuery = hajin::normalizeSearch(searchQuery_);

        if ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series)) {
            for (size_t i = 0; i < allSeries_.size(); ++i) {
                const auto& sg = allSeries_[i];
                if (!selectedGroup.empty() && sg.group != selectedGroup) continue;
                if (!normQuery.empty()) {
                    if (hajin::normalizeSearch(sg.name).find(normQuery) == std::string::npos &&
                        hajin::normalizeSearch(sg.group).find(normQuery) == std::string::npos) {
                        continue;
                    }
                }
                filteredSeriesIndices_.push_back(i);
            }
            if (resetItemCursor) {
                selectedItemIdx_ = 0;
                itemScroll_ = 0;
            } else if (selectedItemIdx_ >= static_cast<int>(filteredSeriesIndices_.size())) {
                selectedItemIdx_ = std::max(0, static_cast<int>(filteredSeriesIndices_.size()) - 1);
            }
        } else {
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
        }
        clampScrolls();
    }

    int activeBrowserItemCount() const {
        if (currentTab_ == AppTab::Search) {
            return static_cast<int>(searchFilteredResults_.size());
        }
        if (currentTab_ == AppTab::Catalog) {
            return static_cast<int>(catalogSubItems_.size());
        }
        return static_cast<int>(filteredIndices_.size());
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

    void openSeriesDetail(size_t seriesIdx) {
        if (seriesIdx >= allSeries_.size()) return;
        if (allSeries_[seriesIdx].isRemoteSaimo && !allSeries_[seriesIdx].episodesLoaded) {
            startLoadingSeriesEpisodes(static_cast<int>(seriesIdx));
            return;
        }
        activeSeriesIdx_ = static_cast<int>(seriesIdx);
        selectedSeasonIdx_ = 0;
        selectedEpIdx_ = 0;
        epScroll_ = 0;

        // Auto-select the most recently watched episode of this series (Prime Video / Netflix style!)
        const auto& sg = allSeries_[seriesIdx];
        int64_t bestTime = -1;
        size_t bestChIdx = 0;
        bool foundRecent = false;
        for (size_t chIdx : sg.episodeIndices) {
            const auto* hist = findHistoryByUrl(channels_[chIdx].url);
            if (hist && hist->updatedAt > bestTime) {
                bestTime = hist->updatedAt;
                bestChIdx = chIdx;
                foundRecent = true;
            }
        }

        if (foundRecent) {
            int targetSeason = std::max(1, channels_[bestChIdx].season);
            for (size_t s = 0; s < sg.seasons.size(); ++s) {
                if (sg.seasons[s] == targetSeason) {
                    selectedSeasonIdx_ = static_cast<int>(s);
                    break;
                }
            }
        }

        rebuildSeasonEpisodes();

        if (foundRecent) {
            for (size_t i = 0; i < seasonEpisodeChannels_.size(); ++i) {
                if (seasonEpisodeChannels_[i] == bestChIdx) {
                    selectedEpIdx_ = static_cast<int>(i);
                    constexpr int visibleCards = 4;
                    if (selectedEpIdx_ >= visibleCards) epScroll_ = selectedEpIdx_ - visibleCards + 1;
                    break;
                }
            }
        }
        seriesEnterTick_ = SDL_GetTicks();
        epFocusTick_ = seriesEnterTick_;
        mode_ = AppMode::SeriesDetail;
    }

    void rebuildSeasonEpisodes() {
        seasonEpisodeChannels_.clear();
        if (activeSeriesIdx_ < 0 || activeSeriesIdx_ >= static_cast<int>(allSeries_.size())) return;
        const auto& sg = allSeries_[activeSeriesIdx_];
        if (sg.seasons.empty()) return;
        if (selectedSeasonIdx_ < 0) selectedSeasonIdx_ = 0;
        if (selectedSeasonIdx_ >= static_cast<int>(sg.seasons.size())) {
            selectedSeasonIdx_ = static_cast<int>(sg.seasons.size()) - 1;
        }
        int targetSeason = sg.seasons[selectedSeasonIdx_];
        for (size_t chIdx : sg.episodeIndices) {
            int s = std::max(1, channels_[chIdx].season);
            if (s == targetSeason) {
                seasonEpisodeChannels_.push_back(chIdx);
            }
        }
        if (selectedEpIdx_ >= static_cast<int>(seasonEpisodeChannels_.size())) {
            selectedEpIdx_ = std::max(0, static_cast<int>(seasonEpisodeChannels_.size()) - 1);
        }
        if (epScroll_ > selectedEpIdx_) epScroll_ = selectedEpIdx_;
    }

    bool isSeriesFavorite(const SeriesGroup& sg) const {
        if (favorites_.find(hajin::makeSeriesFavoriteKey(sg.name)) != favorites_.end()) return true;
        if (sg.isRemoteSaimo && !sg.saimoRef.name.empty() &&
            favorites_.find(hajin::makeSeriesFavoriteKey(sg.saimoRef.name)) != favorites_.end()) {
            return true;
        }
        return false;
    }

    void toggleSeriesFavorite(const SeriesGroup& sg) {
        std::string key = hajin::makeSeriesFavoriteKey(sg.name);
        std::string altKey = (sg.isRemoteSaimo && !sg.saimoRef.name.empty())
                                 ? hajin::makeSeriesFavoriteKey(sg.saimoRef.name)
                                 : "";
        bool wasFav = isSeriesFavorite(sg);
        if (wasFav) {
            favorites_.erase(key);
            if (!altKey.empty()) favorites_.erase(altKey);
            setToast(std::string(tr("Série removida dos Favoritos: ", "Series removed from Favorites: ")) + sg.name, 2400);
        } else {
            favorites_.insert(key);
            setToast(std::string(tr("Série adicionada aos Favoritos: ", "Series added to Favorites: ")) + sg.name, 2400);
        }
        hajin::saveFavorites(favorites_);
        rebuildFavoritesView();
    }

    void rebuildFavoritesView() {
        favoriteItems_.clear();
        favChannelCount_ = 0;
        favVodCount_ = 0;

        std::string normQuery = hajin::normalizeSearch(searchQuery_);

        // 1. Favorite Series (always first, like Prime Video / SaimoTV!)
        for (size_t i = 0; i < allSeries_.size(); ++i) {
            const auto& sg = allSeries_[i];
            if (!isSeriesFavorite(sg)) continue;
            ++favVodCount_;
            if (selectedFavFilter_ == 1) continue; // Only Live Channels
            if (!normQuery.empty() &&
                hajin::normalizeSearch(sg.name).find(normQuery) == std::string::npos &&
                hajin::normalizeSearch(sg.group).find(normQuery) == std::string::npos) {
                continue;
            }
            favoriteItems_.push_back(FavoriteItem{true, i});
        }

        // 2. Favorite Movies & Live Channels
        for (size_t i = 0; i < channels_.size(); ++i) {
            const auto& ch = channels_[i];
            if (!ch.isFavorite) continue;
            bool isLive = (ch.category == hajin::MediaCategory::Live);
            if (isLive) ++favChannelCount_;
            else ++favVodCount_;

            if (selectedFavFilter_ == 1 && !isLive) continue;
            if (selectedFavFilter_ == 2 && isLive) continue;
            if (!normQuery.empty() &&
                hajin::normalizeSearch(ch.title).find(normQuery) == std::string::npos &&
                hajin::normalizeSearch(ch.group).find(normQuery) == std::string::npos) {
                continue;
            }
            favoriteItems_.push_back(FavoriteItem{false, i});
        }

        if (selectedFavIdx_ >= static_cast<int>(favoriteItems_.size())) {
            selectedFavIdx_ = std::max(0, static_cast<int>(favoriteItems_.size()) - 1);
        }
        clampFavScroll();
    }

    void clampFavScroll() {
        constexpr int visiblePosters = 5;
        if (selectedFavIdx_ < favScroll_) favScroll_ = selectedFavIdx_;
        if (selectedFavIdx_ >= favScroll_ + visiblePosters) {
            favScroll_ = selectedFavIdx_ - visiblePosters + 1;
        }
        if (favScroll_ < 0) favScroll_ = 0;
    }

    void toggleFavoriteAt(size_t channelIndex) {
        if (channelIndex >= channels_.size()) return;
        auto& ch = channels_[channelIndex];
        ch.isFavorite = !ch.isFavorite;
        if (ch.isFavorite) {
            favorites_.insert(ch.url);
            setToast(std::string(tr("Adicionado aos Favoritos: ", "Added to Favorites: ")) + ch.title, 2200);
        } else {
            favorites_.erase(ch.url);
            setToast(std::string(tr("Removido dos Favoritos: ", "Removed from Favorites: ")) + ch.title, 2200);
        }
        hajin::saveFavorites(favorites_);
        recountCategories();
        rebuildFavoritesView();
    }

    void startPlayback(size_t channelIndex,
                       const std::vector<size_t>& queueList,
                       int queuePos,
                       int seriesGroupIdx,
                       AppMode returnMode,
                       bool restartFromZero = false) {
        if (channelIndex >= channels_.size()) return;
        startPlaybackWithChannel(channels_[channelIndex],
                                 static_cast<int>(channelIndex),
                                 queueList,
                                 queuePos,
                                 seriesGroupIdx,
                                 returnMode,
                                 restartFromZero);
    }

    void startPlaybackWithChannel(const hajin::Channel& ch,
                                  int channelIndex,
                                  const std::vector<size_t>& queueList,
                                  int queuePos,
                                  int seriesGroupIdx,
                                  AppMode returnMode,
                                  bool restartFromZero) {
        if (mode_ == AppMode::Player) {
            saveCurrentPlaybackProgress(false);
        }

        playingChannelSnapshot_ = ch;
        playingQueue_ = queueList;
        playingQueuePos_ = queuePos;
        playingChannelIdx_ = channelIndex;
        playerReturnMode_ = returnMode;
        playingSeriesIdx_ = seriesGroupIdx;

        // If playing a series episode from History/Favorites/Search, locate its SeriesGroup so the Prime Video drawer works!
        if (playingSeriesIdx_ < 0 && ch.category == hajin::MediaCategory::Series) {
            std::string targetKey = hajin::normalizeSearch(ch.seriesName.empty() ? ch.title : ch.seriesName);
            for (size_t i = 0; i < allSeries_.size(); ++i) {
                if (hajin::normalizeSearch(allSeries_[i].name) == targetKey) {
                    playingSeriesIdx_ = static_cast<int>(i);
                    break;
                }
            }
        }

        if (playingSeriesIdx_ >= 0 && playingSeriesIdx_ < static_cast<int>(allSeries_.size())) {
            activeSeriesIdx_ = playingSeriesIdx_;
            const auto& sg = allSeries_[playingSeriesIdx_];
            int epSeason = std::max(1, ch.season);
            selectedSeasonIdx_ = 0;
            for (size_t s = 0; s < sg.seasons.size(); ++s) {
                if (sg.seasons[s] == epSeason) {
                    selectedSeasonIdx_ = static_cast<int>(s);
                    break;
                }
            }
            rebuildSeasonEpisodes();
            for (size_t i = 0; i < seasonEpisodeChannels_.size(); ++i) {
                if (static_cast<int>(seasonEpisodeChannels_[i]) == channelIndex) {
                    playerEpCursor_ = static_cast<int>(i);
                    break;
                }
            }
            clampPlayerEpisodeScroll();
        }

        // Check saved watch history for auto-resume!
        double resumePos = 0.0;
        if (!restartFromZero && ch.category != hajin::MediaCategory::Live) {
            const auto* hist = findHistoryByUrl(ch.url);
            if (hist && !hist->completed && hist->positionSec > 5.0) {
                resumePos = hist->positionSec;
            }
        }

        std::string effUa = !ch.userAgent.empty() ? ch.userAgent : config_.defaultUserAgent;
        std::string effRef = !ch.referer.empty() ? ch.referer : config_.defaultReferer;
        bool isLiveHint = (ch.category == hajin::MediaCategory::Live);
        bool isSeriesHint = (ch.category == hajin::MediaCategory::Series);

        recapSkipped_ = (resumePos > 45.0);
        introSkipped_ = (resumePos > 130.0);
        endedHistorySaved_ = false;
        screenLocked_ = false;
        showLockHintUntil_ = 0;
        bHoldStart_ = 0;
        playerEpisodesOpen_ = false;
        focusedPlayerBtn_ = static_cast<int>(PlayerControlBtn::PlayPause);
        nextHistorySaveTick_ = SDL_GetTicks() + 10000;

        player_.open(ch.url, effUa, effRef, ch.title, ch.group, isLiveHint, isSeriesHint,
                     resumePos, ch.fallbackUrls);
        mode_ = AppMode::Player;
        showHudUntil_ = SDL_GetTicks() + 4500;

        if (resumePos > 5.0) {
            setToast(std::string(tr("Retomando de ", "Resuming from ")) + formatTimeSec(resumePos), 2400);
        }
    }

    void playFromHistoryIndex(size_t histIdx, bool restartFromZero) {
        if (histIdx >= history_.size()) return;
        const auto& e = history_[histIdx];

        // If present in currently loaded playlist, use the full Channel (preserving custom UA/Referer & queue)
        for (size_t i = 0; i < channels_.size(); ++i) {
            if (channels_[i].url == e.url) {
                std::vector<size_t> singleQueue = {i};
                startPlayback(i, singleQueue, 0, -1, AppMode::Browser, restartFromZero);
                return;
            }
        }

        // Otherwise play directly from saved WatchHistoryEntry metadata!
        hajin::Channel ch;
        ch.url = e.url;
        ch.title = e.title;
        ch.group = e.group;
        ch.seriesName = e.seriesName;
        ch.episodeTitle = e.title;
        ch.season = e.season;
        ch.episode = e.episode;
        ch.category = e.category;
        ch.isFavorite = (favorites_.find(ch.url) != favorites_.end());
        hajin::parseSeriesMetadata(ch);

        std::vector<size_t> emptyQueue;
        startPlaybackWithChannel(ch, -1, emptyQueue, -1, -1, AppMode::Browser, restartFromZero);
    }

    void playNextInQueue(int step) {
        if (playingSeriesIdx_ >= 0 && !seasonEpisodeChannels_.empty()) {
            int curPos = -1;
            for (size_t i = 0; i < seasonEpisodeChannels_.size(); ++i) {
                if (static_cast<int>(seasonEpisodeChannels_[i]) == playingChannelIdx_) {
                    curPos = static_cast<int>(i);
                    break;
                }
            }
            int nextPos = curPos + step;
            if (curPos >= 0 && nextPos >= 0 && nextPos < static_cast<int>(seasonEpisodeChannels_.size())) {
                startPlayback(seasonEpisodeChannels_[nextPos], seasonEpisodeChannels_, nextPos,
                              playingSeriesIdx_, playerReturnMode_);
                return;
            }
        }
        int nextPos = playingQueuePos_ + step;
        if (!playingQueue_.empty() && nextPos >= 0 && nextPos < static_cast<int>(playingQueue_.size())) {
            startPlayback(playingQueue_[nextPos], playingQueue_, nextPos,
                          playingSeriesIdx_, playerReturnMode_);
        }
    }

    void clampPlayerEpisodeScroll() {
        constexpr int visibleCards = 4;
        if (playerEpCursor_ < playerEpScroll_) playerEpScroll_ = playerEpCursor_;
        if (playerEpCursor_ >= playerEpScroll_ + visibleCards) {
            playerEpScroll_ = playerEpCursor_ - visibleCards + 1;
        }
        if (playerEpScroll_ < 0) playerEpScroll_ = 0;
    }

    void triggerSearchKeyboard() {
        if (currentTab_ == AppTab::Search) {
            openGlobalSearchKeyboard();
            return;
        }
        std::string result;
        if (openSwitchKeyboard(tr("Pesquisar no HajinTV", "Search HajinTV"),
                               tr("Digite o nome do filme, série, canal ou grupo (vazio para limpar)",
                                  "Type movie, series, channel or group name (empty to clear)"),
                               searchQuery_,
                               result,
                               128)) {
            searchQuery_ = result;
            if (!hajin::trim(searchQuery_).empty()) {
                hajin::addRecentSearch(recentSearches_, searchQuery_);
            }
            if (currentTab_ == AppTab::Lists || currentTab_ == AppTab::Visual ||
                currentTab_ == AppTab::Feedback || currentTab_ == AppTab::Updates ||
                currentTab_ == AppTab::WhatsNew) {
                currentTab_ = AppTab::Search;
                executeGlobalSearch(searchQuery_, false);
                return;
            }
            if (currentTab_ == AppTab::Catalog && !searchQuery_.empty() &&
                catalogSubView_ == CatalogSubView::Hub) {
                // Searching from Catalog Hub immediately shows all matching movies & series!
                rebuildCatalogSubList(true);
            } else {
                rebuildView(true);
            }
            focusPane_ = FocusPane::Items;
            if (searchQuery_.empty()) {
                setToast(tr("Pesquisa limpa.", "Search cleared."));
            } else {
                setToast(std::string(tr("Pesquisa: \"", "Search: \"")) + searchQuery_ + "\" (" +
                         std::to_string(activeBrowserItemCount()) + ")");
            }
        }
    }

    void executeListsAction(int actionIdx) {
        switch (actionIdx) {
            case 0: { // Edit Canais source URL
                std::string url;
                if (openSwitchKeyboard(tr("Endereço da Lista de Canais", "Channels Source URL"),
                                       tr("Cole qualquer link .m3u / .m3u8 ou portal (vazio desativa)",
                                          "Paste any .m3u / .m3u8 or portal URL (empty disables)"),
                                       config_.channelsSourceUrl,
                                       url,
                                       512)) {
                    config_.channelsSourceUrl = url;
                    hajin::saveConfig(config_);
                    setToast(url.empty()
                                 ? tr("Endereço de Canais limpo. Clique em Salvar e Carregar.",
                                      "Channels URL cleared. Click Save & Load.")
                                 : tr("Endereço de Canais atualizado. Clique em Salvar e Carregar.",
                                      "Channels URL updated. Click Save & Load."));
                }
                break;
            }
            case 1: { // Edit Filmes e séries source URL
                std::string url;
                if (openSwitchKeyboard(tr("Endereço de Filmes e Séries", "Movies & Series Source URL"),
                                       tr("Cole qualquer link .m3u / .m3u8 ou portal (vazio desativa)",
                                          "Paste any .m3u / .m3u8 or portal URL (empty disables)"),
                                       config_.vodSourceUrl,
                                       url,
                                       512)) {
                    config_.vodSourceUrl = url;
                    hajin::saveConfig(config_);
                    setToast(url.empty()
                                 ? tr("Endereço de Filmes e Séries limpo. Clique em Salvar e Carregar.",
                                      "Movies & Series URL cleared. Click Save & Load.")
                                 : tr("Endereço de Filmes e Séries atualizado. Clique em Salvar e Carregar.",
                                      "Movies & Series URL updated. Click Save & Load."));
                }
                break;
            }
            case 2: { // Save & Load Sources
                hajin::saveConfig(config_);
                if (config_.channelsSourceUrl.empty() && config_.vodSourceUrl.empty()) {
                    channels_.clear();
                    allSeries_.clear();
                    vodIndex_ = hajin::SaimoVodIndex{};
                    recountCategories();
                    setToast(tr("Configurações salvas (nenhum link ativo).",
                                "Settings saved (no active links)."));
                } else {
                    startLoadingConfiguredSources();
                }
                break;
            }
            case 3: { // Clear all source URLs cleanly
                config_.channelsSourceUrl.clear();
                config_.vodSourceUrl.clear();
                hajin::saveConfig(config_);
                setToast(tr("Links limpos! Digite qualquer endereço quando desejar.",
                            "Links cleared! Enter any URL whenever you want."));
                break;
            }
            case 4: { // Add custom M3U URL
                std::string url;
                if (!openSwitchKeyboard(tr("Adicionar Lista M3U por Link", "Add M3U Playlist URL"),
                                        tr("Digite o URL http:// ou https:// da lista M3U",
                                           "Enter the http:// or https:// M3U playlist URL"),
                                        "https://",
                                        url,
                                        512)) {
                    return;
                }
                if (!hajin::isHttpUrl(url)) {
                    setToast(tr("Link inválido. Use http:// ou https://",
                                "Invalid link. Use http:// or https://"), 3500);
                    return;
                }
                std::string name;
                std::string suggested = hajin::derivePlaylistName(url);
                if (!openSwitchKeyboard(tr("Nome da Lista", "Playlist Name"),
                                        tr("Opcional: nome para identificar esta lista",
                                           "Optional: display name for this playlist"),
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
            case 5: { // Refresh SD card files
                refreshAllPlaylists();
                setToast(std::string(tr("Pasta sdmc:/switch/HajinTV/ atualizada (",
                                        "Folder sdmc:/switch/HajinTV/ refreshed (")) +
                         std::to_string(localPlaylists_.size()) +
                         tr(" arquivos locais)", " local files)"));
                break;
            }
            case 6: { // Edit default User-Agent
                std::string ua;
                if (openSwitchKeyboard(tr("User-Agent Padrão", "Default User-Agent"),
                                       tr("Cabeçalho User-Agent enviado nas listas e streams (vazio = padrão)",
                                          "User-Agent header sent to playlists and streams (empty = default)"),
                                       config_.defaultUserAgent,
                                       ua,
                                       256)) {
                    config_.defaultUserAgent = ua.empty() ? hajin::DEFAULT_USER_AGENT : ua;
                    hajin::saveConfig(config_);
                    setToast(tr("User-Agent atualizado.", "User-Agent updated."));
                }
                break;
            }
            case 7: { // Edit default Referer
                std::string ref;
                if (openSwitchKeyboard(tr("Referer Padrão", "Default Referer"),
                                       tr("Cabeçalho Referer enviado nas listas e streams (vazio para limpar)",
                                          "Referer header sent to playlists and streams (empty to clear)"),
                                       config_.defaultReferer,
                                       ref,
                                       256)) {
                    config_.defaultReferer = ref;
                    hajin::saveConfig(config_);
                    setToast(ref.empty()
                                 ? tr("Referer padrão removido.", "Default Referer cleared.")
                                 : tr("Referer padrão atualizado.", "Default Referer updated."));
                }
                break;
            }
        }
    }

    void editSelectedPlaylistHeaders() {
        if (selectedListIdx_ < 0 || selectedListIdx_ >= static_cast<int>(playlists_.size())) return;
        auto& chosen = playlists_[selectedListIdx_];
        if (chosen.isLocal) {
            setToast(tr("Arquivos locais usam cabeçalhos do M3U ou os padrões globais.",
                        "Local files use M3U headers or global defaults."));
            return;
        }

        std::string ua = chosen.userAgent;
        if (openSwitchKeyboard(std::string(tr("User-Agent da Lista: ", "Playlist User-Agent: ")) + chosen.name,
                               tr("Deixe vazio para usar o User-Agent padrão",
                                  "Leave empty to use default User-Agent"),
                               ua, ua, 256)) {
            chosen.userAgent = ua;
        }
        std::string ref = chosen.referer;
        if (openSwitchKeyboard(std::string(tr("Referer da Lista: ", "Playlist Referer: ")) + chosen.name,
                               tr("Deixe vazio para usar o Referer padrão",
                                  "Leave empty to use default Referer"),
                               ref, ref, 256)) {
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
        setToast(std::string(tr("Cabeçalhos salvos para ", "Headers saved for ")) + chosen.name);
    }

    void deleteSelectedRemotePlaylist() {
        if (selectedListIdx_ < 0 || selectedListIdx_ >= static_cast<int>(playlists_.size())) return;
        const auto chosen = playlists_[selectedListIdx_];
        if (chosen.isLocal) {
            setToast(tr("Arquivos locais devem ser removidos diretamente do cartão SD.",
                        "Local files must be removed directly from the SD card."));
            return;
        }
        remotePlaylists_.erase(
            std::remove_if(remotePlaylists_.begin(), remotePlaylists_.end(),
                           [&](const hajin::PlaylistSource& p) { return p.location == chosen.location; }),
            remotePlaylists_.end());
        hajin::saveRemotePlaylists(remotePlaylists_);
        hajin::removeUrlFromLinksTxt(chosen.location);
        refreshAllPlaylists();
        if (playlists_.empty()) focusPane_ = FocusPane::Groups;
        setToast(std::string(tr("Lista removida: ", "Playlist removed: ")) + chosen.name);
    }

    void switchTab(AppTab newTab, bool pushHistory = true) {
        if (currentTab_ == newTab) return;
        // Track real NX-Mod-Manager navigation back-stack when entering dedicated sub-pages
        if (pushHistory && topIconIndexForTab(newTab) < 0) {
            if (tabBackStack_.empty() || tabBackStack_.back() != currentTab_) {
                tabBackStack_.push_back(currentTab_);
                if (tabBackStack_.size() > 8) tabBackStack_.erase(tabBackStack_.begin());
            }
        } else if (topIconIndexForTab(newTab) >= 0) {
            tabBackStack_.clear();
        }
        // Stop live inline background playback & release ~6 MB video RAM/VRAM when leaving the Live tab
        if (currentTab_ == AppTab::Live && liveInlinePlaying_) {
            saveCurrentPlaybackProgress(false);
            player_.stop();
            player_.releaseBuffers();
            liveInlinePlaying_ = false;
            liveFullscreen_ = false;
            liveSidebarOpen_ = true;
        }
        tabSlideDir_ = (static_cast<int>(newTab) > static_cast<int>(currentTab_)) ? 1 : -1;
        currentTab_ = newTab;
        tabAnimStartTick_ = SDL_GetTicks();
        seriesFocusTick_ = tabAnimStartTick_;
        if (currentTab_ == AppTab::Search) {
            rebuildGlobalSearch(false);
            searchFocusTick_ = tabAnimStartTick_;
            if (globalSearchQuery_.empty()) searchFocusZone_ = 0;
        } else if (currentTab_ == AppTab::Catalog) {
            if (catalogStatsDirty_) rebuildCatalogStatsAndTrending();
            catalogFocusTick_ = tabAnimStartTick_;
        } else if (currentTab_ == AppTab::Lists) {
            focusPane_ = FocusPane::Groups;
            selectedListAction_ = 0;
        } else if (currentTab_ == AppTab::Visual) {
            focusPane_ = FocusPane::Groups;
            visualFocus_ = VisualFocus::ColorWheel;
        } else if (currentTab_ == AppTab::Feedback) {
            feedbackPane_ = 0;
            feedbackFocusTick_ = tabAnimStartTick_;
            clampFeedbackScroll();
        } else if (currentTab_ == AppTab::Updates) {
            if (updatePhase_ == UpdatePhase::Idle) startUpdateCheck(false);
        } else if (currentTab_ == AppTab::WhatsNew) {
            if (whatsNewSelectedIdx_ >= static_cast<int>(releaseHistory_.size())) {
                whatsNewSelectedIdx_ = 0;
                whatsNewScroll_ = 0;
            }
        } else if (currentTab_ == AppTab::History) {
            rebuildFilteredHistory();
            focusPane_ = filteredHistoryIndices_.empty() ? FocusPane::Groups : FocusPane::Items;
        } else if (currentTab_ == AppTab::Favorites) {
            rebuildFavoritesView();
            favFocusTick_ = tabAnimStartTick_;
        } else if (currentTab_ == AppTab::Events) {
            rebuildEventsView();
            eventsFocusTick_ = tabAnimStartTick_;
        } else if (currentTab_ == AppTab::Live) {
            liveSidebarOpen_ = true;
            liveFullscreen_ = false;
            rebuildLiveView(false);
            if (!liveFilteredIndices_.empty() && !liveInlinePlaying_) {
                startLiveInlineChannel(liveSelectedIdx_, 0);
            }
        } else {
            rebuildView(true);
            focusPane_ = (activeBrowserItemCount() == 0) ? FocusPane::Groups : FocusPane::Items;
        }
    }

    static constexpr int NUM_TOP_ICONS = 5;
    static AppTab topIconTab(int iconIdx) {
        static constexpr AppTab tabs[NUM_TOP_ICONS] = {
            AppTab::Catalog,
            AppTab::Live,
            AppTab::Events,
            AppTab::Favorites,
            AppTab::Search
        };
        return tabs[std::clamp(iconIdx, 0, NUM_TOP_ICONS - 1)];
    }

    static int topIconIndexForTab(AppTab tab) {
        for (int i = 0; i < NUM_TOP_ICONS; ++i) {
            if (topIconTab(i) == tab) return i;
        }
        return -1;
    }

    void popTabBack() {
        if (!tabBackStack_.empty()) {
            AppTab prev = tabBackStack_.back();
            tabBackStack_.pop_back();
            switchTab(prev, false);
        } else {
            switchTab(AppTab::Catalog, false);
        }
    }

    void triggerNavEdgeShake(int dir, Uint32 now) {
        navShakeDir_ = (dir >= 0) ? 1 : -1;
        navShakeStartTick_ = now;
    }

    // =========================================================================
    // Exact TOM-BadEN/NX-Mod-Manager Nested ContextMenu Engine for HajinTV!
    // Supports: Root Menu -> Nested Submenus, ON/OFF Switches, Radio Selectors,
    // Live Value Badges, Description HintCard & Bubblegum Spring Physics!
    // =========================================================================
    void openContextMenu(Uint32 now, MenuPageId startPage = MenuPageId::Root) {
        menuOpen_ = true;
        menuFocusTick_ = now;
        menuStack_.clear();
        MenuStackEntry root;
        root.page = startPage;
        root.selectedIdx = 0;
        root.scrollOffset = 0;
        menuStack_.push_back(root);
        menuSelectedIdx_ = 0;
    }

    void closeContextMenu() {
        menuOpen_ = false;
    }

    MenuPageId activeMenuPage() const {
        return menuStack_.empty() ? MenuPageId::Root : menuStack_.back().page;
    }

    int& activeMenuSelectedIdx() {
        if (menuStack_.empty()) menuStack_.push_back(MenuStackEntry{MenuPageId::Root, 0, 0});
        return menuStack_.back().selectedIdx;
    }

    int& activeMenuScrollOffset() {
        if (menuStack_.empty()) menuStack_.push_back(MenuStackEntry{MenuPageId::Root, 0, 0});
        return menuStack_.back().scrollOffset;
    }

    void pushMenuSubmenu(MenuPageId sub, Uint32 now) {
        menuStack_.push_back(MenuStackEntry{sub, 0, 0});
        menuSelectedIdx_ = 0;
        menuFocusTick_ = now;
    }

    void popMenuLevel(Uint32 now) {
        if (menuStack_.size() > 1) {
            menuStack_.pop_back();
            menuSelectedIdx_ = menuStack_.back().selectedIdx;
            menuFocusTick_ = now;
        } else {
            closeContextMenu();
        }
    }

    std::string menuPageTitle(MenuPageId page) const {
        switch (page) {
            case MenuPageId::Root:             return tr("Menu", "Menu");
            case MenuPageId::ManageLists:      return tr("Gerenciar Listas", "Manage Sources");
            case MenuPageId::SortCatalog:      return tr("Ordenação & Catálogo", "Sort & Catalog");
            case MenuPageId::AccountCommunity: return tr("Conta & Comunidade", "Account & Admin");
            case MenuPageId::BasicSettings:    return tr("Configurações Básicas", "Basic Settings");
            case MenuPageId::ThemePicker:      return tr("Cor do Tema", "Theme Style");
            case MenuPageId::LayoutPicker:     return tr("Layout do Catálogo", "Catalog Layout");
            case MenuPageId::LangPicker:       return tr("Idioma", "Language");
            case MenuPageId::AdvancedSettings: return tr("Configurações Avançadas", "Advanced Settings");
            case MenuPageId::Utilities:        return tr("Utilitários", "Utilities");
        }
        return "Menu";
    }

    std::string menuPageGlyph(MenuPageId page) const {
        switch (page) {
            case MenuPageId::Root:             return "≡";
            case MenuPageId::ManageLists:      return "CF";
            case MenuPageId::SortCatalog:      return "⇅";
            case MenuPageId::AccountCommunity: return "🛡";
            case MenuPageId::BasicSettings:    return "⚙";
            case MenuPageId::ThemePicker:      return "🎨";
            case MenuPageId::LayoutPicker:     return "⊞";
            case MenuPageId::LangPicker:       return "🌐";
            case MenuPageId::AdvancedSettings: return "⚡";
            case MenuPageId::Utilities:        return "🧰";
        }
        return "≡";
    }

    std::vector<ContextMenuRow> buildMenuRows(MenuPageId page) const {
        std::vector<ContextMenuRow> rows;
        const auto& curTheme = THEME_PRESETS[std::clamp(config_.themePreset, 0, NUM_THEME_PRESETS - 1)];
        const auto& curLayout = UI_LAYOUTS[std::clamp(config_.uiLayout, 0, NUM_UI_LAYOUTS - 1)];

        if (page == MenuPageId::Root) {
            rows.push_back({101, MenuRowKind::Submenu, "CF",
                tr("Gerenciar Listas & Fontes", "Manage Sources & Lists"),
                tr("Configure links de Canais, Filmes e Séries:\n• Adicionar links M3U / Portal / Cartão SD\n• Recarregar catálogo e canais\n• Ir direto para Ao Vivo e Eventos",
                   "Manage Channels, Movies & Series links:\n• Add M3U / Portal / SD Card sources\n• Reload catalog and channels\n• Jump to Live TV and Events"),
                ">", false, true, MenuPageId::ManageLists});

            rows.push_back({102, MenuRowKind::Submenu, "⇅",
                tr("Ordenação & Catálogo", "Sort & Catalog"),
                tr("Escolha como ordenar e filtrar filmes e séries:\n• Ordenar por Recentes / Padrão\n• Ordenar por Título (A–Z)\n• Ordenar por Melhores (Ranking ★)\n• Abrir Busca Global e Favoritos",
                   "Choose how to sort and browse movies & series:\n• Sort by Recent / Default\n• Sort by Title (A-Z)\n• Sort by Top Rated (Ranking ★)\n• Open Global Search & Favorites"),
                config_.catalogSortMode == 1 ? "A–Z" : (config_.catalogSortMode == 2 ? "★ Top" : tr("Padrão", "Default")),
                false, true, MenuPageId::SortCatalog});

            std::string userBadge = (loggedInUserIdx_ >= 0 && loggedInUserIdx_ < static_cast<int>(users_.size()))
                ? ("@" + users_[loggedInUserIdx_].username)
                : tr("Entrar", "Sign In");
            rows.push_back({103, MenuRowKind::Submenu, "🛡",
                tr("Conta, Feedback & Admin", "Account, Feedback & Admin"),
                tr("Comunidade, comentários e moderação:\n• Login / Cadastro para comentar séries\n• Enviar melhorias e feedback\n• Painel Exclusivo de Administrador",
                   "Community, comments and moderation:\n• Sign In / Sign Up to comment on series\n• Send improvements and feedback\n• Exclusive Administrator Panel"),
                userBadge, false, true, MenuPageId::AccountCommunity});

            rows.push_back({104, MenuRowKind::Submenu, "⚙",
                tr("Configurações Básicas", "Basic Settings"),
                tr("Ajuste aparência, cores e estilo do app:\n• 13 Temas (Neumórfico 3D, Veltrium Silk, Matcha Aris...)\n• 10 Layouts do Catálogo (incl. Veltrium Glass)\n• Cantos dos cards e Idioma",
                   "Adjust appearance, colors and app style:\n• 13 Themes (3D Neumorphic, Veltrium Silk, Matcha Aris...)\n• 10 Catalog Layouts (incl. Veltrium Glass)\n• Card corners and Language"),
                ">", false, true, MenuPageId::BasicSettings});

            rows.push_back({105, MenuRowKind::Submenu, "⚡",
                tr("Configurações Avançadas", "Advanced Settings"),
                tr("Desempenho, telemetria Switch e efeitos:\n• Monitor de FPS e Memória (RAM)\n• Efeito Chiclete (Elástico)\n• Personagens Live-Anime 60 FPS\n• Cartão de Dicas e Tela de Abertura",
                   "Performance, Switch telemetry and effects:\n• FPS & Memory (RAM) Monitor\n• Bubblegum Elastic Effects\n• 60 FPS Live-Anime Characters\n• Menu Hint Card & Splash Screen"),
                ">", false, true, MenuPageId::AdvancedSettings});

            rows.push_back({106, MenuRowKind::Submenu, "🧰",
                tr("Utilitários", "Utilities"),
                tr("Ferramentas rápidas para gerenciar dados locais:\n• Histórico Assistido (Onde Parei)\n• Procurar Atualizações OTA\n• Reparar Cache de Capas\n• Restaurar Configurações Padrão",
                   "Quick utilities for local data management:\n• Watch History (Continue Watching)\n• Check OTA Updates\n• Repair Cover Cache\n• Reset Default Settings"),
                ">", false, true, MenuPageId::Utilities});

            rows.push_back({107, MenuRowKind::Action, "v",
                tr("Versões Anteriores", "Version History"),
                tr("Veja o histórico completo de versões do HajinTV,\nnovidades adicionadas, correções e instale\natualizações OTA direto pelo GitHub.",
                   "View complete HajinTV version history,\nchangelogs, fixes and install OTA\nupdates directly from GitHub."),
                updatePhase_ == UpdatePhase::UpdateAvailable ? tr("NOVO!", "NEW!") : ">",
                false, true, MenuPageId::Root});

            rows.push_back({108, MenuRowKind::Action, "i",
                tr("Sobre o HajinTV", "About HajinTV"),
                tr("Guia completo do aplicativo e ajuda rápida:\n• Introdução e Início Rápido\n• Como adicionar links e listas M3U\n• Comentários, Spoilers e Perguntas Frequentes",
                   "Complete app guide and quick help:\n• Introduction & Quick Start\n• How to add M3U & Portal links\n• Comments, Spoilers & FAQ"),
                ">", false, true, MenuPageId::Root});
        } else if (page == MenuPageId::ManageLists) {
            rows.push_back({201, MenuRowKind::Action, "CF",
                tr("Configurar Links (Canais / Filmes)", "Configure Sources (Live / VOD)"),
                tr("Abre a tela dedicada Configurar Listas para colar\nseu link de Canais, Filmes/Séries (.m3u, .m3u8,\nportal .txt/.json) ou escolher lista no Cartão SD.",
                   "Open the dedicated Manage Sources screen to paste\nLive TV or Movie/Series links or pick an SD list."),
                ">", false, true, MenuPageId::Root});
            rows.push_back({202, MenuRowKind::Action, "↻",
                tr("Recarregar Listas Agora", "Reload Sources Now"),
                tr("Atualiza imediatamente os canais, filmes e séries\na partir das fontes salvas em Configurar Listas.",
                   "Immediately reloads channels, movies and series\nfrom your saved sources."),
                std::to_string(channels_.size()), false, true, MenuPageId::Root});
            rows.push_back({203, MenuRowKind::Action, "TV",
                tr("Ir para Canais Ao Vivo", "Open Live TV"),
                tr("Abre o player de Canais Ao Vivo com guia EPG\ne troca rápida de canais.",
                   "Open the Live TV player with EPG guide\nand quick channel zapping."),
                ">", false, true, MenuPageId::Root});
            rows.push_back({204, MenuRowKind::Action, "EV",
                tr("Ir para Eventos & Esportes", "Open Events & Sports"),
                tr("Mostra os jogos e eventos ao vivo detectados\nnas suas listas de canais.",
                   "Show live sports and events detected\nin your channel playlists."),
                ">", false, true, MenuPageId::Root});
            rows.push_back({205, MenuRowKind::Action, "✕",
                tr("Limpar Links Salvos", "Clear Saved Links"),
                tr("Deixa os campos de Link de Canais e Link de\nFilmes/Séries novamente 100% em branco.",
                   "Clears both Channels and Movies/Series source\nURLs back to blank."),
                tr("Limpar", "Clear"), false, false, MenuPageId::Root});
        } else if (page == MenuPageId::SortCatalog) {
            rows.push_back({301, MenuRowKind::Radio, "★",
                tr("Ordenar: Padrão / Recentes", "Sort: Default / Recent"),
                tr("Exibe os filmes e séries na ordem original\ne destaques mais recentes do catálogo.",
                   "Displays movies and series in default\nand most recent catalog order."),
                "", config_.catalogSortMode == 0, true, MenuPageId::Root});
            rows.push_back({302, MenuRowKind::Radio, "AZ",
                tr("Ordenar: Título (A–Z)", "Sort: Title (A-Z)"),
                tr("Organiza séries e filmes em ordem alfabética\npara localizar títulos rapidamente.",
                   "Sorts series and movies alphabetically\nto locate titles quickly."),
                "", config_.catalogSortMode == 1, true, MenuPageId::Root});
            rows.push_back({303, MenuRowKind::Radio, "🏆",
                tr("Ordenar: Melhores (Ranking ★)", "Sort: Top Rated (Ranking ★)"),
                tr("Coloca as séries e filmes mais bem avaliados\ne favoritados no topo do catálogo.",
                   "Brings highest rated and favorited series\nand movies to the top of the catalog."),
                "", config_.catalogSortMode == 2, true, MenuPageId::Root});
            rows.push_back({304, MenuRowKind::Action, "🔍",
                tr("Abrir Busca Global", "Open Global Search"),
                tr("Pesquise instantaneamente em Filmes, Séries,\nCanais, Eventos e Ranking de Melhores Séries.",
                   "Instantly search Movies, Series, Live TV,\nEvents and Top Ranked Series."),
                "[-]", false, true, MenuPageId::Root});
            rows.push_back({305, MenuRowKind::Action, "♥",
                tr("Meus Favoritos", "My Favorites"),
                tr("Acesse rapidamente todas as séries, filmes\ne canais que você marcou com favorito.",
                   "Quickly access all series, movies and\nchannels you have favorited."),
                std::to_string(favorites_.size()), false, true, MenuPageId::Root});
        } else if (page == MenuPageId::AccountCommunity) {
            std::string accStatus = (loggedInUserIdx_ >= 0 && loggedInUserIdx_ < static_cast<int>(users_.size()))
                ? ("@" + users_[loggedInUserIdx_].username)
                : tr("Visitante", "Guest");
            rows.push_back({401, MenuRowKind::Action, "👤",
                tr("Minha Conta / Login", "My Account / Sign In"),
                tr("Entre ou crie sua conta para comentar em séries,\nmarcar trechos com ||spoiler|| e enviar feedback.",
                   "Sign in or register to post series comments,\nuse ||spoiler|| tags and submit feedback."),
                accStatus, false, true, MenuPageId::Root});
            rows.push_back({402, MenuRowKind::Action, "★",
                tr("Melhorias & Feedback", "Improvements & Feedback"),
                tr("Avalie o HajinTV de 1 a 5 estrelas e envie\nsugestões de melhorias ou relatos de bugs.",
                   "Rate HajinTV from 1 to 5 stars and send\nimprovement ideas or bug reports."),
                ">", false, true, MenuPageId::Root});
            rows.push_back({403, MenuRowKind::Action, "🛡",
                tr("Painel Administrador", "Administrator Panel"),
                tr("Acesso exclusivo do administrador: fila de revisão\nde palavrões e denúncias, tags, avisos, suspensão\npor dias e banimento de comentários.",
                   "Exclusive admin moderation queue: profanity &\nreports review, tags, warnings, timed mute\nand comment bans."),
                "Admin", false, true, MenuPageId::Root});
        } else if (page == MenuPageId::BasicSettings) {
            rows.push_back({501, MenuRowKind::Action, "🎨",
                tr("Tema & Cores Completo (HSV)", "Full Theme & Color Wheel"),
                tr("Abre a tela completa Tema & Cores com roda HSV,\npré-visualização ao vivo e todos os controles.",
                   "Opens the full Theme & Colors screen with\nHSV color wheel and live preview."),
                ">", false, true, MenuPageId::Root});
            rows.push_back({502, MenuRowKind::Submenu, "◐",
                tr("Cor do Tema (13 Estilos)", "Theme Style (13 Presets)"),
                tr("Troque o tema do app na hora sem reiniciar:\nNeumórfico 3D, Veltrium Silk Glass, Matcha Aris,\nPreto OLED, Futurista 3D, Switch Branco e mais!",
                   "Switch app theme instantly without restarting:\n3D Neumorphic, Veltrium Silk Glass, Matcha Aris,\nOLED Black, Futuristic 3D, Switch White & more!"),
                isEn() ? curTheme.nameEn : curTheme.namePt, false, true, MenuPageId::ThemePicker});
            rows.push_back({503, MenuRowKind::Submenu, "⊞",
                tr("Layout do Catálogo (10 Artes)", "Catalog Layout (10 Styles)"),
                tr("Escolha entre 10 layouts visuais exclusivos:\nVeltrium Silk Glass, Vitrine 3D, Vision AnimeHub,\nSpatial Cinema, Lâminas Anime Slash e mais!",
                   "Choose from 10 bespoke visual layouts:\nVeltrium Silk Glass, 3D Showcase, Vision AnimeHub,\nSpatial Cinema, Anime Slash Blades and more!"),
                isEn() ? curLayout.nameEn : curLayout.namePt, false, true, MenuPageId::LayoutPicker});
            const char* cornerLblPt[3] = {"Suave", "Arredondado", "Ultra"};
            const char* cornerLblEn[3] = {"Subtle", "Rounded", "Ultra"};
            rows.push_back({504, MenuRowKind::Action, "▢",
                tr("Cantos dos Cards", "Card Corners"),
                tr("Alterna o arredondamento das bordas dos cards,\ncápsulas e botões entre Suave, Arredondado e Ultra.",
                   "Cycles card and capsule corner roundness\nbetween Subtle, Rounded and Ultra."),
                isEn() ? cornerLblEn[std::clamp(config_.cornerStyle, 0, 2)] : cornerLblPt[std::clamp(config_.cornerStyle, 0, 2)],
                false, true, MenuPageId::Root});
            rows.push_back({505, MenuRowKind::Submenu, "🌐",
                tr("Idioma", "Language"),
                tr("Altere o idioma da interface do aplicativo\nentre Português (BR) e English em tempo real.",
                   "Change interface language between\nPortuguese (BR) and English live."),
                isEn() ? "English" : "Português (BR)", false, true, MenuPageId::LangPicker});
        } else if (page == MenuPageId::ThemePicker) {
            for (int i = 0; i < NUM_THEME_PRESETS; ++i) {
                const auto& pr = THEME_PRESETS[i];
                rows.push_back({600 + i, MenuRowKind::Radio, pr.isLight ? "☀" : "☾",
                    isEn() ? pr.nameEn : pr.namePt,
                    std::string(isEn() ? pr.subEn : pr.subPt) +
                        tr("\n• Aplicação instantânea a 60 FPS\n• Salvo automaticamente no cartão SD",
                           "\n• Instant 60 FPS live apply\n• Automatically saved to SD card"),
                    "", config_.themePreset == i, true, MenuPageId::Root});
            }
        } else if (page == MenuPageId::LayoutPicker) {
            for (int i = 0; i < NUM_UI_LAYOUTS; ++i) {
                const auto& ly = UI_LAYOUTS[i];
                rows.push_back({700 + i, MenuRowKind::Radio, "⊞",
                    isEn() ? ly.nameEn : ly.namePt,
                    std::string(isEn() ? ly.subEn : ly.subPt) +
                        tr("\n• Arte exclusiva Nano Banana no romfs/\n• Totalmente navegável com Joy-Con e Touch",
                           "\n• Bespoke Nano Banana art in romfs/\n• Full Joy-Con and Touchscreen support"),
                    "", config_.uiLayout == i, true, MenuPageId::Root});
            }
        } else if (page == MenuPageId::LangPicker) {
            rows.push_back({750, MenuRowKind::Radio, "BR",
                "Português (BR)",
                tr("Usar interface completa em Português do Brasil.", "Use Brazilian Portuguese interface."),
                "", !isEn(), true, MenuPageId::Root});
            rows.push_back({751, MenuRowKind::Radio, "EN",
                "English",
                tr("Usar interface completa em Inglês.", "Use full English interface."),
                "", isEn(), true, MenuPageId::Root});
        } else if (page == MenuPageId::AdvancedSettings) {
            rows.push_back({801, MenuRowKind::Switch, "FP",
                tr("Monitor de FPS", "FPS Monitor"),
                tr("Exibe a taxa de quadros real (FPS:60) na\ncápsula de status do topo direito.",
                   "Shows real-time framerate (FPS:60) inside\nthe top-right status capsule."),
                "", config_.showFps, true, MenuPageId::Root});
            rows.push_back({802, MenuRowKind::Switch, "RM",
                tr("Monitor de Memória (RAM)", "Memory Monitor (RAM)"),
                tr("Exibe o uso real de memória RAM do Switch (MB)\nna cápsula de status do topo direito.",
                   "Shows live Nintendo Switch RAM usage (MB)\ninside the top-right status capsule."),
                "", config_.showMem, true, MenuPageId::Root});
            rows.push_back({803, MenuRowKind::Switch, "🫧",
                tr("Efeito Chiclete (Elástico)", "Bubblegum Elastic Effects"),
                tr("Ativa física elástica de mola chiclete no Menu (X),\nnos cards da Vitrine 3D e no foco dos botões.",
                   "Enables elastic spring-damper bubblegum physics\non the Menu (X), 3D Showcase and button focus."),
                "", config_.effectsMode == 3, true, MenuPageId::Root});
            rows.push_back({804, MenuRowKind::Switch, "✨",
                tr("Personagens Live-Anime 60 FPS", "60 FPS Live-Anime Characters"),
                tr("Mantém respiração suave, piscar natural dos olhos\ne balanço de cabelo em todos os personagens.",
                   "Enables smooth breathing, eye blinking and gentle\nhair sway on all anime characters."),
                "", config_.liveAnimeEnabled, true, MenuPageId::Root});
            rows.push_back({805, MenuRowKind::Switch, "💬",
                tr("Cartão de Dicas no Menu", "Menu Description Card"),
                tr("Exibe o cartão explicativo flutuante à esquerda\ndo Menu (X) igual ao NX-Mod-Manager.",
                   "Shows the floating description hint card to the\nleft of the Menu (X) just like NX-Mod-Manager."),
                "", config_.showMenuHintCard, true, MenuPageId::Root});
            const char* focPt[3] = {"Pulso", "Limpa", "3D"};
            const char* focEn[3] = {"Pulse", "Clean", "3D"};
            rows.push_back({806, MenuRowKind::Action, "◎",
                tr("Brilho de Foco", "Focus Glow Style"),
                tr("Altera o estilo do destaque ao navegar com\nJoy-Con entre Pulso Switch, Borda Limpa e Sombra 3D.",
                   "Changes Joy-Con focus highlight between\nSwitch Pulse, Clean Border and 3D Shadow."),
                isEn() ? focEn[std::clamp(config_.focusStyle, 0, 2)] : focPt[std::clamp(config_.focusStyle, 0, 2)],
                false, true, MenuPageId::Root});
            rows.push_back({807, MenuRowKind::Action, "★",
                tr("Tela de Abertura (Welcome)", "Splash Screen (Welcome)"),
                tr("Alterna entre a abertura Neumórfica Clean (#0) e\nas 9 aberturas Anime Nano Banana (#1 a #9).",
                   "Cycles between Clean Neumorphic Splash (#0)\nand 9 Nano Banana Anime Splashes (#1 to #9)."),
                "#" + std::to_string(std::clamp(config_.splashStyle, 0, 9)), false, true, MenuPageId::Root});
        } else if (page == MenuPageId::Utilities) {
            rows.push_back({901, MenuRowKind::Action, "H",
                tr("Ver Histórico Assistido", "View Watch History"),
                tr("Abre sua lista completa de filmes e séries\njá assistidos e exatamente onde você parou.",
                   "Opens your full list of watched movies and\nseries with exact resume timestamps."),
                std::to_string(history_.size()), false, true, MenuPageId::Root});
            rows.push_back({902, MenuRowKind::Action, "⬆",
                tr("Procurar Atualização (OTA)", "Check for Updates (OTA)"),
                tr("Verifica agora se há uma nova versão do\nHajinTV.nro publicada no GitHub Releases.",
                   "Checks GitHub Releases now for a newer\nHajinTV.nro update."),
                updatePhase_ == UpdatePhase::UpdateAvailable ? tr("Disponível", "Available") : "v5.0.0",
                false, true, MenuPageId::Root});
            rows.push_back({903, MenuRowKind::Action, "🖼",
                tr("Limpar Cache de Capas", "Clear Cover Cache"),
                tr("Libera a memória de miniaturas e recarrega capas\nde filmes e séries limpas sob demanda.",
                   "Frees thumbnail memory and reloads fresh movie\nand series posters on demand."),
                tr("Reparar", "Repair"), false, true, MenuPageId::Root});
            rows.push_back({904, MenuRowKind::Action, "🗑",
                tr("Limpar Histórico Assistido", "Clear Watch History"),
                tr("Remove todos os itens salvos na faixa 'Onde Parei'\ne no histórico local do Switch.",
                   "Clears all saved items from Continue Watching\nand local watch history."),
                tr("Limpar", "Clear"), false, false, MenuPageId::Root});
            rows.push_back({905, MenuRowKind::Action, "↺",
                tr("Restaurar Padrões do App", "Reset App Defaults"),
                tr("Restaura Tema Neumórfico 3D, Efeito Chiclete,\nLive-Anime 60 FPS e todas as opções padrão.",
                   "Restores 3D Neumorphic Theme, Bubblegum Effects,\n60 FPS Live-Anime and default settings."),
                tr("Padrão", "Reset"), false, false, MenuPageId::Root});
        }
        return rows;
    }

    void executeContextMenuRow(const ContextMenuRow& row, Uint32 now) {
        if (row.kind == MenuRowKind::Submenu) {
            pushMenuSubmenu(row.targetSubmenu, now);
            return;
        }
        // Theme Picker (600..611) — stays open & applies live!
        if (row.id >= 600 && row.id < 600 + NUM_THEME_PRESETS) {
            setThemePreset(row.id - 600);
            return;
        }
        // Layout Picker (700..708) — stays open & applies live!
        if (row.id >= 700 && row.id < 700 + NUM_UI_LAYOUTS) {
            setUiLayout(row.id - 700);
            return;
        }
        switch (row.id) {
            // Root direct actions
            case 107:
                closeContextMenu();
                switchTab(AppTab::WhatsNew);
                break;
            case 108:
                closeContextMenu();
                switchTab(AppTab::About);
                break;
            // Manage Lists
            case 201:
                closeContextMenu();
                switchTab(AppTab::Lists);
                break;
            case 202:
                closeContextMenu();
                refreshAllPlaylists();
                if (!config_.channelsSourceUrl.empty() || !config_.vodSourceUrl.empty()) {
                    startLoadingConfiguredSources();
                } else {
                    setToast(tr("Nenhum link salvo. Abra Configurar Listas para colar seu link!",
                                "No saved links. Open Manage Sources to paste your link!"), 2600);
                }
                break;
            case 203:
                closeContextMenu();
                switchTab(AppTab::Live);
                break;
            case 204:
                closeContextMenu();
                switchTab(AppTab::Events);
                break;
            case 205:
                config_.channelsSourceUrl.clear();
                config_.vodSourceUrl.clear();
                hajin::saveConfig(config_);
                setToast(tr("Links limpos! Os campos agora estão em branco.", "Links cleared! Fields are now blank."), 2200);
                break;
            // Sort & Catalog
            case 301:
            case 302:
            case 303:
                config_.catalogSortMode = row.id - 301;
                hajin::saveConfig(config_);
                if (config_.catalogSortMode == 1) {
                    std::sort(allSeries_.begin(), allSeries_.end(), [](const SeriesGroup& a, const SeriesGroup& b) {
                        return hajin::toLowerAscii(a.name) < hajin::toLowerAscii(b.name);
                    });
                } else if (config_.catalogSortMode == 2) {
                    std::sort(allSeries_.begin(), allSeries_.end(), [](const SeriesGroup& a, const SeriesGroup& b) {
                        return a.baseRating > b.baseRating;
                    });
                }
                catalogStatsDirty_ = true;
                rebuildCatalogStatsAndTrending();
                setToast(config_.catalogSortMode == 1 ? tr("Ordenação: Título (A–Z)", "Sort: Title (A-Z)")
                       : (config_.catalogSortMode == 2 ? tr("Ordenação: Melhores (Ranking ★)", "Sort: Top Rated (Ranking ★)")
                                                       : tr("Ordenação: Padrão / Recentes", "Sort: Default / Recent")), 2000);
                break;
            case 304:
                closeContextMenu();
                switchTab(AppTab::Search);
                break;
            case 305:
                closeContextMenu();
                switchTab(AppTab::Favorites);
                break;
            // Account & Community
            case 401:
                closeContextMenu();
                switchTab(AppTab::Account);
                break;
            case 402:
                closeContextMenu();
                switchTab(AppTab::Feedback);
                break;
            case 403:
                closeContextMenu();
                switchTab(AppTab::Account);
                if (loggedInUserIdx_ < 0 || loggedInUserIdx_ >= static_cast<int>(users_.size()) ||
                    !users_[loggedInUserIdx_].isAdmin) {
                    openAuthModal(2);
                }
                break;
            // Basic Settings
            case 501:
                closeContextMenu();
                switchTab(AppTab::Visual);
                break;
            case 504:
                setCornerStyle((config_.cornerStyle + 1) % 3);
                break;
            // Language Picker
            case 750:
                config_.language = "pt-BR";
                hajin::saveConfig(config_);
                text_.clearCache();
                setToast("Idioma alterado para Português (BR)!", 2000);
                break;
            case 751:
                config_.language = "en";
                hajin::saveConfig(config_);
                text_.clearCache();
                setToast("Language switched to English!", 2000);
                break;
            // Advanced Settings Switches & Cycles
            case 801:
                config_.showFps = !config_.showFps;
                hajin::saveConfig(config_);
                setToast(config_.showFps ? tr("Monitor de FPS: Ligado", "FPS Monitor: On")
                                         : tr("Monitor de FPS: Desligado", "FPS Monitor: Off"), 1800);
                break;
            case 802:
                config_.showMem = !config_.showMem;
                if (config_.showMem) pollSwitchMemory();
                hajin::saveConfig(config_);
                setToast(config_.showMem ? tr("Monitor de Memória (RAM): Ligado", "Memory Monitor (RAM): On")
                                         : tr("Monitor de Memória (RAM): Desligado", "Memory Monitor (RAM): Off"), 1800);
                break;
            case 803:
                setEffectsMode(config_.effectsMode == 3 ? 1 : 3);
                break;
            case 804:
                config_.liveAnimeEnabled = !config_.liveAnimeEnabled;
                g_liveAnimeEnabled = config_.liveAnimeEnabled;
                hajin::saveConfig(config_);
                setToast(config_.liveAnimeEnabled ? tr("Live-Anime 60 FPS: Ligado", "60 FPS Live-Anime: On")
                                                  : tr("Live-Anime 60 FPS: Desligado", "60 FPS Live-Anime: Off"), 1800);
                break;
            case 805:
                config_.showMenuHintCard = !config_.showMenuHintCard;
                hajin::saveConfig(config_);
                setToast(config_.showMenuHintCard ? tr("Cartão de Dicas: Ligado", "Hint Card: On")
                                                  : tr("Cartão de Dicas: Desligado", "Hint Card: Off"), 1800);
                break;
            case 806:
                setFocusStyle((config_.focusStyle + 1) % 3);
                break;
            case 807:
                config_.splashStyle = (config_.splashStyle + 1) % 10;
                hajin::saveConfig(config_);
                setToast(std::string(tr("Tela de Abertura: #", "Splash Screen: #")) + std::to_string(config_.splashStyle), 1800);
                break;
            // Utilities
            case 901:
                closeContextMenu();
                switchTab(AppTab::History);
                break;
            case 902:
                closeContextMenu();
                switchTab(AppTab::WhatsNew);
                if (updatePhase_ != UpdatePhase::Checking && updatePhase_ != UpdatePhase::Downloading) {
                    startUpdateCheck(true);
                }
                break;
            case 903:
                text_.clearCache();
                releaseLayoutAssets();
                if (config_.uiLayout > 0) ensureLayoutAssetsLoaded();
                setToast(tr("Cache de interface e capas atualizado!", "UI & cover cache refreshed!"), 2200);
                break;
            case 904:
                history_.clear();
                hajin::saveWatchHistory(history_);
                rebuildHistoryLookup();
                setToast(tr("Histórico assistido limpo com sucesso!", "Watch history cleared!"), 2200);
                break;
            case 905:
                resetDesignDefaults();
                break;
            default:
                break;
        }
    }

    // =========================================================================
    // Community Accounts, Series Comments, Partial ||Spoiler|| & Admin Moderation
    // =========================================================================
    void openAuthModal(int mode) {
        authModalOpen_ = true;
        authMode_ = std::clamp(mode, 0, 2); // 0=Login, 1=Cadastro, 2=Login Admin
        authRow_ = 0;
        if (authMode_ == 2) {
            authUserDraft_ = hajin::DEFAULT_ADMIN_USER;
            authPassDraft_.clear();
        } else if (authUserDraft_.empty()) {
            authUserDraft_ = displaySwitchUsername();
        }
    }

    void executeAuthSubmit() {
        std::string u = hajin::trim(authUserDraft_);
        std::string p = authPassDraft_;
        if (u.empty() || p.empty()) {
            setToast(tr("Preencha usuário e senha!", "Enter username and password!"), 2400);
            return;
        }
        std::string ph = hajin::hashAccountPassword(p);
        if (authMode_ == 1) {
            for (const auto& acc : users_) {
                if (hajin::toLowerAscii(acc.username) == hajin::toLowerAscii(u)) {
                    setToast(tr("Este nome de usuário já existe! Faça Login.", "Username already exists! Sign in."), 2600);
                    return;
                }
            }
            hajin::UserAccount nu;
            nu.username = u;
            nu.passwordHash = ph;
            nu.email = hajin::trim(authEmailDraft_);
            nu.isAdmin = false;
            nu.createdAt = static_cast<int64_t>(std::time(nullptr));
            users_.push_back(std::move(nu));
            hajin::saveUserAccounts(users_);
            loggedInUserIdx_ = static_cast<int>(users_.size()) - 1;
            authModalOpen_ = false;
            authPassDraft_.clear();
            setToast(std::string(tr("Conta criada! Bem-vindo, ", "Account created! Welcome, ")) + u + "!", 2600);
            return;
        }
        for (size_t i = 0; i < users_.size(); ++i) {
            if (hajin::toLowerAscii(users_[i].username) == hajin::toLowerAscii(u) &&
                users_[i].passwordHash == ph) {
                if (authMode_ == 2 && !users_[i].isAdmin) {
                    setToast(tr("Acesso negado: esta conta não é Administrador!", "Access denied: not an Admin account!"), 2800);
                    return;
                }
                loggedInUserIdx_ = static_cast<int>(i);
                authModalOpen_ = false;
                authPassDraft_.clear();
                if (users_[i].isAdmin) {
                    switchTab(AppTab::Account);
                    setToast(tr("🛡 Login de Administrador autorizado!", "🛡 Administrator login authorized!"), 2600);
                } else {
                    setToast(std::string(tr("Login efetuado: ", "Signed in as: ")) + users_[i].username, 2400);
                }
                return;
            }
        }
        setToast(tr("Usuário ou senha incorretos!", "Invalid username or password!"), 2600);
    }

    void handleAuthModalInput(u64 kDown, u64 kDir) {
        if (kDown & HidNpadButton_B) {
            authModalOpen_ = false;
            return;
        }
        if (kDown & HidNpadButton_ZL) { authMode_ = (authMode_ + 2) % 3; authRow_ = 0; return; }
        if (kDown & HidNpadButton_ZR) { authMode_ = (authMode_ + 1) % 3; authRow_ = 0; return; }
        int maxRow = (authMode_ == 1) ? 3 : 2; // 0=User, 1=Pass, (2=Email if signup), last=Submit
        if (kDir & HidNpadButton_AnyUp) authRow_ = (authRow_ + maxRow) % (maxRow + 1);
        else if (kDir & HidNpadButton_AnyDown) authRow_ = (authRow_ + 1) % (maxRow + 1);
        if (kDown & HidNpadButton_A) {
            if (authRow_ == 0) {
                std::string res;
                if (openSwitchKeyboard(tr("Nome de Usuário", "Username"), tr("Digite seu usuário", "Type username"), authUserDraft_, res, 32)) {
                    authUserDraft_ = hajin::trim(res);
                }
            } else if (authRow_ == 1) {
                std::string res;
                if (openSwitchKeyboard(tr("Senha", "Password"), tr("Digite sua senha", "Type password"), authPassDraft_, res, 32)) {
                    authPassDraft_ = res;
                }
            } else if (authMode_ == 1 && authRow_ == 2) {
                std::string res;
                if (openSwitchKeyboard(tr("E-mail (opcional)", "Email (optional)"), tr("Digite seu e-mail", "Type email"), authEmailDraft_, res, 64)) {
                    authEmailDraft_ = hajin::trim(res);
                }
            } else {
                executeAuthSubmit();
            }
        }
    }

    void handleSpoilerConfirmInput(u64 kDown) {
        if (kDown & HidNpadButton_A) {
            revealedSpoilers_.insert(spoilerConfirmCommentId_);
            spoilerConfirmCommentId_ = 0;
            setToast(tr("Spoiler revelado.", "Spoiler revealed."), 1800);
        } else if (kDown & HidNpadButton_B) {
            spoilerConfirmCommentId_ = 0;
            setToast(tr("Spoiler mantido oculto.", "Spoiler kept hidden."), 1600);
        }
    }

    void tryAddSeriesComment(const std::string& seriesKey) {
        if (loggedInUserIdx_ < 0 || loggedInUserIdx_ >= static_cast<int>(users_.size())) {
            openAuthModal(0);
            setToast(tr("Faça login ou crie sua conta para comentar nas séries!",
                        "Sign in or register to post series comments!"), 2600);
            return;
        }
        int daysLeft = 0;
        if (hajin::isUserBlockedFromComments(users_[loggedInUserIdx_], static_cast<int64_t>(std::time(nullptr)), daysLeft)) {
            if (users_[loggedInUserIdx_].commentBanned) {
                setToast(tr("Você foi banido dos comentários pelo Admin (pode assistir normalmente).",
                            "You are banned from comments by Admin (watching is still allowed)."), 3200);
            } else {
                setToast(std::string(tr("Penalidade ativa: sem acesso aos comentários por ", "Penalty active: muted for ")) +
                             std::to_string(daysLeft) + tr(" dia(s). Você pode continuar assistindo!", " day(s). You can still watch!"),
                         3200);
            }
            return;
        }
        std::string txt;
        if (!openSwitchKeyboard(tr("Novo Comentário (use ||trecho|| p/ Spoiler parcial)", "New Comment (use ||part|| for partial Spoiler)"),
                                tr("Dica: envolva apenas o spoiler com ||texto|| para embaçar só aquela parte!",
                                   "Tip: wrap only the spoiler part with ||text|| to blur just that part!"),
                                "", txt, 240)) {
            return;
        }
        txt = hajin::trim(txt);
        if (txt.empty()) return;

        hajin::SeriesComment c;
        c.id = nextCommentId_++;
        c.seriesKey = seriesKey;
        c.author = users_[loggedInUserIdx_].username;
        c.text = txt;
        c.createdAt = static_cast<int64_t>(std::time(nullptr));
        std::string badWord;
        if (hajin::detectProfanity(txt, badWord)) {
            c.flaggedProfanity = true;
            c.flaggedWord = badWord;
            c.pendingReview = true;
            comments_.insert(comments_.begin(), std::move(c));
            hajin::saveSeriesComments(comments_);
            setToast(tr("⚠ Palavrão detectado! Comentário enviado para verificação do Administrador.",
                        "⚠ Profanity detected! Sent to Admin verification queue."), 3400);
            return;
        }
        comments_.insert(comments_.begin(), std::move(c));
        hajin::saveSeriesComments(comments_);
        setToast(tr("✓ Comentário publicado na série!", "✓ Comment posted!"), 2200);
    }

    void reportCommentAsSpoiler(int64_t cid) {
        for (auto& c : comments_) {
            if (c.id == cid) {
                c.wholeSpoiler = true;
                c.spoilerReports++;
                c.pendingReview = true;
                if (c.reportReason.empty()) c.reportReason = "Denúncia de Spoiler";
                revealedSpoilers_.erase(cid);
                hajin::saveSeriesComments(comments_);
                setToast(tr("🙈 Denunciado como Spoiler! O texto foi embaçado e enviado ao Admin.",
                            "🙈 Reported as Spoiler! Text blurred and sent to Admin."), 2800);
                return;
            }
        }
    }

    void reportCommentForAbuse(int64_t cid) {
        for (auto& c : comments_) {
            if (c.id == cid) {
                c.abuseReports++;
                c.pendingReview = true;
                c.reportReason = "Denúncia de conteúdo impróprio";
                hajin::saveSeriesComments(comments_);
                setToast(tr("🚩 Comentário denunciado! Enviado para o sistema de verificação do Admin.",
                            "🚩 Comment reported! Sent to Admin verification queue."), 2800);
                return;
            }
        }
    }

    const hajin::UserAccount* findAccountByName(const std::string& name) const {
        for (const auto& u : users_) {
            if (hajin::toLowerAscii(u.username) == hajin::toLowerAscii(name)) return &u;
        }
        return nullptr;
    }

    void handleAccountAdminInput(u64 kDown, u64 kDir) {
        if (loggedInUserIdx_ < 0 || loggedInUserIdx_ >= static_cast<int>(users_.size())) {
            if (kDown & HidNpadButton_A) openAuthModal(0);
            else if (kDown & HidNpadButton_Y) openAuthModal(1);
            else if (kDown & HidNpadButton_Minus) openAuthModal(2);
            return;
        }
        auto& me = users_[loggedInUserIdx_];
        if (!me.isAdmin) {
            if (kDown & HidNpadButton_Y) {
                loggedInUserIdx_ = -1;
                setToast(tr("Você saiu da sua conta.", "Signed out."), 2000);
            } else if (kDown & HidNpadButton_Minus) {
                openAuthModal(2);
            }
            return;
        }
        // EXCLUSIVE ADMIN MODERATION PANEL INPUT
        if ((kDown & HidNpadButton_ZL) || (kDown & HidNpadButton_ZR)) {
            adminTab_ = (adminTab_ == 0) ? 1 : 0;
            adminSelectedIdx_ = 0;
            return;
        }
        if (adminTab_ == 0) {
            int cnt = static_cast<int>(comments_.size());
            if (cnt > 0) {
                if (kDir & HidNpadButton_AnyUp) adminSelectedIdx_ = (adminSelectedIdx_ + cnt - 1) % cnt;
                else if (kDir & HidNpadButton_AnyDown) adminSelectedIdx_ = (adminSelectedIdx_ + 1) % cnt;
                adminSelectedIdx_ = std::clamp(adminSelectedIdx_, 0, cnt - 1);
                auto& cm = comments_[adminSelectedIdx_];
                if (kDown & HidNpadButton_A) {
                    cm.pendingReview = false;
                    cm.flaggedProfanity = false;
                    hajin::saveSeriesComments(comments_);
                    setToast(tr("✓ Comentário aprovado e liberado!", "✓ Comment approved!"), 2000);
                } else if (kDown & HidNpadButton_Y) {
                    cm.wholeSpoiler = !cm.wholeSpoiler;
                    hajin::saveSeriesComments(comments_);
                    setToast(cm.wholeSpoiler ? tr("🙈 Marcado como Spoiler!", "🙈 Marked as Spoiler!")
                                             : tr("Spoiler removido.", "Spoiler cleared."), 2000);
                } else if (kDown & HidNpadButton_X) {
                    static const char* kTags[4] = {"Fixado 📌", "Destaque ★", "Verificado ✓", ""};
                    int nextT = 0;
                    for (int t = 0; t < 4; ++t) if (cm.tag == kTags[t]) { nextT = (t + 1) % 4; break; }
                    cm.tag = kTags[nextT];
                    hajin::saveSeriesComments(comments_);
                    setToast(cm.tag.empty() ? tr("Tag removida.", "Tag cleared.")
                                            : (std::string(tr("Tag aplicada: ", "Tag set: ")) + cm.tag), 2000);
                } else if (kDown & HidNpadButton_Minus) {
                    comments_.erase(comments_.begin() + adminSelectedIdx_);
                    if (adminSelectedIdx_ >= static_cast<int>(comments_.size())) adminSelectedIdx_ = std::max(0, static_cast<int>(comments_.size()) - 1);
                    hajin::saveSeriesComments(comments_);
                    setToast(tr("🗑 Comentário excluído pelo Admin.", "🗑 Comment deleted by Admin."), 2000);
                }
            }
        } else {
            int cnt = static_cast<int>(users_.size());
            if (cnt > 0) {
                if (kDir & HidNpadButton_AnyUp) adminSelectedIdx_ = (adminSelectedIdx_ + cnt - 1) % cnt;
                else if (kDir & HidNpadButton_AnyDown) adminSelectedIdx_ = (adminSelectedIdx_ + 1) % cnt;
                adminSelectedIdx_ = std::clamp(adminSelectedIdx_, 0, cnt - 1);
                auto& u = users_[adminSelectedIdx_];
                if (kDown & HidNpadButton_A && !u.isAdmin) {
                    static constexpr int kDays[5] = {1, 3, 7, 15, 30};
                    adminPenaltyStep_ = (adminPenaltyStep_ + 1) % 5;
                    int d = kDays[adminPenaltyStep_];
                    u.muteUntilUnix = static_cast<int64_t>(std::time(nullptr)) + static_cast<int64_t>(d) * 86400;
                    hajin::saveUserAccounts(users_);
                    setToast(u.username + tr(" suspenso dos comentários por ", " muted from comments for ") +
                             std::to_string(d) + tr(" dia(s) (só assiste).", " day(s) (watch only)."), 2800);
                } else if (kDown & HidNpadButton_Y && !u.isAdmin) {
                    u.commentBanned = !u.commentBanned;
                    if (!u.commentBanned) u.muteUntilUnix = 0;
                    hajin::saveUserAccounts(users_);
                    setToast(u.commentBanned ? (u.username + tr(" BANIDO dos comentários (apenas assiste)!", " BANNED from comments (watch only)!"))
                                             : (u.username + tr(" desbanido dos comentários!", " unbanned!")), 2800);
                } else if (kDown & HidNpadButton_X) {
                    static const char* kUTags[5] = {"VIP ★", "Verificado ✓", "Apoiador", "Aviso ⚠", ""};
                    int nextT = 0;
                    for (int t = 0; t < 5; ++t) if (u.tag == kUTags[t]) { nextT = (t + 1) % 5; break; }
                    u.tag = kUTags[nextT];
                    hajin::saveUserAccounts(users_);
                    setToast(u.tag.empty() ? tr("Tag do usuário removida.", "User tag cleared.")
                                           : (std::string(tr("Tag no usuário: ", "User tag: ")) + u.tag), 2000);
                } else if (kDown & HidNpadButton_Minus) {
                    std::string warn;
                    if (openSwitchKeyboard(tr("Enviar Aviso ao Usuário", "Send User Warning"),
                                           tr("Digite a mensagem de aviso para ", "Type warning for ") + u.username,
                                           u.warningMsg, warn, 140)) {
                        u.warningMsg = hajin::trim(warn);
                        hajin::saveUserAccounts(users_);
                        setToast(tr("⚠ Aviso salvo no perfil do usuário!", "⚠ Warning saved to user profile!"), 2400);
                    }
                }
            }
        }
    }

    static std::string formatBytesReadable(int64_t bytes) {
        char buf[48];
        if (bytes < 1024) {
            std::snprintf(buf, sizeof(buf), "%lld B", static_cast<long long>(bytes));
        } else if (bytes < 1024 * 1024) {
            std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
        } else {
            std::snprintf(buf, sizeof(buf), "%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
        }
        return std::string(buf);
    }

    static std::string formatEtaHMS(int sec) {
        if (sec < 0) return "--:--:--";
        int h = sec / 3600;
        int m = (sec % 3600) / 60;
        int s = sec % 60;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", h, m, s);
        return std::string(buf);
    }

    void startUpdateCheck(bool manual) {
        if (updateWorker_.active.load()) return;
        updateWorker_.cancelAndJoin();
        updateWorker_.active.store(true);
        updateWorker_.done.store(false);
        updateWorker_.cancel.store(false);
        updateWorker_.isDownloadJob = false;
        updateWorker_.manualCheck = manual;
        updatePhase_ = UpdatePhase::Checking;
        updateErrorMsg_.clear();

        std::string ua = config_.defaultUserAgent;
        updateWorker_.worker = std::thread([this, ua]() {
            std::string raw, err;
            hajin::UpdateManifest mf;
            bool ok = hajin::fetchUrlToString(hajin::UPDATE_MANIFEST_URL, ua, "", raw, err, &updateWorker_.cancel);
            if (ok) {
                if (!hajin::parseUpdateManifestJson(raw, mf)) {
                    ok = false;
                    err = "Manifesto de atualização inválido.";
                }
            }
            {
                std::lock_guard<std::mutex> lk(updateWorker_.mtx);
                updateWorker_.ok = ok;
                updateWorker_.error = std::move(err);
                updateWorker_.manifest = std::move(mf);
            }
            updateWorker_.done.store(true);
            updateWorker_.active.store(false);
        });
    }

    void startUpdateDownload() {
        if (updateWorker_.active.load()) return;
        if (latestManifest_.downloadUrl.empty()) {
            updateErrorMsg_ = tr("Link de download da atualização indisponível.", "Update download link unavailable.");
            updatePhase_ = UpdatePhase::Error;
            return;
        }
        // Stop playback & free video buffers before downloading so Switch RAM stays low
        if (mode_ == AppMode::Player || liveInlinePlaying_) {
            saveCurrentPlaybackProgress(false);
            player_.stop();
            player_.releaseBuffers();
            liveInlinePlaying_ = false;
        }
        updateWorker_.cancelAndJoin();
        updateWorker_.active.store(true);
        updateWorker_.done.store(false);
        updateWorker_.cancel.store(false);
        updateWorker_.isDownloadJob = true;
        updatePhase_ = UpdatePhase::Downloading;
        updateModalOpen_ = true;
        updateErrorMsg_.clear();

        std::string url = latestManifest_.downloadUrl;
        std::string ua = config_.defaultUserAgent;
        std::string targetNro = selfNroPath_;
        std::string tmpNro = targetNro + ".tmp";

        updateWorker_.worker = std::thread([this, url, ua, targetNro, tmpNro]() {
            std::string err;
            bool ok = hajin::downloadFileWithProgress(
                url, tmpNro, ua, updateWorker_.dlProgress, &updateWorker_.cancel, err);
            if (ok) {
                ok = hajin::installDownloadedNro(tmpNro, targetNro, err);
            }
            {
                std::lock_guard<std::mutex> lk(updateWorker_.mtx);
                updateWorker_.ok = ok;
                updateWorker_.error = std::move(err);
            }
            updateWorker_.done.store(true);
            updateWorker_.active.store(false);
        });
    }

    void pollUpdateWorker(Uint32 /*now*/) {
        if (!updateWorker_.done.load()) return;
        if (updateWorker_.worker.joinable()) updateWorker_.worker.join();
        updateWorker_.done.store(false);

        bool isDl = updateWorker_.isDownloadJob;
        bool manual = updateWorker_.manualCheck;
        bool ok = false;
        std::string err;
        hajin::UpdateManifest mf;
        {
            std::lock_guard<std::mutex> lk(updateWorker_.mtx);
            ok = updateWorker_.ok;
            err = updateWorker_.error;
            mf = updateWorker_.manifest;
        }

        if (!isDl) {
            lastUpdateCheckTime_ = formatClockHHMM(static_cast<int64_t>(std::time(nullptr)));
            if (!ok) {
                updateErrorMsg_ = err;
                updatePhase_ = UpdatePhase::Error;
                if (manual) {
                    setToast(tr("Sem conexão para verificar atualizações.", "No connection to check updates."), 2600);
                }
                return;
            }
            latestManifest_ = mf;
            if (!mf.releases.empty()) {
                releaseHistory_ = mf.releases;
                if (whatsNewSelectedIdx_ >= static_cast<int>(releaseHistory_.size())) {
                    whatsNewSelectedIdx_ = 0;
                    whatsNewScroll_ = 0;
                }
            }
            if (hajin::compareSemVer(mf.latestVersion, hajin::APP_CURRENT_VERSION) > 0) {
                updatePhase_ = UpdatePhase::UpdateAvailable;
                updateMandatory_ = mf.required;
                updateModalOpen_ = true;
                updateModalBtn_ = 1; // Focus "Atualizar" by default
                updateModalScroll_ = 0;
                splashActive_ = false;
            } else {
                updatePhase_ = UpdatePhase::UpToDate;
                updateMandatory_ = false;
                if (manual) {
                    setToast(std::string(tr("HajinTV já está atualizado (v", "HajinTV is up to date (v")) +
                                 hajin::APP_CURRENT_VERSION + ")!",
                             2500);
                }
            }
        } else {
            if (ok) {
                updatePhase_ = UpdatePhase::ReadyToRestart;
                updateModalOpen_ = true;
                setToast(tr("Atualização instalada! Pressione [A] para reiniciar.",
                            "Update installed! Press [A] to restart."), 3200);
            } else {
                updateErrorMsg_ = err;
                updatePhase_ = UpdatePhase::Error;
                updateModalBtn_ = 1; // Retry
                setToast(tr("Falha ao baixar atualização.", "Failed to download update."), 3000);
            }
        }
    }

    bool handleUpdateModalInput(u64 kDown, u64 kDir) {
        if (updatePhase_ == UpdatePhase::Downloading) {
            return true; // Lock controls while downloading safely
        }
        if (updatePhase_ == UpdatePhase::ReadyToRestart) {
            if (kDown & (HidNpadButton_A | HidNpadButton_Plus | HidNpadButton_B)) {
                updateRelaunchRequested_ = true;
                updateRequestQuit_ = true;
                return false;
            }
            return true;
        }
        if (kDir & HidNpadButton_AnyLeft) {
            updateModalBtn_ = 0;
        } else if (kDir & HidNpadButton_AnyRight) {
            updateModalBtn_ = 1;
        } else if (kDir & HidNpadButton_AnyUp) {
            updateModalScroll_ = std::max(0, updateModalScroll_ - 1);
        } else if (kDir & HidNpadButton_AnyDown) {
            ++updateModalScroll_;
        } else if (kDown & HidNpadButton_B) {
            if (updateMandatory_) {
                updateModalBtn_ = 0; // Highlight "Fechar" on mandatory update
            } else {
                updateModalOpen_ = false;
            }
        } else if (kDown & HidNpadButton_A) {
            if (updateModalBtn_ == 0) {
                if (updateMandatory_) {
                    updateRequestQuit_ = true;
                    return false; // Immediately close the app if user refuses mandatory update!
                }
                updateModalOpen_ = false;
            } else {
                startUpdateDownload();
            }
        }
        return true;
    }

    void handleUpdateModalTouch(int tx, int ty, bool isMotion) {
        if (isMotion) return;
        if (updatePhase_ == UpdatePhase::Downloading) return;
        if (updatePhase_ == UpdatePhase::ReadyToRestart) {
            if (tx >= 360 && tx <= 920 && ty >= 380 && ty <= 470) {
                updateRelaunchRequested_ = true;
                updateRequestQuit_ = true;
            }
            return;
        }
        // Two Nintendo Switch dialog buttons at bottom of modal (y: 526..598)
        if (ty >= 520 && ty <= 604) {
            if (tx >= 280 && tx <= 636) {
                updateModalBtn_ = 0;
                if (updateMandatory_) {
                    updateRequestQuit_ = true;
                } else {
                    updateModalOpen_ = false;
                }
                return;
            }
            if (tx >= 644 && tx <= 1000) {
                updateModalBtn_ = 1;
                startUpdateDownload();
                return;
            }
        }
    }

    bool handleBrowserInput(u64 kDown, u64 kHeld, u64 kDir, Uint32 now) {
        if (kDown & HidNpadButton_Plus) {
            return false;
        }

        // Exact NX-Mod-Manager Nested Slide-Out ContextMenu Drawer (toggled with [X])
        if (menuOpen_) {
            if (kDown & HidNpadButton_X) {
                closeContextMenu();
                return true;
            }
            if (kDown & HidNpadButton_B) {
                popMenuLevel(now);
                return true;
            }
            auto rows = buildMenuRows(activeMenuPage());
            int cnt = static_cast<int>(rows.size());
            int& selIdx = activeMenuSelectedIdx();
            int& scrOff = activeMenuScrollOffset();
            if (cnt > 0) {
                selIdx = std::clamp(selIdx, 0, cnt - 1);
                constexpr int maxVis = 7;
                if (kDir & HidNpadButton_AnyUp) {
                    selIdx = (selIdx + cnt - 1) % cnt;
                    menuSelectedIdx_ = selIdx;
                    menuFocusTick_ = now;
                } else if (kDir & HidNpadButton_AnyDown) {
                    selIdx = (selIdx + 1) % cnt;
                    menuSelectedIdx_ = selIdx;
                    menuFocusTick_ = now;
                } else if (kDown & HidNpadButton_A) {
                    executeContextMenuRow(rows[selIdx], now);
                    return true;
                }
                if (selIdx < scrOff) scrOff = selIdx;
                if (selIdx >= scrOff + maxVis) scrOff = selIdx - maxVis + 1;
                if (scrOff < 0) scrOff = 0;
            }
            return true;
        }

        if (kDown & HidNpadButton_X) {
            openContextMenu(now, MenuPageId::Root);
            return true;
        }

        // L / R glides the NX-Mod-Manager GlobalHeader Navigation Capsule cleanly across the 5 main tabs
        if (kDown & HidNpadButton_L) {
            int cur = topIconIndexForTab(currentTab_);
            if (cur == 0) {
                triggerNavEdgeShake(-1, now);
            } else {
                int next = (cur < 0) ? 0 : (cur - 1);
                switchTab(topIconTab(next));
            }
            return true;
        }
        if (kDown & HidNpadButton_R) {
            int cur = topIconIndexForTab(currentTab_);
            if (cur == NUM_TOP_ICONS - 1) {
                triggerNavEdgeShake(1, now);
            } else {
                int next = (cur < 0) ? 0 : (cur + 1);
                switchTab(topIconTab(next));
            }
            return true;
        }

        // [-] opens quick search from non-Search/non-Feedback/non-Live tabs when no search query is being cleared
        if ((kDown & HidNpadButton_Minus) &&
            currentTab_ != AppTab::Live &&
            currentTab_ != AppTab::Feedback &&
            currentTab_ != AppTab::History &&
            currentTab_ != AppTab::Visual &&
            currentTab_ != AppTab::Updates &&
            currentTab_ != AppTab::WhatsNew &&
            searchQuery_.empty() &&
            (currentTab_ != AppTab::Search || globalSearchQuery_.empty())) {
            triggerSearchKeyboard();
            return true;
        }

        // SaimoTV-style Global Search Tab ("Buscar")
        if (currentTab_ == AppTab::Search) {
            if ((kDown & HidNpadButton_Minus) && !globalSearchQuery_.empty()) {
                executeGlobalSearch("", false);
                searchFocusZone_ = 0;
                setToast(tr("Busca limpa.", "Search cleared."));
                return true;
            }
            if (!globalSearchQuery_.empty()) {
                if (kDown & HidNpadButton_ZL) {
                    searchFilter_ = (searchFilter_ + 5) % 6;
                    applySearchFilter(true);
                    searchFocusTick_ = SDL_GetTicks();
                    return true;
                }
                if (kDown & HidNpadButton_ZR) {
                    searchFilter_ = (searchFilter_ + 1) % 6;
                    applySearchFilter(true);
                    searchFocusTick_ = SDL_GetTicks();
                    return true;
                }
            }

            bool hasRecent = !recentSearches_.empty();
            bool hasResults = !searchFilteredResults_.empty();

            if (searchFocusZone_ == 0) {
                // Zone 0: Search bar
                if (kDown & HidNpadButton_A) {
                    openGlobalSearchKeyboard();
                } else if ((kDown & HidNpadButton_Y) && !globalSearchQuery_.empty()) {
                    executeGlobalSearch("", false);
                    setToast(tr("Busca limpa.", "Search cleared."));
                } else if (kDir & HidNpadButton_AnyDown) {
                    if (hasRecent) {
                        searchFocusZone_ = 1;
                        searchRecentIdx_ = std::clamp(searchRecentIdx_, 0, visibleRecentChipsCount());
                    } else if (hasResults) {
                        searchFocusZone_ = 2;
                    }
                    searchFocusTick_ = SDL_GetTicks();
                }
            } else if (searchFocusZone_ == 1) {
                // Zone 1: Buscas recentes chips + "Limpar" button at index visibleRecentChipsCount()
                int maxIdx = visibleRecentChipsCount();
                if (!hasRecent || maxIdx <= 0) {
                    searchFocusZone_ = 0;
                } else {
                    if (searchRecentIdx_ > maxIdx) searchRecentIdx_ = maxIdx;
                    if (kDir & HidNpadButton_AnyLeft) {
                        searchRecentIdx_ = std::max(0, searchRecentIdx_ - 1);
                    } else if (kDir & HidNpadButton_AnyRight) {
                        searchRecentIdx_ = std::min(maxIdx, searchRecentIdx_ + 1);
                    } else if (kDir & HidNpadButton_AnyUp) {
                        searchFocusZone_ = 0;
                    } else if (kDir & HidNpadButton_AnyDown) {
                        if (hasResults) searchFocusZone_ = 2;
                    } else if (kDown & HidNpadButton_A) {
                        if (searchRecentIdx_ >= maxIdx) {
                            recentSearches_.clear();
                            hajin::saveRecentSearches(recentSearches_);
                            searchRecentIdx_ = 0;
                            searchFocusZone_ = 0;
                            setToast(tr("Buscas recentes limpas.", "Recent searches cleared."));
                        } else {
                            std::string picked = recentSearches_[searchRecentIdx_];
                            executeGlobalSearch(picked, true);
                        }
                    } else if (kDown & HidNpadButton_B) {
                        searchFocusZone_ = 0;
                    }
                }
            } else {
                // Zone 2: 5-column results grid
                constexpr int cols = 5;
                int total = static_cast<int>(searchFilteredResults_.size());
                if (total <= 0) {
                    searchFocusZone_ = hasRecent ? 1 : 0;
                } else {
                    int prev = searchSelectedIdx_;
                    if (kDir & HidNpadButton_AnyLeft) {
                        if (searchSelectedIdx_ > 0) --searchSelectedIdx_;
                    } else if (kDir & HidNpadButton_AnyRight) {
                        if (searchSelectedIdx_ + 1 < total) ++searchSelectedIdx_;
                    } else if (kDir & HidNpadButton_AnyUp) {
                        if (searchSelectedIdx_ >= cols) {
                            searchSelectedIdx_ -= cols;
                        } else {
                            searchFocusZone_ = hasRecent ? 1 : 0;
                        }
                    } else if (kDir & HidNpadButton_AnyDown) {
                        if (searchSelectedIdx_ + cols < total) {
                            searchSelectedIdx_ += cols;
                        } else if (searchSelectedIdx_ / cols < (total - 1) / cols) {
                            searchSelectedIdx_ = total - 1;
                        }
                    }
                    if (searchSelectedIdx_ != prev) {
                        searchFocusTick_ = SDL_GetTicks();
                        clampSearchScroll();
                    }
                    if (kDown & HidNpadButton_A) {
                        openSearchResult(searchFilteredResults_[searchSelectedIdx_]);
                    } else if (kDown & HidNpadButton_Y) {
                        toggleSearchResultFavorite(searchFilteredResults_[searchSelectedIdx_]);
                    } else if (kDown & HidNpadButton_B) {
                        searchFocusZone_ = 0;
                    }
                }
            }
            return true;
        }

        // Account / Exclusive Admin Moderation Panel Tab
        if (currentTab_ == AppTab::Account) {
            handleAccountAdminInput(kDown, kDir);
            return true;
        }

        // Dedicated About / Help Tab (exact NX-Mod-Manager Help 2-pane layout!)
        if (currentTab_ == AppTab::About) {
            if (kDown & HidNpadButton_B) {
                popTabBack();
                return true;
            }
            constexpr int numTopics = 6;
            if (kDir & HidNpadButton_AnyUp) {
                aboutSelectedIdx_ = (aboutSelectedIdx_ + numTopics - 1) % numTopics;
            } else if (kDir & HidNpadButton_AnyDown) {
                aboutSelectedIdx_ = (aboutSelectedIdx_ + 1) % numTopics;
            }
            return true;
        }

        // Unified Version History & OTA Updates Tab (EXACT match to reference video!)
        if (currentTab_ == AppTab::Updates || currentTab_ == AppTab::WhatsNew) {
            if (kDown & HidNpadButton_B) {
                popTabBack();
                return true;
            }
            int cnt = static_cast<int>(releaseHistory_.size());
            if (cnt > 0) {
                if (kDir & HidNpadButton_AnyUp) {
                    whatsNewSelectedIdx_ = (whatsNewSelectedIdx_ + cnt - 1) % cnt;
                } else if (kDir & HidNpadButton_AnyDown) {
                    whatsNewSelectedIdx_ = (whatsNewSelectedIdx_ + 1) % cnt;
                }
                constexpr int maxVis = 6;
                if (whatsNewSelectedIdx_ < whatsNewScroll_) whatsNewScroll_ = whatsNewSelectedIdx_;
                if (whatsNewSelectedIdx_ >= whatsNewScroll_ + maxVis) whatsNewScroll_ = whatsNewSelectedIdx_ - maxVis + 1;
            }
            if (kDown & HidNpadButton_A) {
                if (updatePhase_ == UpdatePhase::UpdateAvailable) {
                    startUpdateDownload();
                    updateModalOpen_ = true;
                } else if (updatePhase_ != UpdatePhase::Checking && updatePhase_ != UpdatePhase::Downloading) {
                    startUpdateCheck(true);
                }
            } else if (kDown & HidNpadButton_Y) {
                if (updatePhase_ != UpdatePhase::Checking && updatePhase_ != UpdatePhase::Downloading) {
                    startUpdateCheck(true);
                }
            }
            return true;
        }

        // Feedback / Rating Tab ("Avaliar")
        if (currentTab_ == AppTab::Feedback) {
            if (kDown & HidNpadButton_Minus) {
                openFeedbackWebhookKeyboard();
                return true;
            }
            if ((kDown & HidNpadButton_ZL) || (kDown & HidNpadButton_ZR)) {
                if (!feedbacks_.empty()) {
                    feedbackPane_ = (feedbackPane_ == 0) ? 1 : 0;
                    feedbackFocusTick_ = SDL_GetTicks();
                }
                return true;
            }

            if (feedbackPane_ == 0) {
                // Left form: Row 0=Stars(1..5), 1=Kind(0..3), 2=Area(0..4), 3=Comment, 4=Submit/Clear
                if (kDir & HidNpadButton_AnyUp) {
                    feedbackRow_ = std::max(0, feedbackRow_ - 1);
                    feedbackFocusTick_ = SDL_GetTicks();
                } else if (kDir & HidNpadButton_AnyDown) {
                    feedbackRow_ = std::min(4, feedbackRow_ + 1);
                    feedbackFocusTick_ = SDL_GetTicks();
                }

                if (feedbackRow_ == 0) {
                    if (kDir & HidNpadButton_AnyLeft) {
                        feedbackRating_ = std::max(1, feedbackRating_ - 1);
                    } else if (kDir & HidNpadButton_AnyRight) {
                        feedbackRating_ = std::min(5, feedbackRating_ + 1);
                    } else if (kDown & HidNpadButton_A) {
                        feedbackRow_ = 1;
                    }
                } else if (feedbackRow_ == 1) {
                    if (kDir & HidNpadButton_AnyLeft) {
                        feedbackKindIdx_ = std::max(0, feedbackKindIdx_ - 1);
                    } else if (kDir & HidNpadButton_AnyRight) {
                        feedbackKindIdx_ = std::min(3, feedbackKindIdx_ + 1);
                    } else if (kDown & HidNpadButton_A) {
                        feedbackRow_ = 2;
                    }
                } else if (feedbackRow_ == 2) {
                    if (kDir & HidNpadButton_AnyLeft) {
                        feedbackAreaIdx_ = std::max(0, feedbackAreaIdx_ - 1);
                    } else if (kDir & HidNpadButton_AnyRight) {
                        feedbackAreaIdx_ = std::min(4, feedbackAreaIdx_ + 1);
                    } else if (kDown & HidNpadButton_A) {
                        feedbackRow_ = 3;
                    }
                } else if (feedbackRow_ == 3) {
                    if (kDown & HidNpadButton_A) {
                        openFeedbackCommentKeyboard();
                    } else if (kDown & HidNpadButton_Y) {
                        feedbackDraftMessage_.clear();
                        setToast(tr("Comentário limpo.", "Comment cleared."));
                    } else if ((kDir & HidNpadButton_AnyRight) && !feedbacks_.empty()) {
                        feedbackPane_ = 1;
                    }
                } else if (feedbackRow_ == 4) {
                    if (kDir & HidNpadButton_AnyLeft) {
                        feedbackBtnIdx_ = 0;
                    } else if (kDir & HidNpadButton_AnyRight) {
                        if (feedbackBtnIdx_ == 0) feedbackBtnIdx_ = 1;
                        else if (!feedbacks_.empty()) feedbackPane_ = 1;
                    } else if (kDown & HidNpadButton_A) {
                        if (feedbackBtnIdx_ == 0) {
                            submitCurrentFeedback();
                        } else {
                            feedbackRating_ = 5;
                            feedbackKindIdx_ = 0;
                            feedbackAreaIdx_ = 0;
                            feedbackDraftMessage_.clear();
                            setToast(tr("Formulário limpo.", "Form cleared."));
                        }
                    }
                }
            } else {
                // Right pane: Saved feedback reviews list
                int total = static_cast<int>(feedbacks_.size());
                if (total <= 0) {
                    feedbackPane_ = 0;
                } else {
                    if (kDir & HidNpadButton_AnyUp) {
                        feedbackSelectedIdx_ = std::max(0, feedbackSelectedIdx_ - 1);
                        clampFeedbackScroll();
                    } else if (kDir & HidNpadButton_AnyDown) {
                        feedbackSelectedIdx_ = std::min(total - 1, feedbackSelectedIdx_ + 1);
                        clampFeedbackScroll();
                    } else if ((kDir & HidNpadButton_AnyLeft) || (kDown & HidNpadButton_B)) {
                        feedbackPane_ = 0;
                    } else if (kDown & HidNpadButton_Y) {
                        if (feedbackSelectedIdx_ >= 0 && feedbackSelectedIdx_ < total) {
                            feedbacks_.erase(feedbacks_.begin() + feedbackSelectedIdx_);
                            hajin::saveFeedbackEntries(feedbacks_);
                            clampFeedbackScroll();
                            if (feedbacks_.empty()) feedbackPane_ = 0;
                            setToast(tr("Avaliação removida.", "Review removed."));
                        }
                    }
                }
            }
            return true;
        }

        // Nintendo Switch OS Layout "Design" Tab (Tema, Cores, Cantos, Abertura Welcome, Idioma & Reset)
        if (currentTab_ == AppTab::Visual) {
            if (kDown & HidNpadButton_Y) {
                if (designSection_ == 3) {
                    replayWelcomeSplash();
                } else {
                    setLightThemeMode(!config_.lightTheme);
                }
                return true;
            }
            if (kDown & HidNpadButton_Minus) {
                resetDesignDefaults();
                return true;
            }

            if (focusPane_ == FocusPane::Groups) {
                if (kDir & HidNpadButton_AnyUp) {
                    designSection_ = (designSection_ + 6) % 7;
                } else if (kDir & HidNpadButton_AnyDown) {
                    designSection_ = (designSection_ + 1) % 7;
                } else if (kDown & HidNpadButton_ZL) {
                    designSection_ = (designSection_ + 6) % 7;
                } else if (kDown & HidNpadButton_ZR) {
                    designSection_ = (designSection_ + 1) % 7;
                } else if ((kDir & HidNpadButton_AnyRight) || (kDown & HidNpadButton_A)) {
                    if (designSection_ == 5 && (kDown & HidNpadButton_A)) {
                        resetDesignDefaults();
                    } else {
                        focusPane_ = FocusPane::Items;
                        if (designSection_ == 1) visualFocus_ = VisualFocus::ColorWheel;
                        if (designSection_ == 3) {
                            designSplashCursor_ = std::clamp(config_.splashStyle, 0, NUM_WELCOME_STYLES - 1);
                            ensureSplashBgLoaded(designSplashCursor_);
                        }
                        if (designSection_ == 6) {
                            designLayoutCursor_ = std::clamp(config_.uiLayout, 0, NUM_UI_LAYOUTS - 1);
                            ensureLayoutAssetsLoaded();
                        }
                    }
                }
                return true;
            }

            // Right Detail Panel (focusPane_ == FocusPane::Items)
            if (kDown & HidNpadButton_B) {
                focusPane_ = FocusPane::Groups;
                return true;
            }

            if (designSection_ == 0) {
                // Galeria 4x3 simétrica de 12 Estilos de Design (Neumórfico 3D Padrão + 11 Estilos incl. Matcha Aris & Switch Branco!)
                if (kDir & HidNpadButton_AnyLeft) {
                    if (designThemeCursor_ % 4 == 0) {
                        focusPane_ = FocusPane::Groups;
                    } else {
                        --designThemeCursor_;
                    }
                } else if (kDir & HidNpadButton_AnyRight) {
                    designThemeCursor_ = (designThemeCursor_ + 1) % NUM_THEME_PRESETS;
                } else if (kDir & HidNpadButton_AnyUp) {
                    designThemeCursor_ = (designThemeCursor_ + NUM_THEME_PRESETS - 4) % NUM_THEME_PRESETS;
                } else if (kDir & HidNpadButton_AnyDown) {
                    designThemeCursor_ = (designThemeCursor_ + 4) % NUM_THEME_PRESETS;
                } else if (kDown & HidNpadButton_A) {
                    setThemePreset(designThemeCursor_);
                } else if (kDown & HidNpadButton_ZL) {
                    designSection_ = 5;
                    focusPane_ = FocusPane::Groups;
                } else if (kDown & HidNpadButton_ZR) {
                    designSection_ = 1;
                    visualFocus_ = VisualFocus::ColorWheel;
                }
            } else if (designSection_ == 1) {
                // Cores do Sistema: Roda de Cores HSV + 8 Cores Rápidas
                if ((kDown & HidNpadButton_ZL) || (kDown & HidNpadButton_ZR)) {
                    visualFocus_ = (visualFocus_ == VisualFocus::ColorWheel)
                                       ? VisualFocus::Presets
                                       : VisualFocus::ColorWheel;
                    return true;
                }
                if (visualFocus_ == VisualFocus::ColorWheel) {
                    HidAnalogStickState stick = padGetStickPos(&pad_, 0);
                    double dx = 0.0, dy = 0.0;
                    if (std::abs(stick.x) > 3500) dx = static_cast<double>(stick.x) / 32767.0 * 0.032;
                    if (std::abs(stick.y) > 3500) dy = -static_cast<double>(stick.y) / 32767.0 * 0.032;

                    if (kHeld & HidNpadButton_Left)  dx -= 0.025;
                    if (kHeld & HidNpadButton_Right) dx += 0.025;
                    if (kHeld & HidNpadButton_Up)    dy -= 0.025;
                    if (kHeld & HidNpadButton_Down)  dy += 0.025;

                    if (dx != 0.0 || dy != 0.0) {
                        wheelNormX_ += dx;
                        wheelNormY_ += dy;
                        updateAccentFromWheel(false);
                        colorDirty_ = true;
                    } else if (colorDirty_) {
                        hajin::saveConfig(config_);
                        colorDirty_ = false;
                    }

                    if (kDown & HidNpadButton_A) {
                        hajin::saveConfig(config_);
                        setToast(std::string(tr("Cor salva: ", "Color saved: ")) + colorToHex(accent_), 2000);
                    }
                } else {
                    if (kDir & HidNpadButton_AnyLeft) {
                        selectedPresetIdx_ = (selectedPresetIdx_ + NUM_COLOR_PRESETS - 1) % NUM_COLOR_PRESETS;
                    } else if (kDir & HidNpadButton_AnyRight) {
                        selectedPresetIdx_ = (selectedPresetIdx_ + 1) % NUM_COLOR_PRESETS;
                    } else if (kDir & HidNpadButton_AnyUp) {
                        visualFocus_ = VisualFocus::ColorWheel;
                    }
                    if (kDown & HidNpadButton_A) {
                        const auto& pr = COLOR_PRESETS[selectedPresetIdx_];
                        setAccentRgb(pr.r, pr.g, pr.b, true);
                        rgbToWheelPos(pr.r, pr.g, pr.b, wheelNormX_, wheelNormY_);
                        setToast(std::string(tr("Cor aplicada: ", "Color applied: ")) +
                                 (isEn() ? pr.nameEn : pr.namePt), 2000);
                    }
                }
            } else if (designSection_ == 2) {
                // Cantos & Efeitos (Row 0=Cantos, Row 1=Efeitos, Row 2=Brilho, Row 3=Tela Switch V1/Lite/V2/OLED)
                if (kDir & HidNpadButton_AnyUp) {
                    designEffectRow_ = (designEffectRow_ + 3) % 4;
                } else if (kDir & HidNpadButton_AnyDown) {
                    designEffectRow_ = (designEffectRow_ + 1) % 4;
                } else if ((kDir & HidNpadButton_AnyLeft) || (kDir & HidNpadButton_AnyRight) ||
                           (kDown & HidNpadButton_A)) {
                    bool isLeft = (kDir & HidNpadButton_AnyLeft) != 0;
                    if (designEffectRow_ == 0) setCornerStyle((config_.cornerStyle + (isLeft ? 2 : 1)) % 3);
                    else if (designEffectRow_ == 1) setEffectsMode((config_.effectsMode + (isLeft ? 3 : 1)) % 4);
                    else if (designEffectRow_ == 2) setFocusStyle((config_.focusStyle + (isLeft ? 2 : 1)) % 3);
                    else setDisplayProfile((config_.displayProfile + (isLeft ? 3 : 1)) % 4);
                }
            } else if (designSection_ == 3) {
                // Abertura Welcome (Galeria 5x2 de 10 Estilos Anime + Switch Clean!)
                if (kDir & HidNpadButton_AnyLeft) {
                    if (designSplashCursor_ % 5 == 0) {
                        focusPane_ = FocusPane::Groups;
                    } else {
                        --designSplashCursor_;
                        ensureSplashBgLoaded(designSplashCursor_);
                    }
                } else if (kDir & HidNpadButton_AnyRight) {
                    designSplashCursor_ = (designSplashCursor_ + 1) % NUM_WELCOME_STYLES;
                    ensureSplashBgLoaded(designSplashCursor_);
                } else if (kDir & HidNpadButton_AnyUp) {
                    designSplashCursor_ = (designSplashCursor_ + 5) % NUM_WELCOME_STYLES;
                    ensureSplashBgLoaded(designSplashCursor_);
                } else if (kDir & HidNpadButton_AnyDown) {
                    designSplashCursor_ = (designSplashCursor_ + 5) % NUM_WELCOME_STYLES;
                    ensureSplashBgLoaded(designSplashCursor_);
                } else if (kDown & HidNpadButton_A) {
                    setSplashStyle(designSplashCursor_);
                } else if (kDown & HidNpadButton_ZL) {
                    designSection_ = 2;
                } else if (kDown & HidNpadButton_ZR) {
                    designSection_ = 4;
                }
            } else if (designSection_ == 4) {
                // Idioma: Português (BR) / English (US)
                if ((kDir & HidNpadButton_AnyLeft) || (kDir & HidNpadButton_AnyRight) ||
                    (kDown & HidNpadButton_A)) {
                    config_.language = isEn() ? "pt-BR" : "en";
                    hajin::saveConfig(config_);
                    text_.clearCache();
                    setToast(tr("Idioma alterado para Português (Brasil)",
                                "Language changed to English (US)"), 2500);
                }
            } else if (designSection_ == 5) {
                // Restaurar Padrão Neumórfico 3D
                if (kDown & HidNpadButton_A) {
                    resetDesignDefaults();
                }
            } else if (designSection_ == 6) {
                // Galeria 4x3 dos 10 Layouts UI Completos (incl. Veltrium Silk Glass!)
                if (kDir & HidNpadButton_AnyLeft) {
                    if (designLayoutCursor_ % 4 == 0) focusPane_ = FocusPane::Groups;
                    else --designLayoutCursor_;
                } else if (kDir & HidNpadButton_AnyRight) {
                    designLayoutCursor_ = (designLayoutCursor_ + 1) % NUM_UI_LAYOUTS;
                } else if (kDir & HidNpadButton_AnyUp) {
                    designLayoutCursor_ = (designLayoutCursor_ + NUM_UI_LAYOUTS - 4) % NUM_UI_LAYOUTS;
                } else if (kDir & HidNpadButton_AnyDown) {
                    designLayoutCursor_ = (designLayoutCursor_ + 4) % NUM_UI_LAYOUTS;
                } else if (kDown & HidNpadButton_A) {
                    setUiLayout(designLayoutCursor_);
                }
            }
            return true;
        }

        // Catalog Tab (10 Complete Selectable UI Layouts incl. Veltrium Silk Glass + SaimoTV Hub + 3D Vitrine!)
        if (currentTab_ == AppTab::Catalog) {
            if (config_.uiLayout > 0) {
                if (config_.uiLayout == 9 && ((kDown & HidNpadButton_ZL) || (kDown & HidNpadButton_ZR))) {
                    // One-Click Veltrium Silk Accent Swap (Chrome White -> Cyan -> Royal Violet -> Crimson -> Magenta!)
                    static constexpr SDL_Color silkSwatches[5] = {
                        {236, 240, 248, 255}, {0, 216, 255, 255}, {139, 92, 246, 255},
                        {255, 46, 126, 255},  {245, 166, 35, 255}
                    };
                    static const char* silkNamesPt[5] = {"Chrome Prata", "Ciano Elétrico", "Violeta Real", "Carmesim Neon", "Ouro Seda"};
                    static const char* silkNamesEn[5] = {"Silver Chrome", "Electric Cyan", "Royal Violet", "Neon Crimson", "Silk Gold"};
                    veltriumAccentIdx_ = (veltriumAccentIdx_ + ((kDown & HidNpadButton_ZR) ? 1 : 4)) % 5;
                    const auto& sc = silkSwatches[veltriumAccentIdx_];
                    setAccentRgb(sc.r, sc.g, sc.b, true);
                    setToast(std::string("Veltrium Silk: ") + (isEn() ? silkNamesEn[veltriumAccentIdx_] : silkNamesPt[veltriumAccentIdx_]), 1800);
                    return true;
                }
                if (kDown & HidNpadButton_Minus) {
                    setUiLayout((config_.uiLayout + 1) % NUM_UI_LAYOUTS);
                    return true;
                }
                const auto& pool = catalogSubItems_.empty() ? catalogTrending_ : catalogSubItems_;
                int cnt = static_cast<int>(pool.size());
                int maxSlots = (config_.uiLayout == 3 || config_.uiLayout == 6) ? 4
                               : ((config_.uiLayout == 5) ? 5 : std::max(1, cnt));
                if (kDir & HidNpadButton_AnyLeft) {
                    customLayoutIdx_ = (customLayoutIdx_ + maxSlots - 1) % maxSlots;
                    catalogFocusTick_ = SDL_GetTicks();
                    return true;
                }
                if (kDir & HidNpadButton_AnyRight) {
                    customLayoutIdx_ = (customLayoutIdx_ + 1) % maxSlots;
                    catalogFocusTick_ = SDL_GetTicks();
                    return true;
                }
                if (kDown & HidNpadButton_ZL) {
                    int next = (static_cast<int>(catalogSubView_) + NUM_CATALOG_SUBS - 1) % NUM_CATALOG_SUBS;
                    catalogSubView_ = static_cast<CatalogSubView>(next);
                    rebuildCatalogSubList(true);
                    customLayoutIdx_ = 0;
                    return true;
                }
                if (kDown & HidNpadButton_ZR) {
                    int next = (static_cast<int>(catalogSubView_) + 1) % NUM_CATALOG_SUBS;
                    catalogSubView_ = static_cast<CatalogSubView>(next);
                    rebuildCatalogSubList(true);
                    customLayoutIdx_ = 0;
                    return true;
                }
                if (cnt > 0) {
                    const auto& it = pool[((customLayoutIdx_ % cnt) + cnt) % cnt];
                    if (kDown & HidNpadButton_A) {
                        if (it.isSeries) openSeriesDetail(it.index);
                        else {
                            std::vector<size_t> q = {it.index};
                            startPlayback(it.index, q, 0, -1, AppMode::Browser);
                        }
                        return true;
                    }
                    if (kDown & HidNpadButton_Y) {
                        if (it.isSeries) toggleSeriesFavorite(allSeries_[it.index]);
                        else toggleFavoriteAt(it.index);
                        return true;
                    }
                }
                return true;
            }
            if (kDown & HidNpadButton_ZL) {
                int next = (static_cast<int>(catalogSubView_) + NUM_CATALOG_SUBS - 1) % NUM_CATALOG_SUBS;
                catalogSubView_ = static_cast<CatalogSubView>(next);
                rebuildCatalogSubList(true);
                catalogFocusTick_ = SDL_GetTicks();
                return true;
            }
            if (kDown & HidNpadButton_ZR) {
                int next = (static_cast<int>(catalogSubView_) + 1) % NUM_CATALOG_SUBS;
                catalogSubView_ = static_cast<CatalogSubView>(next);
                rebuildCatalogSubList(true);
                catalogFocusTick_ = SDL_GetTicks();
                return true;
            }
            if (kDown & HidNpadButton_Minus && !searchQuery_.empty()) {
                searchQuery_.clear();
                rebuildCatalogSubList(true);
                setToast(tr("Pesquisa limpa.", "Search cleared."));
                return true;
            }

            bool inHub = (catalogSubView_ == CatalogSubView::Hub && searchQuery_.empty());
            if (inHub) {
                // Row order in Catalog Hub:
                // Row 0 = Histórico (O que já vi & Onde parei — apenas Filmes e Séries!)
                // Row 1 = Catálogo: 6 Cards de Temas & Ranking (★ Melhores, 2026, Séries, Desenho, Terror, Comédia)
                // Row 2 = Em alta (Filmes & Séries)
                const auto& contList = getContinueWatchingIndices();
                bool hasCont = !contList.empty();
                if (!hasCont && catalogHubRow_ == 0) catalogHubRow_ = 1;

                if (kDir & HidNpadButton_AnyUp) {
                    if (catalogHubRow_ == 2) catalogHubRow_ = 1;
                    else if (catalogHubRow_ == 1 && hasCont) catalogHubRow_ = 0;
                    catalogFocusTick_ = SDL_GetTicks();
                } else if (kDir & HidNpadButton_AnyDown) {
                    if (catalogHubRow_ == 0) catalogHubRow_ = 1;
                    else if (catalogHubRow_ == 1) catalogHubRow_ = 2;
                    catalogFocusTick_ = SDL_GetTicks();
                } else if (kDir & HidNpadButton_AnyLeft) {
                    if (catalogHubRow_ == 0 && hasCont) {
                        catalogContIdx_ = std::max(0, catalogContIdx_ - 1);
                    } else if (catalogHubRow_ == 1) {
                        catalogCatCardIdx_ = std::max(0, catalogCatCardIdx_ - 1);
                    } else if (catalogHubRow_ == 2 && !catalogTrending_.empty()) {
                        catalogTrendIdx_ = std::max(0, catalogTrendIdx_ - 1);
                    }
                    clampCatalogScrolls();
                    catalogFocusTick_ = SDL_GetTicks();
                } else if (kDir & HidNpadButton_AnyRight) {
                    if (catalogHubRow_ == 0 && hasCont) {
                        catalogContIdx_ = std::min(static_cast<int>(contList.size()) - 1, catalogContIdx_ + 1);
                    } else if (catalogHubRow_ == 1) {
                        catalogCatCardIdx_ = std::min(5, catalogCatCardIdx_ + 1);
                    } else if (catalogHubRow_ == 2 && !catalogTrending_.empty()) {
                        catalogTrendIdx_ = std::min(static_cast<int>(catalogTrending_.size()) - 1, catalogTrendIdx_ + 1);
                    }
                    clampCatalogScrolls();
                    catalogFocusTick_ = SDL_GetTicks();
                }

                if (kDown & HidNpadButton_A) {
                    if (catalogHubRow_ == 0 && hasCont &&
                        catalogContIdx_ < static_cast<int>(contList.size())) {
                        const auto& he = history_[contList[catalogContIdx_]];
                        playFromHistoryIndex(contList[catalogContIdx_], he.completed);
                    } else if (catalogHubRow_ == 1) {
                        // Enter chosen Hub Theme Card directly into Vitrine 3D!
                        static constexpr CatalogSubView hubMap[6] = {
                            CatalogSubView::TopRanked, CatalogSubView::Year2026, CatalogSubView::Series,
                            CatalogSubView::Kids,      CatalogSubView::Horror,   CatalogSubView::Comedy
                        };
                        catalogSubView_ = hubMap[std::clamp(catalogCatCardIdx_, 0, 5)];
                        catalogShowcaseMode_ = true;
                        rebuildCatalogSubList(true);
                        catalogFocusTick_ = SDL_GetTicks();
                        seriesFocusTick_ = catalogFocusTick_;
                    } else if (catalogHubRow_ == 2 && !catalogTrending_.empty() &&
                               catalogTrendIdx_ < static_cast<int>(catalogTrending_.size())) {
                        const auto& it = catalogTrending_[catalogTrendIdx_];
                        if (it.isSeries) {
                            openSeriesDetail(it.index);
                        } else {
                            std::vector<size_t> q = {it.index};
                            startPlayback(it.index, q, 0, -1, AppMode::Browser);
                        }
                    }
                } else if (kDown & HidNpadButton_Y) {
                    if (catalogHubRow_ == 0 && hasCont && catalogContIdx_ < static_cast<int>(contList.size())) {
                        size_t remIdx = contList[catalogContIdx_];
                        history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(remIdx));
                        hajin::saveWatchHistory(history_);
                        rebuildHistoryLookup();
                        setToast(tr("Removido do Histórico do Catálogo", "Removed from Catalog History"), 2000);
                    } else if (catalogHubRow_ == 2 && !catalogTrending_.empty() &&
                               catalogTrendIdx_ < static_cast<int>(catalogTrending_.size())) {
                        const auto& it = catalogTrending_[catalogTrendIdx_];
                        if (it.isSeries) toggleSeriesFavorite(allSeries_[it.index]);
                        else toggleFavoriteAt(it.index);
                    }
                }
                return true;
            }

            // Sub-category / Theme Vitrine 3D (Coverflow Zoom + Right Detail Sidebar) or List mode
            if (kDown & HidNpadButton_Minus) {
                if (!searchQuery_.empty()) {
                    searchQuery_.clear();
                    rebuildCatalogSubList(true);
                    setToast(tr("Pesquisa limpa.", "Search cleared."));
                } else {
                    catalogShowcaseMode_ = !catalogShowcaseMode_;
                    setToast(catalogShowcaseMode_ ? tr("Modo Vitrine 3D ativado!", "3D Showcase Mode enabled!")
                                                  : tr("Modo Lista ativado", "List Mode enabled"), 1800);
                }
                return true;
            }
            int cnt = static_cast<int>(catalogSubItems_.size());
            if (cnt > 0) {
                int prev = catalogListIdx_;
                if (catalogShowcaseMode_) {
                    // Horizontal 3D Coverflow navigation: [Left/Right] browse sideways, [Up/Down] skip 10!
                    if (kDir & HidNpadButton_AnyLeft) {
                        catalogListIdx_ = (catalogListIdx_ + cnt - 1) % cnt;
                    } else if (kDir & HidNpadButton_AnyRight) {
                        catalogListIdx_ = (catalogListIdx_ + 1) % cnt;
                    } else if (kDir & HidNpadButton_AnyUp) {
                        catalogListIdx_ = std::max(0, catalogListIdx_ - 10);
                    } else if (kDir & HidNpadButton_AnyDown) {
                        catalogListIdx_ = std::min(cnt - 1, catalogListIdx_ + 10);
                    }
                } else {
                    if (kDir & HidNpadButton_AnyUp) {
                        catalogListIdx_ = std::max(0, catalogListIdx_ - 1);
                    } else if (kDir & HidNpadButton_AnyDown) {
                        catalogListIdx_ = std::min(cnt - 1, catalogListIdx_ + 1);
                    } else if (kDir & HidNpadButton_AnyLeft) {
                        catalogListIdx_ = std::max(0, catalogListIdx_ - 8);
                    } else if (kDir & HidNpadButton_AnyRight) {
                        catalogListIdx_ = std::min(cnt - 1, catalogListIdx_ + 8);
                    }
                }
                if (catalogListIdx_ != prev) {
                    seriesFocusTick_ = SDL_GetTicks();
                    clampCatalogScrolls();
                }

                if (kDown & HidNpadButton_A) {
                    const auto& it = catalogSubItems_[catalogListIdx_];
                    if (it.isSeries) {
                        openSeriesDetail(it.index);
                    } else {
                        std::vector<size_t> q = {it.index};
                        startPlayback(it.index, q, 0, -1, AppMode::Browser);
                    }
                } else if (kDown & HidNpadButton_Y) {
                    const auto& it = catalogSubItems_[catalogListIdx_];
                    if (it.isSeries) toggleSeriesFavorite(allSeries_[it.index]);
                    else toggleFavoriteAt(it.index);
                    if (catalogSubView_ == CatalogSubView::TopRanked) {
                        rebuildCatalogSubList(false);
                    }
                }
            }
            if (kDown & HidNpadButton_B) {
                if (!searchQuery_.empty()) {
                    searchQuery_.clear();
                    rebuildCatalogSubList(true);
                } else {
                    catalogSubView_ = CatalogSubView::Hub;
                }
            }
            return true;
        }

        // SaimoTV-inspired Sports Events Tab ("Eventos": Ao vivo agora | Hoje mais tarde | Amanhã)
        if (currentTab_ == AppTab::Events) {
            if (kDown & HidNpadButton_Minus && !searchQuery_.empty()) {
                searchQuery_.clear();
                rebuildEventsView();
                return true;
            }

            if (kDir & HidNpadButton_AnyUp) {
                for (int r = eventsRow_ - 1; r >= 0; --r) {
                    if (!eventsBucket(r).empty()) {
                        eventsRow_ = r;
                        eventsFocusTick_ = SDL_GetTicks();
                        break;
                    }
                }
            } else if (kDir & HidNpadButton_AnyDown) {
                for (int r = eventsRow_ + 1; r < 3; ++r) {
                    if (!eventsBucket(r).empty()) {
                        eventsRow_ = r;
                        eventsFocusTick_ = SDL_GetTicks();
                        break;
                    }
                }
            } else if (kDir & HidNpadButton_AnyLeft) {
                if (eventsCursor_[eventsRow_] > 0) {
                    --eventsCursor_[eventsRow_];
                    clampEventsScroll(eventsRow_);
                    eventsFocusTick_ = SDL_GetTicks();
                }
            } else if (kDir & HidNpadButton_AnyRight) {
                int cnt = static_cast<int>(eventsBucket(eventsRow_).size());
                if (eventsCursor_[eventsRow_] + 1 < cnt) {
                    ++eventsCursor_[eventsRow_];
                    clampEventsScroll(eventsRow_);
                    eventsFocusTick_ = SDL_GetTicks();
                }
            }

            if (kDown & HidNpadButton_A) {
                const auto& b = eventsBucket(eventsRow_);
                if (!b.empty() && eventsCursor_[eventsRow_] < static_cast<int>(b.size())) {
                    const auto& ev = allEvents_[b[eventsCursor_[eventsRow_]]];
                    openLiveChannelFromEvent(ev.channelIndex);
                }
            }
            return true;
        }

        // SaimoTV-inspired Live TV Tab (live video playing behind translucent Canais sidebar + bottom bar!)
        if (currentTab_ == AppTab::Live) {
            if (kDown || kDir) liveHudUntil_ = SDL_GetTicks() + 4500;

            if (liveFullscreen_) {
                if (kDown & HidNpadButton_B) {
                    liveFullscreen_ = false;
                    liveSidebarOpen_ = true;
                    return true;
                }
                if (kDir & HidNpadButton_AnyUp) {
                    if (!liveFilteredIndices_.empty() && liveSelectedIdx_ > 0) {
                        startLiveInlineChannel(liveSelectedIdx_ - 1, 0);
                    }
                    return true;
                }
                if (kDir & HidNpadButton_AnyDown) {
                    if (!liveFilteredIndices_.empty() &&
                        liveSelectedIdx_ + 1 < static_cast<int>(liveFilteredIndices_.size())) {
                        startLiveInlineChannel(liveSelectedIdx_ + 1, 0);
                    }
                    return true;
                }
                if (kDown & HidNpadButton_A) {
                    player_.togglePause();
                    return true;
                }
                if (kDown & HidNpadButton_Y && livePlayingChannelIdx_ >= 0) {
                    toggleFavoriteAt(static_cast<size_t>(livePlayingChannelIdx_));
                    return true;
                }
                if (kDown & HidNpadButton_Minus && liveTotalSources_ > 1) {
                    startLiveInlineChannel(liveSelectedIdx_, liveActiveSourceIdx_ + 1);
                    setToast(std::string(tr("Fonte ", "Source ")) +
                             std::to_string(liveActiveSourceIdx_ + 1) + "/" +
                             std::to_string(liveTotalSources_), 1800);
                    return true;
                }
                return true;
            }

            if ((kDown & HidNpadButton_ZL) || (kDir & HidNpadButton_AnyLeft)) {
                if (!liveCategories_.empty()) {
                    liveCatIdx_ = (liveCatIdx_ + static_cast<int>(liveCategories_.size()) - 1) %
                                  static_cast<int>(liveCategories_.size());
                    rebuildLiveFilteredChannels(true);
                }
                return true;
            }
            if ((kDown & HidNpadButton_ZR) || (kDir & HidNpadButton_AnyRight)) {
                if (!liveCategories_.empty()) {
                    liveCatIdx_ = (liveCatIdx_ + 1) % static_cast<int>(liveCategories_.size());
                    rebuildLiveFilteredChannels(true);
                }
                return true;
            }

            int liveCnt = static_cast<int>(liveFilteredIndices_.size());
            if (liveCnt > 0) {
                if (kDir & HidNpadButton_AnyUp) {
                    liveSelectedIdx_ = std::max(0, liveSelectedIdx_ - 1);
                    clampLiveScroll();
                } else if (kDir & HidNpadButton_AnyDown) {
                    liveSelectedIdx_ = std::min(liveCnt - 1, liveSelectedIdx_ + 1);
                    clampLiveScroll();
                }

                if (kDown & HidNpadButton_A) {
                    size_t chosenIdx = liveFilteredIndices_[liveSelectedIdx_];
                    if (liveInlinePlaying_ && static_cast<int>(chosenIdx) == livePlayingChannelIdx_) {
                        liveFullscreen_ = true;
                        liveSidebarOpen_ = false;
                    } else {
                        startLiveInlineChannel(liveSelectedIdx_, 0);
                    }
                } else if (kDown & HidNpadButton_Y) {
                    toggleFavoriteAt(liveFilteredIndices_[liveSelectedIdx_]);
                    if (liveCatIdx_ == 1) rebuildLiveFilteredChannels(false);
                } else if (kDown & HidNpadButton_B) {
                    if (liveInlinePlaying_) {
                        liveFullscreen_ = true;
                        liveSidebarOpen_ = false;
                    }
                } else if (kDown & HidNpadButton_Minus) {
                    if (liveInlinePlaying_ && liveTotalSources_ > 1) {
                        startLiveInlineChannel(liveSelectedIdx_, liveActiveSourceIdx_ + 1);
                        setToast(std::string(tr("Fonte ", "Source ")) +
                                 std::to_string(liveActiveSourceIdx_ + 1) + "/" +
                                 std::to_string(liveTotalSources_), 1800);
                    } else if (!searchQuery_.empty()) {
                        searchQuery_.clear();
                        rebuildLiveFilteredChannels(true);
                    }
                }
            }
            return true;
        }

        // Favorites Tab (SaimoTV-inspired Hero Banner + Filter Pills + Poster Cards!)
        if (currentTab_ == AppTab::Favorites) {
            if (kDown & HidNpadButton_ZL) {
                selectedFavFilter_ = (selectedFavFilter_ + 2) % 3;
                selectedFavIdx_ = 0;
                favScroll_ = 0;
                rebuildFavoritesView();
                favFocusTick_ = SDL_GetTicks();
                return true;
            }
            if (kDown & HidNpadButton_ZR) {
                selectedFavFilter_ = (selectedFavFilter_ + 1) % 3;
                selectedFavIdx_ = 0;
                favScroll_ = 0;
                rebuildFavoritesView();
                favFocusTick_ = SDL_GetTicks();
                return true;
            }
            if (kDown & HidNpadButton_Minus && !searchQuery_.empty()) {
                searchQuery_.clear();
                rebuildFavoritesView();
                return true;
            }

            int favCnt = static_cast<int>(favoriteItems_.size());
            if (favCnt > 0) {
                int prev = selectedFavIdx_;
                if ((kDir & HidNpadButton_AnyLeft) || (kDir & HidNpadButton_AnyUp)) {
                    selectedFavIdx_ = std::max(0, selectedFavIdx_ - 1);
                } else if ((kDir & HidNpadButton_AnyRight) || (kDir & HidNpadButton_AnyDown)) {
                    selectedFavIdx_ = std::min(favCnt - 1, selectedFavIdx_ + 1);
                }
                if (selectedFavIdx_ != prev) {
                    favFocusTick_ = SDL_GetTicks();
                    clampFavScroll();
                }

                if (kDown & HidNpadButton_A) {
                    const auto& item = favoriteItems_[selectedFavIdx_];
                    if (item.isSeries) {
                        openSeriesDetail(item.index);
                    } else {
                        std::vector<size_t> q = {item.index};
                        startPlayback(item.index, q, 0, -1, AppMode::Browser);
                    }
                } else if (kDown & HidNpadButton_Y) {
                    const auto& item = favoriteItems_[selectedFavIdx_];
                    if (item.isSeries) {
                        toggleSeriesFavorite(allSeries_[item.index]);
                    } else {
                        toggleFavoriteAt(item.index);
                    }
                }
            }
            return true;
        }

        // History Tab (Continue Watching / All History / Watched)
        if (currentTab_ == AppTab::History) {
            constexpr int numFilters = 3;
            if (kDir & HidNpadButton_AnyLeft) {
                focusPane_ = FocusPane::Groups;
            } else if (kDir & HidNpadButton_AnyRight) {
                if (!filteredHistoryIndices_.empty()) focusPane_ = FocusPane::Items;
            } else if (kDir & HidNpadButton_AnyUp) {
                if (focusPane_ == FocusPane::Groups) {
                    selectedHistoryFilter_ = (selectedHistoryFilter_ + numFilters - 1) % numFilters;
                    selectedHistoryIdx_ = 0;
                    historyScroll_ = 0;
                    rebuildFilteredHistory();
                } else if (!filteredHistoryIndices_.empty()) {
                    selectedHistoryIdx_ = std::max(0, selectedHistoryIdx_ - 1);
                    clampHistoryScroll();
                }
            } else if (kDir & HidNpadButton_AnyDown) {
                if (focusPane_ == FocusPane::Groups) {
                    selectedHistoryFilter_ = (selectedHistoryFilter_ + 1) % numFilters;
                    selectedHistoryIdx_ = 0;
                    historyScroll_ = 0;
                    rebuildFilteredHistory();
                } else if (!filteredHistoryIndices_.empty()) {
                    selectedHistoryIdx_ = std::min(static_cast<int>(filteredHistoryIndices_.size()) - 1,
                                                   selectedHistoryIdx_ + 1);
                    clampHistoryScroll();
                }
            }

            if (kDown & HidNpadButton_A) {
                if (focusPane_ == FocusPane::Groups) {
                    if (!filteredHistoryIndices_.empty()) focusPane_ = FocusPane::Items;
                } else if (selectedHistoryIdx_ >= 0 &&
                           selectedHistoryIdx_ < static_cast<int>(filteredHistoryIndices_.size())) {
                    playFromHistoryIndex(filteredHistoryIndices_[selectedHistoryIdx_], false);
                }
            } else if (kDown & HidNpadButton_Y && focusPane_ == FocusPane::Items &&
                       selectedHistoryIdx_ >= 0 &&
                       selectedHistoryIdx_ < static_cast<int>(filteredHistoryIndices_.size())) {
                playFromHistoryIndex(filteredHistoryIndices_[selectedHistoryIdx_], true);
            } else if (kDown & HidNpadButton_Minus) {
                if (focusPane_ == FocusPane::Items && selectedHistoryIdx_ >= 0 &&
                    selectedHistoryIdx_ < static_cast<int>(filteredHistoryIndices_.size())) {
                    size_t removeIdx = filteredHistoryIndices_[selectedHistoryIdx_];
                    std::string removedTitle = history_[removeIdx].title;
                    history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(removeIdx));
                    hajin::saveWatchHistory(history_);
                    rebuildHistoryLookup();
                    setToast(std::string(tr("Removido do histórico: ", "Removed from history: ")) + removedTitle, 2200);
                } else if (!searchQuery_.empty()) {
                    searchQuery_.clear();
                    rebuildFilteredHistory();
                }
            }
            return true;
        }

        // Config / Lists Tab (SaimoTV-inspired "Listas e conteúdo" + My M3U Lists)
        if (currentTab_ == AppTab::Catalog) {
            rebuildCatalogStatsAndTrending();
            catalogFocusTick_ = tabAnimStartTick_;
        } else if (currentTab_ == AppTab::Lists) {
            if (kDown & HidNpadButton_B) {
                popTabBack();
                return true;
            }
            constexpr int numActions = 8;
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
            } else if (kDown & HidNpadButton_Y) {
                if (focusPane_ == FocusPane::Groups) {
                    if (selectedListAction_ == 0) {
                        config_.channelsSourceUrl.clear();
                        hajin::saveConfig(config_);
                        setToast(tr("Link de Canais apagado. Clique em Salvar e Carregar.",
                                    "Channels URL cleared. Click Save & Load."));
                    } else if (selectedListAction_ == 1) {
                        config_.vodSourceUrl.clear();
                        hajin::saveConfig(config_);
                        setToast(tr("Link de Filmes e Séries apagado. Clique em Salvar e Carregar.",
                                    "Movies & Series URL cleared. Click Save & Load."));
                    }
                } else if (focusPane_ == FocusPane::Items) {
                    deleteSelectedRemotePlaylist();
                }
            } else if ((kDown & HidNpadButton_Minus) && focusPane_ == FocusPane::Items) {
                deleteSelectedRemotePlaylist();
            } else if (((kDown & HidNpadButton_ZL) || (kDown & HidNpadButton_ZR)) && focusPane_ == FocusPane::Items) {
                editSelectedPlaylistHeaders();
            }
            return true;
        }

        // Media Tabs (Live / Movies / Series / Favorites)
        if (kDown & HidNpadButton_Minus && !searchQuery_.empty()) {
            searchQuery_.clear();
            rebuildView(true);
            setToast(tr("Filtro de pesquisa limpo.", "Search filter cleared."));
            return true;
        }

        int itemCount = activeBrowserItemCount();

        if (kDir & HidNpadButton_AnyLeft) {
            focusPane_ = FocusPane::Groups;
        } else if (kDir & HidNpadButton_AnyRight) {
            if (itemCount > 0) focusPane_ = FocusPane::Items;
        } else if (kDir & HidNpadButton_AnyUp) {
            if (focusPane_ == FocusPane::Groups && !groups_.empty()) {
                selectedGroupIdx_ = std::max(0, selectedGroupIdx_ - 1);
                rebuildFilteredItems(true);
            } else if (focusPane_ == FocusPane::Items && itemCount > 0) {
                int prev = selectedItemIdx_;
                selectedItemIdx_ = std::max(0, selectedItemIdx_ - 1);
                if (selectedItemIdx_ != prev) seriesFocusTick_ = SDL_GetTicks();
                clampScrolls();
            }
        } else if (kDir & HidNpadButton_AnyDown) {
            if (focusPane_ == FocusPane::Groups && !groups_.empty()) {
                selectedGroupIdx_ = std::min(static_cast<int>(groups_.size()) - 1, selectedGroupIdx_ + 1);
                rebuildFilteredItems(true);
            } else if (focusPane_ == FocusPane::Items && itemCount > 0) {
                int prev = selectedItemIdx_;
                selectedItemIdx_ = std::min(itemCount - 1, selectedItemIdx_ + 1);
                if (selectedItemIdx_ != prev) seriesFocusTick_ = SDL_GetTicks();
                clampScrolls();
            }
        }

        if (kDown & HidNpadButton_ZL) {
            if (focusPane_ == FocusPane::Groups && !groups_.empty()) {
                selectedGroupIdx_ = std::max(0, selectedGroupIdx_ - 8);
                rebuildFilteredItems(true);
            } else if (itemCount > 0) {
                selectedItemIdx_ = std::max(0, selectedItemIdx_ - 9);
                clampScrolls();
            }
        }
        if (kDown & HidNpadButton_ZR) {
            if (focusPane_ == FocusPane::Groups && !groups_.empty()) {
                selectedGroupIdx_ = std::min(static_cast<int>(groups_.size()) - 1, selectedGroupIdx_ + 8);
                rebuildFilteredItems(true);
            } else if (itemCount > 0) {
                selectedItemIdx_ = std::min(itemCount - 1, selectedItemIdx_ + 9);
                clampScrolls();
            }
        }

        if (kDown & HidNpadButton_A) {
            if (focusPane_ == FocusPane::Groups) {
                if (itemCount > 0) focusPane_ = FocusPane::Items;
            } else if (selectedItemIdx_ >= 0 && selectedItemIdx_ < itemCount) {
                if ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series)) {
                    openSeriesDetail(filteredSeriesIndices_[selectedItemIdx_]);
                } else {
                    startPlayback(filteredIndices_[selectedItemIdx_],
                                  filteredIndices_,
                                  selectedItemIdx_,
                                  -1,
                                  AppMode::Browser);
                }
            }
        } else if (kDown & HidNpadButton_Y) {
            if (focusPane_ == FocusPane::Items && selectedItemIdx_ >= 0 && selectedItemIdx_ < itemCount) {
                if ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series)) {
                    toggleSeriesFavorite(allSeries_[filteredSeriesIndices_[selectedItemIdx_]]);
                } else {
                    toggleFavoriteAt(filteredIndices_[selectedItemIdx_]);
                }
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

    // Prime Video style Series Detail screen controls (+ Interactive Comments, Spoiler & Reports!)
    void handleSeriesDetailInput(u64 kDown, u64 kDir, Uint32 /*now*/) {
        if (kDown & HidNpadButton_B) {
            if (seriesShowComments_) {
                seriesShowComments_ = false;
                return;
            }
            mode_ = AppMode::Browser;
            return;
        }
        if (activeSeriesIdx_ < 0 || activeSeriesIdx_ >= static_cast<int>(allSeries_.size())) {
            mode_ = AppMode::Browser;
            return;
        }
        const auto& sg = allSeries_[activeSeriesIdx_];

        // Toggle Series Comments panel with [ZR] or [ZL]!
        if ((kDown & HidNpadButton_ZR) || (kDown & HidNpadButton_ZL)) {
            seriesShowComments_ = !seriesShowComments_;
            seriesCommentIdx_ = 0;
            return;
        }

        if (seriesShowComments_) {
            std::vector<size_t> visibleIdx;
            bool isAdm = (loggedInUserIdx_ >= 0 && loggedInUserIdx_ < static_cast<int>(users_.size()) && users_[loggedInUserIdx_].isAdmin);
            for (size_t i = 0; i < comments_.size(); ++i) {
                if (comments_[i].seriesKey == sg.name && (!comments_[i].pendingReview || isAdm)) {
                    visibleIdx.push_back(i);
                }
            }
            int cnt = static_cast<int>(visibleIdx.size());
            if (cnt > 0) {
                if (kDir & HidNpadButton_AnyUp) seriesCommentIdx_ = (seriesCommentIdx_ + cnt - 1) % cnt;
                else if (kDir & HidNpadButton_AnyDown) seriesCommentIdx_ = (seriesCommentIdx_ + 1) % cnt;
                seriesCommentIdx_ = std::clamp(seriesCommentIdx_, 0, cnt - 1);
                const auto& cm = comments_[visibleIdx[seriesCommentIdx_]];
                bool hasSpoil = cm.wholeSpoiler || hajin::commentHasPartialSpoiler(cm.text);
                if (kDown & HidNpadButton_A) {
                    if (hasSpoil && revealedSpoilers_.find(cm.id) == revealedSpoilers_.end()) {
                        spoilerConfirmCommentId_ = cm.id;
                    } else {
                        tryAddSeriesComment(sg.name);
                    }
                    return;
                }
                if (kDown & HidNpadButton_X) {
                    reportCommentAsSpoiler(cm.id);
                    return;
                }
                if (kDown & HidNpadButton_Minus) {
                    reportCommentForAbuse(cm.id);
                    return;
                }
            }
            if (kDown & HidNpadButton_Y || (cnt == 0 && (kDown & HidNpadButton_A))) {
                tryAddSeriesComment(sg.name);
            }
            return;
        }

        // Switch seasons with L / R
        if ((kDown & HidNpadButton_L) && sg.seasons.size() > 1) {
            selectedSeasonIdx_ = (selectedSeasonIdx_ + static_cast<int>(sg.seasons.size()) - 1) %
                                 static_cast<int>(sg.seasons.size());
            selectedEpIdx_ = 0;
            epScroll_ = 0;
            rebuildSeasonEpisodes();
            return;
        }
        if ((kDown & HidNpadButton_R) && sg.seasons.size() > 1) {
            selectedSeasonIdx_ = (selectedSeasonIdx_ + 1) % static_cast<int>(sg.seasons.size());
            selectedEpIdx_ = 0;
            epScroll_ = 0;
            rebuildSeasonEpisodes();
            return;
        }

        int epCount = static_cast<int>(seasonEpisodeChannels_.size());
        if (epCount > 0) {
            int prevEp = selectedEpIdx_;
            if ((kDir & HidNpadButton_AnyLeft) || (kDir & HidNpadButton_AnyUp)) {
                selectedEpIdx_ = std::max(0, selectedEpIdx_ - 1);
            } else if ((kDir & HidNpadButton_AnyRight) || (kDir & HidNpadButton_AnyDown)) {
                selectedEpIdx_ = std::min(epCount - 1, selectedEpIdx_ + 1);
            }
            if (selectedEpIdx_ != prevEp) epFocusTick_ = SDL_GetTicks();
            constexpr int visibleCards = 4;
            if (selectedEpIdx_ < epScroll_) epScroll_ = selectedEpIdx_;
            if (selectedEpIdx_ >= epScroll_ + visibleCards) epScroll_ = selectedEpIdx_ - visibleCards + 1;
            if (epScroll_ < 0) epScroll_ = 0;

            if (kDown & HidNpadButton_A) {
                startPlayback(seasonEpisodeChannels_[selectedEpIdx_],
                              seasonEpisodeChannels_,
                              selectedEpIdx_,
                              activeSeriesIdx_,
                              AppMode::SeriesDetail);
            } else if (kDown & HidNpadButton_Y) {
                toggleSeriesFavorite(sg);
            }
        }
    }

    bool canShowSkipRecap(const hajin::StreamInfo& info) const {
        return !recapSkipped_ && info.seekable &&
               info.recapStartSec >= 0.0 && info.recapEndSec > info.recapStartSec &&
               info.positionSec >= info.recapStartSec && info.positionSec < info.recapEndSec;
    }

    bool canShowSkipIntro(const hajin::StreamInfo& info) const {
        return !introSkipped_ && info.seekable &&
               info.introStartSec >= 0.0 && info.introEndSec > info.introStartSec &&
               info.positionSec >= info.introStartSec && info.positionSec < info.introEndSec;
    }

    void triggerActiveSkip(const hajin::StreamInfo& info) {
        if (canShowSkipRecap(info)) {
            player_.seekTo(info.recapEndSec);
            recapSkipped_ = true;
            setToast(tr("Resumo pulado", "Recap skipped"), 1800);
        } else if (canShowSkipIntro(info)) {
            player_.seekTo(info.introEndSec);
            introSkipped_ = true;
            setToast(tr("Abertura pulada", "Intro skipped"), 1800);
        }
    }

    void executePlayerButton(PlayerControlBtn btn, Uint32 now) {
        switch (btn) {
            case PlayerControlBtn::Rewind:
                player_.seekRelative(-10.0);
                break;
            case PlayerControlBtn::PlayPause:
                if (player_.state() == hajin::PlayerState::Error ||
                    player_.state() == hajin::PlayerState::Ended) {
                    startPlaybackWithChannel(playingChannelSnapshot_, playingChannelIdx_, playingQueue_,
                                             playingQueuePos_, playingSeriesIdx_, playerReturnMode_, true);
                } else {
                    player_.togglePause();
                    saveCurrentPlaybackProgress(false);
                }
                break;
            case PlayerControlBtn::Forward:
                player_.seekRelative(10.0);
                break;
            case PlayerControlBtn::Lock:
                screenLocked_ = true;
                playerEpisodesOpen_ = false;
                showHudUntil_ = 0;
                showLockHintUntil_ = now + 2600;
                break;
            case PlayerControlBtn::Episodes:
                if (playingSeriesIdx_ >= 0 && !seasonEpisodeChannels_.empty()) {
                    playerEpisodesOpen_ = !playerEpisodesOpen_;
                    showHudUntil_ = now + 8000;
                } else {
                    setToast(tr("Disponível apenas ao assistir séries",
                                "Only available while watching series"), 2000);
                }
                break;
            case PlayerControlBtn::Next:
                playNextInQueue(1);
                break;
            case PlayerControlBtn::Audio:
                player_.toggleMute();
                break;
            case PlayerControlBtn::Aspect: {
                int next = (static_cast<int>(aspectMode_) + 1) % 3;
                aspectMode_ = static_cast<hajin::AspectMode>(next);
                setToast(std::string(tr("Tela: ", "Aspect: ")) + aspectModeLabel(aspectMode_), 1600);
                break;
            }
            case PlayerControlBtn::Favorite:
                if (playingChannelIdx_ >= 0) {
                    toggleFavoriteAt(static_cast<size_t>(playingChannelIdx_));
                }
                break;
            case PlayerControlBtn::Back:
                saveCurrentPlaybackProgress(false);
                player_.stop();
                player_.releaseBuffers();
                mode_ = playerReturnMode_;
                break;
        }
    }

    void handlePlayerInput(u64 kDown, u64 kHeld, u64 kDir, Uint32 now) {
        // Screen Lock mode: ignore accidental taps/buttons; hold B for 0.8s to unlock
        if (screenLocked_) {
            if (kDown) {
                showLockHintUntil_ = now + 3000;
            }
            if (kHeld & HidNpadButton_B) {
                if (bHoldStart_ == 0) bHoldStart_ = now;
                showLockHintUntil_ = now + 3000;
                if (now - bHoldStart_ >= 800) {
                    screenLocked_ = false;
                    bHoldStart_ = 0;
                    showHudUntil_ = now + 4500;
                    setToast(tr("Tela desbloqueada", "Screen unlocked"), 1800);
                }
            } else {
                bHoldStart_ = 0;
            }
            return;
        }

        hajin::StreamInfo info = player_.getInfo();

        // Contextual Skip Recap / Skip Intro shortcut via ZR
        if ((kDown & HidNpadButton_ZR) && (canShowSkipRecap(info) || canShowSkipIntro(info))) {
            triggerActiveSkip(info);
            return;
        }

        if (kDown || kDir) {
            showHudUntil_ = now + (playerEpisodesOpen_ ? 8000 : 4500);
        }

        // Prime Video in-player Episodes drawer mode
        if (playerEpisodesOpen_) {
            if ((kDown & HidNpadButton_B) || (kDir & HidNpadButton_AnyUp)) {
                playerEpisodesOpen_ = false;
                return;
            }
            if (playingSeriesIdx_ >= 0 && playingSeriesIdx_ < static_cast<int>(allSeries_.size())) {
                const auto& sg = allSeries_[playingSeriesIdx_];
                if ((kDown & HidNpadButton_L) && sg.seasons.size() > 1) {
                    selectedSeasonIdx_ = (selectedSeasonIdx_ + static_cast<int>(sg.seasons.size()) - 1) %
                                         static_cast<int>(sg.seasons.size());
                    rebuildSeasonEpisodes();
                    playerEpCursor_ = 0;
                    playerEpScroll_ = 0;
                    return;
                }
                if ((kDown & HidNpadButton_R) && sg.seasons.size() > 1) {
                    selectedSeasonIdx_ = (selectedSeasonIdx_ + 1) % static_cast<int>(sg.seasons.size());
                    rebuildSeasonEpisodes();
                    playerEpCursor_ = 0;
                    playerEpScroll_ = 0;
                    return;
                }
            }
            int cnt = static_cast<int>(seasonEpisodeChannels_.size());
            if (cnt > 0) {
                if (kDir & HidNpadButton_AnyLeft) {
                    playerEpCursor_ = std::max(0, playerEpCursor_ - 1);
                    clampPlayerEpisodeScroll();
                } else if (kDir & HidNpadButton_AnyRight) {
                    playerEpCursor_ = std::min(cnt - 1, playerEpCursor_ + 1);
                    clampPlayerEpisodeScroll();
                } else if (kDown & HidNpadButton_A) {
                    startPlayback(seasonEpisodeChannels_[playerEpCursor_],
                                  seasonEpisodeChannels_,
                                  playerEpCursor_,
                                  playingSeriesIdx_,
                                  playerReturnMode_);
                }
            }
            return;
        }

        // Normal clean player controls
        if (kDown & HidNpadButton_B) {
            saveCurrentPlaybackProgress(false);
            player_.stop();
            player_.releaseBuffers();
            mode_ = playerReturnMode_;
            return;
        }

        if (kDown & HidNpadButton_Plus) {
            executePlayerButton(PlayerControlBtn::PlayPause, now);
            return;
        }

        if (kDown & HidNpadButton_Minus) {
            executePlayerButton(PlayerControlBtn::Lock, now);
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
        if (kDown & HidNpadButton_X) {
            executePlayerButton(PlayerControlBtn::Aspect, now);
            return;
        }
        if (kDown & HidNpadButton_Y) {
            executePlayerButton(PlayerControlBtn::Favorite, now);
            return;
        }
        if (kDown & HidNpadButton_ZL) {
            playNextInQueue(-1);
            return;
        }
        if (kDown & HidNpadButton_ZR) {
            playNextInQueue(1);
            return;
        }

        // Down arrow opens the Prime Video Episodes drawer directly when watching a series!
        if (kDir & HidNpadButton_AnyDown) {
            if (playingSeriesIdx_ >= 0 && !seasonEpisodeChannels_.empty()) {
                playerEpisodesOpen_ = true;
                showHudUntil_ = now + 8000;
            }
            return;
        }

        // Left / Right move focus across the clean player buttons when HUD is visible, or seek when hidden
        bool hudVisible = (now < showHudUntil_) || (player_.state() == hajin::PlayerState::Paused);
        if (kDir & HidNpadButton_AnyLeft) {
            if (hudVisible) {
                focusedPlayerBtn_ = (focusedPlayerBtn_ + NUM_PLAYER_BTNS - 1) % NUM_PLAYER_BTNS;
            } else {
                player_.seekRelative(-10.0);
            }
        } else if (kDir & HidNpadButton_AnyRight) {
            if (hudVisible) {
                focusedPlayerBtn_ = (focusedPlayerBtn_ + 1) % NUM_PLAYER_BTNS;
            } else {
                player_.seekRelative(10.0);
            }
        }

        if (kDown & HidNpadButton_A) {
            executePlayerButton(static_cast<PlayerControlBtn>(focusedPlayerBtn_), now);
        }
    }

    void handleTouch(int tx, int ty, bool isMotion, Uint32 now) {
        if (updateModalOpen_) {
            handleUpdateModalTouch(tx, ty, isMotion);
            return;
        }
        if (spoilerConfirmCommentId_ != 0) {
            if (!isMotion) {
                int mx = (SCREEN_W - 540) / 2, my = (SCREEN_H - 240) / 2;
                if (ty >= my + 158 && ty <= my + 214) {
                    if (tx >= mx + 32 && tx <= mx + 264) {
                        handleSpoilerConfirmInput(HidNpadButton_A);
                    } else if (tx >= mx + 276 && tx <= mx + 508) {
                        handleSpoilerConfirmInput(HidNpadButton_B);
                    }
                } else if (tx < mx || tx > mx + 540 || ty < my || ty > my + 240) {
                    handleSpoilerConfirmInput(HidNpadButton_B);
                }
            }
            return;
        }
        if (authModalOpen_) {
            if (!isMotion) {
                int mw = 560, mh = 430;
                int mx = (SCREEN_W - mw) / 2, my = (SCREEN_H - mh) / 2;
                if (tx < mx || tx > mx + mw || ty < my || ty > my + mh) {
                    authModalOpen_ = false;
                    return;
                }
                // Mode pills: Entrar / Criar Conta / Login Admin
                if (ty >= my + 18 && ty <= my + 60) {
                    for (int m = 0; m < 3; ++m) {
                        int px = mx + 24 + m * 172;
                        if (tx >= px && tx <= px + 164) {
                            authMode_ = m;
                            authRow_ = 0;
                            return;
                        }
                    }
                }
                // Fields & Submit button
                if (tx >= mx + 28 && tx <= mx + mw - 28) {
                    if (ty >= my + 100 && ty <= my + 162) { authRow_ = 0; handleAuthModalInput(HidNpadButton_A, 0); return; }
                    if (ty >= my + 172 && ty <= my + 234) { authRow_ = 1; handleAuthModalInput(HidNpadButton_A, 0); return; }
                    if (authMode_ == 1 && ty >= my + 244 && ty <= my + 306) { authRow_ = 2; handleAuthModalInput(HidNpadButton_A, 0); return; }
                    int btnY = (authMode_ == 1) ? (my + 326) : (my + 264);
                    if (ty >= btnY - 4 && ty <= btnY + 54) { executeAuthSubmit(); return; }
                }
            }
            return;
        }
        if (splashActive_) {
            if (!isMotion) {
                splashActive_ = false;
                tabAnimStartTick_ = now;
                if (!(currentTab_ == AppTab::Visual && designSection_ == 3)) {
                    releaseSplashBg();
                }
            }
            return;
        }
        if (loader_.active.load()) return;

        // Player touchscreen interaction
        if (mode_ == AppMode::Player) {
            if (isMotion) return;

            // Screen Locked: only the side circular padlock button responds!
            if (screenLocked_) {
                int ldx = tx - 64;
                int ldy = ty - 360;
                if (now < showLockHintUntil_ && (ldx * ldx + ldy * ldy) <= 44 * 44) {
                    screenLocked_ = false;
                    showHudUntil_ = now + 4500;
                    setToast(tr("Tela desbloqueada", "Screen unlocked"), 1800);
                } else {
                    showLockHintUntil_ = now + 3200;
                }
                return;
            }

            hajin::StreamInfo info = player_.getInfo();
            // Floating Skip Recap / Skip Intro button (bottom right, above controls)
            if ((canShowSkipRecap(info) || canShowSkipIntro(info)) &&
                tx >= 980 && tx <= 1252 && ty >= 516 && ty <= 568) {
                triggerActiveSkip(info);
                return;
            }

            // Prime Video episodes drawer touch
            if (playerEpisodesOpen_) {
                if (ty < 460) {
                    playerEpisodesOpen_ = false;
                    return;
                }
                if (ty >= 530 && ty <= 666) {
                    int col = (tx - 36) / 304;
                    int idx = playerEpScroll_ + col;
                    if (col >= 0 && col < 4 && idx >= 0 && idx < static_cast<int>(seasonEpisodeChannels_.size())) {
                        startPlayback(seasonEpisodeChannels_[idx], seasonEpisodeChannels_, idx,
                                      playingSeriesIdx_, playerReturnMode_);
                    }
                }
                return;
            }

            bool hudVisible = (now < showHudUntil_) || (player_.state() == hajin::PlayerState::Paused);
            if (!hudVisible) {
                showHudUntil_ = now + 4500;
                return;
            }

            showHudUntil_ = now + 4500;

            // Side floating circular Lock button (left edge, vertically centered at 64, 360)
            {
                int ldx = tx - 64;
                int ldy = ty - 360;
                if (ldx * ldx + ldy * ldy <= 36 * 36) {
                    focusedPlayerBtn_ = static_cast<int>(PlayerControlBtn::Lock);
                    executePlayerButton(PlayerControlBtn::Lock, now);
                    return;
                }
            }

            // Center Play / Rewind / Forward circular buttons
            if (ty >= 310 && ty <= 410) {
                if (tx >= 470 && tx <= 550) { executePlayerButton(PlayerControlBtn::Rewind, now); return; }
                if (tx >= 596 && tx <= 684) { executePlayerButton(PlayerControlBtn::PlayPause, now); return; }
                if (tx >= 730 && tx <= 810) { executePlayerButton(PlayerControlBtn::Forward, now); return; }
            }

            // Clickable progress bar (seek directly)
            if (!info.isLive && info.seekable && info.durationSec > 0.0 &&
                tx >= 36 && tx <= SCREEN_W - 36 && ty >= 596 && ty <= 628) {
                double frac = static_cast<double>(tx - 36) / static_cast<double>(SCREEN_W - 72);
                player_.seekTo(std::clamp(frac, 0.0, 1.0) * info.durationSec);
                return;
            }

            // Bottom clean action buttons row (6 balanced buttons; Lock is on the left side!)
            if (ty >= 646 && ty <= 708) {
                int bx = 28;
                const PlayerControlBtn rowBtns[6] = {
                    PlayerControlBtn::Episodes,
                    PlayerControlBtn::Next,
                    PlayerControlBtn::Audio,
                    PlayerControlBtn::Aspect,
                    PlayerControlBtn::Favorite,
                    PlayerControlBtn::Back
                };
                for (int i = 0; i < 6; ++i) {
                    int bw = 194;
                    if (tx >= bx && tx <= bx + bw) {
                        focusedPlayerBtn_ = static_cast<int>(rowBtns[i]);
                        executePlayerButton(rowBtns[i], now);
                        return;
                    }
                    bx += bw + 12;
                }
                return;
            }

            // Tap empty video area toggles HUD off
            showHudUntil_ = 0;
            return;
        }

        // Series Detail touchscreen interaction
        if (mode_ == AppMode::SeriesDetail) {
            if (isMotion) return;
            // Back button top-left
            if (tx >= 28 && tx <= 148 && ty >= 22 && ty <= 62) {
                mode_ = AppMode::Browser;
                return;
            }
            // Play first/selected button
            if (tx >= 28 && tx <= 290 && ty >= 234 && ty <= 288 && !seasonEpisodeChannels_.empty()) {
                startPlayback(seasonEpisodeChannels_[selectedEpIdx_], seasonEpisodeChannels_,
                              selectedEpIdx_, activeSeriesIdx_, AppMode::SeriesDetail);
                return;
            }
            // Favorite Series button next to Play button
            if (tx >= 302 && tx <= 536 && ty >= 234 && ty <= 288 && activeSeriesIdx_ >= 0 &&
                activeSeriesIdx_ < static_cast<int>(allSeries_.size())) {
                toggleSeriesFavorite(allSeries_[activeSeriesIdx_]);
                return;
            }
            // Comments toggle button right next to Favorite button
            if (tx >= 548 && tx <= 796 && ty >= 234 && ty <= 288) {
                seriesShowComments_ = !seriesShowComments_;
                seriesCommentIdx_ = 0;
                return;
            }
            if (seriesShowComments_ && activeSeriesIdx_ >= 0 && activeSeriesIdx_ < static_cast<int>(allSeries_.size())) {
                if (ty >= 312 && ty <= 362 && tx >= 920) {
                    tryAddSeriesComment(allSeries_[activeSeriesIdx_].name);
                    return;
                }
                return;
            }
            // Season pills (y: 326..364)
            if (ty >= 322 && ty <= 368 && activeSeriesIdx_ >= 0 &&
                activeSeriesIdx_ < static_cast<int>(allSeries_.size())) {
                const auto& sg = allSeries_[activeSeriesIdx_];
                int sx = 28;
                for (size_t i = 0; i < sg.seasons.size(); ++i) {
                    int sw = 136;
                    if (tx >= sx && tx <= sx + sw) {
                        selectedSeasonIdx_ = static_cast<int>(i);
                        selectedEpIdx_ = 0;
                        epScroll_ = 0;
                        rebuildSeasonEpisodes();
                        return;
                    }
                    sx += sw + 10;
                }
            }
            // Bottom Prime Video episodes cards (y: 416..636)
            if (ty >= 412 && ty <= 646) {
                int col = (tx - 28) / 308;
                int idx = epScroll_ + col;
                if (col >= 0 && col < 4 && idx >= 0 && idx < static_cast<int>(seasonEpisodeChannels_.size())) {
                    selectedEpIdx_ = idx;
                    startPlayback(seasonEpisodeChannels_[idx], seasonEpisodeChannels_,
                                  idx, activeSeriesIdx_, AppMode::SeriesDetail);
                }
            }
            return;
        }

        // Design Tab (Nintendo Switch OS Layout): Touch for sidebar, theme cards, Color Wheel, effects, language & reset!
        if (currentTab_ == AppTab::Visual && !menuOpen_) {
            // Color Wheel drag/tap when inside Section 1 ("Cores do Sistema")
            if (designSection_ == 1) {
                double dx = tx - WHEEL_CX;
                double dy = ty - WHEEL_CY;
                double dist = std::sqrt(dx * dx + dy * dy);
                if (dist <= WHEEL_RADIUS + 18) {
                    focusPane_ = FocusPane::Items;
                    visualFocus_ = VisualFocus::ColorWheel;
                    wheelNormX_ = dx / WHEEL_RADIUS;
                    wheelNormY_ = dy / WHEEL_RADIUS;
                    updateAccentFromWheel(!isMotion);
                    colorDirty_ = isMotion;
                    return;
                }
            }
            if (isMotion) return;

            // Left Switch OS Sidebar (x: 24..314, 7 sections starting y=114, pitch 50)
            if (tx >= 24 && tx <= 314 && ty >= 114 && ty <= 466) {
                int idx = (ty - 114) / 50;
                if (idx >= 0 && idx < 7) {
                    designSection_ = idx;
                    focusPane_ = FocusPane::Groups;
                    if (designSection_ == 3) {
                        designSplashCursor_ = std::clamp(config_.splashStyle, 0, NUM_WELCOME_STYLES - 1);
                        ensureSplashBgLoaded(designSplashCursor_);
                    } else if (designSection_ == 6) {
                        designLayoutCursor_ = std::clamp(config_.uiLayout, 0, NUM_UI_LAYOUTS - 1);
                        ensureLayoutAssetsLoaded();
                    }
                    return;
                }
            }

            // Bottom-right "Testar Abertura" button inside Section 3 Live Welcome Preview
            if (designSection_ == 3 && tx >= 690 && tx <= 1226 && ty >= 566 && ty <= 638) {
                replayWelcomeSplash();
                return;
            }

            // Right Switch OS Detail Panel controls
            if (tx >= 330 && tx <= 1256 && ty >= 86 && ty <= 454) {
                focusPane_ = FocusPane::Items;
                if (designSection_ == 0 && ty >= 146 && ty <= 448) {
                    int col = (tx - 352) / 223;
                    int row = (ty - 148) / 74;
                    if (col >= 0 && col < 4 && row >= 0 && row < 4) {
                        int idx = row * 4 + col;
                        if (idx >= 0 && idx < NUM_THEME_PRESETS) {
                            setThemePreset(idx);
                            return;
                        }
                    }
                } else if (designSection_ == 1 && ty >= 316 && ty <= 376) {
                    for (int i = 0; i < NUM_COLOR_PRESETS; ++i) {
                        int px = 656 + i * 64;
                        int py = 344;
                        if ((tx - px) * (tx - px) + (ty - py) * (ty - py) <= 24 * 24) {
                            selectedPresetIdx_ = i;
                            visualFocus_ = VisualFocus::Presets;
                            const auto& pr = COLOR_PRESETS[i];
                            setAccentRgb(pr.r, pr.g, pr.b, true);
                            rgbToWheelPos(pr.r, pr.g, pr.b, wheelNormX_, wheelNormY_);
                            setToast(std::string(tr("Cor aplicada: ", "Color applied: ")) +
                                     (isEn() ? pr.nameEn : pr.namePt), 2000);
                            return;
                        }
                    }
                } else if (designSection_ == 2) {
                    const int rowYs[4] = {166, 236, 306, 376};
                    for (int r = 0; r < 4; ++r) {
                        if (ty >= rowYs[r] - 6 && ty <= rowYs[r] + 54) {
                            designEffectRow_ = r;
                            int optCount = (r == 1 || r == 3) ? 4 : 3;
                            int optW = (r == 1 || r == 3) ? 136 : 182;
                            int optStep = (r == 1 || r == 3) ? 144 : 194;
                            for (int c = 0; c < optCount; ++c) {
                                int bx = 640 + c * optStep;
                                if (tx >= bx && tx <= bx + optW) {
                                    if (r == 0) setCornerStyle(c);
                                    else if (r == 1) setEffectsMode(c);
                                    else if (r == 2) setFocusStyle(c);
                                    else setDisplayProfile(c);
                                    return;
                                }
                            }
                        }
                    }
                } else if (designSection_ == 3) {
                    // Top-right "[Y] Testar Abertura" pill
                    if (tx >= 980 && tx <= 1236 && ty >= 96 && ty <= 142) {
                        replayWelcomeSplash();
                        return;
                    }
                    // 5x2 Grid of 10 Welcome Opening styles
                    if (ty >= 156 && ty <= 444) {
                        int col = (tx - 352) / 178;
                        int row = (ty - 158) / 142;
                        if (col >= 0 && col < 5 && row >= 0 && row < 2) {
                            int idx = row * 5 + col;
                            if (idx >= 0 && idx < NUM_WELCOME_STYLES) {
                                setSplashStyle(idx);
                                return;
                            }
                        }
                    }
                } else if (designSection_ == 4 && ty >= 192 && ty <= 324) {
                    if (tx >= 354 && tx <= 778) {
                        config_.language = "pt-BR";
                        hajin::saveConfig(config_);
                        text_.clearCache();
                        setToast("Idioma alterado para Português (Brasil)", 2200);
                        return;
                    }
                    if (tx >= 792 && tx <= 1222) {
                        config_.language = "en";
                        hajin::saveConfig(config_);
                        text_.clearCache();
                        setToast("Language changed to English (US)", 2200);
                        return;
                    }
                } else if (designSection_ == 5 && ty >= 322 && ty <= 382 && tx >= 354 && tx <= 740) {
                    resetDesignDefaults();
                    return;
                } else if (designSection_ == 6 && ty >= 150 && ty <= 448) {
                    int col = (tx - 352) / 223;
                    int row = (ty - 152) / 100;
                    if (col >= 0 && col < 4 && row >= 0 && row < 3) {
                        int idx = row * 4 + col;
                        if (idx >= 0 && idx < NUM_UI_LAYOUTS) {
                            setUiLayout(idx);
                            return;
                        }
                    }
                }
            }
        }

        if (isMotion) return;

        // Touch handling when Nested NX-Mod-Manager ContextMenu Drawer is open
        if (menuOpen_) {
            const int drawerW = 468;
            const int drawerX = SCREEN_W - drawerW;
            if (tx < drawerX) {
                closeContextMenu();
                return;
            }
            // Drawer bottom-right "(B) Voltar" capsule pill
            if (ty >= 642 && tx >= SCREEN_W - 180) {
                popMenuLevel(now);
                return;
            }
            auto rows = buildMenuRows(activeMenuPage());
            int cnt = static_cast<int>(rows.size());
            int& selIdx = activeMenuSelectedIdx();
            int& scrOff = activeMenuScrollOffset();
            constexpr int maxVis = 7;
            for (int vi = 0; vi < maxVis; ++vi) {
                int idx = scrOff + vi;
                if (idx >= cnt) break;
                int ry = 88 + vi * 74;
                if (ty >= ry && ty <= ry + 68) {
                    selIdx = idx;
                    menuSelectedIdx_ = idx;
                    menuFocusTick_ = now;
                    executeContextMenuRow(rows[idx], now);
                    return;
                }
            }
            return;
        }

        bool isDedicatedSwitchScreen = (currentTab_ == AppTab::Updates ||
                                        currentTab_ == AppTab::WhatsNew ||
                                        currentTab_ == AppTab::Lists ||
                                        currentTab_ == AppTab::About);

        // Bottom bar Switch CapsuleHints shortcuts: (X) Menu & (-) Buscar
        if (!isDedicatedSwitchScreen && ty >= SCREEN_H - 50 && currentTab_ != AppTab::Live) {
            if (tx >= 1140) {
                openContextMenu(now, MenuPageId::Root);
                return;
            }
            if (tx >= 980 && tx < 1140) {
                triggerSearchKeyboard();
                return;
            }
        }

        // NX-Mod-Manager GlobalHeader Navigation Capsule: 5 icons inside left capsule + right status capsule -> Menu
        if (ty >= 8 && ty <= 68) {
            if (!isDedicatedSwitchScreen) {
                for (int i = 0; i < NUM_TOP_ICONS; ++i) {
                    int icx = 80 + i * 52;
                    int icy = 37;
                    if ((tx - icx) * (tx - icx) + (ty - icy) * (ty - icy) <= 24 * 24) {
                        switchTab(topIconTab(i));
                        return;
                    }
                }
            }
            // Tapping right Status Capsule opens ContextMenu (X)
            if (tx >= 920) {
                openContextMenu(now, MenuPageId::Root);
                return;
            }
        }

        if (currentTab_ == AppTab::About) {
            // Left 6 Topic Pills (x: 28..312, y: 92..572)
            if (tx >= 24 && tx <= 318 && ty >= 88 && ty <= 576) {
                int idx = (ty - 92) / 78;
                if (idx >= 0 && idx < 6) aboutSelectedIdx_ = idx;
                return;
            }
            // Bottom-Right "(B) Voltar" pill
            if (tx >= 1090 && tx <= 1260 && ty >= 648 && ty <= 708) {
                popTabBack();
                return;
            }
            return;
        }

        // Guest Account / Admin Login touchscreen buttons
        if (currentTab_ == AppTab::Account &&
            (loggedInUserIdx_ < 0 || loggedInUserIdx_ >= static_cast<int>(users_.size()))) {
            if (ty >= 356 && ty <= 418) {
                if (tx >= 296 && tx <= 514) { openAuthModal(0); return; }
                if (tx >= 530 && tx <= 748) { openAuthModal(1); return; }
                if (tx >= 764 && tx <= 986) { openAuthModal(2); return; }
            }
            return;
        }

        if (currentTab_ == AppTab::Updates || currentTab_ == AppTab::WhatsNew) {
            // Left Version Pills (x: 28..312, y: 92..572, 6 visible rows @ 78px pitch)
            if (tx >= 24 && tx <= 318 && ty >= 88 && ty <= 576) {
                int rel = (ty - 92) / 78;
                int idx = whatsNewScroll_ + rel;
                if (idx >= 0 && idx < static_cast<int>(releaseHistory_.size())) {
                    whatsNewSelectedIdx_ = idx;
                }
                return;
            }
            // Top-Right inline OTA Check / Update button inside right panel (x: 960..1230, y: 108..154)
            if (tx >= 960 && tx <= 1236 && ty >= 104 && ty <= 158) {
                if (updatePhase_ == UpdatePhase::UpdateAvailable) {
                    startUpdateDownload();
                    updateModalOpen_ = true;
                } else if (updatePhase_ != UpdatePhase::Checking && updatePhase_ != UpdatePhase::Downloading) {
                    startUpdateCheck(true);
                }
                return;
            }
            // Bottom-Right "(B) Voltar" button (x: 1090..1256, y: 652..704)
            if (tx >= 1090 && tx <= 1260 && ty >= 648 && ty <= 708) {
                popTabBack();
                return;
            }
            return;
        }

        if (currentTab_ == AppTab::Feedback) {
            // Left Form Column (x: 40..720)
            if (tx >= 40 && tx <= 720) {
                feedbackPane_ = 0;
                // Row 0: 5 Stars (x: 56 + i*66, y: 172..222)
                if (ty >= 168 && ty <= 228) {
                    int starIdx = (tx - 56) / 66;
                    if (starIdx >= 0 && starIdx < 5) {
                        feedbackRow_ = 0;
                        feedbackRating_ = starIdx + 1;
                        feedbackFocusTick_ = now;
                    }
                    return;
                }
                // Row 1: 4 Kind pills (y: 266..304)
                if (ty >= 262 && ty <= 308) {
                    int px = 56;
                    for (int i = 0; i < 4; ++i) {
                        int pw = 154;
                        if (tx >= px && tx <= px + pw) {
                            feedbackRow_ = 1;
                            feedbackKindIdx_ = i;
                            feedbackFocusTick_ = now;
                            return;
                        }
                        px += pw + 10;
                    }
                }
                // Row 2: 5 Area pills (y: 344..382)
                if (ty >= 340 && ty <= 386) {
                    int px = 56;
                    for (int i = 0; i < 5; ++i) {
                        int pw = 122;
                        if (tx >= px && tx <= px + pw) {
                            feedbackRow_ = 2;
                            feedbackAreaIdx_ = i;
                            feedbackFocusTick_ = now;
                            return;
                        }
                        px += pw + 9;
                    }
                }
                // Row 3: Comment input box (x: 56..704, y: 416..530)
                if (ty >= 412 && ty <= 534 && tx >= 56 && tx <= 704) {
                    feedbackRow_ = 3;
                    openFeedbackCommentKeyboard();
                    return;
                }
                // Row 4: Submit & Clear buttons (y: 550..602)
                if (ty >= 546 && ty <= 606) {
                    if (tx >= 56 && tx <= 356) {
                        feedbackRow_ = 4;
                        feedbackBtnIdx_ = 0;
                        submitCurrentFeedback();
                    } else if (tx >= 372 && tx <= 516) {
                        feedbackRow_ = 4;
                        feedbackBtnIdx_ = 1;
                        feedbackRating_ = 5;
                        feedbackKindIdx_ = 0;
                        feedbackAreaIdx_ = 0;
                        feedbackDraftMessage_.clear();
                        setToast(tr("Formulário limpo.", "Form cleared."));
                    }
                    return;
                }
                return;
            }

            // Right Summary & Saved Reviews Column (x: 744..1240)
            if (tx >= 744 && tx <= 1240) {
                // Optional Webhook button (x: 1054..1224, y: 158..190)
                if (tx >= 1048 && tx <= 1228 && ty >= 154 && ty <= 194) {
                    openFeedbackWebhookKeyboard();
                    return;
                }
                // Saved reviews list (3 cards: y = 302 + i * 116, h = 104)
                if (ty >= 302 && ty <= 650 && !feedbacks_.empty()) {
                    int rel = (ty - 302) / 116;
                    int idx = feedbackScroll_ + rel;
                    if (rel >= 0 && rel < 3 && idx >= 0 && idx < static_cast<int>(feedbacks_.size())) {
                        feedbackPane_ = 1;
                        feedbackSelectedIdx_ = idx;
                        feedbackFocusTick_ = now;
                    }
                }
            }
            return;
        }

        if (currentTab_ == AppTab::Search) {
            // 1. Search bar (x: 240..1040, y: 136..184)
            if (ty >= 132 && ty <= 188 && tx >= 240 && tx <= 1040) {
                searchFocusZone_ = 0;
                if (!globalSearchQuery_.empty() && tx >= 948) {
                    executeGlobalSearch("", false);
                    setToast(tr("Busca limpa.", "Search cleared."));
                } else {
                    openGlobalSearchKeyboard();
                }
                return;
            }
            // 2. Buscas recentes chips (y: 220..258)
            if (!recentSearches_.empty() && ty >= 220 && ty <= 258 && tx >= 240) {
                int cx = 240;
                int shown = visibleRecentChipsCount();
                for (int i = 0; i < shown; ++i) {
                    int cw = std::clamp(text_.measureWidth(text_.small(), recentSearches_[i]) + 28, 64, 170);
                    if (tx >= cx && tx <= cx + cw) {
                        searchFocusZone_ = 1;
                        searchRecentIdx_ = i;
                        std::string picked = recentSearches_[i];
                        executeGlobalSearch(picked, true);
                        return;
                    }
                    cx += cw + 10;
                }
                // "Limpar" chip
                std::string clrLabel = tr("Limpar", "Clear");
                int clrw = text_.measureWidth(text_.small(), clrLabel) + 28;
                if (tx >= cx && tx <= cx + clrw) {
                    recentSearches_.clear();
                    hajin::saveRecentSearches(recentSearches_);
                    searchRecentIdx_ = 0;
                    searchFocusZone_ = 0;
                    setToast(tr("Buscas recentes limpas.", "Recent searches cleared."));
                    return;
                }
            }
            // Quick Discovery Chips when search query is empty (y: 274..314: ★ Melhores Séries | 2026 | Terror | Comédia | Desenho | Animes)
            if (globalSearchQuery_.empty() && ty >= 272 && ty <= 318 && tx >= 240) {
                const char* discTerms[6] = {"Melhores Séries", "2026", "Terror", "Comédia", "Desenho", "Animes"};
                int dx = 240;
                for (int i = 0; i < 6; ++i) {
                    std::string lbl = (i == 0) ? tr("★ Melhores Séries", "★ Top Series") : discTerms[i];
                    int dw = text_.measureWidth(text_.small(), lbl) + 28;
                    if (tx >= dx && tx <= dx + dw) {
                        executeGlobalSearch(discTerms[i], true);
                        searchFocusZone_ = searchFilteredResults_.empty() ? 0 : 2;
                        searchFocusTick_ = now;
                        return;
                    }
                    dx += dw + 10;
                }
            }
            // 3. Result Filter Pills (y: 270..308, when query is non-empty: 6 filters incl. ★ Melhores Séries!)
            if (!globalSearchQuery_.empty() && ty >= 270 && ty <= 308 && tx >= 40) {
                const char* filterNames[6] = {
                    tr("Tudo", "All"),
                    tr("Filmes", "Movies"),
                    tr("Séries", "Series"),
                    tr("Canais", "Channels"),
                    tr("Eventos", "Events"),
                    tr("★ Melhores Séries", "★ Top Series")
                };
                int fx = 40;
                for (int i = 0; i < 6; ++i) {
                    std::string lbl = std::string(filterNames[i]) + " (" + std::to_string(searchCounts_[i]) + ")";
                    int fw = text_.measureWidth(text_.small(), lbl) + 24;
                    if (tx >= fx && tx <= fx + fw) {
                        searchFilter_ = i;
                        applySearchFilter(true);
                        searchFocusZone_ = searchFilteredResults_.empty() ? 0 : 2;
                        searchFocusTick_ = now;
                        return;
                    }
                    fx += fw + 8;
                }
            }
            // 4. Result Cards Grid (5 cols x 2 rows, y: 318..670)
            if (!searchFilteredResults_.empty() && ty >= 318 && ty <= 670 && tx >= 40) {
                int col = (tx - 40) / 243;
                int row = (ty - 318) / 176;
                if (col >= 0 && col < 5 && row >= 0 && row < 2) {
                    int idx = (searchScrollRow_ + row) * 5 + col;
                    if (idx >= 0 && idx < static_cast<int>(searchFilteredResults_.size())) {
                        searchFocusZone_ = 2;
                        searchSelectedIdx_ = idx;
                        openSearchResult(searchFilteredResults_[idx]);
                    }
                }
            }
            return;
        }

        if (currentTab_ == AppTab::Events) {
            // 3 horizontal event rows at y = 216, 374, 532 (height ~126 each)
            const int rowYs[3] = {216, 374, 532};
            for (int r = 0; r < 3; ++r) {
                if (ty >= rowYs[r] && ty <= rowYs[r] + 128) {
                    const auto& b = eventsBucket(r);
                    int col = (tx - 28) / 308;
                    int idx = eventsScroll_[r] + col;
                    if (col >= 0 && col < 4 && idx >= 0 && idx < static_cast<int>(b.size())) {
                        eventsRow_ = r;
                        eventsCursor_[r] = idx;
                        openLiveChannelFromEvent(allEvents_[b[idx]].channelIndex);
                    }
                    return;
                }
            }
            return;
        }

        if (currentTab_ == AppTab::Catalog) {
            if (config_.uiLayout > 0) {
                // Veltrium Silk Glass (Layout #9): One-Click Accent Swatch Dots at bottom-left + Workspace shortcuts!
                if (config_.uiLayout == 9) {
                    static constexpr SDL_Color silkSwatches[4] = {
                        {236, 240, 248, 255}, {0, 216, 255, 255}, {139, 92, 246, 255}, {255, 46, 126, 255}
                    };
                    static const char* silkNamesPt[4] = {"Chrome Prata", "Ciano Elétrico", "Violeta Real", "Carmesim Neon"};
                    static const char* silkNamesEn[4] = {"Silver Chrome", "Electric Cyan", "Royal Violet", "Neon Crimson"};
                    if (ty >= 604 && ty <= 656 && tx >= 34 && tx <= 246) {
                        for (int i = 0; i < 4; ++i) {
                            int dx = 61 + i * 42;
                            int dy = 630;
                            if ((tx - dx) * (tx - dx) + (ty - dy) * (ty - dy) <= 18 * 18) {
                                veltriumAccentIdx_ = i;
                                setAccentRgb(silkSwatches[i].r, silkSwatches[i].g, silkSwatches[i].b, true);
                                setToast(std::string("Veltrium Silk: ") + (isEn() ? silkNamesEn[i] : silkNamesPt[i]), 1800);
                                return;
                            }
                        }
                    }
                    // Sidebar WORKSPACE quick taps (x: 34..246, y: 392..574)
                    if (tx >= 34 && tx <= 246 && ty >= 392 && ty <= 574) {
                        int wi = (ty - 392) / 36;
                        if (wi == 0) switchTab(AppTab::History);
                        else if (wi == 1) switchTab(AppTab::Favorites);
                        else if (wi == 2) switchTab(AppTab::Lists);
                        else if (wi == 3) switchTab(AppTab::Visual);
                        else if (wi == 4) switchTab(AppTab::About);
                        return;
                    }
                }
                // Touch support for all 9 copied UI layouts!
                if (ty >= 82 && ty <= 130 && tx >= 980 && tx <= 1256) {
                    setUiLayout((config_.uiLayout + 1) % NUM_UI_LAYOUTS);
                    return;
                }
                const auto& pool = catalogSubItems_.empty() ? catalogTrending_ : catalogSubItems_;
                int cnt = static_cast<int>(pool.size());
                int maxSlots = (config_.uiLayout == 3 || config_.uiLayout == 6) ? 4
                               : ((config_.uiLayout == 5) ? 5 : std::max(1, cnt));
                if (tx < 360) {
                    customLayoutIdx_ = (customLayoutIdx_ + maxSlots - 1) % maxSlots;
                    catalogFocusTick_ = now;
                } else if (tx > 920) {
                    customLayoutIdx_ = (customLayoutIdx_ + 1) % maxSlots;
                    catalogFocusTick_ = now;
                } else if (cnt > 0) {
                    const auto& it = pool[customLayoutIdx_ % cnt];
                    if (it.isSeries) openSeriesDetail(it.index);
                    else {
                        std::vector<size_t> q = {it.index};
                        startPlayback(it.index, q, 0, -1, AppMode::Browser);
                    }
                }
                return;
            }
            // Sub-nav 12-Theme scrollable pill bar (y: 156..200)
            if (ty >= 156 && ty <= 200) {
                if (tx >= 996 && tx <= 1250) {
                    if (catalogSubView_ == CatalogSubView::Hub && searchQuery_.empty()) {
                        triggerSearchKeyboard();
                    } else {
                        catalogShowcaseMode_ = !catalogShowcaseMode_;
                        setToast(catalogShowcaseMode_ ? tr("Modo Vitrine 3D!", "3D Showcase Mode!")
                                                      : tr("Modo Lista", "List Mode"), 1600);
                    }
                    return;
                }
                int subStart = std::clamp(static_cast<int>(catalogSubView_) - 3, 0, NUM_CATALOG_SUBS - 8);
                int px = 36;
                for (int k = 0; k < 8; ++k) {
                    int idx = subStart + k;
                    int pw = 114;
                    if (tx >= px && tx <= px + pw) {
                        catalogSubView_ = static_cast<CatalogSubView>(idx);
                        rebuildCatalogSubList(true);
                        catalogFocusTick_ = now;
                        seriesFocusTick_ = now;
                        return;
                    }
                    px += pw + 5;
                }
                return;
            }

            bool inHub = (catalogSubView_ == CatalogSubView::Hub && searchQuery_.empty());
            if (inHub) {
                const auto& contList = getContinueWatchingIndices();
                bool hasCont = !contList.empty();
                int themeCardTop = hasCont ? 396 : 272;
                int trendCardTop = hasCont ? 520 : 400;

                // Row 0 (TOP): Histórico — O que já vi & Onde parei (y: 230..366)
                if (hasCont && ty >= 224 && ty <= 368) {
                    int col = (tx - 28) / 206;
                    int idx = catalogContScroll_ + col;
                    if (col >= 0 && col < 6 && idx >= 0 && idx < static_cast<int>(contList.size())) {
                        catalogHubRow_ = 0;
                        catalogContIdx_ = idx;
                        const auto& he = history_[contList[idx]];
                        playFromHistoryIndex(contList[idx], he.completed);
                    }
                    return;
                }
                // Row 1 (MIDDLE): 6 Hub Theme cards (★ Melhores, 2026, Séries, Desenho, Terror, Comédia)
                if (ty >= themeCardTop - 4 && ty <= themeCardTop + 92) {
                    int col = (tx - 28) / 206;
                    if (col >= 0 && col < 6) {
                        static constexpr CatalogSubView hubMap[6] = {
                            CatalogSubView::TopRanked, CatalogSubView::Year2026, CatalogSubView::Series,
                            CatalogSubView::Kids,      CatalogSubView::Horror,   CatalogSubView::Comedy
                        };
                        catalogHubRow_ = 1;
                        catalogCatCardIdx_ = col;
                        catalogSubView_ = hubMap[col];
                        catalogShowcaseMode_ = true;
                        rebuildCatalogSubList(true);
                        catalogFocusTick_ = now;
                        seriesFocusTick_ = now;
                    }
                    return;
                }
                // Row 2 (BOTTOM): Em alta — Filmes & Séries
                if (ty >= trendCardTop - 4 && ty <= 676) {
                    int col = (tx - 28) / 206;
                    int idx = catalogTrendScroll_ + col;
                    if (col >= 0 && col < 6 && idx >= 0 && idx < static_cast<int>(catalogTrending_.size())) {
                        catalogHubRow_ = 2;
                        catalogTrendIdx_ = idx;
                        const auto& it = catalogTrending_[idx];
                        if (it.isSeries) openSeriesDetail(it.index);
                        else {
                            std::vector<size_t> q = {it.index};
                            startPlayback(it.index, q, 0, -1, AppMode::Browser);
                        }
                    }
                }
                return;
            }

            // Vitrine 3D Coverflow + Right Detail Sidebar touch (y: 204..664)
            if (catalogShowcaseMode_ && !catalogSubItems_.empty() && ty >= 204 && ty <= 664) {
                int cnt = static_cast<int>(catalogSubItems_.size());
                // Right Detail Sidebar action buttons (x: 784..1252)
                if (tx >= 784 && tx <= 1252 && ty >= 588 && ty <= 646) {
                    const auto& it = catalogSubItems_[catalogListIdx_];
                    if (tx <= 1012) {
                        if (it.isSeries) openSeriesDetail(it.index);
                        else {
                            std::vector<size_t> q = {it.index};
                            startPlayback(it.index, q, 0, -1, AppMode::Browser);
                        }
                    } else {
                        if (it.isSeries) toggleSeriesFavorite(allSeries_[it.index]);
                        else toggleFavoriteAt(it.index);
                        if (catalogSubView_ == CatalogSubView::TopRanked) rebuildCatalogSubList(false);
                    }
                    return;
                }
                // Left Stage Coverflow touch: left flank -> prev, right flank -> next, center zoomed poster -> open!
                if (tx >= 28 && tx <= 768) {
                    if (tx < 285) {
                        catalogListIdx_ = (catalogListIdx_ + cnt - 1) % cnt;
                        seriesFocusTick_ = now;
                        clampCatalogScrolls();
                    } else if (tx > 515) {
                        catalogListIdx_ = (catalogListIdx_ + 1) % cnt;
                        seriesFocusTick_ = now;
                        clampCatalogScrolls();
                    } else {
                        const auto& it = catalogSubItems_[catalogListIdx_];
                        if (it.isSeries) openSeriesDetail(it.index);
                        else {
                            std::vector<size_t> q = {it.index};
                            startPlayback(it.index, q, 0, -1, AppMode::Browser);
                        }
                    }
                }
                return;
            }

            // Sub-list touch (y: 214..664)
            if (ty >= 214 && ty <= 664) {
                int rel = (ty - 214) / 56;
                int idx = catalogListScroll_ + rel;
                if (idx >= 0 && idx < static_cast<int>(catalogSubItems_.size())) {
                    catalogListIdx_ = idx;
                    const auto& it = catalogSubItems_[idx];
                    if (it.isSeries) openSeriesDetail(it.index);
                    else {
                        std::vector<size_t> q = {it.index};
                        startPlayback(it.index, q, 0, -1, AppMode::Browser);
                    }
                }
            }
            return;
        }

        if (currentTab_ == AppTab::Live) {
            liveHudUntil_ = now + 4500;
            if (liveFullscreen_) {
                if (ty >= 664 && tx <= 96) {
                    liveFullscreen_ = false;
                    liveSidebarOpen_ = true;
                } else if (ty >= 664 && tx >= 96 && tx <= 170) {
                    player_.togglePause();
                } else if (ty >= 664 && tx >= 170 && tx <= 235) {
                    if (!liveFilteredIndices_.empty() &&
                        liveSelectedIdx_ + 1 < static_cast<int>(liveFilteredIndices_.size())) {
                        startLiveInlineChannel(liveSelectedIdx_ + 1, 0);
                    }
                } else if (ty >= 664 && tx >= 300 && tx <= 420 && liveTotalSources_ > 1) {
                    startLiveInlineChannel(liveSelectedIdx_, liveActiveSourceIdx_ + 1);
                } else if (ty > 74 && ty < 664) {
                    liveFullscreen_ = false;
                    liveSidebarOpen_ = true;
                }
                return;
            }

            if (tx >= 14 && tx <= 338 && ty >= 82 && ty <= 656) {
                if (ty >= 118 && ty <= 156) {
                    triggerSearchKeyboard();
                    return;
                }
                if (ty >= 158 && ty <= 194) {
                    int px = 26;
                    for (int i = liveCatScroll_; i < static_cast<int>(liveCategories_.size()); ++i) {
                        int pw = std::min(110, text_.measureWidth(text_.small(), liveCategories_[i]) + 22);
                        if (px + pw > 330) break;
                        if (tx >= px && tx <= px + pw) {
                            liveCatIdx_ = i;
                            rebuildLiveFilteredChannels(true);
                            return;
                        }
                        px += pw + 6;
                    }
                    return;
                }
                if (ty >= 204 && ty <= 650) {
                    int rel = (ty - 204) / 49;
                    int idx = liveScroll_ + rel;
                    if (idx >= 0 && idx < static_cast<int>(liveFilteredIndices_.size())) {
                        size_t chIdx = liveFilteredIndices_[idx];
                        if (liveInlinePlaying_ && static_cast<int>(chIdx) == livePlayingChannelIdx_) {
                            liveFullscreen_ = true;
                            liveSidebarOpen_ = false;
                        } else {
                            startLiveInlineChannel(idx, 0);
                        }
                    }
                }
                return;
            }

            if (ty >= 666) {
                if (tx >= 18 && tx <= 74) {
                    liveFullscreen_ = !liveFullscreen_;
                    liveSidebarOpen_ = !liveFullscreen_;
                } else if (tx >= 82 && tx <= 134) {
                    player_.togglePause();
                } else if (tx >= 140 && tx <= 192) {
                    if (!liveFilteredIndices_.empty() &&
                        liveSelectedIdx_ + 1 < static_cast<int>(liveFilteredIndices_.size())) {
                        startLiveInlineChannel(liveSelectedIdx_ + 1, 0);
                    }
                } else if (tx >= 280 && tx <= 400 && liveTotalSources_ > 1) {
                    startLiveInlineChannel(liveSelectedIdx_, liveActiveSourceIdx_ + 1);
                } else if (tx >= 1110 && tx <= 1260 && liveInlinePlaying_) {
                    liveFullscreen_ = true;
                    liveSidebarOpen_ = false;
                }
                return;
            }

            if (tx > 350 && ty > 74 && ty < 664 && liveInlinePlaying_) {
                liveFullscreen_ = true;
                liveSidebarOpen_ = false;
            }
            return;
        }

        if (currentTab_ == AppTab::Favorites) {
            if (!favoriteItems_.empty() && selectedFavIdx_ < static_cast<int>(favoriteItems_.size()) &&
                ty >= 210 && ty <= 258) {
                const auto& item = favoriteItems_[selectedFavIdx_];
                if (tx >= 36 && tx <= 250) {
                    if (item.isSeries) openSeriesDetail(item.index);
                    else {
                        std::vector<size_t> q = {item.index};
                        startPlayback(item.index, q, 0, -1, AppMode::Browser);
                    }
                    return;
                }
                if (tx >= 264 && tx <= 478) {
                    if (item.isSeries) toggleSeriesFavorite(allSeries_[item.index]);
                    else toggleFavoriteAt(item.index);
                    return;
                }
            }
            if (ty >= 330 && ty <= 374) {
                int px = 36;
                const int pillW[3] = {96, 114, 174};
                for (int i = 0; i < 3; ++i) {
                    if (tx >= px && tx <= px + pillW[i]) {
                        selectedFavFilter_ = i;
                        selectedFavIdx_ = 0;
                        favScroll_ = 0;
                        rebuildFavoritesView();
                        favFocusTick_ = now;
                        return;
                    }
                    px += pillW[i] + 10;
                }
            }
            if (ty >= 400 && ty <= 668) {
                int col = (tx - 36) / 244;
                int idx = favScroll_ + col;
                if (col >= 0 && col < 5 && idx >= 0 && idx < static_cast<int>(favoriteItems_.size())) {
                    selectedFavIdx_ = idx;
                    const auto& item = favoriteItems_[idx];
                    if (item.isSeries) openSeriesDetail(item.index);
                    else {
                        std::vector<size_t> q = {item.index};
                        startPlayback(item.index, q, 0, -1, AppMode::Browser);
                    }
                }
            }
            return;
        }

        if (currentTab_ == AppTab::History) {
            if (tx >= 24 && tx <= 316 && ty >= 120) {
                int idx = (ty - 120) / 56;
                if (idx >= 0 && idx < 3) {
                    focusPane_ = FocusPane::Groups;
                    selectedHistoryFilter_ = idx;
                    selectedHistoryIdx_ = 0;
                    historyScroll_ = 0;
                    rebuildFilteredHistory();
                }
            } else if (tx >= 336 && tx <= 1256 && ty >= 120) {
                int rel = (ty - 120) / 76;
                int idx = historyScroll_ + rel;
                if (idx >= 0 && idx < static_cast<int>(filteredHistoryIndices_.size())) {
                    focusPane_ = FocusPane::Items;
                    selectedHistoryIdx_ = idx;
                    playFromHistoryIndex(filteredHistoryIndices_[idx], false);
                }
            }
            return;
        }

        if (currentTab_ == AppTab::Catalog) {
            rebuildCatalogStatsAndTrending();
            catalogFocusTick_ = tabAnimStartTick_;
        } else if (currentTab_ == AppTab::Lists) {
            // Bottom-Right "(B) Voltar" pill (x: 1090..1260, y: 650..708)
            if (tx >= 1090 && tx <= 1260 && ty >= 648 && ty <= 708) {
                switchTab(AppTab::Catalog);
                return;
            }
            // Left Switch Settings card ("| Fontes")
            if (tx >= 24 && tx <= 650) {
                if (tx >= 542 && tx <= 626 && ty >= 176 && ty <= 206) {
                    config_.channelsSourceUrl.clear();
                    hajin::saveConfig(config_);
                    setToast(tr("Link de Canais apagado.", "Channels URL cleared."));
                    return;
                }
                if (ty >= 208 && ty <= 254) {
                    focusPane_ = FocusPane::Groups;
                    selectedListAction_ = 0;
                    executeListsAction(0);
                    return;
                }
                if (tx >= 542 && tx <= 626 && ty >= 286 && ty <= 316) {
                    config_.vodSourceUrl.clear();
                    hajin::saveConfig(config_);
                    setToast(tr("Link de Filmes e Séries apagado.", "Movies & Series URL cleared."));
                    return;
                }
                if (ty >= 318 && ty <= 364) {
                    focusPane_ = FocusPane::Groups;
                    selectedListAction_ = 1;
                    executeListsAction(1);
                    return;
                }
                if (ty >= 394 && ty <= 446) {
                    focusPane_ = FocusPane::Groups;
                    if (tx <= 310) {
                        selectedListAction_ = 2;
                        executeListsAction(2);
                    } else {
                        selectedListAction_ = 3;
                        executeListsAction(3);
                    }
                    return;
                }
                if (ty >= 486 && ty <= 646) {
                    focusPane_ = FocusPane::Groups;
                    int row = (ty - 486) / 76;
                    int col = (tx < 336) ? 0 : 1;
                    int act = 4 + row * 2 + col;
                    if (act >= 4 && act <= 7) {
                        selectedListAction_ = act;
                        executeListsAction(act);
                    }
                    return;
                }
            } else if (tx >= 674 && tx <= 1256 && ty >= 142) {
                int rel = (ty - 142) / 64;
                int idx = listScroll_ + rel;
                if (idx >= 0 && idx < static_cast<int>(playlists_.size())) {
                    focusPane_ = FocusPane::Items;
                    selectedListIdx_ = idx;
                    // Tapping the right red "Excluir" pill deletes that playlist directly!
                    if (tx >= 1114 && tx <= 1244 && !playlists_[idx].isLocal) {
                        deleteSelectedRemotePlaylist();
                    } else {
                        startLoadingPlaylist(playlists_[idx]);
                    }
                }
            }
            return;
        }

        if (currentTab_ == AppTab::Visual || currentTab_ == AppTab::Feedback ||
            currentTab_ == AppTab::Updates || currentTab_ == AppTab::WhatsNew) return;

        // Media tabs touch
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
            int count = activeBrowserItemCount();
            if (idx >= 0 && idx < count) {
                focusPane_ = FocusPane::Items;
                selectedItemIdx_ = idx;
                if ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series)) {
                    openSeriesDetail(filteredSeriesIndices_[idx]);
                } else {
                    startPlayback(filteredIndices_[idx], filteredIndices_, idx, -1, AppMode::Browser);
                }
            }
        }
    }

    void renderSplashIntro(Uint32 now) {
        Uint32 elapsed = now - splashStartTick_;
        double t = std::clamp(static_cast<double>(elapsed) / static_cast<double>(SPLASH_DURATION_MS), 0.0, 1.0);
        int styleIdx = std::clamp(config_.splashStyle, 0, NUM_WELCOME_STYLES - 1);
        const auto& ws = WELCOME_STYLES[styleIdx];
        ensureSplashBgLoaded(styleIdx);

        std::string greetTxt = isEn() ? "Welcome" : "Bem-vindo";
        std::string userTxt = displaySwitchUsername();

        if (styleIdx == 0 || !splashBgTex_) {
            // Style 0: Switch Branco Clean (or QClay Iridescent Liquid Orb + Frosted Glass Card when preset 8!)
            int cx = SCREEN_W / 2;
            int cy = SCREEN_H / 2 - 14;
            if (g_themePreset == 8) {
                drawIridescentGlassBackdrop(renderer_, now);
                drawFloatingParticles(renderer_, 0, 0, SCREEN_W, SCREEN_H, now, accent_);
                double orbT = (g_effectsMode == 0) ? 1.0 : easeOutBack(std::clamp(t / 0.42, 0.0, 1.0));
                int orbR = static_cast<int>(158.0 * std::clamp(orbT, 0.2, 1.08));
                drawIridescentLiquidOrb(renderer_, cx, cy, orbR, now);

                // Floating Frosted Translucent Glass Card over the Liquid 3D Orb!
                int gcW = 580, gcH = 296;
                int gcX = cx - gcW / 2, gcY = cy - gcH / 2;
                drawSoftCardShadow(renderer_, gcX, gcY, gcW, gcH, 28);
                fillRoundedRect(renderer_, gcX, gcY, gcW, gcH, 28, SDL_Color{255, 255, 255, 196});
                strokeRoundedRect(renderer_, gcX, gcY, gcW, gcH, 28, SDL_Color{255, 255, 255, 235});
                // Mini holo dual-circle emblem top-right of glass card (nod to QClay card!)
                fillCircle(renderer_, gcX + gcW - 56, gcY + 34, 13, SDL_Color{244, 86, 182, 210});
                fillCircle(renderer_, gcX + gcW - 40, gcY + 34, 13, SDL_Color{56, 198, 255, 210});
            } else if (g_themePreset == 9) {
                drawFuturistic3DBackdrop(renderer_, now);
                drawFloatingParticles(renderer_, 0, 0, SCREEN_W, SCREEN_H, now, accent_);
                double orbT = (g_effectsMode == 0) ? 1.0 : easeOutBack(std::clamp(t / 0.42, 0.0, 1.0));
                int holoR = static_cast<int>(156.0 * std::clamp(orbT, 0.2, 1.08));
                drawFuturistic3DWireframe(renderer_, cx, cy, holoR, now,
                                          SDL_Color{0, 229, 255, 255}, SDL_Color{138, 76, 255, 255});

                int gcW = 590, gcH = 304;
                int gcX = cx - gcW / 2, gcY = cy - gcH / 2;
                drawSoftCardShadow(renderer_, gcX, gcY, gcW, gcH, 26);
                fillRoundedRect(renderer_, gcX, gcY, gcW, gcH, 26, SDL_Color{10, 16, 34, 206});
                strokeRoundedRect(renderer_, gcX, gcY, gcW, gcH, 26, SDL_Color{0, 229, 255, 220});
            } else if (g_themePreset == 10) {
                // FULL Matcha Aris ✿ Anime Welcome Opening (Sunburst + Full Character Board + Chunky Sticker Greeting!)
                ensureArisAssetsLoaded();
                drawMatchaArisBackdrop(renderer_, arisSunburstTex_, now);
                drawFloatingParticles(renderer_, 0, 0, SCREEN_W, SCREEN_H, now, SDL_Color{148, 174, 106, 255});
                renderArisCharacterBoard(112, 118, 466, now, true);

                int txCx = 900;
                int txCy = 340;
                double pillT = easeOutCubic(std::clamp(t / 0.25, 0.0, 1.0));
                fillRoundedRect(renderer_, txCx - 118, txCy - 126, 236, 32, 16, COL_WHITE);
                strokeRoundedRect(renderer_, txCx - 118, txCy - 126, 236, 32, 16, SDL_Color{142, 152, 108, 255});
                text_.drawAlpha(text_.small(), std::string("HAJIN TV  ✿  v") + hajin::APP_CURRENT_VERSION,
                                txCx, txCy - 118, SDL_Color{110, 126, 78, 255}, static_cast<Uint8>(pillT * 255.0), 0, true);

                double titleT = (g_effectsMode == 0) ? 1.0 : easeOutBack(std::clamp((t - 0.05) / 0.36, 0.0, 1.0));
                int slideY = static_cast<int>((1.0 - titleT) * 40.0);
                Uint8 titleA = static_cast<Uint8>(std::clamp(t / 0.20, 0.0, 1.0) * 255.0);
                text_.drawStickerText(text_.splashTitle(), greetTxt, txCx, txCy - 72 + slideY,
                                      SDL_Color{148, 178, 104, 255}, SDL_Color{96, 114, 64, 255}, COL_WHITE, 560, titleA);

                double nameT = (g_effectsMode == 0) ? 1.0 : easeOutBack(std::clamp((t - 0.16) / 0.36, 0.0, 1.0));
                int nameSlide = static_cast<int>((1.0 - nameT) * 30.0);
                Uint8 nameA = static_cast<Uint8>(std::clamp((t - 0.12) / 0.22, 0.0, 1.0) * 255.0);
                text_.drawStickerText(text_.splashSub(), userTxt, txCx, txCy + 14 + nameSlide,
                                      SDL_Color{232, 148, 168, 255}, SDL_Color{146, 86, 102, 255}, COL_WHITE, 520, nameA, true);

                int pbW = 300, pbX = txCx - 150, pbY = txCy + 96;
                fillRoundedRect(renderer_, pbX - 4, pbY - 4, pbW + 8, 16, 8, COL_WHITE);
                int fillW = static_cast<int>(pbW * easeOutCubic(std::clamp(t / 0.86, 0.0, 1.0)));
                if (fillW > 0) fillRoundedRect(renderer_, pbX, pbY, std::max(8, fillW), 8, 4, SDL_Color{148, 174, 106, 255});
                text_.drawAlpha(text_.small(), tr("Tema Matcha Aris ✿  •  Aperte qualquer botão",
                                                  "Matcha Aris Theme ✿  •  Press any button"),
                                txCx, pbY + 24, SDL_Color{92, 106, 68, 255}, nameA, 0, true);
                if (t > 0.84) {
                    double fo = (t - 0.84) / 0.16;
                    fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{COL_BG.r, COL_BG.g, COL_BG.b, static_cast<Uint8>(fo * 255.0)});
                }
                return;
            } else if (g_themePreset == 0) {
                // DEFAULT: Sculpted 3D Neumorphic Porcelain Welcome Stage (#E8ECF2 + Dual Light/Shadow Card + Slider!)
                fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{232, 236, 242, 255});
                int cardW = 640, cardH = 340;
                int cardX = cx - cardW / 2, cardY = cy - cardH / 2 + 12;
                drawNeuRaisedBox(renderer_, cardX, cardY, cardW, cardH, 28, SDL_Color{232, 236, 242, 255});
                drawNeuKnob(renderer_, cardX + 68, cardY + 68, 24, std::clamp(t * 0.85, 0.1, 0.85), accent_);
                drawNeuToggle(renderer_, cardX + cardW - 102, cardY + 52, 68, 32, true, accent_);
            } else {
                fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, COL_BG);
                drawFloatingParticles(renderer_, 0, 0, SCREEN_W, SCREEN_H, now, accent_);

                for (int ring = 0; ring < 3; ++ring) {
                    double rt = std::clamp((t - ring * 0.10) / 0.72, 0.0, 1.0);
                    if (rt <= 0.0) continue;
                    double e = easeOutCubic(rt);
                    int rad = static_cast<int>(50 + e * (280 + ring * 95));
                    Uint8 alpha = static_cast<Uint8>((1.0 - rt) * 110.0);
                    strokeCircle(renderer_, cx, cy, rad, 3, SDL_Color{accent_.r, accent_.g, accent_.b, alpha});
                }

                double auraT = easeOutCubic(std::min(1.0, t / 0.40));
                fillCircle(renderer_, cx, cy, static_cast<int>(96 + auraT * 100),
                           SDL_Color{accent_.r, accent_.g, accent_.b, static_cast<Uint8>(auraT * 36.0)});
            }

            // Top brand pill
            double pillT = easeOutCubic(std::clamp(t / 0.25, 0.0, 1.0));
            int pillW = 228;
            fillRoundedRect(renderer_, cx - pillW / 2, cy - 124, pillW, 34, 17, COL_SURFACE);
            strokeRoundedRect(renderer_, cx - pillW / 2, cy - 124, pillW, 34, 17, accent_);
            text_.drawAlpha(text_.small(), std::string("HAJIN TV  •  v") + hajin::APP_CURRENT_VERSION,
                            cx, cy - 116, accentBright_, static_cast<Uint8>(pillT * 255.0), 0, true);

            // Animated chunky anime sticker "Bem-vindo" / "Welcome"
            double titleT = (g_effectsMode == 0) ? 1.0 : easeOutBack(std::clamp((t - 0.05) / 0.36, 0.0, 1.0));
            int slideY = static_cast<int>((1.0 - titleT) * 44.0);
            Uint8 titleA = static_cast<Uint8>(std::clamp(t / 0.20, 0.0, 1.0) * 255.0);
            SDL_Color puffCol = g_lightTheme ? COL_WHITE : SDL_Color{28, 34, 48, 255};
            SDL_Color borderCol = g_lightTheme ? mixColor(accent_, SDL_Color{8, 24, 38, 255}, 0.48)
                                               : mixColor(accent_, COL_WHITE, 0.35);
            text_.drawStickerText(text_.splashTitle(), greetTxt, cx, cy - 68 + slideY,
                                  accent_, borderCol, puffCol, 760, titleA);

            // Switch Username right below in chunky sticker style
            double nameT = (g_effectsMode == 0) ? 1.0 : easeOutBack(std::clamp((t - 0.16) / 0.36, 0.0, 1.0));
            int nameSlide = static_cast<int>((1.0 - nameT) * 32.0);
            Uint8 nameA = static_cast<Uint8>(std::clamp((t - 0.12) / 0.22, 0.0, 1.0) * 255.0);
            SDL_Color userFill = g_lightTheme ? SDL_Color{24, 30, 44, 255} : COL_WHITE;
            text_.drawStickerText(text_.splashSub(), userTxt, cx, cy + 16 + nameSlide,
                                  userFill, accent_, puffCol, 760, nameA, true);

            // Progress bar & subtle hint
            int pbW = 320;
            int pbX = cx - pbW / 2;
            int pbY = cy + 96;
            double loadFrac = easeOutCubic(std::clamp(t / 0.86, 0.0, 1.0));
            if (g_themePreset == 0) {
                drawNeuSlider(renderer_, pbX, pbY - 2, pbW, 12, loadFrac, accent_);
            } else {
                fillRoundedRect(renderer_, pbX, pbY, pbW, 8, 4, COL_PANEL);
                int fillW = static_cast<int>(pbW * loadFrac);
                if (fillW > 0) fillRoundedRect(renderer_, pbX, pbY, std::max(8, fillW), 8, 4, accent_);
            }
            text_.drawAlpha(text_.small(),
                            tr("Filmes, Séries e TV no Nintendo Switch  •  Aperte qualquer botão",
                               "Movies, Series & TV on Nintendo Switch  •  Press any button"),
                            cx, pbY + 22, COL_TEXT_MUTED, nameA, 0, true);
        } else {
            // Styles 1..9: Full-bleed Anime Character Welcome Banner (ROMFS + FFmpeg!)
            fillGradientRoundedRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, 0, ws.bgTop, ws.bgBot);

            // Subtle easeOutCubic cinematic zoom-in (1.035 -> 1.000)
            double zoom = (g_effectsMode == 0) ? 1.0 : (1.035 - 0.035 * easeOutCubic(std::clamp(t / 0.72, 0.0, 1.0)));
            int dstW = static_cast<int>(SCREEN_W * zoom);
            int dstH = static_cast<int>(SCREEN_H * zoom);
            SDL_Rect bgDst{(SCREEN_W - dstW) / 2, (SCREEN_H - dstH) / 2, dstW, dstH};
            SDL_RenderCopy(renderer_, splashBgTex_, nullptr, &bgDst);

            // Soft floating sparkles over banner
            drawFloatingParticles(renderer_, 0, 0, SCREEN_W, SCREEN_H, now, ws.accent);

            int textCx = ws.textOnLeft ? 360 : 885;
            int baseY = 236;

            // Subtle soft readability pill behind brand tag
            double pillT = easeOutCubic(std::clamp(t / 0.24, 0.0, 1.0));
            Uint8 pillA = static_cast<Uint8>(pillT * 240.0);
            int brandW = 224;
            SDL_Color pillBg = ws.darkBg ? SDL_Color{20, 18, 28, 210} : SDL_Color{255, 255, 255, 225};
            SDL_Color pillTxt = ws.darkBg ? ws.fillCol : ws.borderCol;
            fillRoundedRect(renderer_, textCx - brandW / 2, baseY - 62, brandW, 32, 16, pillBg);
            strokeRoundedRect(renderer_, textCx - brandW / 2, baseY - 62, brandW, 32, 16, ws.accent);
            text_.drawAlpha(text_.small(), std::string("HAJIN TV  •  v") + hajin::APP_CURRENT_VERSION,
                            textCx, baseY - 54, pillTxt, pillA, 0, true);

            // Main chunky anime bubble-sticker "Bem-vindo" / "Welcome"
            double titleT = (g_effectsMode == 0) ? 1.0 : easeOutBack(std::clamp((t - 0.06) / 0.36, 0.0, 1.0));
            int titleSlide = static_cast<int>((1.0 - titleT) * 44.0);
            Uint8 titleA = static_cast<Uint8>(std::clamp(t / 0.20, 0.0, 1.0) * 255.0);
            SDL_Color outerPuff = ws.darkBg ? SDL_Color{248, 240, 212, 0} : COL_WHITE;
            text_.drawStickerText(text_.splashTitle(), greetTxt, textCx, baseY - 8 + titleSlide,
                                  ws.fillCol, ws.borderCol, outerPuff, 560, titleA);

            // Switch User Profile Nickname in matching secondary sticker color!
            double nameT = (g_effectsMode == 0) ? 1.0 : easeOutBack(std::clamp((t - 0.16) / 0.36, 0.0, 1.0));
            int nameSlide = static_cast<int>((1.0 - nameT) * 34.0);
            Uint8 nameA = static_cast<Uint8>(std::clamp((t - 0.12) / 0.22, 0.0, 1.0) * 255.0);
            text_.drawStickerText(text_.splashSub(), userTxt, textCx, baseY + 80 + nameSlide,
                                  ws.userCol, ws.userBorder, outerPuff, 540, nameA, true);

            // Sleek rounded bottom progress pill on the text side
            int pbW = 300;
            int pbX = textCx - pbW / 2;
            int pbY = baseY + 154;
            fillRoundedRect(renderer_, pbX - 4, pbY - 4, pbW + 8, 16, 8, pillBg);
            int fillW = static_cast<int>(pbW * easeOutCubic(std::clamp(t / 0.86, 0.0, 1.0)));
            if (fillW > 0) fillRoundedRect(renderer_, pbX, pbY, std::max(8, fillW), 8, 4, ws.accent);

            // Subtle skip hint pill
            std::string skipTxt = tr("Aperte qualquer botão para entrar", "Press any button to enter");
            int skipW = text_.measureWidth(text_.small(), skipTxt) + 28;
            fillRoundedRect(renderer_, textCx - skipW / 2, pbY + 24, skipW, 26, 13, pillBg);
            text_.drawAlpha(text_.small(), skipTxt, textCx, pbY + 29, pillTxt, nameA, 0, true);
        }

        // Smooth fade-out curtain in the last 16%
        if (t > 0.84) {
            double fo = (t - 0.84) / 0.16;
            Uint8 fadeA = static_cast<Uint8>(fo * 255.0);
            fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{COL_BG.r, COL_BG.g, COL_BG.b, fadeA});
        }
    }

    // Shared NX-Mod-Manager GlobalHeader Right Floating Status Capsule!
    // Renders optional FPS, optional Switch RAM (MB), Real Switch Clock, Real Wi-Fi/X & Real Battery % inside ONE sleek capsule!
    void renderGlobalStatusCapsule(int rightEdgeX, int centerY) {
        std::string batStr = std::to_string(batteryPct_) + "%";
        std::string clkStr = switchClockStr_.empty()
            ? formatClockHHMM(static_cast<int64_t>(std::time(nullptr)))
            : switchClockStr_;
        std::string fpsStr = "FPS:" + std::to_string(fpsDisplay_);
        std::string memStr = (memTotalMB_ > 0)
            ? (std::to_string(memUsedMB_) + "/" + std::to_string(memTotalMB_) + "M")
            : (std::to_string(memUsedMB_) + "MB");

        int batW = text_.measureWidth(text_.small(), batStr);
        int clkW = text_.measureWidth(text_.small(), clkStr);
        int fpsW = config_.showFps ? (text_.measureWidth(text_.small(), fpsStr) + 16) : 0;
        int memW = config_.showMem ? (text_.measureWidth(text_.small(), memStr) + 16) : 0;

        int statH = 46;
        int statW = 20 + fpsW + memW + clkW + 18 + 30 + 10 + batW + 10 + 30 + 18;
        int statX = rightEdgeX - statW;
        int statY = centerY - statH / 2;

        drawSoftCardShadow(renderer_, statX, statY, statW, statH, statH / 2);
        fillRoundedRect(renderer_, statX, statY, statW, statH, statH / 2, COL_SURFACE);
        strokeRoundedRect(renderer_, statX, statY, statW, statH, statH / 2, COL_BORDER);

        int rx = rightEdgeX - 18;
        rx -= 30;
        drawBatteryIcon(renderer_, rx, centerY - 7, batteryPct_, batteryCharging_, COL_TEXT);
        rx -= (batW + 10);
        text_.draw(text_.small(), batStr, rx, centerY - 9, batteryCharging_ ? COL_GREEN : COL_TEXT);
        rx -= 34;
        drawWifiIcon(renderer_, rx + 8, centerY - 1, netConnected_, netWifiStrength_,
                     netIsEthernet_ ? accent_ : COL_TEXT, COL_TEXT_MUTED);
        rx -= (clkW + 16);
        text_.draw(text_.small(), clkStr, rx, centerY - 9, COL_TEXT);
        if (config_.showMem) {
            rx -= memW;
            text_.draw(text_.small(), memStr, rx, centerY - 9, accentBright_);
        }
        if (config_.showFps) {
            rx -= fpsW;
            SDL_Color fpsCol = (fpsDisplay_ >= 55) ? COL_TEXT_DIM : (fpsDisplay_ >= 30 ? COL_GOLD : COL_LIVE_RED);
            text_.draw(text_.small(), fpsStr, rx, centerY - 9, fpsCol);
        }
    }

    // Shared NX-Mod-Manager GlobalHeader Floating Title Capsule (for dedicated sub-pages like Version History, Lists & About!)
    void renderDedicatedTitleCapsule(const char* glyph, const std::string& title, const std::string& subtitle = "") {
        int tw = text_.measureWidth(text_.heading(), title);
        int sw = subtitle.empty() ? 0 : (text_.measureWidth(text_.small(), subtitle) + 14);
        int capX = 24, capY = 14, capH = 46;
        int capW = 16 + 30 + 12 + tw + sw + 22;
        drawSoftCardShadow(renderer_, capX, capY, capW, capH, capH / 2);
        fillRoundedRect(renderer_, capX, capY, capW, capH, capH / 2, COL_SURFACE);
        strokeRoundedRect(renderer_, capX, capY, capW, capH, capH / 2, COL_BORDER);
        fillCircle(renderer_, capX + 26, capY + capH / 2, 14, COL_TEXT);
        text_.draw(text_.small(), glyph, capX + 26, capY + capH / 2 - 9, COL_SURFACE, 0, true);
        text_.draw(text_.heading(), title, capX + 48, capY + 11, COL_TEXT);
        if (!subtitle.empty()) {
            text_.draw(text_.small(), subtitle, capX + 48 + tw + 12, capY + 15, COL_TEXT_DIM);
        }
    }

    // Exact NX-Mod-Manager GlobalHeader: Floating Navigation Capsule [L ••• R] + Title Capsule + Status Capsule!
    void renderTopBar(Uint32 now) {
        if (g_themePreset == 8) {
            fillRect(renderer_, 0, 0, SCREEN_W, 74, SDL_Color{255, 255, 255, 168});
        } else if (g_themePreset == 9) {
            fillRect(renderer_, 0, 0, SCREEN_W, 74, SDL_Color{10, 15, 32, 192});
        } else if (g_themePreset == 10) {
            fillRect(renderer_, 0, 0, SCREEN_W, 74, SDL_Color{252, 255, 244, 214});
        } else if (g_themePreset == 12) {
            fillRect(renderer_, 0, 0, SCREEN_W, 74, SDL_Color{10, 12, 18, 198});
        } else {
            fillRect(renderer_, 0, 0, SCREEN_W, 74, COL_BG);
        }
        fillRect(renderer_, 0, 73, SCREEN_W, 1, COL_BORDER);

        // Edge bounce shake offset (identical to GlobalHeader::shakeNavigationHighlight!)
        int shakePx = 0;
        if (navShakeStartTick_ > 0 && now >= navShakeStartTick_ && (now - navShakeStartTick_) < 260) {
            double p = static_cast<double>(now - navShakeStartTick_) / 260.0;
            shakePx = static_cast<int>(std::round(std::sin(p * PI * 3.0) * (1.0 - p) * 10.0 * navShakeDir_));
        }

        // LEFT: NX-Mod-Manager Floating Navigation Capsule ([L]  [Icon1..Icon5 with sliding highlight]  [R])
        const int navCapX = 20, navCapY = 13, navCapH = 48;
        const int navCapW = 336;
        drawSoftCardShadow(renderer_, navCapX, navCapY, navCapW, navCapH, navCapH / 2);
        fillRoundedRect(renderer_, navCapX, navCapY, navCapW, navCapH, navCapH / 2, COL_SURFACE);
        strokeRoundedRect(renderer_, navCapX, navCapY, navCapW, navCapH, navCapH / 2, COL_BORDER);

        // Left [L] & Right [R] bumper hint labels inside the Navigation Capsule
        fillRoundedRect(renderer_, navCapX + 10, navCapY + 13, 24, 22, 7, COL_PANEL);
        text_.draw(text_.small(), "L", navCapX + 22, navCapY + 15, COL_TEXT_MUTED, 0, true);
        fillRoundedRect(renderer_, navCapX + navCapW - 34, navCapY + 13, 24, 22, 7, COL_PANEL);
        text_.draw(text_.small(), "R", navCapX + navCapW - 22, navCapY + 15, COL_TEXT_MUTED, 0, true);

        // Animated sliding highlight pill inside the Navigation Capsule (cubicOut glide + edge shake!)
        int activeNavIdx = topIconIndexForTab(currentTab_);
        if (activeNavIdx >= 0) {
            int hlX = 56 + static_cast<int>(std::round(navPillX_)) + shakePx;
            int hlY = navCapY + 4;
            int hlW = 48, hlH = 40;
            fillRoundedRect(renderer_, hlX, hlY, hlW, hlH, hlH / 2, accent_);
            strokeRoundedRect(renderer_, hlX, hlY, hlW, hlH, hlH / 2, accentBright_);
        }

        // 5 Main Page Icons aligned inside the Navigation Capsule (centers at 80 + i * 52)
        for (int i = 0; i < NUM_TOP_ICONS; ++i) {
            AppTab t = topIconTab(i);
            bool active = (currentTab_ == t);
            int cx = 80 + i * 52;
            int cy = 37;
            SDL_Color icCol = active ? COL_WHITE : COL_TEXT_MUTED;
            if (i == 0) drawGridIcon(renderer_, cx, cy, icCol);
            else if (i == 1) drawTvIcon(renderer_, cx, cy, icCol);
            else if (i == 2) drawEventsIcon(renderer_, cx, cy, icCol);
            else if (i == 3) drawHeartIcon(renderer_, cx, cy, icCol);
            else drawSearchIcon(renderer_, cx - 2, cy - 2, 6, icCol);
        }

        // CENTER-LEFT: Floating Title Capsule ("| HAJINTV • <Aba Atual>")
        std::string curSec = tabLabel(currentTab_);
        int wHajin = text_.measureWidth(text_.heading(), "HAJIN");
        int wTv = text_.measureWidth(text_.heading(), "TV");
        int wSec = text_.measureWidth(text_.small(), curSec);
        int brandPillX = navCapX + navCapW + 12;
        int brandPillW = 30 + wHajin + wTv + 24 + wSec + 22;
        drawSoftCardShadow(renderer_, brandPillX, 14, brandPillW, 46, 23);
        fillRoundedRect(renderer_, brandPillX, 14, brandPillW, 46, 23, COL_SURFACE);
        strokeRoundedRect(renderer_, brandPillX, 14, brandPillW, 46, 23, COL_BORDER);

        fillRoundedRect(renderer_, brandPillX + 14, 25, 4, 24, 2, accent_);
        text_.draw(text_.heading(), "HAJIN", brandPillX + 24, 24, COL_TEXT);
        text_.draw(text_.heading(), "TV", brandPillX + 26 + wHajin, 24, accent_);
        int dotX = brandPillX + 26 + wHajin + wTv + 10;
        fillCircle(renderer_, dotX, 37, 3, accent_);
        text_.draw(text_.small(), curSec, dotX + 10, 28, accentBright_);

        // RIGHT: Floating Status Capsule (Real Switch FPS | RAM | Clock | Wi-Fi/X | Battery %)
        renderGlobalStatusCapsule(SCREEN_W - 20, 37);
    }

    // Exact NX-Mod-Manager GlobalFooter: Floating Index Capsule on Left + Individual CapsuleHints on Right!
    void renderFooter(const std::string& leftHint, const std::string& rightHint) {
        fillRect(renderer_, 0, SCREEN_H - 48, SCREEN_W, 48, COL_BG);
        fillRect(renderer_, 0, SCREEN_H - 48, SCREEN_W, 1, COL_BORDER);

        // Left: Floating Index / Status Capsule (cornerRadius = 17, height = 34)
        std::string idxText = rightHint.empty() ? "HajinTV v5.1.1" : rightHint;
        int iw = std::clamp(text_.measureWidth(text_.small(), idxText) + 28, 112, 270);
        int iy = SCREEN_H - 41;
        fillRoundedRect(renderer_, 20, iy, iw, 34, 17, COL_SURFACE);
        strokeRoundedRect(renderer_, 20, iy, iw, 34, 17, COL_BORDER);
        text_.draw(text_.small(), idxText, 20 + iw / 2, iy + 8, COL_TEXT_MUTED, iw - 18, true);
        (void)leftHint;

        // Right: Individual Floating CapsuleHints rounded pills (exact NX-Mod-Manager style!)
        int rx = SCREEN_W - 20;
        int cy = SCREEN_H - 24;
        rx = drawSwitchBtnHintRight(renderer_, text_, "X", tr("Menu", "Menu"), rx, cy);
        rx = drawSwitchBtnHintRight(renderer_, text_, "-", tr("Buscar", "Search"), rx, cy);
        rx = drawSwitchBtnHintRight(renderer_, text_, "R", tr("Abas", "Tabs"), rx, cy);
        rx = drawSwitchBtnHintRight(renderer_, text_, "Y", tr("Favorito", "Favorite"), rx, cy);
        rx = drawSwitchBtnHintRight(renderer_, text_, "A", tr("Abrir", "Select"), rx, cy);
    }

    // Exact TOM-BadEN/NX-Mod-Manager Right Slide-Out ContextMenu Drawer!
    // Features: Nested Submenu Stack, Switches, Radios, Value Badges, Live Description HintCard & Chiclete Spring Physics!
    void renderSlideOutMenu(Uint32 now) {
        if (menuAnim_ <= 0.005) return;
        double t = (g_effectsMode == 3) ? menuAnim_ : easeOutCubic(std::clamp(menuAnim_, 0.0, 1.0));
        double tAlpha = std::clamp(t, 0.0, 1.0);

        // Soft dimmed backdrop over current screen
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, {0, 0, 0, static_cast<Uint8>(tAlpha * 110.0)});

        // In Chiclete (Bubblegum) mode, the drawer stretches elastically with spring velocity!
        int stretchW = (g_effectsMode == 3) ? static_cast<int>(std::round(menuVel_ * 90.0)) : 0;
        const int baseW = 468;
        const int drawerW = std::clamp(baseW + stretchW, 434, 516);
        int drawerX = SCREEN_W - static_cast<int>(std::round(t * static_cast<double>(baseW))) - (stretchW / 2);

        MenuPageId page = activeMenuPage();
        auto rows = buildMenuRows(page);
        int cnt = static_cast<int>(rows.size());
        int selIdx = (cnt > 0) ? std::clamp(activeMenuSelectedIdx(), 0, cnt - 1) : 0;
        int scrOff = (cnt > 0) ? std::clamp(activeMenuScrollOffset(), 0, std::max(0, cnt - 1)) : 0;

        // 1. EXACT NX-MOD-MANAGER LEFT FLOATING HINT CARD (ONLY shown when enabled AND row has description — NEVER blank!)
        if (config_.showMenuHintCard && cnt > 0 && !rows[selIdx].hint.empty() && tAlpha > 0.25) {
            double hAlpha = std::clamp((tAlpha - 0.25) / 0.55, 0.0, 1.0);
            int hcW = 360;
            int hcX = drawerX - hcW - 18;
            int hcY = 88;
            int hcH = 248;
            if (hcX > 16) {
                drawSoftCardShadow(renderer_, hcX, hcY, hcW, hcH, 14);
                SDL_Color hcBg = COL_SURFACE;
                hcBg.a = static_cast<Uint8>(248.0 * hAlpha);
                fillRoundedRect(renderer_, hcX, hcY, hcW, hcH, 14, hcBg);
                strokeRoundedRect(renderer_, hcX, hcY, hcW, hcH, 14, COL_BORDER);
                // Accent vertical bar + Bold Row Title
                fillRoundedRect(renderer_, hcX + 22, hcY + 24, 4, 22, 2, accent_);
                text_.draw(text_.heading(), rows[selIdx].title, hcX + 34, hcY + 22, COL_TEXT, hcW - 54);
                fillRect(renderer_, hcX + 22, hcY + 56, hcW - 44, 1, COL_BORDER);
                // Multi-line Portuguese description guide (newline aware!)
                int ly = hcY + 70;
                std::istringstream iss(rows[selIdx].hint);
                std::string seg;
                while (std::getline(iss, seg) && ly < hcY + hcH - 22) {
                    int used = drawWrappedText(text_.small(), seg, hcX + 22, ly, hcW - 44, 23, 3, COL_TEXT_MUTED);
                    ly += used * 23 + 4;
                }
            }
        }

        // 2. Soft drop shadow along left edge of right slide-out drawer
        for (int s = 0; s < 16; ++s) {
            Uint8 sa = static_cast<Uint8>((16 - s) * 3 * tAlpha);
            fillRect(renderer_, drawerX - s - 1, 0, 1, SCREEN_H, {0, 0, 0, sa});
        }

        // 3. Full-height Switch Right Drawer Panel (37% width — exact contextMenu.xml geometry!)
        fillRect(renderer_, drawerX, 0, drawerW, SCREEN_H, COL_SURFACE);
        fillRect(renderer_, drawerX, 0, 1, SCREEN_H, COL_BORDER);

        // 4. Drawer Top Header: Floating Title Capsule ("[icon] Menu" / submenu title) + "v5.0.0" on right
        std::string pTitle = menuPageTitle(page);
        std::string pGlyph = menuPageGlyph(page);
        int ptw = text_.measureWidth(text_.heading(), pTitle);
        int capW = std::min(drawerW - 116, 16 + 28 + 12 + ptw + 22);
        fillRoundedRect(renderer_, drawerX + 22, 16, capW, 48, 24, COL_BG);
        strokeRoundedRect(renderer_, drawerX + 22, 16, capW, 48, 24, COL_BORDER);
        fillCircle(renderer_, drawerX + 44, 40, 14, accent_);
        if (page == MenuPageId::Root) {
            drawMenuLinesIcon(renderer_, drawerX + 44, 40, COL_WHITE);
        } else {
            text_.draw(text_.small(), pGlyph, drawerX + 44, 31, COL_WHITE, 0, true);
        }
        text_.draw(text_.heading(), pTitle, drawerX + 66, 27, COL_TEXT, capW - 56);

        std::string ver = std::string("v") + hajin::APP_CURRENT_VERSION;
        int vw = text_.measureWidth(text_.small(), ver);
        text_.draw(text_.small(), ver, drawerX + drawerW - 24 - vw, 31, COL_TEXT_DIM);
        fillRect(renderer_, drawerX + 22, 76, drawerW - 44, 1, COL_BORDER);

        // 5. Scrollable ContextMenu Cells (7 visible rows @ 74px pitch, crisp 1px bottom dividers, Switch/Radio/Badge widgets!)
        constexpr int maxVis = 7;
        bool is3DMenu = (g_themePreset == 9);
        double pulse = uiPulse(now, 220.0);
        for (int vi = 0; vi < maxVis; ++vi) {
            int idx = scrOff + vi;
            if (idx >= cnt) break;
            const auto& row = rows[idx];
            bool sel = (idx == selIdx);

            int gumRowLag = (g_effectsMode == 3)
                                ? static_cast<int>(std::round(menuVel_ * static_cast<double>(vi - 3) * 14.0))
                                : 0;
            int rx = drawerX + 22 + gumRowLag;
            int ry = 88 + vi * 74;
            int rw = drawerW - 44;
            int rh = 66;
            if (sel && g_effectsMode == 3) {
                applyChicleteSquash(now - menuFocusTick_, rx, ry, rw, rh, 1.15);
            }

            if (sel) {
                if (is3DMenu) {
                    fillRoundedRect(renderer_, rx + 4, ry + 5, rw, rh, 12, SDL_Color{138, 76, 255, 80});
                }
                if (g_themePreset == 0) {
                    drawNeuRaisedBox(renderer_, rx, ry, rw, rh, 14, COL_CARD_FOCUS);
                    drawFocusEffect(renderer_, rx, ry, rw, rh, 14, accent_, accentBright_, pulse);
                } else {
                    fillRoundedRect(renderer_, rx, ry, rw, rh, 12, COL_CARD_FOCUS);
                    drawFocusEffect(renderer_, rx, ry, rw, rh, 12, accent_, accentBright_, pulse);
                }
            } else {
                fillRoundedRect(renderer_, rx, ry, rw, rh, 10, COL_SURFACE);
                fillRect(renderer_, rx + 12, ry + rh + 3, rw - 24, 1, COL_BORDER);
            }

            // Left circular icon badge (scales gently on focus just like ContextMenuCell::FOCUS_ICON_SCALE!)
            int icRad = sel ? 17 : 15;
            fillCircle(renderer_, rx + 28, ry + rh / 2, icRad, sel ? accent_ : COL_PANEL);
            text_.draw(text_.small(), row.glyph, rx + 28, ry + rh / 2 - 9,
                       sel ? COL_WHITE : COL_TEXT_MUTED, 0, true);

            // Right widget area (SwitchView / RadioView / Badge + Chevron)
            int rightUsedW = 28;
            if (row.kind == MenuRowKind::Switch) {
                // Crisp Switch OS animated pill toggle (52x28)
                int swW = 52, swH = 28;
                int swX = rx + rw - 16 - swW;
                int swY = ry + (rh - swH) / 2;
                fillRoundedRect(renderer_, swX, swY, swW, swH, swH / 2, row.stateOn ? accent_ : COL_PANEL);
                strokeRoundedRect(renderer_, swX, swY, swW, swH, swH / 2, row.stateOn ? accentBright_ : COL_BORDER);
                int knobX = row.stateOn ? (swX + swW - 14) : (swX + 14);
                fillCircle(renderer_, knobX, swY + swH / 2, 10, COL_WHITE);
                rightUsedW = swW + 26;
            } else if (row.kind == MenuRowKind::Radio) {
                // Crisp Switch OS RadioView ring
                int rcx = rx + rw - 28;
                int rcy = ry + rh / 2;
                strokeCircle(renderer_, rcx, rcy, 11, 2, row.stateOn ? accent_ : COL_TEXT_DIM);
                if (row.stateOn) {
                    fillCircle(renderer_, rcx, rcy, 6, accent_);
                }
                rightUsedW = 46;
            } else {
                // Value badge + '>' chevron
                int chevX = rx + rw - 22;
                if (!row.badge.empty() && row.badge != ">") {
                    int bw = std::min(136, text_.measureWidth(text_.small(), row.badge) + 18);
                    int bx = chevX - bw - 8;
                    int by = ry + (rh - 26) / 2;
                    fillRoundedRect(renderer_, bx, by, bw, 26, 13, row.highlightBadge ? accentSoft_ : COL_PANEL);
                    text_.draw(text_.small(), row.badge, bx + bw / 2, by + 4,
                               row.highlightBadge ? accentBright_ : COL_TEXT_DIM, bw - 10, true);
                    rightUsedW = bw + 38;
                }
                text_.draw(text_.body(), ">", chevX, ry + rh / 2 - 11, sel ? accent_ : COL_TEXT_DIM);
            }

            // Row Title
            text_.draw(text_.body(), row.title, rx + 56, ry + rh / 2 - 11,
                       sel ? COL_TEXT : COL_TEXT_MUTED, rw - 68 - rightUsedW);
        }

        // Scroll indicator bar if submenu has > 7 rows (e.g., 12 Themes / 9 Layouts!)
        if (cnt > maxVis) {
            int barX = drawerX + drawerW - 10;
            int barTop = 92, barH = 510;
            fillRoundedRect(renderer_, barX, barTop, 4, barH, 2, COL_PANEL);
            int thumbH = std::max(44, (barH * maxVis) / cnt);
            int maxScr = std::max(1, cnt - maxVis);
            int thumbY = barTop + ((barH - thumbH) * scrOff) / maxScr;
            fillRoundedRect(renderer_, barX, thumbY, 4, thumbH, 2, accent_);
        }

        // 6. Drawer Bottom Footer: Floating Index Capsule ("1 / 8") + Floating CapsuleHints ("[A] Selecionar  [B] Voltar")
        fillRect(renderer_, drawerX + 22, SCREEN_H - 70, drawerW - 44, 1, COL_BORDER);
        std::string idxStr = std::to_string(cnt > 0 ? (selIdx + 1) : 0) + " / " + std::to_string(cnt);
        fillRoundedRect(renderer_, drawerX + 22, SCREEN_H - 54, 96, 36, 18, COL_BG);
        strokeRoundedRect(renderer_, drawerX + 22, SCREEN_H - 54, 96, 36, 18, COL_BORDER);
        text_.draw(text_.small(), idxStr, drawerX + 70, SCREEN_H - 45, COL_TEXT, 84, true);

        int frx = drawerX + drawerW - 22;
        int fcy = SCREEN_H - 36;
        frx = drawSwitchBtnHintRight(renderer_, text_, "B",
                                     (menuStack_.size() > 1) ? tr("Voltar", "Back") : tr("Fechar", "Close"),
                                     frx, fcy);
        frx = drawSwitchBtnHintRight(renderer_, text_, "A", tr("OK", "Select"), frx, fcy);
    }

    // Exact NX-Mod-Manager Dedicated "Sobre o HajinTV" (Help / About) 2-Pane Page!
    void renderAboutTab(Uint32 now) {
        double pulse = uiPulse(now, 230.0);

        // 1. Unified NX-Mod-Manager Dedicated GlobalHeader (Floating Title Capsule + Floating Status Capsule)
        fillRect(renderer_, 0, 0, SCREEN_W, 74, COL_BG);
        fillRect(renderer_, 24, 73, SCREEN_W - 48, 1, COL_BORDER);
        renderDedicatedTitleCapsule("i", tr("Sobre o HajinTV", "About HajinTV"),
                                    std::string("v") + hajin::APP_CURRENT_VERSION);
        renderGlobalStatusCapsule(SCREEN_W - 24, 37);

        struct AboutTopic {
            const char* tabPt;
            const char* tabEn;
            const char* sec1TitlePt;
            const char* sec1TitleEn;
            const char* sec1BodyPt;
            const char* sec1BodyEn;
            const char* sec2TitlePt;
            const char* sec2TitleEn;
            const char* sec2BodyPt;
            const char* sec2BodyEn;
        };
        static const AboutTopic topics[6] = {
            {"Introdução", "Introduction",
             "O que é o HajinTV", "What is HajinTV",
             "Player de filmes, séries, animes e canais ao vivo desenvolvido especialmente para Nintendo Switch com interface nativa a 60 FPS inspirada no sistema de navegação por cápsulas do NX-Mod-Manager.",
             "A native 60 FPS Nintendo Switch player for movies, series, anime and live TV featuring the capsule-based Switch OS navigation system inspired by NX-Mod-Manager.",
             "Destaques da Versão 5.0.0", "Version 5.0.0 Highlights",
             "• Navegação por Cápsulas [L] / [R] com deslize animado\n• Menu Lateral ContextMenu (X) com Submenus, Switches ON/OFF e Radios\n• 12 Temas (Neumórfico 3D, Matcha Aris, OLED) + 9 Layouts Nano Banana\n• Efeito Chiclete elástico + Personagens Live-Anime a 60 FPS\n• Telemetria real do Switch (FPS, RAM, Hora, Wi-Fi/X e Bateria)",
             "• Animated Capsule Navigation [L] / [R]\n• Nested ContextMenu (X) with Submenus, Switches and Radio options\n• 12 Themes + 9 Nano Banana Layouts\n• Bubblegum Elastic Effects + 60 FPS Live-Anime Characters\n• Real Switch Telemetry (FPS, RAM, Clock, Wi-Fi/X & Battery)"},
            {"Início Rápido", "Quick Start",
             "Como começar a assistir", "How to start watching",
             "1. Aperte (X) para abrir o Menu e entre em 'Gerenciar Listas & Fontes' -> 'Configurar Links'.\n2. Cole seu link de Filmes/Séries ou Canais (.m3u, .m3u8, portal) ou selecione uma lista no Cartão SD.\n3. Clique em 'Salvar e Carregar' e volte ao Catálogo!",
             "1. Press (X) to open Menu -> 'Manage Sources' -> 'Configure Sources'.\n2. Paste your Movies/Series or Live TV link (.m3u, .m3u8, portal) or select an SD list.\n3. Click 'Save & Load' and return to Catalog!",
             "Atalhos Principais do Joy-Con", "Main Joy-Con Shortcuts",
             "• [L] / [R]: Troca rápida entre Catálogo, Ao Vivo, Eventos, Favoritos e Buscar\n• [X]: Abre o Menu Lateral completo (Configurações, Temas, Updates)\n• [-]: Busca Global instantânea (com filtro ★ Melhores Séries)\n• [Y]: Favoritar série/filme   •   [B]: Voltar tela anterior",
             "• [L] / [R]: Switch between Catalog, Live TV, Events, Favorites and Search\n• [X]: Open right slide-out ContextMenu\n• [-]: Instant Global Search (with ★ Top Series ranking)\n• [Y]: Favorite title   •   [B]: Go back"},
            {"Listas & Links", "Sources & Links",
             "Links 100% em branco ao iniciar", "100% Blank Sources on Startup",
             "O HajinTV inicia com os campos de links limpos para você ter liberdade total de colocar qualquer lista M3U, M3U8, portal compatível ou arquivo local do Cartão SD (sdmc:/switch/HajinTV/lists/).",
             "HajinTV starts with blank source fields so you can freely add any M3U, M3U8, compatible portal URL or local SD card list (sdmc:/switch/HajinTV/lists/).",
             "Capas Automáticas", "Automatic Covers",
             "Ao carregar suas listas, o HajinTV busca automaticamente capas de filmes, séries e animes em segundo plano com cache rápido no Cartão SD sem travar a interface.",
             "When playlists load, HajinTV automatically fetches movie, series and anime covers in the background with fast SD caching at 60 FPS."},
            {"Comentários & Spoiler", "Comments & Spoilers",
             "Sistema de Spoiler Parcial ||texto||", "Partial Spoiler ||text|| System",
             "Ao comentar em qualquer série, envolva apenas o trecho com spoiler entre barras duplas, por exemplo: Eu amei o final ||quando o herói retorna||! O trecho fica embaçado e pede confirmação antes de revelar.",
             "When commenting on any series, wrap only the spoiler part with double pipes like: I loved ||the plot twist||! That segment stays blurred until confirmed.",
             "Denúncias & Painel Administrador", "Reports & Admin Panel",
             "Qualquer usuário pode denunciar spoiler ou abuso embaixo dos comentários. Palavrões vão automaticamente para a fila de revisão do Administrador (Menu -> Conta & Comunidade -> Painel Administrador).",
             "Anyone can report spoilers or abuse below comments. Profanity automatically routes to the Admin moderation queue (Menu -> Account & Admin)."},
            {"Temas & Efeitos", "Themes & Effects",
             "12 Temas + 9 Layouts Nano Banana", "12 Themes + 9 Nano Banana Layouts",
             "Troque instantaneamente em Menu (X) -> Configurações Básicas -> Cor do Tema ou Layout do Catálogo. Todos os 9 layouts usam artes exclusivas embutidas no romfs/ rodando a 60 FPS.",
             "Switch instantly via Menu (X) -> Basic Settings -> Theme Style or Catalog Layout. All 9 layouts use bespoke romfs/ artworks running smoothly at 60 FPS.",
             "Efeito Chiclete & Live-Anime", "Bubblegum & Live-Anime",
             "Em Menu (X) -> Configurações Avançadas você pode ligar ou desligar com um toque: Monitor de FPS, Monitor de RAM, Efeito Chiclete elástico, Personagens Live-Anime 60 FPS e o Cartão de Dicas do Menu.",
             "In Menu (X) -> Advanced Settings you can toggle with one press: FPS Monitor, RAM Monitor, Bubblegum Elastic Effects, 60 FPS Live-Anime and Menu Hint Card."},
            {"Perguntas Frequentes", "FAQ",
             "Como atualizar o HajinTV no Switch?", "How to update HajinTV on Switch?",
             "Abra Menu (X) -> 'Versões Anteriores' e pressione [A]. O app verifica automaticamente o último HajinTV.nro oficial no GitHub Releases, baixa com verificação e aplica a atualização OTA.",
             "Open Menu (X) -> 'Version History' and press [A]. The app checks GitHub Releases for the latest official HajinTV.nro and updates OTA.",
             "Sem Wi-Fi ou Erro de Rede?", "No Wi-Fi or Network Error?",
             "Verifique o ícone de Wi-Fi na cápsula do topo direito (um X vermelho indica Switch desconectado). Confira também se o relógio do Switch está sincronizado para evitar erros HTTPS.",
             "Check the Wi-Fi icon in the top-right status capsule (a red X means disconnected). Also ensure your Switch system clock is synced for HTTPS."}
        };

        // 2. LEFT COLUMN (25%): 6 Centered Topic Pills + Bottom-Left Floating Index Capsule ("1 / 6")
        for (int i = 0; i < 6; ++i) {
            bool sel = (i == aboutSelectedIdx_);
            int rx = 28, ry = 92 + i * 78, rw = 284, rh = 66;
            if (sel) {
                fillRoundedRect(renderer_, rx, ry, rw, rh, 12, accentSoft_);
                drawFocusEffect(renderer_, rx, ry, rw, rh, 12, accent_, accentBright_, pulse);
            } else {
                fillRoundedRect(renderer_, rx, ry, rw, rh, 12, COL_SURFACE);
                strokeRoundedRect(renderer_, rx, ry, rw, rh, 12, COL_BORDER);
            }
            text_.draw(text_.body(), tr(topics[i].tabPt, topics[i].tabEn),
                       rx + rw / 2, ry + 22, COL_TEXT, rw - 24, true);
        }

        std::string cntPill = std::to_string(aboutSelectedIdx_ + 1) + " / 6";
        drawSoftCardShadow(renderer_, 28, 654, 118, 42, 21);
        fillRoundedRect(renderer_, 28, 654, 118, 42, 21, COL_SURFACE);
        strokeRoundedRect(renderer_, 28, 654, 118, 42, 21, COL_BORDER);
        text_.draw(text_.body(), cntPill, 28 + 59, 663, COL_TEXT, 100, true);

        // 3. RIGHT PANEL (75%): Single Crisp Full-Height Card with Vertical Pipe '|' SectionTitles!
        const int px = 332, py = 92, pw = 920, ph = 548;
        drawSoftCardShadow(renderer_, px, py, pw, ph, 16);
        fillRoundedRect(renderer_, px, py, pw, ph, 16, COL_SURFACE);
        strokeRoundedRect(renderer_, px, py, pw, ph, 16, COL_BORDER);

        const auto& tp = topics[std::clamp(aboutSelectedIdx_, 0, 5)];
        int ly = py + 30;
        fillRoundedRect(renderer_, px + 30, ly + 2, 4, 24, 2, accent_);
        text_.draw(text_.heading(), tr(tp.sec1TitlePt, tp.sec1TitleEn), px + 46, ly, COL_TEXT);
        ly += 42;
        {
            std::istringstream iss(tr(tp.sec1BodyPt, tp.sec1BodyEn));
            std::string seg;
            while (std::getline(iss, seg) && ly < py + 280) {
                int used = drawWrappedText(text_.body(), seg, px + 34, ly, pw - 68, 28, 5, COL_TEXT_MUTED);
                ly += used * 28 + 8;
            }
        }
        ly = std::max(ly + 18, py + 240);
        fillRoundedRect(renderer_, px + 30, ly + 2, 4, 24, 2, accent_);
        text_.draw(text_.heading(), tr(tp.sec2TitlePt, tp.sec2TitleEn), px + 46, ly, COL_TEXT);
        ly += 42;
        {
            std::istringstream iss(tr(tp.sec2BodyPt, tp.sec2BodyEn));
            std::string seg;
            while (std::getline(iss, seg) && ly < py + ph - 26) {
                int used = drawWrappedText(text_.body(), seg, px + 34, ly, pw - 68, 28, 4, COL_TEXT_MUTED);
                ly += used * 28 + 6;
            }
        }

        // 4. Bottom-Right Floating CapsuleHint "(B) Voltar"
        drawSwitchBtnHintRight(renderer_, text_, "B", tr("Voltar", "Back"), SCREEN_W - 28, 675);
    }

    void renderBrowser(Uint32 now) {
        if (currentTab_ == AppTab::Live) {
            renderLiveTvTab(now);
            renderSlideOutMenu(now);
            return;
        }
        if (g_themePreset == 8) {
            drawIridescentGlassBackdrop(renderer_, now);
        } else if (g_themePreset == 9) {
            drawFuturistic3DBackdrop(renderer_, now);
        } else if (g_themePreset == 10) {
            ensureArisAssetsLoaded();
            drawMatchaArisBackdrop(renderer_, arisSunburstTex_, now);
        } else if (g_themePreset == 12) {
            ensureVeltriumSilkLoaded();
            drawVeltriumSilkBackdrop(renderer_, veltriumSilkTex_, accent_, now);
        }
        if (currentTab_ == AppTab::Updates || currentTab_ == AppTab::WhatsNew) {
            renderWhatsNewTab(now);
            renderSlideOutMenu(now);
            return;
        }
        if (currentTab_ == AppTab::Lists) {
            renderListsTab(now);
            renderSlideOutMenu(now);
            return;
        }
        if (currentTab_ == AppTab::About) {
            renderAboutTab(now);
            renderSlideOutMenu(now);
            return;
        }
        renderTopBar(now);
        if (currentTab_ == AppTab::Search) {
            renderSearchTab(now);
        } else if (currentTab_ == AppTab::Catalog) {
            renderCatalogTab(now);
        } else if (currentTab_ == AppTab::Events) {
            renderEventsTab(now);
        } else if (currentTab_ == AppTab::Favorites) {
            renderFavoritesTab(now);
        } else if (currentTab_ == AppTab::History) {
            renderHistoryTab();
        } else if (currentTab_ == AppTab::Visual) {
            renderVisualTab(now);
        } else if (currentTab_ == AppTab::Feedback) {
            renderFeedbackTab(now);
        } else if (currentTab_ == AppTab::Account) {
            renderAccountAdminTab(now);
        }
        renderSlideOutMenu(now);
    }

    // =========================================================================
    // AUTH MODAL (Login / Cadastro / Acesso Exclusivo Admin) & SPOILER WARNING
    // =========================================================================
    void renderAuthModal(Uint32 now) {
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{0, 0, 0, 178});
        int mw = 560, mh = 430;
        int mx = (SCREEN_W - mw) / 2, my = (SCREEN_H - mh) / 2;
        drawSoftCardShadow(renderer_, mx, my, mw, mh, 24);
        fillRoundedRect(renderer_, mx, my, mw, mh, 24, COL_SURFACE);
        strokeRoundedRect(renderer_, mx, my, mw, mh, 24, accent_);

        const char* modeTitles[3] = {tr("Entrar (Login)", "Sign In"), tr("Criar Conta", "Register"), tr("🛡 Login Admin", "🛡 Admin Login")};
        for (int m = 0; m < 3; ++m) {
            int tx = mx + 24 + m * 172;
            bool act = (authMode_ == m);
            fillRoundedRect(renderer_, tx, my + 22, 164, 34, 17, act ? (m == 2 ? COL_LIVE_RED : accent_) : COL_PANEL);
            text_.draw(text_.small(), modeTitles[m], tx + 82, my + 30, act ? COL_WHITE : COL_TEXT_MUTED, 152, true);
        }
        text_.draw(text_.small(), tr("[ZL/ZR] Alternar aba   •   Padrão Admin: admin / hajin2026",
                                     "[ZL/ZR] Switch mode   •   Default Admin: admin / hajin2026"),
                   mx + mw / 2, my + 68, COL_TEXT_DIM, mw - 40, true);

        double pulse = uiPulse(now, 220.0);
        auto drawField = [&](int row, int fy, const char* lbl, const std::string& val, bool isPass) {
            bool foc = (authRow_ == row);
            fillRoundedRect(renderer_, mx + 32, fy, mw - 64, 58, 14, COL_PANEL);
            if (foc) drawFocusEffect(renderer_, mx + 32, fy, mw - 64, 58, 14, accent_, accentBright_, pulse);
            else strokeRoundedRect(renderer_, mx + 32, fy, mw - 64, 58, 14, COL_BORDER);
            text_.draw(text_.small(), lbl, mx + 48, fy + 8, accentBright_);
            std::string disp = val.empty() ? tr("Aperte [A] para digitar...", "Press [A] to type...")
                                           : (isPass ? std::string(val.size(), '*') : val);
            text_.draw(text_.body(), disp, mx + 48, fy + 28, val.empty() ? COL_TEXT_DIM : COL_TEXT, mw - 104);
        };
        drawField(0, my + 102, tr("USUÁRIO", "USERNAME"), authUserDraft_, false);
        drawField(1, my + 174, tr("SENHA", "PASSWORD"), authPassDraft_, true);
        int btnRow = 2;
        int btnY = my + 264;
        if (authMode_ == 1) {
            drawField(2, my + 246, tr("E-MAIL (OPCIONAL)", "EMAIL (OPTIONAL)"), authEmailDraft_, false);
            btnRow = 3;
            btnY = my + 326;
        }
        bool subFoc = (authRow_ == btnRow);
        fillRoundedRect(renderer_, mx + 32, btnY, mw - 64, 50, 25, authMode_ == 2 ? COL_LIVE_RED : accent_);
        if (subFoc) drawFocusEffect(renderer_, mx + 32, btnY, mw - 64, 50, 25, accent_, accentBright_, pulse);
        text_.draw(text_.body(),
                   authMode_ == 1 ? tr("[A] Criar Conta e Entrar", "[A] Register & Sign In")
                                  : (authMode_ == 2 ? tr("[A] Entrar no Painel Admin", "[A] Enter Admin Panel")
                                                    : tr("[A] Entrar na Conta", "[A] Sign In")),
                   mx + mw / 2, btnY + 13, COL_WHITE, 0, true);
        text_.draw(text_.small(), tr("[A] Digitar / Confirmar   •   [B] Cancelar", "[A] Type / Confirm   •   [B] Cancel"),
                   mx + mw / 2, my + mh - 28, COL_TEXT_DIM, 0, true);
    }

    void renderSpoilerConfirmModal(Uint32 /*now*/) {
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{0, 0, 0, 188});
        int mw = 540, mh = 240;
        int mx = (SCREEN_W - mw) / 2, my = (SCREEN_H - mh) / 2;
        drawSoftCardShadow(renderer_, mx, my, mw, mh, 24);
        fillRoundedRect(renderer_, mx, my, mw, mh, 24, COL_SURFACE);
        strokeRoundedRect(renderer_, mx, my, mw, mh, 24, COL_GOLD);
        text_.draw(text_.heading(), tr("⚠ ATENÇÃO: CONTÉM SPOILER!", "⚠ WARNING: CONTAINS SPOILER!"),
                   mx + mw / 2, my + 28, COL_GOLD, mw - 40, true);
        drawWrappedText(text_.body(),
                        tr("Este comentário ou trecho embaçado foi marcado como SPOILER desta série. Deseja revelar mesmo assim?",
                           "This blurred comment or section is marked as a SPOILER. Do you want to reveal it?"),
                        mx + 34, my + 74, mw - 68, 26, 3, COL_TEXT_MUTED);
        fillRoundedRect(renderer_, mx + 36, my + 162, 224, 48, 24, accent_);
        text_.draw(text_.body(), tr("[A] Ver Spoiler", "[A] Show Spoiler"), mx + 148, my + 174, COL_WHITE, 0, true);
        fillRoundedRect(renderer_, mx + 280, my + 162, 224, 48, 24, COL_PANEL);
        strokeRoundedRect(renderer_, mx + 280, my + 162, 224, 48, 24, COL_BORDER);
        text_.draw(text_.body(), tr("[B] Cancelar", "[B] Cancel"), mx + 392, my + 174, COL_TEXT, 0, true);
    }

    void renderAccountAdminTab(Uint32 now) {
        double pulse = uiPulse(now, 230.0);
        if (loggedInUserIdx_ < 0 || loggedInUserIdx_ >= static_cast<int>(users_.size())) {
            int cx = 240, cy = 140, cw = 800, ch = 420;
            drawSoftCardShadow(renderer_, cx, cy, cw, ch, 24);
            fillRoundedRect(renderer_, cx, cy, cw, ch, 24, COL_SURFACE);
            strokeRoundedRect(renderer_, cx, cy, cw, ch, 24, COL_BORDER);
            text_.draw(text_.hero(), tr("Conta & Comunidade HajinTV", "HajinTV Account & Community"), cx + cw / 2, cy + 44, COL_TEXT, 0, true);
            drawWrappedText(text_.body(),
                            tr("Crie seu cadastro ou faça login para comentar nas séries (com marcação de spoiler parcial ||trecho||) e enviar dicas na aba Feedback & Melhorias!",
                               "Register or sign in to comment on series (with partial ||spoiler|| tags) and send tips in Feedback!"),
                            cx + 60, cy + 106, cw - 120, 28, 3, COL_TEXT_MUTED);
            fillRoundedRect(renderer_, cx + 60, cy + 220, 210, 52, 26, accent_);
            text_.draw(text_.body(), tr("[A] Entrar (Login)", "[A] Sign In"), cx + 165, cy + 234, COL_WHITE, 0, true);
            fillRoundedRect(renderer_, cx + 295, cy + 220, 210, 52, 26, COL_PANEL);
            strokeRoundedRect(renderer_, cx + 295, cy + 220, 210, 52, 26, accent_);
            text_.draw(text_.body(), tr("[Y] Criar Conta", "[Y] Register"), cx + 400, cy + 234, COL_TEXT, 0, true);
            fillRoundedRect(renderer_, cx + 530, cy + 220, 210, 52, 26, SDL_Color{180, 24, 34, 255});
            text_.draw(text_.body(), tr("[-] Login Admin 🛡", "[-] Admin Login 🛡"), cx + 635, cy + 234, COL_WHITE, 0, true);
            text_.draw(text_.small(), tr("Dica Admin: usuário 'admin' • senha 'hajin2026'", "Admin default: 'admin' / 'hajin2026'"),
                       cx + cw / 2, cy + 340, COL_TEXT_DIM, 0, true);
            renderFooter(tr("[A] Login   [Y] Cadastro   [-] Acesso Administrador   [X] Menu", "[A] Sign In   [Y] Register   [-] Admin Login   [X] Menu"), "HajinTV v5.1.1");
            return;
        }

        const auto& me = users_[loggedInUserIdx_];
        if (!me.isAdmin) {
            int cx = 240, cy = 136, cw = 800, ch = 430;
            drawSoftCardShadow(renderer_, cx, cy, cw, ch, 24);
            fillRoundedRect(renderer_, cx, cy, cw, ch, 24, COL_SURFACE);
            text_.draw(text_.hero(), std::string("👤 ") + me.username, cx + 44, cy + 36, COL_TEXT);
            if (!me.tag.empty()) {
                int bx = cx + 44;
                drawBadge(renderer_, text_, me.tag, bx, cy + 92, accent_, COL_WHITE, bx);
            }
            int daysLeft = 0;
            bool blocked = hajin::isUserBlockedFromComments(me, static_cast<int64_t>(std::time(nullptr)), daysLeft);
            std::string stTxt = !blocked ? tr("Status: ✓ Ativo (pode comentar e assistir)", "Status: ✓ Active (can comment & watch)")
                                         : (me.commentBanned ? tr("Status: 🚫 Banido dos comentários (apenas assiste)", "Status: 🚫 Banned from comments (watch only)")
                                                             : (std::string(tr("Status: ⏳ Suspenso dos comentários por ", "Status: ⏳ Muted for ")) +
                                                                std::to_string(daysLeft) + tr(" dia(s) (assiste normalmente)", " day(s) (watch only)")));
            text_.draw(text_.body(), stTxt, cx + 44, cy + 136, blocked ? COL_LIVE_RED : COL_GREEN);
            if (!me.warningMsg.empty()) {
                fillRoundedRect(renderer_, cx + 44, cy + 188, cw - 88, 76, 14, SDL_Color{82, 54, 14, 230});
                text_.draw(text_.small(), tr("⚠ AVISO DO ADMINISTRADOR:", "⚠ ADMIN WARNING:"), cx + 62, cy + 198, COL_GOLD);
                text_.draw(text_.body(), me.warningMsg, cx + 62, cy + 224, COL_WHITE, cw - 124);
            }
            fillRoundedRect(renderer_, cx + 44, cy + 318, 220, 48, 24, COL_PANEL);
            text_.draw(text_.body(), tr("[Y] Sair da Conta", "[Y] Sign Out"), cx + 154, cy + 330, COL_TEXT, 0, true);
            fillRoundedRect(renderer_, cx + 286, cy + 318, 240, 48, 24, SDL_Color{180, 24, 34, 255});
            text_.draw(text_.body(), tr("[-] Login Admin 🛡", "[-] Admin Login 🛡"), cx + 406, cy + 330, COL_WHITE, 0, true);
            renderFooter(tr("[Y] Sair   [-] Entrar como Admin   [X] Menu", "[Y] Sign Out   [-] Admin Login   [X] Menu"), "HajinTV v5.1.1");
            return;
        }

        // EXCLUSIVE ADMIN MODERATION PANEL
        text_.draw(text_.hero(), tr("🛡 Painel de Verificação & Moderação (Admin)", "🛡 Admin Verification & Moderation Panel"), 32, 86, COL_TEXT);
        fillRoundedRect(renderer_, 32, 134, 290, 34, 17, adminTab_ == 0 ? accent_ : COL_PANEL);
        text_.draw(text_.small(), tr("Fila de Verificação & Comentários", "Verification Queue & Comments"), 177, 142, adminTab_ == 0 ? COL_WHITE : COL_TEXT_MUTED, 0, true);
        fillRoundedRect(renderer_, 334, 134, 270, 34, 17, adminTab_ == 1 ? accent_ : COL_PANEL);
        text_.draw(text_.small(), tr("Usuários, Penalidades & Ban", "Users, Penalties & Bans"), 469, 142, adminTab_ == 1 ? COL_WHITE : COL_TEXT_MUTED, 0, true);

        if (adminTab_ == 0) {
            int maxShow = 6;
            int start = std::max(0, adminSelectedIdx_ - 2);
            for (int row = 0; row < maxShow && start + row < static_cast<int>(comments_.size()); ++row) {
                int idx = start + row;
                const auto& cm = comments_[idx];
                bool sel = (idx == adminSelectedIdx_);
                int ry = 182 + row * 78;
                fillRoundedRect(renderer_, 32, ry, SCREEN_W - 64, 70, 14, sel ? COL_CARD_FOCUS : COL_SURFACE);
                if (sel) drawFocusEffect(renderer_, 32, ry, SCREEN_W - 64, 70, 14, accent_, accentBright_, pulse);
                else strokeRoundedRect(renderer_, 32, ry, SCREEN_W - 64, 70, 14, COL_BORDER);
                int bx = 48;
                if (cm.flaggedProfanity) drawBadge(renderer_, text_, "⚠ PALAVRÃO: " + cm.flaggedWord, bx, ry + 10, COL_LIVE_RED, COL_WHITE, bx);
                if (cm.pendingReview) drawBadge(renderer_, text_, "VERIFICAÇÃO", bx, ry + 10, COL_GOLD, SDL_Color{16, 14, 10, 255}, bx);
                if (cm.wholeSpoiler) drawBadge(renderer_, text_, "SPOILER", bx, ry + 10, SDL_Color{138, 76, 255, 255}, COL_WHITE, bx);
                if (!cm.tag.empty()) drawBadge(renderer_, text_, cm.tag, bx, ry + 10, accent_, COL_WHITE, bx);
                text_.draw(text_.small(), cm.author + "  •  " + cm.seriesKey, bx + 8, ry + 12, COL_TEXT_MUTED, 460);
                text_.draw(text_.body(), cm.text, 48, ry + 38, COL_TEXT, SCREEN_W - 110);
            }
            if (comments_.empty()) {
                text_.draw(text_.heading(), tr("Nenhum comentário na fila ainda.", "No comments in queue yet."), SCREEN_W / 2, 360, COL_TEXT_DIM, 0, true);
            }
            renderFooter(tr("[A] ✓ Aprovar   [Y] 🙈 Spoiler   [X] 🏷 Tag   [-] 🗑 Excluir   [ZL/ZR] Usuários",
                            "[A] ✓ Approve   [Y] 🙈 Spoiler   [X] 🏷 Tag   [-] 🗑 Delete   [ZL/ZR] Users"), "HajinTV v5.1.1");
        } else {
            int maxShow = 6;
            int start = std::max(0, adminSelectedIdx_ - 2);
            int64_t nowU = static_cast<int64_t>(std::time(nullptr));
            for (int row = 0; row < maxShow && start + row < static_cast<int>(users_.size()); ++row) {
                int idx = start + row;
                const auto& u = users_[idx];
                bool sel = (idx == adminSelectedIdx_);
                int ry = 182 + row * 78;
                fillRoundedRect(renderer_, 32, ry, SCREEN_W - 64, 70, 14, sel ? COL_CARD_FOCUS : COL_SURFACE);
                if (sel) drawFocusEffect(renderer_, 32, ry, SCREEN_W - 64, 70, 14, accent_, accentBright_, pulse);
                else strokeRoundedRect(renderer_, 32, ry, SCREEN_W - 64, 70, 14, COL_BORDER);
                int daysLeft = 0;
                bool blk = hajin::isUserBlockedFromComments(u, nowU, daysLeft);
                int bx = 48;
                text_.draw(text_.heading(), u.username, bx, ry + 10, COL_TEXT);
                bx += text_.measureWidth(text_.heading(), u.username) + 16;
                if (!u.tag.empty()) drawBadge(renderer_, text_, u.tag, bx, ry + 12, accent_, COL_WHITE, bx);
                if (u.commentBanned) drawBadge(renderer_, text_, "🚫 BANIDO COMENTÁRIOS", bx, ry + 12, COL_LIVE_RED, COL_WHITE, bx);
                else if (blk) drawBadge(renderer_, text_, "⏳ SUSPENSO " + std::to_string(daysLeft) + "D", bx, ry + 12, COL_GOLD, SDL_Color{16, 14, 10, 255}, bx);
                else drawBadge(renderer_, text_, "✓ ATIVO", bx, ry + 12, COL_GREEN, COL_WHITE, bx);
                std::string sub = u.warningMsg.empty() ? (u.email.empty() ? tr("Sem avisos.", "No warnings.") : u.email)
                                                       : (std::string("⚠ Aviso: ") + u.warningMsg);
                text_.draw(text_.small(), sub, 48, ry + 42, u.warningMsg.empty() ? COL_TEXT_DIM : COL_GOLD, SCREEN_W - 110);
            }
            renderFooter(tr("[A] ⏳ Penalidade Dias (1/3/7/15/30d)   [Y] 🚫 Banir/Desbanir   [X] 🏷 Tag   [-] ⚠ Aviso   [ZL/ZR] Comentários",
                            "[A] ⏳ Mute Days (1/3/7/15/30d)   [Y] 🚫 Ban/Unban   [X] 🏷 Tag   [-] ⚠ Warn   [ZL/ZR] Comments"), "HajinTV v5.1.1");
        }
    }

    // Interactive Rating, Suggestions & Feedback Tab ("Avaliar")
    void renderFeedbackTab(Uint32 now) {
        double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(now) / 260.0);

        if (g_themePreset != 8 && g_themePreset != 9 && g_themePreset != 10) {
            fillRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 116, COL_BG);
        }
        fillRect(renderer_, 0, 74, SCREEN_W, 110, {accent_.r, accent_.g, accent_.b, 14});

        // Header
        text_.draw(text_.title(), tr("Avalie o HajinTV e dê dicas de melhoria", "Rate HajinTV & Share Improvement Tips"),
                   40, 92, COL_TEXT);
        text_.draw(text_.small(),
                   tr("Conte se está gostando, reporte problemas ou sugira novidades para as próximas versões.",
                      "Tell us if you're enjoying it, report bugs, or suggest ideas for upcoming updates."),
                   40, 124, COL_TEXT_MUTED);

        // =========================================================================
        // LEFT COLUMN: Interactive Rating & Suggestions Form (x: 40..720, y: 152..622)
        // =========================================================================
        const int lx = 40, ly = 150, lw = 680, lh = 474;
        fillRoundedRect(renderer_, lx, ly, lw, lh, 14, COL_SURFACE);
        strokeRoundedRect(renderer_, lx, ly, lw, lh, 14, (feedbackPane_ == 0) ? accent_ : COL_BORDER);

        // Row 0: 1..5 Star Rating
        bool r0Focus = (feedbackPane_ == 0 && feedbackRow_ == 0);
        text_.draw(text_.small(),
                   tr("1. Como você avalia o aplicativo?", "1. How do you rate the app?"),
                   lx + 18, ly + 12, r0Focus ? accentBright_ : COL_TEXT_MUTED);

        for (int i = 0; i < 5; ++i) {
            int sx = lx + 16 + i * 66;
            int sy = ly + 34;
            bool filled = (i < feedbackRating_);
            bool isSelectedStar = (r0Focus && i == feedbackRating_ - 1);
            fillRoundedRect(renderer_, sx, sy, 58, 46, 12,
                            filled ? SDL_Color{56, 44, 16, 255} : COL_PANEL);
            if (isSelectedStar) {
                Uint8 ga = static_cast<Uint8>(30 + pulse * 30);
                fillRoundedRect(renderer_, sx + 1, sy + 1, 56, 44, 11, SDL_Color{COL_GOLD.r, COL_GOLD.g, COL_GOLD.b, ga});
                strokeRoundedRect(renderer_, sx, sy, 58, 46, 12, COL_GOLD);
                strokeRoundedRect(renderer_, sx + 1, sy + 1, 56, 44, 11, COL_GOLD);
            } else {
                strokeRoundedRect(renderer_, sx, sy, 58, 46, 12, filled ? SDL_Color{180, 140, 24, 255} : COL_BORDER);
            }
            text_.draw(text_.heading(), filled ? "★" : "☆", sx + 29, sy + 5,
                       filled ? COL_GOLD : COL_TEXT_DIM, 0, true);
            text_.draw(text_.small(), std::to_string(i + 1), sx + 29, sy + 28,
                       filled ? COL_TEXT : COL_TEXT_DIM, 0, true);
        }

        // Dynamic mood badge next to the 5 stars
        int moodX = lx + 356;
        fillRoundedRect(renderer_, moodX, ly + 34, 306, 46, 12, COL_PANEL);
        strokeRoundedRect(renderer_, moodX, ly + 34, 306, 46, 12, r0Focus ? accentBright_ : COL_BORDER);
        std::string scoreTxt = std::to_string(feedbackRating_) + "/5  •  " + feedbackRatingMood(feedbackRating_);
        text_.draw(text_.body(), scoreTxt, moodX + 14, ly + 46,
                   feedbackRating_ >= 4 ? COL_GOLD : COL_TEXT, 282);

        // Row 1: Feedback Type pills
        bool r1Focus = (feedbackPane_ == 0 && feedbackRow_ == 1);
        text_.draw(text_.small(),
                   tr("2. Qual o motivo do seu retorno?", "2. What kind of feedback is this?"),
                   lx + 18, ly + 94, r1Focus ? accentBright_ : COL_TEXT_MUTED);

        int kx = lx + 16;
        for (int i = 0; i < 4; ++i) {
            bool active = (feedbackKindIdx_ == i);
            int kw = 154;
            int ky = ly + 116;
            SDL_Color bg = active ? accentSoft_ : COL_PANEL;
            SDL_Color bd = active ? (r1Focus ? accentBright_ : accent_) : COL_BORDER;
            fillRoundedRect(renderer_, kx, ky, kw, 38, 19, bg);
            strokeRoundedRect(renderer_, kx, ky, kw, 38, 19, bd);
            if (active && r1Focus) strokeRoundedRect(renderer_, kx + 1, ky + 1, kw - 2, 36, 18, accentBright_);
            text_.draw(text_.small(), feedbackKindLabel(feedbackKindKey(i)),
                       kx + kw / 2, ky + 10, active ? COL_TEXT : COL_TEXT_MUTED, kw - 10, true);
            kx += kw + 10;
        }

        // Row 2: Area of the App pills
        bool r2Focus = (feedbackPane_ == 0 && feedbackRow_ == 2);
        text_.draw(text_.small(),
                   tr("3. Sobre qual parte do app?", "3. Which part of the app?"),
                   lx + 18, ly + 170, r2Focus ? accentBright_ : COL_TEXT_MUTED);

        int ax = lx + 16;
        for (int i = 0; i < 5; ++i) {
            bool active = (feedbackAreaIdx_ == i);
            int aw = 122;
            int ay = ly + 194;
            fillRoundedRect(renderer_, ax, ay, aw, 36, 18, active ? accentSoft_ : COL_PANEL);
            strokeRoundedRect(renderer_, ax, ay, aw, 36, 18,
                              active ? (r2Focus ? accentBright_ : accent_) : COL_BORDER);
            if (active && r2Focus) strokeRoundedRect(renderer_, ax + 1, ay + 1, aw - 2, 34, 17, accentBright_);
            text_.draw(text_.small(), feedbackAreaLabel(i),
                       ax + aw / 2, ay + 9, active ? COL_TEXT : COL_TEXT_MUTED, aw - 10, true);
            ax += aw + 9;
        }

        // Row 3: Comment / Improvement tip input box
        bool r3Focus = (feedbackPane_ == 0 && feedbackRow_ == 3);
        text_.draw(text_.small(),
                   tr("4. Escreva sua dica de melhoria ou comentário ([A] abrir teclado):",
                      "4. Write your improvement tip or comment ([A] open keyboard):"),
                   lx + 18, ly + 244, r3Focus ? accentBright_ : COL_TEXT_MUTED);

        int mx = lx + 16, my = ly + 266, mw = lw - 32, mh = 114;
        fillRoundedRect(renderer_, mx, my, mw, mh, 12, COL_CARD);
        strokeRoundedRect(renderer_, mx, my, mw, mh, 12, r3Focus ? accentBright_ : COL_BORDER);
        if (r3Focus) strokeRoundedRect(renderer_, mx + 1, my + 1, mw - 2, mh - 2, 11, accent_);

        if (feedbackDraftMessage_.empty()) {
            drawWrappedLines(text_.body(),
                             tr("Toque aqui ou pressione [A] para escrever sua opinião, ideia de novo recurso ou melhoria para o HajinTV...",
                                "Tap here or press [A] to write your opinion, feature idea, or improvement tip for HajinTV..."),
                             mx + 16, my + 18, mw - 32, 24, 3, COL_TEXT_DIM);
        } else {
            drawWrappedLines(text_.body(), feedbackDraftMessage_,
                             mx + 16, my + 14, mw - 32, 24, 4, COL_TEXT);
        }
        std::string charCnt = std::to_string(feedbackDraftMessage_.size()) + "/360";
        int ccw = text_.measureWidth(text_.small(), charCnt);
        text_.draw(text_.small(), charCnt, mx + mw - ccw - 12, my + mh - 22, COL_TEXT_DIM);

        // Row 4: Primary Submit button + Clear button (sleek pill buttons!)
        bool r4Focus = (feedbackPane_ == 0 && feedbackRow_ == 4);
        int by = ly + 400;
        bool subSel = (r4Focus && feedbackBtnIdx_ == 0);
        fillRoundedRect(renderer_, lx + 16, by, 300, 52, 24, subSel ? accent_ : accentSoft_);
        if (subSel) {
            Uint8 ga = static_cast<Uint8>(26 + pulse * 30);
            fillRoundedRect(renderer_, lx + 17, by + 1, 298, 50, 23, SDL_Color{255, 255, 255, ga});
            strokeRoundedRect(renderer_, lx + 16, by, 300, 52, 24, COL_TEXT);
        } else {
            strokeRoundedRect(renderer_, lx + 16, by, 300, 52, 24, accentBright_);
        }
        text_.draw(text_.heading(), tr("✓ Enviar Avaliação", "✓ Submit Feedback"),
                   lx + 166, by + 13, subSel ? COL_WHITE : COL_TEXT, 0, true);

        bool clrSel = (r4Focus && feedbackBtnIdx_ == 1);
        fillRoundedRect(renderer_, lx + 332, by, 144, 52, 24, clrSel ? SDL_Color{76, 30, 42, 255} : COL_PANEL);
        strokeRoundedRect(renderer_, lx + 332, by, 144, 52, 24, clrSel ? COL_LIVE_RED : COL_BORDER);
        text_.draw(text_.body(), tr("Limpar", "Clear"), lx + 404, by + 15,
                   clrSel ? COL_TEXT : COL_TEXT_MUTED, 0, true);

        // Storage hint right of buttons
        text_.draw(text_.small(),
                   hajin::isHttpUrl(config_.feedbackWebhookUrl)
                       ? tr("SD + Webhook ativo", "SD + Webhook active")
                       : tr("Salvo em feedback.tsv", "Saved to feedback.tsv"),
                   lx + 492, by + 17,
                   hajin::isHttpUrl(config_.feedbackWebhookUrl) ? COL_GREEN : COL_TEXT_DIM, 174);

        // =========================================================================
        // RIGHT COLUMN: Satisfaction Summary & Saved Reviews (x: 744..1240)
        // =========================================================================
        const int rx = 744, rw = 496;

        // Summary card (y: 150..254)
        fillRoundedRect(renderer_, rx, 150, rw, 104, 14, COL_SURFACE);
        strokeRoundedRect(renderer_, rx, 150, rw, 104, 14, COL_BORDER);

        double avgRating = 0.0;
        if (!feedbacks_.empty()) {
            int sum = 0;
            for (const auto& fb : feedbacks_) sum += std::clamp(fb.rating, 1, 5);
            avgRating = static_cast<double>(sum) / static_cast<double>(feedbacks_.size());
        }
        char avgBuf[16];
        std::snprintf(avgBuf, sizeof(avgBuf), feedbacks_.empty() ? "--" : "%.1f", avgRating);
        text_.draw(text_.hero(), avgBuf, rx + 20, 166, COL_GOLD);
        text_.draw(text_.heading(), "★", rx + 24 + text_.measureWidth(text_.hero(), avgBuf), 174, COL_GOLD);

        std::string revCnt = std::to_string(feedbacks_.size()) +
                             (feedbacks_.size() == 1 ? tr(" avaliação enviada", " review submitted")
                                                     : tr(" avaliações enviadas", " reviews submitted"));
        text_.draw(text_.body(), revCnt, rx + 126, 168, COL_TEXT);
        text_.draw(text_.small(),
                   tr("Suas respostas e dicas ficam registradas aqui.",
                      "Your answers and improvement tips are saved here."),
                   rx + 126, 194, COL_TEXT_MUTED, 340);

        // Optional Webhook pill button (top right of summary card)
        bool whActive = hajin::isHttpUrl(config_.feedbackWebhookUrl);
        fillRoundedRect(renderer_, rx + rw - 180, 158, 164, 30, 15, whActive ? SDL_Color{18, 56, 38, 255} : COL_PANEL);
        strokeRoundedRect(renderer_, rx + rw - 180, 158, 164, 30, 15, whActive ? COL_GREEN : COL_BORDER);
        text_.draw(text_.small(),
                   whActive ? tr("● Webhook OK [-]", "● Webhook ON [-]")
                            : tr("Webhook [-] (opc.)", "Webhook [-] (opt.)"),
                   rx + rw - 98, 164, whActive ? COL_GREEN : COL_TEXT_MUTED, 154, true);

        // Satisfaction bar at bottom of summary card
        fillRoundedRect(renderer_, rx + 20, 232, rw - 40, 6, 3, COL_PANEL);
        if (!feedbacks_.empty()) {
            int barW = static_cast<int>((rw - 40) * std::clamp(avgRating / 5.0, 0.0, 1.0));
            fillRoundedRect(renderer_, rx + 20, 232, barW, 6, 3, COL_GOLD);
        }

        // Saved Reviews list header
        text_.draw(text_.heading(),
                   tr("Avaliações e Dicas Enviadas", "Submitted Reviews & Tips"),
                   rx, 268, (feedbackPane_ == 1) ? accentBright_ : COL_TEXT);

        if (feedbacks_.empty()) {
            fillRoundedRect(renderer_, rx, 302, rw, 150, 14, COL_SURFACE);
            strokeRoundedRect(renderer_, rx, 302, rw, 150, 14, COL_BORDER);
            text_.draw(text_.body(),
                       tr("Nenhuma avaliação enviada ainda!", "No feedback submitted yet!"),
                       rx + rw / 2, 348, COL_TEXT, 0, true);
            text_.draw(text_.small(),
                       tr("Escolha de 1 a 5 estrelas ao lado, escreva sua dica e clique em Enviar.",
                          "Pick 1 to 5 stars on the left, write your tip, and press Submit."),
                       rx + rw / 2, 384, COL_TEXT_MUTED, rw - 36, true);
        } else {
            constexpr int maxVisible = 3;
            for (int i = 0; i < maxVisible; ++i) {
                int idx = feedbackScroll_ + i;
                if (idx >= static_cast<int>(feedbacks_.size())) break;
                const auto& fb = feedbacks_[idx];
                bool sel = (feedbackPane_ == 1 && idx == feedbackSelectedIdx_);
                int cy = 302 + i * 116;

                fillRoundedRect(renderer_, rx, cy, rw, 104, 12, sel ? COL_CARD_FOCUS : COL_CARD);
                strokeRoundedRect(renderer_, rx, cy, rw, 104, 12, sel ? accentBright_ : COL_BORDER);

                // Stars + kind badge + area badge + date
                std::string stars;
                for (int s = 0; s < 5; ++s) stars += (s < fb.rating) ? "★" : "☆";
                text_.draw(text_.body(), stars, rx + 14, cy + 10, COL_GOLD);

                int bx = rx + 122;
                SDL_Color kindBg = (fb.kind == "bug") ? SDL_Color{120, 32, 40, 255}
                                   : (fb.kind == "good") ? SDL_Color{20, 92, 54, 255}
                                                         : accentSoft_;
                drawBadge(renderer_, text_, feedbackKindLabel(fb.kind), bx, cy + 10, kindBg, COL_TEXT, bx);
                drawBadge(renderer_, text_, fb.area, bx, cy + 10, COL_PANEL, COL_TEXT_MUTED, bx);

                std::string dt = formatShortDate(fb.createdAt);
                int dw = text_.measureWidth(text_.small(), dt);
                text_.draw(text_.small(), dt, rx + rw - 14 - dw, cy + 13, COL_TEXT_DIM);

                // Comment text (2 wrapped lines)
                drawWrappedLines(text_.small(), fb.message, rx + 14, cy + 44, rw - 28, 22, 2,
                                 sel ? COL_TEXT : COL_TEXT_MUTED);
            }

            if (feedbacks_.size() > 3) {
                std::string pg = std::to_string(feedbackSelectedIdx_ + 1) + " / " + std::to_string(feedbacks_.size());
                int pw = text_.measureWidth(text_.small(), pg);
                text_.draw(text_.small(), pg, rx + rw - pw, 650, COL_TEXT_DIM);
            }
        }

        renderFooter(
            tr("[Setas] Navegar   [A] Escolher / Digitar / Enviar   [ZL/ZR] Alternar Lista   [Y] Apagar item   [-] Webhook   [L/R] Abas",
               "[D-Pad] Navigate   [A] Pick / Type / Submit   [ZL/ZR] Switch List   [Y] Delete item   [-] Webhook   [L/R] Tabs"),
            "HajinTV v5.1.1");
    }

    // SaimoTV-inspired Global Search Tab ("Buscar"): clean pill input, Buscas recentes + Limpar, unified results grid!
    void renderSearchTab(Uint32 now) {
        double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(now) / 260.0);

        // Subtle ambient cinema backdrop glow matching SaimoTV Buscar screenshot
        if (g_themePreset != 8 && g_themePreset != 9 && g_themePreset != 10) {
            fillRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 116, COL_BG);
        }
        fillRect(renderer_, 0, 74, SCREEN_W, 140, {accent_.r, accent_.g, accent_.b, 14});

        // 1. Centered "Buscar" title + large glowing pill search bar (x: 240..1040)
        text_.draw(text_.title(), tr("Buscar", "Search"), 240, 96, COL_TEXT);

        int bx = 240, by = 136, bw = 800, bh = 48;
        bool barFocused = (searchFocusZone_ == 0);
        if (g_themePreset == 0) {
            drawNeuInsetBox(renderer_, bx, by, bw, bh, 24, COL_PANEL);
        } else {
            fillRoundedRect(renderer_, bx, by, bw, bh, 24, COL_CARD);
        }
        if (barFocused) {
            Uint8 glowA = static_cast<Uint8>(20 + pulse * 24);
            fillRoundedRect(renderer_, bx + 1, by + 1, bw - 2, bh - 2, 23,
                            SDL_Color{accent_.r, accent_.g, accent_.b, glowA});
            strokeRoundedRect(renderer_, bx, by, bw, bh, 24, accentBright_);
            strokeRoundedRect(renderer_, bx + 1, by + 1, bw - 2, bh - 2, 23, accent_);
        } else {
            strokeRoundedRect(renderer_, bx, by, bw, bh, 24, COL_BORDER);
        }

        // Magnifying glass icon inside left of bar
        drawSearchIcon(renderer_, bx + 26, by + 22, 7, barFocused ? accentBright_ : COL_TEXT_MUTED);

        if (globalSearchQuery_.empty()) {
            text_.draw(text_.body(),
                       tr("Filmes, séries, animes, doramas e canais",
                          "Movies, series, anime, dramas and channels"),
                       bx + 50, by + 13, COL_TEXT_DIM, bw - 190);
            std::string typeHint = tr("[A] Digitar", "[A] Type");
            int tw = text_.measureWidth(text_.small(), typeHint);
            fillRoundedRect(renderer_, bx + bw - tw - 26, by + 11, tw + 16, 26, 13,
                            barFocused ? accentSoft_ : COL_SURFACE);
            strokeRoundedRect(renderer_, bx + bw - tw - 26, by + 11, tw + 16, 26, 13,
                              barFocused ? accentBright_ : COL_BORDER);
            text_.draw(text_.small(), typeHint, bx + bw - tw - 18, by + 15,
                       barFocused ? COL_TEXT : COL_TEXT_MUTED);
        } else {
            text_.draw(text_.body(), globalSearchQuery_, bx + 50, by + 13, COL_TEXT, bw - 165);
            // Clear pill inside right side of bar
            std::string clrTxt = tr("× Limpar [Y]", "× Clear [Y]");
            int cw = text_.measureWidth(text_.small(), clrTxt);
            fillRoundedRect(renderer_, bx + bw - cw - 24, by + 11, cw + 14, 26, 13, {48, 26, 36, 255});
            strokeRoundedRect(renderer_, bx + bw - cw - 24, by + 11, cw + 14, 26, 13, {239, 68, 68, 190});
            text_.draw(text_.small(), clrTxt, bx + bw - cw - 17, by + 15, {252, 165, 165, 255});
        }

        // 2. "Buscas recentes" section right below the search bar (identical to screenshot!)
        text_.draw(text_.small(), tr("Buscas recentes", "Recent searches"), 240, 198, COL_TEXT_MUTED);

        if (recentSearches_.empty()) {
            text_.draw(text_.small(),
                       tr("Nenhuma busca recente — pressione [A] ou [X] para pesquisar em todo o app.",
                          "No recent searches yet — press [A] or [X] to search across the entire app."),
                       240, 226, COL_TEXT_DIM, 800);
        } else {
            int cx = 240;
            int cy = 222;
            int shown = visibleRecentChipsCount();
            for (int i = 0; i < shown; ++i) {
                bool sel = (searchFocusZone_ == 1 && searchRecentIdx_ == i);
                int cw = std::clamp(text_.measureWidth(text_.small(), recentSearches_[i]) + 28, 64, 170);
                fillRoundedRect(renderer_, cx, cy, cw, 32, 16, sel ? accentSoft_ : COL_CARD);
                strokeRoundedRect(renderer_, cx, cy, cw, 32, 16, sel ? accentBright_ : COL_BORDER);
                text_.draw(text_.small(), recentSearches_[i], cx + 14, cy + 7,
                           sel ? COL_TEXT : COL_TEXT_MUTED, cw - 24);
                cx += cw + 10;
            }
            // "Limpar" chip at the end (just like screenshot!)
            bool clrSel = (searchFocusZone_ == 1 && searchRecentIdx_ >= shown);
            std::string clrLabel = tr("Limpar", "Clear");
            int clrw = text_.measureWidth(text_.small(), clrLabel) + 28;
            fillRoundedRect(renderer_, cx, cy, clrw, 32, 16, clrSel ? COL_LIVE_RED : COL_PANEL);
            strokeRoundedRect(renderer_, cx, cy, clrw, 32, 16, clrSel ? COL_LIVE_RED : COL_BORDER);
            text_.draw(text_.small(), clrLabel, cx + 14, cy + 7,
                       clrSel ? COL_WHITE : COL_TEXT_MUTED);
        }

        // 3. Quick Discovery Chips when empty ("★ Melhores Séries", "2026", "Terror", "Comédia", "Desenho", "Animes")
        if (globalSearchQuery_.empty()) {
            text_.draw(text_.small(), tr("Explorar por Ranking & Temas", "Browse by Ranking & Themes"), 240, 256, accentBright_);
            const char* discLabels[6] = {
                tr("★ Melhores Séries", "★ Top Series"),
                "2026",
                tr("Terror", "Horror"),
                tr("Comédia", "Comedy"),
                tr("Desenho", "Cartoons"),
                "Animes"
            };
            int dx = 240, dy = 280;
            for (int i = 0; i < 6; ++i) {
                int dw = text_.measureWidth(text_.small(), discLabels[i]) + 28;
                fillRoundedRect(renderer_, dx, dy, dw, 34, 17, (i == 0) ? accent_ : COL_CARD);
                strokeRoundedRect(renderer_, dx, dy, dw, 34, 17, (i == 0) ? accentBright_ : COL_BORDER);
                text_.draw(text_.small(), discLabels[i], dx + dw / 2, dy + 8,
                           (i == 0) ? COL_WHITE : COL_TEXT, 0, true);
                dx += dw + 10;
            }
        }

        // 4. Unified Search Results (shown when user has searched for something!)
        if (!globalSearchQuery_.empty()) {
            fillRect(renderer_, 40, 264, SCREEN_W - 80, 1, COL_BORDER);

            // Filter pills: Tudo | Filmes | Séries | Canais | Eventos | ★ Melhores Séries
            const char* filterNames[6] = {
                tr("Tudo", "All"),
                tr("Filmes", "Movies"),
                tr("Séries", "Series"),
                tr("Canais", "Channels"),
                tr("Eventos", "Events"),
                tr("★ Melhores Séries", "★ Top Series")
            };
            int fx = 40, fy = 274;
            for (int i = 0; i < 6; ++i) {
                bool active = (searchFilter_ == i);
                std::string lbl = std::string(filterNames[i]) + " (" + std::to_string(searchCounts_[i]) + ")";
                int fw = text_.measureWidth(text_.small(), lbl) + 24;
                fillRoundedRect(renderer_, fx, fy, fw, 32, 16, active ? (i == 5 ? COL_GOLD : accent_) : COL_CARD);
                strokeRoundedRect(renderer_, fx, fy, fw, 32, 16, active ? accentBright_ : COL_BORDER);
                text_.draw(text_.small(), lbl, fx + 12, fy + 7,
                           active ? COL_WHITE : COL_TEXT_MUTED);
                fx += fw + 8;
            }

            std::string filterHint = tr("[ZL/ZR] Filtrar categoria", "[ZL/ZR] Filter category");
            int fhw = text_.measureWidth(text_.small(), filterHint);
            text_.draw(text_.small(), filterHint, SCREEN_W - 40 - fhw, fy + 7, COL_TEXT_DIM);

            if (searchFilteredResults_.empty()) {
                fillRoundedRect(renderer_, 240, 360, 800, 140, 20, COL_SURFACE);
                strokeRoundedRect(renderer_, 240, 360, 800, 140, 20, COL_BORDER);
                text_.draw(text_.heading(),
                           tr("Nenhum resultado encontrado", "No results found"),
                           640, 396, COL_TEXT, 0, true);
                text_.draw(text_.small(),
                           tr("Tente outro termo ou mude o filtro com [ZL/ZR].",
                              "Try another keyword or switch filters with [ZL/ZR]."),
                           640, 438, COL_TEXT_MUTED, 0, true);
            } else {
                constexpr int cols = 5;
                constexpr int visRows = 2;
                constexpr int cardW = 228;
                constexpr int cardH = 162;
                constexpr int gapX = 15;
                constexpr int gapY = 14;
                int total = static_cast<int>(searchFilteredResults_.size());
                int64_t nowUnix = static_cast<int64_t>(std::time(nullptr));
                Uint32 focusElapsed = now - searchFocusTick_;

                for (int r = 0; r < visRows; ++r) {
                    for (int c = 0; c < cols; ++c) {
                        int idx = (searchScrollRow_ + r) * cols + c;
                        if (idx >= total) break;

                        const auto& item = searchFilteredResults_[idx];
                        bool sel = (searchFocusZone_ == 2 && idx == searchSelectedIdx_);
                        int lift = sel ? static_cast<int>(std::round(easeOutCubic(std::min(1.0, focusElapsed / 140.0)) * 5.0)) : 0;
                        int x = 40 + c * (cardW + gapX);
                        int y = 318 + r * (cardH + gapY) - lift;

                        SDL_Color kindCol = accent_;
                        std::string badgeTxt;
                        std::string titleTxt;
                        std::string sub1Txt;
                        std::string sub2Txt;
                        bool isFav = false;
                        double progRatio = 0.0;
                        bool isWatched = false;

                        if (item.kind == SearchResultKind::Movie && item.index < channels_.size()) {
                            const auto& ch = channels_[item.index];
                            kindCol = {20, 184, 166, 255}; // Teal
                            badgeTxt = tr("FILME", "MOVIE");
                            titleTxt = ch.title;
                            sub1Txt = ch.group;
                            isFav = ch.isFavorite;
                            if (const auto* h = findHistoryByUrl(ch.url)) {
                                if (h->completed) isWatched = true;
                                else if (h->durationSec > 10.0) progRatio = std::clamp(h->positionSec / h->durationSec, 0.0, 1.0);
                            }
                            sub2Txt = isWatched ? tr("✓ Assistido", "✓ Watched")
                                                : (progRatio > 0.02 ? tr("▶ Continuar assistindo", "▶ Continue watching")
                                                                    : tr("▶ Assistir agora", "▶ Watch now"));
                        } else if (item.kind == SearchResultKind::Series && item.index < allSeries_.size()) {
                            const auto& sg = allSeries_[item.index];
                            kindCol = {99, 102, 241, 255}; // Indigo
                            std::string ng = hajin::normalizeSearch(sg.group);
                            if (ng.find("anime") != std::string::npos) badgeTxt = "ANIME";
                            else if (ng.find("dorama") != std::string::npos) badgeTxt = "DORAMA";
                            else if (ng.find("novela") != std::string::npos) badgeTxt = "NOVELA";
                            else badgeTxt = tr("SÉRIE", "SERIES");
                            titleTxt = sg.name;
                            sub1Txt = sg.group;
                            isFav = isSeriesFavorite(sg);
                            int epCnt = sg.episodesLoaded ? static_cast<int>(sg.episodeIndices.size()) : sg.remoteEpisodeCount;
                            char rBuf[32];
                            std::snprintf(rBuf, sizeof(rBuf), "★ %.1f", computeItemRating(true, item.index));
                            if (searchFilter_ == 5) {
                                badgeTxt = "#" + std::to_string(idx + 1) + "  " + rBuf;
                                kindCol = (idx == 0) ? COL_GOLD : accent_;
                            }
                            sub2Txt = std::string(rBuf) + "  •  " +
                                      ((epCnt > 0) ? (std::to_string(epCnt) + tr(" eps", " eps")) : tr("Ver episódios", "View episodes"));
                        } else if (item.kind == SearchResultKind::Channel && item.index < channels_.size()) {
                            const auto& ch = channels_[item.index];
                            kindCol = {239, 68, 68, 255}; // Live Red
                            badgeTxt = tr("● AO VIVO", "● LIVE");
                            titleTxt = ch.title;
                            isFav = ch.isFavorite;
                            const auto* prog = getCurrentEpgProgramForChannel(item.index, nowUnix);
                            if (prog) {
                                sub1Txt = prog->title;
                                if (prog->endUnix > prog->startUnix) {
                                    progRatio = std::clamp(
                                        static_cast<double>(nowUnix - prog->startUnix) /
                                            static_cast<double>(prog->endUnix - prog->startUnix),
                                        0.0, 1.0);
                                }
                            } else {
                                sub1Txt = ch.group;
                            }
                            sub2Txt = tr("Ir para Ao Vivo", "Open Live TV");
                        } else if (item.kind == SearchResultKind::Event && item.index < allEvents_.size()) {
                            const auto& ev = allEvents_[item.index];
                            bool evLive = (nowUnix >= ev.startUnix && nowUnix < ev.endUnix);
                            kindCol = evLive ? SDL_Color{239, 68, 68, 255} : SDL_Color{245, 158, 11, 255};
                            badgeTxt = evLive ? tr("● AO VIVO", "● LIVE") : formatClockHHMM(ev.startUnix);
                            titleTxt = ev.title;
                            sub1Txt = ev.league.empty() ? tr("Evento esportivo", "Sports event") : ev.league;
                            sub2Txt = std::string("TV: ") + ev.channelName;
                        }

                        // Rounded Card shadow + body
                        if (sel) {
                            fillRoundedRect(renderer_, x + 4, y + 6, cardW, cardH, 16, SDL_Color{0, 0, 0, 95});
                        }
                        fillRoundedRect(renderer_, x, y, cardW, cardH, 16, sel ? COL_CARD_FOCUS : COL_CARD);
                        // Top rounded colored accent pill
                        fillRoundedRect(renderer_, x + 14, y + 4, cardW - 28, 4, 2, kindCol);
                        if (sel) {
                            Uint8 ga = static_cast<Uint8>(20 + pulse * 24);
                            fillRoundedRect(renderer_, x + 1, y + 1, cardW - 2, cardH - 2, 15,
                                            SDL_Color{accent_.r, accent_.g, accent_.b, ga});
                            strokeRoundedRect(renderer_, x, y, cardW, cardH, 16, accentBright_);
                            strokeRoundedRect(renderer_, x + 1, y + 1, cardW - 2, cardH - 2, 15, accent_);
                        } else {
                            strokeRoundedRect(renderer_, x, y, cardW, cardH, 16, COL_BORDER);
                        }

                        // Badge + optional favorite star
                        int bxOut = 0;
                        drawBadge(renderer_, text_, badgeTxt, x + 12, y + 14, kindCol, COL_WHITE, bxOut);
                        if (isFav) {
                            text_.draw(text_.small(), "★", x + cardW - 24, y + 14, COL_GOLD);
                        }

                        // Title (up to 2 crisp lines if long)
                        text_.draw(text_.body(), titleTxt, x + 12, y + 48, COL_TEXT, cardW - 24);
                        text_.draw(text_.small(), sub1Txt, x + 12, y + 80, COL_TEXT_MUTED, cardW - 24);
                        text_.draw(text_.small(), sub2Txt, x + 12, y + 124,
                                   sel ? accentBright_ : COL_TEXT_DIM, cardW - 24);

                        // Optional rounded progress bar (watch history or live EPG)
                        if (progRatio > 0.01) {
                            fillRoundedRect(renderer_, x + 12, y + cardH - 12, cardW - 24, 4, 2, COL_PANEL);
                            int pwFill = std::max(4, static_cast<int>((cardW - 24) * progRatio));
                            fillRoundedRect(renderer_, x + 12, y + cardH - 12, pwFill, 4, 2, kindCol);
                        }
                    }
                }

                // Vertical scroll counter on bottom right above footer
                int totalRows = (total + cols - 1) / cols;
                if (totalRows > visRows) {
                    std::string pg = std::to_string(searchSelectedIdx_ + 1) + " / " + std::to_string(total);
                    int pw = text_.measureWidth(text_.small(), pg);
                    text_.draw(text_.small(), pg, SCREEN_W - 40 - pw, 660, COL_TEXT_DIM);
                }
            }
        }

        renderFooter(
            tr("[A] Digitar / Abrir   [X] Teclado   [Y] Favorito / Limpar   [ZL/ZR] Filtrar   [L/R] Abas",
               "[A] Type / Open   [X] Keyboard   [Y] Favorite / Clear   [ZL/ZR] Filter   [L/R] Tabs"),
            "HajinTV v5.1.1");
    }

    // SaimoTV-inspired Sports Events Tab ("Eventos"): Hero match header + Ao vivo agora | Hoje mais tarde | Amanhã!
    void renderEventsTab(Uint32 now) {
        double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(now) / 240.0);

        // 1. Top Focused Event Hero Header (y: 72..184)
        fillRect(renderer_, 0, 72, SCREEN_W, 112, COL_SURFACE);
        fillCircle(renderer_, SCREEN_W - 220, 128, 140, SDL_Color{accent_.r, accent_.g, accent_.b, 22});
        fillRect(renderer_, 0, 183, SCREEN_W, 1, COL_BORDER);

        const hajin::LiveSportEvent* focusedEv = nullptr;
        bool focusedIsLive = (eventsRow_ == 0);
        const auto& curB = eventsBucket(eventsRow_);
        if (!curB.empty() && eventsCursor_[eventsRow_] < static_cast<int>(curB.size())) {
            focusedEv = &allEvents_[curB[eventsCursor_[eventsRow_]]];
        }

        if (focusedEv) {
            int bx = 28;
            drawBadge(renderer_, text_, focusedEv->league, bx, 90, COL_PANEL, COL_TEXT_MUTED, bx);
            if (focusedIsLive) {
                drawBadge(renderer_, text_, tr("● AO VIVO", "● LIVE"), bx, 90, COL_LIVE_RED, COL_TEXT, bx);
            } else {
                std::string tmLbl = (eventsRow_ == 2 ? std::string(tr("amanhã ", "tomorrow ")) : std::string("")) +
                                    formatClockHHMM(focusedEv->startUnix);
                drawBadge(renderer_, text_, tmLbl, bx, 90, accentSoft_, accentBright_, bx);
            }
            drawBadge(renderer_, text_, focusedEv->channelName, bx, 90, COL_PANEL, COL_TEXT, bx);

            text_.draw(text_.hero(), focusedEv->title, 28, 122, COL_TEXT, 940);

            // Right CTA rounded pill indicator
            fillRoundedRect(renderer_, SCREEN_W - 252, 114, 224, 44, 22, focusedIsLive ? COL_LIVE_RED : accent_);
            drawPlayIcon(renderer_, SCREEN_W - 226, 136, 15, COL_WHITE);
            text_.draw(text_.body(), tr("Assistir no Canal", "Watch on Channel"),
                       SCREEN_W - 204, 125, COL_WHITE);
        } else {
            text_.draw(text_.hero(), tr("Eventos ao Vivo", "Live Events"), 28, 102, COL_TEXT);
            text_.draw(text_.small(),
                       tr("Jogos e transmissões esportivas em tempo real dos canais configurados.",
                          "Live sports matches and upcoming schedules from your configured channels."),
                       28, 146, COL_TEXT_MUTED);
        }

        if (eventsLive_.empty() && eventsToday_.empty() && eventsTomorrow_.empty()) {
            fillRoundedRect(renderer_, 28, 212, SCREEN_W - 56, 430, 20, COL_SURFACE);
            strokeRoundedRect(renderer_, 28, 212, SCREEN_W - 56, 430, 20, COL_BORDER);
            text_.draw(text_.heading(),
                       tr("Nenhum evento esportivo encontrado no guia EPG agora",
                          "No sports events found in the EPG guide right now"),
                       SCREEN_W / 2, 390, COL_TEXT_MUTED, 0, true);
            text_.draw(text_.small(),
                       tr("Adicione seu link de Canais em Configurar Listas ou verifique a data/hora do console.",
                          "Add your Channels URL in Manage Sources or check your console date/time."),
                       SCREEN_W / 2, 428, COL_TEXT_DIM, 0, true);
            renderFooter(tr("[L/R] Abas   [X] Pesquisar   [+] Sair", "[L/R] Tabs   [X] Search   [+] Exit"),
                         "HajinTV v5.1.1");
            return;
        }

        // 2. Three Horizontal Rows: "Ao vivo agora" | "Hoje mais tarde" | "Amanhã"
        const char* rowTitles[3] = {
            tr("Ao vivo agora", "Live now"),
            tr("Hoje mais tarde", "Later today"),
            tr("Amanhã", "Tomorrow")
        };
        const int rowYs[3] = {216, 374, 532};

        auto initialsOf = [](const std::string& s) -> std::string {
            std::string res;
            bool takeNext = true;
            for (unsigned char c : s) {
                if (std::isalnum(c)) {
                    if (takeNext && res.size() < 3) {
                        res.push_back(static_cast<char>(std::toupper(c)));
                        takeNext = false;
                    }
                } else {
                    takeNext = true;
                }
            }
            if (res.empty() && !s.empty()) res = s.substr(0, std::min<size_t>(2, s.size()));
            return res;
        };

        for (int r = 0; r < 3; ++r) {
            const auto& bucket = eventsBucket(r);
            int headerY = rowYs[r] - 24;
            text_.draw(text_.body(), rowTitles[r], 28, headerY,
                       (eventsRow_ == r) ? COL_TEXT : COL_TEXT_MUTED);

            if (bucket.empty()) {
                text_.draw(text_.small(), tr("Sem eventos neste período", "No events in this period"),
                           28, rowYs[r] + 36, COL_TEXT_DIM);
                continue;
            }

            constexpr int visCards = 4;
            int cnt = static_cast<int>(bucket.size());
            if (cnt > visCards) {
                std::string pg = std::to_string(eventsCursor_[r] + 1) + " / " + std::to_string(cnt);
                int pw = text_.measureWidth(text_.small(), pg);
                text_.draw(text_.small(), pg, SCREEN_W - 28 - pw, headerY + 2, COL_TEXT_DIM);
            }

            for (int i = 0; i < visCards; ++i) {
                int idx = eventsScroll_[r] + i;
                if (idx >= cnt) break;

                const auto& ev = allEvents_[bucket[idx]];
                bool sel = (eventsRow_ == r && eventsCursor_[r] == idx);
                bool isLiveRow = (r == 0);

                int cx = 28 + i * 308;
                int cy = rowYs[r] - (sel ? 5 : 0);
                int cw = 296;
                int chH = 122;

                SDL_Color borderCol = isLiveRow
                                          ? SDL_Color{170, 52, 62, 220}
                                          : COL_BORDER;
                if (sel) {
                    SDL_Color gCol = isLiveRow ? COL_LIVE_RED : accent_;
                    Uint8 glowA = static_cast<Uint8>(65 + pulse * 75);
                    strokeRoundedRect(renderer_, cx - 3, cy - 3, cw + 6, chH + 6, 19,
                                      SDL_Color{gCol.r, gCol.g, gCol.b, glowA});
                    borderCol = isLiveRow ? COL_LIVE_RED : accentBright_;
                }

                fillRoundedRect(renderer_, cx, cy, cw, chH, 16, sel ? COL_CARD_FOCUS : COL_CARD);
                strokeRoundedRect(renderer_, cx, cy, cw, chH, 16, borderCol);

                // Top-left league + top-right LIVE / Time badge
                text_.draw(text_.small(), ev.league, cx + 12, cy + 8, COL_TEXT_MUTED, cw - 116);
                if (isLiveRow) {
                    int bxx = cx + cw - 86;
                    drawBadge(renderer_, text_, tr("● AO VIVO", "● LIVE"), bxx, cy + 6, COL_LIVE_RED, COL_WHITE, bxx);
                } else {
                    std::string tStr = (r == 2 ? std::string(tr("am ", "tm ")) : std::string("")) +
                                       formatClockHHMM(ev.startUnix);
                    int tw = text_.measureWidth(text_.small(), tStr) + 14;
                    int bxx = cx + cw - tw - 8;
                    drawBadge(renderer_, text_, tStr, bxx, cy + 6, COL_PANEL, COL_TEXT, bxx);
                }

                // Middle matchup area: Team A badge  x  Team B badge (just like screenshot #1!)
                if (!ev.teamA.empty() && !ev.teamB.empty()) {
                    // Team A emblem + name
                    fillCircle(renderer_, cx + 68, cy + 54, 16, accentSoft_);
                    strokeCircle(renderer_, cx + 68, cy + 54, 16, 1, accentBright_);
                    text_.draw(text_.small(), initialsOf(ev.teamA), cx + 68, cy + 45, COL_TEXT, 0, true);
                    text_.draw(text_.small(), ev.teamA, cx + 68, cy + 74, COL_TEXT, 118, true);

                    // Center "x"
                    text_.draw(text_.heading(), "x", cx + cw / 2, cy + 44,
                               isLiveRow ? COL_LIVE_RED : accentBright_, 0, true);

                    // Team B emblem + name
                    fillCircle(renderer_, cx + cw - 68, cy + 54, 16, COL_PANEL);
                    strokeCircle(renderer_, cx + cw - 68, cy + 54, 16, 1, COL_BORDER);
                    text_.draw(text_.small(), initialsOf(ev.teamB), cx + cw - 68, cy + 45, COL_TEXT, 0, true);
                    text_.draw(text_.small(), ev.teamB, cx + cw - 68, cy + 74, COL_TEXT, 118, true);
                } else {
                    text_.draw(text_.body(), ev.title, cx + cw / 2, cy + 50, COL_TEXT, cw - 24, true);
                }

                // Bottom rounded channel footer pill (e.g. "SportyNet", "ESPN", "CazéTV")
                fillRoundedRect(renderer_, cx + 8, cy + chH - 27, cw - 16, 22, 11, COL_PANEL);
                fillCircle(renderer_, cx + 20, cy + chH - 16, 3, isLiveRow ? COL_LIVE_RED : accent_);
                text_.draw(text_.small(), ev.channelName, cx + 30, cy + chH - 24,
                           sel ? COL_TEXT : COL_TEXT_MUTED, cw - 42);
            }
        }

        renderFooter(tr("[Setas] Escolher jogo   [A] Ir direto pro Canal Ao Vivo   [X] Buscar   [L/R] Abas   [+] Sair",
                        "[D-Pad] Select match   [A] Jump straight to Live Channel   [X] Search   [L/R] Tabs   [+] Exit"),
                     "HajinTV v5.1.1");
    }

    // =========================================================================
    // 8 EXACT COPIED FULL-SCREEN UI LAYOUT RENDERERS (Vision Pro, Spatial Cinema,
    // ColorSplit 4-Cols, Horizon Expedition, Anime Slash Blades, Pastel Accordion,
    // Poster Magazine Stack & Cinema Glow 3D!)
    // =========================================================================
    void renderCustomCatalogLayout(Uint32 now) {
        ensureLayoutAssetsLoaded();
        const auto& pool = catalogSubItems_.empty() ? catalogTrending_ : catalogSubItems_;
        int cnt = static_cast<int>(pool.size());
        double pulse = uiPulse(now, 240.0);
        int lay = std::clamp(config_.uiLayout, 1, NUM_UI_LAYOUTS - 1);

        auto getItemInfo = [&](int slotIdx, std::string& titleOut, std::string& subOut,
                               std::string& urlOut, bool& isSeriesOut, float& ratingOut, int& epOut, std::string& yrOut) {
            if (cnt > 0) {
                const auto& it = pool[(slotIdx % cnt + cnt) % cnt];
                isSeriesOut = it.isSeries;
                ratingOut = computeItemRating(it.isSeries, it.index);
                if (it.isSeries) {
                    const auto& sg = allSeries_[it.index];
                    titleOut = sg.name;
                    subOut = sg.group;
                    urlOut = sg.poster;
                    epOut = sg.episodesLoaded ? static_cast<int>(sg.episodeIndices.size()) : sg.remoteEpisodeCount;
                    yrOut = sg.year.empty() ? "2026" : sg.year;
                } else {
                    const auto& ch = channels_[it.index];
                    titleOut = ch.title;
                    subOut = ch.group;
                    urlOut = ch.logo;
                    epOut = 1;
                    yrOut = hajin::extractYearFromTitle(ch.title);
                    if (yrOut.empty()) yrOut = "2026";
                }
            } else {
                static const char* fallTitles[5] = {"Vinland Saga", "Jujutsu Kaisen", "Bleach TYBW", "One Piece", "Mushoku Tensei"};
                titleOut = fallTitles[(slotIdx % 5 + 5) % 5];
                subOut = "Anime • HD";
                urlOut = "";
                isSeriesOut = true;
                ratingOut = 9.1f - 0.2f * (slotIdx % 4);
                epOut = 24;
                yrOut = "2026";
            }
        };

        auto drawItemPoster = [&](int slotIdx, int x, int y, int w, int h, int rad, bool useBladeFallback) {
            std::string t, s, u, yr; bool isS = true; float rt = 8.8f; int ep = 12;
            getItemInfo(slotIdx, t, s, u, isS, rt, ep, yr);
            int tw = 0, th = 0;
            SDL_Texture* tex = u.empty() && cnt == 0 ? nullptr : posterCache_.getOrRequest((isS ? "s:" : "m:") + t, u, t, isS, tw, th);
            if (tex) {
                drawCoverPoster(renderer_, tex, tw, th, x, y, w, h, false);
            } else if (useBladeFallback && layoutBladeTex_[(slotIdx % 5 + 5) % 5]) {
                SDL_Rect dst{x, y, w, h};
                SDL_RenderCopy(renderer_, layoutBladeTex_[(slotIdx % 5 + 5) % 5], nullptr, &dst);
            } else {
                fillGradientRoundedRect(renderer_, x, y, w, h, rad, UI_LAYOUTS[lay].colA, UI_LAYOUTS[lay].colB);
                text_.draw(text_.small(), t, x + w / 2, y + h / 2 - 8, COL_WHITE, w - 16, true);
            }
        };

        if (lay == 1) {
            // 1. APPLE VISION PRO — ANIMEHUB SPATIAL DESIGN (Image 1!)
            fillGradientRoundedRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 74, 0,
                                    SDL_Color{46, 36, 30, 255}, SDL_Color{22, 18, 18, 255});
            fillCircle(renderer_, 980, 220, 280, SDL_Color{158, 102, 74, 48});
            fillRoundedRect(renderer_, 32, 238, 52, 248, 26, SDL_Color{48, 44, 46, 200});
            strokeRoundedRect(renderer_, 32, 238, 52, 248, 26, SDL_Color{255, 255, 255, 90});
            fillCircle(renderer_, 58, 268, 18, SDL_Color{138, 92, 246, 255});
            const char* railIcons[5] = {"⌂", "♡", "↓", "●", "⚙"};
            for (int r = 0; r < 5; ++r) {
                text_.draw(text_.small(), railIcons[r], 58, 260 + r * 44, r == 0 ? COL_WHITE : SDL_Color{205, 200, 208, 255}, 0, true);
            }
            fillRoundedRect(renderer_, 104, 84, 1144, 582, 28, SDL_Color{58, 50, 46, 195});
            strokeRoundedRect(renderer_, 104, 84, 1144, 582, 28, SDL_Color{255, 255, 255, 115});
            fillRoundedRect(renderer_, 126, 100, 210, 32, 16, SDL_Color{255, 255, 255, 36});
            text_.draw(text_.small(), "🔍 Search Movie...", 142, 107, SDL_Color{235, 230, 228, 255});
            const char* cats[5] = {"Movie", "Action", "Animation", "Mystery", "More"};
            for (int c = 0; c < 5; ++c) {
                int cx = 368 + c * 102;
                fillRoundedRect(renderer_, cx, 100, 92, 32, 16, c == 0 ? SDL_Color{255, 255, 255, 58} : SDL_Color{255, 255, 255, 18});
                text_.draw(text_.small(), cats[c], cx + 46, 107, COL_WHITE, 82, true);
            }
            fillRoundedRect(renderer_, 1020, 100, 204, 32, 16, SDL_Color{255, 255, 255, 34});
            text_.draw(text_.small(), std::string("● ") + displaySwitchUsername() + "  [-] Layout", 1122, 107, COL_WHITE, 190, true);

            fillRoundedRect(renderer_, 126, 146, 226, 284, 18, SDL_Color{34, 30, 30, 175});
            text_.draw(text_.small(), tr("Top 10 Anime", "Top 10 Anime"), 140, 156, COL_WHITE);
            for (int k = 0; k < 2; ++k) {
                drawItemPoster(customLayoutIdx_ + k + 1, 138, 182 + k * 120, 202, 110, 12, true);
            }
            fillRoundedRect(renderer_, 126, 440, 226, 208, 18, SDL_Color{34, 30, 30, 175});
            text_.draw(text_.small(), tr("Continue Assistindo", "Continue Watching"), 140, 450, COL_WHITE);
            for (int k = 0; k < 3; ++k) {
                std::string t, s, u, yr; bool isS = true; float rt = 9.0f; int ep = 12;
                getItemInfo(customLayoutIdx_ + k + 3, t, s, u, isS, rt, ep, yr);
                fillRoundedRect(renderer_, 138, 476 + k * 54, 202, 46, 10, SDL_Color{255, 255, 255, 22});
                drawItemPoster(customLayoutIdx_ + k + 3, 142, 480 + k * 54, 58, 38, 8, true);
                text_.draw(text_.small(), t, 208, 486 + k * 54, COL_WHITE, 124);
                fillRoundedRect(renderer_, 208, 508 + k * 54, 118, 4, 2, SDL_Color{255, 255, 255, 45});
                fillRoundedRect(renderer_, 208, 508 + k * 54, 72, 4, 2, SDL_Color{138, 92, 246, 255});
            }

            std::string hTitle, hSub, hUrl, hYr; bool hIsS = true; float hRt = 9.2f; int hEp = 24;
            getItemInfo(customLayoutIdx_, hTitle, hSub, hUrl, hIsS, hRt, hEp, hYr);
            int hx = 368, hy = 146, hw = 858, hh = 266;
            if (layoutVisionHeroTex_) {
                SDL_Rect hDst{hx, hy, hw, hh};
                drawLiveAnimeCharacter(renderer_, layoutVisionHeroTex_, hDst, now, 400, 0.38, 1.8, SDL_Color{40, 32, 30, 255});
            } else {
                drawItemPoster(customLayoutIdx_, hx, hy, hw, hh, 20, true);
            }
            fillRoundedRect(renderer_, hx, hy + hh - 108, hw, 108, 16, SDL_Color{12, 10, 12, 175});
            strokeRoundedRect(renderer_, hx, hy, hw, hh, 20, SDL_Color{255, 255, 255, 110});
            text_.draw(text_.hero(), hTitle, hx + 26, hy + hh - 94, COL_WHITE, hw - 180);
            fillRoundedRect(renderer_, hx + 26, hy + hh - 46, 134, 34, 17, COL_WHITE);
            text_.draw(text_.small(), tr("▶ Assistir [A]", "▶ Watch [A]"), hx + 93, hy + hh - 38, SDL_Color{16, 16, 22, 255}, 0, true);
            fillRoundedRect(renderer_, hx + 172, hy + hh - 46, 146, 34, 17, SDL_Color{255, 255, 255, 42});
            text_.draw(text_.small(), tr("★ Favoritar [Y]", "★ Favorite [Y]"), hx + 245, hy + hh - 38, COL_WHITE, 0, true);
            fillCircle(renderer_, hx + hw - 68, hy + hh - 28, 16, SDL_Color{255, 255, 255, 45});
            fillCircle(renderer_, hx + hw - 28, hy + hh - 28, 16, SDL_Color{255, 255, 255, 45});
            text_.draw(text_.small(), "<", hx + hw - 68, hy + hh - 36, COL_WHITE, 0, true);
            text_.draw(text_.small(), ">", hx + hw - 28, hy + hh - 36, COL_WHITE, 0, true);

            text_.draw(text_.body(), tr("Você pode gostar", "You might like"), hx, 424, COL_WHITE);
            for (int c = 0; c < 4; ++c) {
                int cx = hx + c * 218;
                drawItemPoster(customLayoutIdx_ + c + 1, cx, 452, 204, 196, 16, true);
                strokeRoundedRect(renderer_, cx, 452, 204, 196, 16, c == 0 ? SDL_Color{138, 92, 246, 255} : SDL_Color{255, 255, 255, 65});
                fillCircle(renderer_, cx + 180, 624, 14, COL_WHITE);
                text_.draw(text_.small(), "▶", cx + 181, 616, SDL_Color{18, 18, 24, 255}, 0, true);
            }
        } else if (lay == 2) {
            // 2. SPATIAL CINEMA PRO — NETFLIX VISION PRO DUAL FLOATING GLASS WINDOWS (Image 2!)
            fillGradientRoundedRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 74, 0,
                                    SDL_Color{26, 28, 34, 255}, SDL_Color{10, 12, 16, 255});
            fillRoundedRect(renderer_, 20, 244, 48, 224, 24, SDL_Color{255, 255, 255, 36});
            const char* nIcons[5] = {"⌂", "🔍", "↓", "♥", "⚙"};
            for (int r = 0; r < 5; ++r) {
                fillCircle(renderer_, 44, 272 + r * 42, 16, r == 0 ? SDL_Color{255, 255, 255, 78} : SDL_Color{255, 255, 255, 22});
                text_.draw(text_.small(), nIcons[r], 44, 264 + r * 42, COL_WHITE, 0, true);
            }
            fillRoundedRect(renderer_, 82, 84, 858, 582, 26, SDL_Color{14, 15, 20, 236});
            strokeRoundedRect(renderer_, 82, 84, 858, 582, 26, SDL_Color{255, 255, 255, 65});
            text_.draw(text_.heading(), "HAJINTV", 112, 108, SDL_Color{229, 9, 20, 255});
            const char* navs[3] = {"⌂  Home", "◈  Discovery", "★  Melhores"};
            for (int n = 0; n < 3; ++n) {
                fillRoundedRect(renderer_, 96, 154 + n * 42, 168, 36, 10, n == 0 ? SDL_Color{255, 255, 255, 28} : SDL_Color{0, 0, 0, 0});
                text_.draw(text_.small(), navs[n], 112, 163 + n * 42, n == 0 ? COL_WHITE : SDL_Color{164, 170, 182, 255});
            }
            text_.draw(text_.small(), "Who's Watching", 110, 300, COL_WHITE);
            std::string profs[3] = {displaySwitchUsername(), "Anime Kids", "Cinema 4K"};
            SDL_Color pCols[3] = {{229, 9, 20, 255}, {46, 144, 250, 255}, {22, 163, 74, 255}};
            for (int p = 0; p < 3; ++p) {
                fillCircle(renderer_, 122, 342 + p * 44, 13, pCols[p]);
                text_.draw(text_.small(), profs[p], 144, 334 + p * 44, SDL_Color{214, 218, 226, 255}, 118);
            }
            std::string hTitle, hSub, hUrl, hYr; bool hIsS = true; float hRt = 9.0f; int hEp = 16;
            getItemInfo(customLayoutIdx_, hTitle, hSub, hUrl, hIsS, hRt, hEp, hYr);
            int cx0 = 280;
            const char* topTabs[4] = {"Movies", "TV Series", "Animation", "[-] Layout"};
            for (int c = 0; c < 4; ++c) {
                fillRoundedRect(renderer_, cx0 + c * 106, 100, 98, 28, 14, c == 0 ? SDL_Color{255, 255, 255, 42} : SDL_Color{255, 255, 255, 16});
                text_.draw(text_.small(), topTabs[c], cx0 + c * 106 + 49, 105, COL_WHITE, 90, true);
            }
            if (layoutSpatialHeroTex_) {
                SDL_Rect sDst{cx0, 142, 640, 258};
                drawLiveAnimeCharacter(renderer_, layoutSpatialHeroTex_, sDst, now, 900, 0.34, 1.8, SDL_Color{24, 26, 36, 255});
                strokeRoundedRect(renderer_, cx0, 142, 640, 258, 18, SDL_Color{255, 255, 255, 55});
            } else {
                drawItemPoster(customLayoutIdx_, cx0, 142, 640, 258, 18, true);
            }
            fillRoundedRect(renderer_, cx0, 294, 640, 106, 16, SDL_Color{10, 12, 18, 195});
            text_.draw(text_.hero(), hTitle, cx0 + 20, 306, COL_WHITE, 600);
            fillRoundedRect(renderer_, cx0 + 20, 352, 124, 34, 17, COL_WHITE);
            text_.draw(text_.small(), "▶ Watch [A]", cx0 + 82, 360, SDL_Color{12, 12, 18, 255}, 0, true);
            fillRoundedRect(renderer_, cx0 + 154, 352, 132, 34, 17, SDL_Color{229, 9, 20, 220});
            text_.draw(text_.small(), "★ Favorito [Y]", cx0 + 220, 360, COL_WHITE, 0, true);

            text_.draw(text_.body(), tr("Recomendados", "Recommended movies"), cx0, 412, COL_WHITE);
            for (int k = 0; k < 4; ++k) {
                drawItemPoster(customLayoutIdx_ + k + 1, cx0 + k * 162, 442, 152, 206, 14, true);
            }

            fillRoundedRect(renderer_, 958, 84, 300, 582, 26, SDL_Color{16, 18, 24, 232});
            strokeRoundedRect(renderer_, 958, 84, 300, 582, 26, SDL_Color{255, 255, 255, 65});
            fillRoundedRect(renderer_, 978, 102, 260, 34, 17, SDL_Color{255, 255, 255, 24});
            text_.draw(text_.small(), "🔍 Search movies...", 994, 110, SDL_Color{188, 194, 208, 255});
            text_.draw(text_.small(), "Trending now", 978, 150, COL_WHITE);
            for (int k = 0; k < 2; ++k) {
                drawItemPoster(customLayoutIdx_ + k + 2, 978, 176 + k * 124, 260, 114, 14, true);
            }
            text_.draw(text_.small(), "Continue watching", 978, 434, COL_WHITE);
            for (int k = 0; k < 3; ++k) {
                std::string t, s, u, yr; bool isS = true; float rt = 8.9f; int ep = 10;
                getItemInfo(customLayoutIdx_ + k + 4, t, s, u, isS, rt, ep, yr);
                fillRoundedRect(renderer_, 978, 462 + k * 62, 260, 54, 12, SDL_Color{255, 255, 255, 20});
                drawItemPoster(customLayoutIdx_ + k + 4, 984, 468 + k * 62, 54, 42, 8, true);
                text_.draw(text_.small(), t, 1046, 474 + k * 62, COL_WHITE, 142);
                text_.draw(text_.small(), yr + " • HD", 1046, 496 + k * 62, SDL_Color{158, 164, 178, 255});
                fillCircle(renderer_, 1214, 489 + k * 62, 13, COL_WHITE);
                text_.draw(text_.small(), "▶", 1215, 481 + k * 62, SDL_Color{16, 18, 24, 255}, 0, true);
            }
        } else if (lay == 3) {
            // 3. COLORSPLIT 4-COLUNAS — ADICOLOR BOLD 4-COLOR EXPANDING ACCORDION (Video 1!)
            static const SDL_Color splitCols[4] = {
                {11, 99, 184, 255}, {246, 198, 39, 255}, {200, 30, 36, 255}, {13, 107, 68, 255}
            };
            static const char* splitNames[4] = {"Séries Blue", "Animes Yellow", "Filmes Red", "Melhores Green"};
            int activeCol = ((customLayoutIdx_ % 4) + 4) % 4;
            int bx = 24, by = 82, bh = 516;
            int totalColsW = 910, activeW = 478, narrowW = (totalColsW - activeW) / 3;
            int cx = bx;
            for (int c = 0; c < 4; ++c) {
                bool act = (c == activeCol);
                int cw = act ? activeW : narrowW;
                fillRect(renderer_, cx, by, cw, bh, splitCols[c]);
                if (layoutBladeTex_[c]) {
                    int imgW = act ? 240 : std::min(cw - 12, 132);
                    int imgH = act ? 390 : 320;
                    SDL_Rect dst{cx + (act ? cw - imgW - 14 : (cw - imgW) / 2), by + bh - imgH, imgW, imgH};
                    drawLiveAnimeCharacter(renderer_, layoutBladeTex_[c], dst, now, static_cast<Uint32>(c * 1150), 0.28, act ? 2.8 : 1.4);
                }
                if (act) {
                    std::string t, s, u, yr; bool isS = true; float rt = 9.0f; int ep = 16;
                    getItemInfo(customLayoutIdx_, t, s, u, isS, rt, ep, yr);
                    text_.draw(text_.hero(), splitNames[c], cx + 26, by + 165, COL_WHITE, 210);
                    drawWrappedText(text_.body(), t, cx + 26, by + 220, 210, 24, 3, COL_WHITE);
                    Uint8 ha = static_cast<Uint8>(140 + pulse * 100);
                    fillCircle(renderer_, cx + cw - 154, by + 210, 12, SDL_Color{255, 255, 255, ha});
                    fillCircle(renderer_, cx + cw - 154, by + 210, 7, SDL_Color{11, 99, 184, 255});
                    fillCircle(renderer_, cx + cw - 96, by + 350, 12, SDL_Color{255, 255, 255, ha});
                    fillCircle(renderer_, cx + cw - 96, by + 350, 7, SDL_Color{11, 99, 184, 255});
                }
                cx += cw;
            }
            int rx = bx + totalColsW, rw = SCREEN_W - rx - 24;
            fillRect(renderer_, rx, by, rw, bh, COL_WHITE);
            std::string t, s, u, yr; bool isS = true; float rt = 9.1f; int ep = 18;
            getItemInfo(customLayoutIdx_, t, s, u, isS, rt, ep, yr);
            text_.draw(text_.small(), "HAJINTV ORIGINALS", rx + 22, by + 20, SDL_Color{120, 126, 138, 255});
            drawWrappedText(text_.heading(), t, rx + 22, by + 44, rw - 44, 24, 2, SDL_Color{16, 18, 24, 255});
            char rBuf[32]; std::snprintf(rBuf, sizeof(rBuf), "★ %.1f  •  %s", rt, yr.c_str());
            text_.draw(text_.small(), rBuf, rx + 22, by + 96, splitCols[activeCol]);
            drawItemPoster(customLayoutIdx_, rx + 58, by + 132, rw - 116, 186, 12, true);
            text_.draw(text_.small(), "CORES / TEMAS", rx + 22, by + 334, SDL_Color{90, 96, 108, 255});
            for (int c = 0; c < 4; ++c) {
                fillCircle(renderer_, rx + 42 + c * 42, by + 372, c == activeCol ? 15 : 12, splitCols[c]);
                if (c == activeCol) strokeCircle(renderer_, rx + 42 + c * 42, by + 372, 18, 2, SDL_Color{16, 18, 24, 255});
            }
            fillRoundedRect(renderer_, rx + 22, by + 432, rw - 92, 46, 6, SDL_Color{14, 16, 22, 255});
            text_.draw(text_.small(), tr("▶ ASSISTIR [A]", "▶ WATCH [A]"), rx + 22 + (rw - 92) / 2, by + 447, COL_WHITE, 0, true);
            fillRoundedRect(renderer_, rx + rw - 62, by + 432, 40, 46, 6, SDL_Color{242, 244, 248, 255});
            strokeRoundedRect(renderer_, rx + rw - 62, by + 432, 40, 46, 6, SDL_Color{200, 206, 218, 255});
            text_.draw(text_.body(), "♥", rx + rw - 42, by + 443, splitCols[activeCol], 0, true);

            fillRect(renderer_, bx, by + bh, SCREEN_W - 48, 66, COL_WHITE);
            text_.draw(text_.small(), tr("EXPLORAR  [-] LAYOUT", "DISCOVER  [-] LAYOUT"), bx + 28, by + bh + 24, SDL_Color{24, 28, 36, 255});
            text_.draw(text_.heading(), "hajintv.", SCREEN_W / 2, by + bh + 20, splitCols[activeCol], 0, true);
            std::string pg = "0" + std::to_string(activeCol + 1) + "  ━━━  04   <   >";
            text_.draw(text_.small(), pg, SCREEN_W - 210, by + bh + 24, SDL_Color{82, 88, 102, 255});
        } else if (lay == 4) {
            // 4. HORIZONTE EXPEDIÇÃO — PATAGONIA / BOREALIS CINEMATIC CARDS + TELEMETRY (Video 2!)
            if (layoutHorizonTex_) {
                SDL_Rect bgDst{0, 74, SCREEN_W, SCREEN_H - 74};
                SDL_RenderCopy(renderer_, layoutHorizonTex_, nullptr, &bgDst);
            } else {
                fillGradientRoundedRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 74, 0, SDL_Color{18, 24, 58, 255}, SDL_Color{40, 28, 42, 255});
            }
            fillRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 74, SDL_Color{10, 14, 28, 72});
            fillRect(renderer_, 56, 104, 4, 42, SDL_Color{250, 204, 21, 255});
            text_.draw(text_.small(), "HAJINTV", 72, 104, COL_WHITE);
            text_.draw(text_.small(), catalogSubLabel(catalogSubView_), 72, 126, SDL_Color{250, 204, 21, 255});
            fillRoundedRect(renderer_, SCREEN_W - 220, 102, 180, 30, 15, SDL_Color{255, 255, 255, 36});
            text_.draw(text_.small(), "[-] Trocar Layout", SCREEN_W - 130, 109, COL_WHITE, 0, true);

            for (int c = 0; c < 4; ++c) {
                bool focus = (c == 0);
                int cw = focus ? 268 : 244;
                int ch = focus ? 314 : 284;
                int cx = 104 + c * 282;
                int cy = focus ? 174 : 190;
                drawItemPoster(customLayoutIdx_ + c, cx, cy, cw, ch, 14, true);
                fillRoundedRect(renderer_, cx, cy, cw, ch, 14, SDL_Color{18, 24, 44, focus ? Uint8(70) : Uint8(118)});
                strokeRoundedRect(renderer_, cx, cy, cw, ch, 14, focus ? SDL_Color{250, 204, 21, 230} : SDL_Color{255, 255, 255, 95});
                fillCircle(renderer_, cx + 28, cy + 28, 12, focus ? SDL_Color{250, 204, 21, 255} : SDL_Color{56, 189, 248, 255});
                std::string t, s, u, yr; bool isS = true; float rt = 9.0f; int ep = 16;
                getItemInfo(customLayoutIdx_ + c, t, s, u, isS, rt, ep, yr);
                drawWrappedText(text_.heading(), t, cx + 20, cy + ch / 2 - 22, cw - 40, 26, 2, COL_WHITE);
                text_.draw(text_.small(), yr + " • " + s, cx + 20, cy + ch - 36, SDL_Color{232, 238, 252, 255}, cw - 40);
            }

            fillRect(renderer_, 0, 526, SCREEN_W, 148, SDL_Color{8, 12, 22, 165});
            for (int n = 0; n < 4; ++n) {
                bool act = (n == (customLayoutIdx_ % 4));
                int nx = 76 + n * 38;
                if (act) fillCircle(renderer_, nx, 548, 14, SDL_Color{250, 204, 21, 255});
                text_.draw(text_.small(), std::to_string(n + 1), nx, 540, act ? SDL_Color{14, 16, 24, 255} : SDL_Color{180, 190, 210, 255}, 0, true);
            }
            std::string t0, s0, u0, yr0; bool isS0 = true; float rt0 = 9.1f; int ep0 = 24;
            getItemInfo(customLayoutIdx_, t0, s0, u0, isS0, rt0, ep0, yr0);
            char scBuf[32]; std::snprintf(scBuf, sizeof(scBuf), "%.1f★", rt0);
            text_.draw(text_.hero(), scBuf, 76, 588, COL_WHITE);
            text_.draw(text_.small(), "RANKING SCORE", 76, 632, SDL_Color{164, 176, 202, 255});
            SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 210);
            const int wx[6] = {330, 368, 405, 444, 482, 526};
            const int wy[6] = {618, 598, 608, 582, 594, 574};
            for (int k = 0; k < 5; ++k) SDL_RenderDrawLine(renderer_, wx[k], wy[k], wx[k + 1], wy[k + 1]);
            text_.draw(text_.hero(), std::to_string(std::max(1, ep0)) + " EP", 330, 624, COL_WHITE);
            text_.draw(text_.heading(), t0, 620, 584, COL_WHITE, 560);
            text_.draw(text_.small(), tr("[◀/▶] Navegar   [A] Assistir Agora   [Y] Favoritar   [-] Trocar Layout",
                                         "[◀/▶] Browse   [A] Watch Now   [Y] Favorite   [-] Switch Layout"),
                       620, 624, SDL_Color{250, 204, 21, 255});
        } else if (lay == 5) {
            // 5. LÂMINAS ANIME SLASH — DUET NIGHT ABYSS DIAGONAL ANIME BLADES (Video 3!)
            fillRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 74, SDL_Color{242, 243, 246, 255});
            text_.draw(text_.hero(), "HAJINTV", 980, 560, SDL_Color{224, 226, 232, 255});
            fillRect(renderer_, 28, 224, 184, 26, SDL_Color{24, 26, 32, 255});
            text_.draw(text_.small(), tr("• Personagens / Catálogo", "• Characters / Catalog"), 38, 229, COL_WHITE);
            const char* sideLinks[5] = {"Destaques 2026", "★ Melhores Séries", "Animes HD", "Terror & Ação", "[-] Trocar Layout"};
            for (int k = 0; k < 5; ++k) {
                text_.draw(text_.small(), sideLinks[k], 40, 266 + k * 34,
                           k == (customLayoutIdx_ % 5) ? SDL_Color{20, 22, 28, 255} : SDL_Color{138, 144, 158, 255});
            }
            int activeBlade = ((customLayoutIdx_ % 5) + 5) % 5;
            int bx = 310;
            const int slant = 112;
            for (int b = 0; b < 5; ++b) {
                bool act = (b == activeBlade);
                int bw = act ? 320 : 94;
                drawSlantedBlade(renderer_, layoutBladeTex_[b], bx, 108, bw, 530, slant,
                                 SDL_Color{34, 38, 52, 255}, act ? accent_ : SDL_Color{255, 255, 255, 255},
                                 now, static_cast<Uint32>(b * 970));
                if (act) {
                    std::string t, s, u, yr; bool isS = true; float rt = 9.2f; int ep = 24;
                    getItemInfo(customLayoutIdx_, t, s, u, isS, rt, ep, yr);
                    fillRoundedRect(renderer_, bx - 90, 534, 340, 92, 10, SDL_Color{18, 20, 28, 222});
                    text_.draw(text_.heading(), t, bx - 74, 546, COL_WHITE, 310);
                    char rBuf[48]; std::snprintf(rBuf, sizeof(rBuf), "★ %.1f  •  %s  •  [A] Ver Mais →", rt, yr.c_str());
                    text_.draw(text_.small(), rBuf, bx - 74, 588, SDL_Color{245, 212, 92, 255}, 310);
                }
                bx += bw + 14;
            }
            text_.draw(text_.small(), tr("Ver Mais →", "Read More →"), 1140, 356, SDL_Color{40, 44, 54, 255});
        } else if (lay == 6) {
            // 6. PASTEL ACCORDION 4-COLUNAS — AIRPODS MAX EXPANDING SHOWCASE (Video 4!)
            fillRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 74, SDL_Color{228, 232, 238, 255});
            static const SDL_Color pCols[4] = {
                {141, 165, 196, 255}, {242, 172, 168, 255}, {169, 183, 162, 255}, {181, 174, 219, 255}
            };
            int actC = ((customLayoutIdx_ % 4) + 4) % 4;
            int fx = 64, fy = 104, fw = SCREEN_W - 128, fh = 532;
            drawSoftCardShadow(renderer_, fx, fy, fw, fh, 26);
            int expW = 572, smW = (fw - expW) / 3, cx = fx;
            for (int c = 0; c < 4; ++c) {
                bool act = (c == actC);
                int cw = act ? expW : smW;
                fillRect(renderer_, cx, fy, cw, fh, pCols[c]);
                std::string t, s, u, yr; bool isS = true; float rt = 9.0f; int ep = 16;
                getItemInfo(customLayoutIdx_ + (c - actC + 4) % 4, t, s, u, isS, rt, ep, yr);
                if (act) {
                    text_.drawAlpha(text_.splashTitle(), "HAJIN", cx + cw / 2, fy + 48, COL_WHITE, 72, cw - 30, true);
                    text_.drawAlpha(text_.splashTitle(), "SERIES", cx + cw / 2, fy + 132, COL_WHITE, 56, cw - 30, true);
                    int pw = 188, ph = 258;
                    drawSoftCardShadow(renderer_, cx + cw / 2 - pw / 2, fy + 76, pw, ph, 20);
                    drawItemPoster(customLayoutIdx_, cx + cw / 2 - pw / 2, fy + 76, pw, ph, 20, true);
                    strokeRoundedRect(renderer_, cx + cw / 2 - pw / 2, fy + 76, pw, ph, 20, COL_WHITE);
                    char scBuf[32]; std::snprintf(scBuf, sizeof(scBuf), "★ %.1f • %s", rt, yr.c_str());
                    text_.draw(text_.heading(), scBuf, cx + cw / 2, fy + 354, COL_WHITE, 0, true);
                    text_.draw(text_.body(), t, cx + cw / 2, fy + 392, COL_WHITE, cw - 48, true);
                    fillRoundedRect(renderer_, cx + cw / 2 - 76, fy + 448, 152, 40, 20, COL_WHITE);
                    text_.draw(text_.small(), tr("▶ Assistir [A]", "▶ Watch [A]"), cx + cw / 2, fy + 459, SDL_Color{40, 46, 58, 255}, 0, true);
                } else {
                    int pw = 112, ph = 156;
                    drawItemPoster(customLayoutIdx_ + (c - actC + 4) % 4, cx + cw / 2 - pw / 2, fy + fh / 2 - ph / 2, pw, ph, 14, true);
                }
                cx += cw;
            }
            strokeRoundedRect(renderer_, fx, fy, fw, fh, 26, COL_WHITE);
        } else if (lay == 7) {
            // 7. POSTER MAGAZINE STACK — PURE BLACK STAGE + BOLD VIBRANT MAGAZINE COVERS (Video 5!)
            fillRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 74, SDL_Color{4, 4, 6, 255});
            static const SDL_Color magBg[6] = {
                {226, 30, 36, 255}, {38, 178, 182, 255}, {22, 86, 232, 255},
                {238, 234, 228, 255}, {242, 46, 168, 255}, {242, 184, 28, 255}
            };
            static const int slots[3] = {-1, 1, 0};
            for (int k = 0; k < 3; ++k) {
                int rel = slots[k];
                bool ctr = (rel == 0);
                int idx = customLayoutIdx_ + rel;
                int cw = ctr ? 380 : 284;
                int ch = ctr ? 504 : 386;
                int cx = SCREEN_W / 2 + rel * 290 - cw / 2;
                int cy = 374 - ch / 2;
                SDL_Color bg = magBg[((idx % 6) + 6) % 6];
                fillRoundedRect(renderer_, cx, cy, cw, ch, 22, bg);
                std::string t, s, u, yr; bool isS = true; float rt = 9.0f; int ep = 12;
                getItemInfo(idx, t, s, u, isS, rt, ep, yr);
                SDL_Color hdrCol = (bg.r > 200 && bg.g > 200 && bg.b > 200) ? SDL_Color{20, 22, 30, 255} : COL_WHITE;
                text_.draw(ctr ? text_.splashSub() : text_.heading(), t, cx + cw / 2, cy + 12, hdrCol, cw - 24, true);
                drawItemPoster(idx, cx + 14, cy + (ctr ? 72 : 52), cw - 28, ch - (ctr ? 116 : 74), 14, true);
                if (ctr) {
                    char sb[48]; std::snprintf(sb, sizeof(sb), "★ %.1f  •  %s  •  [A] Assistir", rt, yr.c_str());
                    text_.draw(text_.small(), sb, cx + cw / 2, cy + ch - 32, hdrCol, cw - 24, true);
                } else {
                    fillRoundedRect(renderer_, cx, cy, cw, ch, 22, SDL_Color{0, 0, 0, 88});
                }
            }
        } else if (lay == 8) {
            // 8. CINEMA GLOW 3D — AMBIENT RADIAL GLOW + 5-CARD RATING STREAMING CAROUSEL (Video 6!)
            fillRect(renderer_, 0, 74, SCREEN_W, SCREEN_H - 74, SDL_Color{8, 7, 10, 255});
            static const SDL_Color glowCols[4] = {
                {210, 26, 38, 255}, {44, 108, 242, 255}, {148, 56, 232, 255}, {232, 134, 24, 255}
            };
            SDL_Color gCol = glowCols[((customLayoutIdx_ % 4) + 4) % 4];
            for (int r = 4; r >= 1; --r) {
                fillCircle(renderer_, SCREEN_W / 2, 370, 92 * r, SDL_Color{gCol.r, gCol.g, gCol.b, static_cast<Uint8>(38 - r * 7)});
            }
            static const int slots[5] = {-2, 2, -1, 1, 0};
            for (int k = 0; k < 5; ++k) {
                int rel = slots[k];
                bool ctr = (rel == 0);
                int idx = customLayoutIdx_ + rel;
                int cw = ctr ? 284 : (std::abs(rel) == 1 ? 218 : 170);
                int ch = ctr ? 410 : (std::abs(rel) == 1 ? 324 : 254);
                int offX = rel == 0 ? 0 : (rel == -1 ? -286 : (rel == 1 ? 286 : (rel == -2 ? -504 : 504)));
                int cx = SCREEN_W / 2 + offX - cw / 2;
                int cy = 376 - ch / 2;
                drawItemPoster(idx, cx, cy, cw, ch, 20, true);
                std::string t, s, u, yr; bool isS = true; float rt = 8.9f; int ep = 16;
                getItemInfo(idx, t, s, u, isS, rt, ep, yr);
                fillRoundedRect(renderer_, cx, cy + ch - 96, cw, 96, 18, SDL_Color{8, 10, 16, 212});
                fillCircle(renderer_, cx + 26, cy + 26, 14, gCol);
                text_.draw(text_.small(), "H", cx + 26, cy + 18, COL_WHITE, 0, true);
                char rStr[20]; std::snprintf(rStr, sizeof(rStr), "%.1f ★", rt);
                text_.draw(ctr ? text_.heading() : text_.body(), rStr, cx + cw - 16 - text_.measureWidth(ctr ? text_.heading() : text_.body(), rStr), cy + 14, COL_WHITE);
                text_.draw(ctr ? text_.heading() : text_.body(), t, cx + 16, cy + ch - 76, COL_WHITE, cw - 32);
                text_.draw(text_.small(), yr + "  •  " + std::to_string(std::max(1, ep)) + tr(" eps", " eps"),
                           cx + 16, cy + ch - 36, SDL_Color{184, 192, 210, 255}, cw - 32);
                if (!ctr) {
                    fillRoundedRect(renderer_, cx, cy, cw, ch, 20, SDL_Color{6, 6, 10, std::abs(rel) == 1 ? Uint8(74) : Uint8(142)});
                } else {
                    strokeRoundedRect(renderer_, cx, cy, cw, ch, 20, SDL_Color{255, 255, 255, 130});
                }
            }
        } else {
            // 9. VELTRIUM SILK GLASS — LIVE ANIMATED SILK BACKDROP + FROSTED DARK GLASS WINDOW (YouTube Veltrium Showcase!)
            ensureVeltriumSilkLoaded();
            drawVeltriumSilkBackdrop(renderer_, veltriumSilkTex_, accent_, now);

            // Outer Floating Frosted-Glass Window Frame (matching Veltrium 00:00-00:46!)
            const int wx = 26, wy = 82, ww = 1228, wh = 576;
            fillRoundedRect(renderer_, wx, wy, ww, wh, 18, SDL_Color{12, 13, 18, 196});
            strokeRoundedRect(renderer_, wx, wy, ww, wh, 18, SDL_Color{255, 255, 255, 42});

            // Window Top Header Bar ("V  HajinTV • Veltrium Glass")
            fillRoundedRect(renderer_, wx, wy, ww, 44, 18, SDL_Color{16, 18, 25, 224});
            fillRect(renderer_, wx, wy + 43, ww, 1, SDL_Color{255, 255, 255, 26});
            text_.draw(text_.small(), "▶   📺   🔍", wx + 22, wy + 13, SDL_Color{165, 174, 192, 255});
            text_.draw(text_.heading(), "V   HajinTV  •  Veltrium Glass", wx + ww / 2, wy + 10, COL_WHITE, 0, true);
            text_.draw(text_.small(), tr("[ZL/ZR] Cor da Seda", "[ZL/ZR] Silk Accent"),
                       wx + ww - 20 - text_.measureWidth(text_.small(), tr("[ZL/ZR] Cor da Seda", "[ZL/ZR] Silk Accent")),
                       wy + 13, accent_);

            // Left Frosted Sidebar Rail (CATÁLOGO / WORKSPACE + Bottom One-Click Accent Swatch Dots!)
            const int sx = wx + 1, sy = wy + 44, sw = 224, sh = wh - 45;
            fillRect(renderer_, sx, sy, sw, sh, SDL_Color{10, 11, 16, 218});
            fillRect(renderer_, sx + sw, sy, 1, sh, SDL_Color{255, 255, 255, 24});

            text_.draw(text_.small(), tr("CATÁLOGO", "FEATURES"), sx + 20, sy + 14, SDL_Color{110, 118, 138, 255});
            const char* catItems[5] = {
                tr("Destaques", "Featured"), tr("★ Melhores", "★ Top Rated"),
                "2026", tr("Séries", "Series"), "Animes"
            };
            for (int i = 0; i < 5; ++i) {
                int iy = sy + 40 + i * 38;
                bool active = (i == (static_cast<int>(catalogSubView_) % 5));
                if (active) {
                    fillRoundedRect(renderer_, sx + 10, iy, sw - 20, 32, 9, SDL_Color{255, 255, 255, 22});
                    fillRoundedRect(renderer_, sx + 10, iy + 6, 3, 20, 2, accent_);
                }
                text_.draw(text_.small(), catItems[i], sx + 26, iy + 7,
                           active ? COL_WHITE : SDL_Color{156, 166, 184, 255});
            }

            text_.draw(text_.small(), "WORKSPACE", sx + 20, sy + 242, SDL_Color{110, 118, 138, 255});
            const char* wsItems[5] = {
                tr("Histórico", "History"), tr("Favoritos", "Favorites"),
                tr("Listas", "Sources"), tr("Temas", "Themes"), tr("Sobre", "About")
            };
            for (int i = 0; i < 5; ++i) {
                int iy = sy + 268 + i * 36;
                text_.draw(text_.small(), wsItems[i], sx + 26, iy + 7, SDL_Color{148, 156, 174, 255});
            }

            // Bottom-Left One-Click Silk Accent Swatch Bar (00:37-00:46 in Veltrium video!)
            fillRect(renderer_, sx + 14, sy + sh - 54, sw - 28, 1, SDL_Color{255, 255, 255, 22});
            static constexpr SDL_Color silkSwatches[4] = {
                {236, 240, 248, 255}, {0, 216, 255, 255}, {139, 92, 246, 255}, {255, 46, 126, 255}
            };
            for (int i = 0; i < 4; ++i) {
                int dx = sx + 34 + i * 42;
                int dy = sy + sh - 27;
                bool cur = (veltriumAccentIdx_ == i);
                if (cur) strokeCircle(renderer_, dx, dy, 13, 2, COL_WHITE);
                fillCircle(renderer_, dx, dy, 10, silkSwatches[i]);
            }

            // Right Main 2-Column Frosted Glass Cards floating over the Live Silk Waves!
            const int gx = sx + sw + 22, gy = sy + 18;
            // Card 1 (Left Frosted Card): Focused Movie / Series Hero + Frosted Toggle & Silk Speed Bar
            const int c1w = 468, c1h = 334;
            fillRoundedRect(renderer_, gx, gy, c1w, c1h, 14, SDL_Color{14, 16, 23, 184});
            strokeRoundedRect(renderer_, gx, gy, c1w, c1h, 14, SDL_Color{255, 255, 255, 38});
            SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 58);
            SDL_RenderDrawLine(renderer_, gx + 16, gy + 1, gx + c1w - 16, gy + 1);

            std::string ft, fs, fu, fyr; bool fisS = true; float frt = 9.2f; int fep = 16;
            getItemInfo(customLayoutIdx_, ft, fs, fu, fisS, frt, fep, fyr);
            drawItemPoster(customLayoutIdx_, gx + 18, gy + 18, 142, 206, 12, true);

            // Top-right frosted toggle pill inside Hero Card (signature Veltrium look!)
            fillRoundedRect(renderer_, gx + c1w - 64, gy + 18, 46, 24, 12, accent_);
            fillCircle(renderer_, gx + c1w - 30, gy + 30, 9, SDL_Color{14, 16, 22, 255});

            text_.draw(text_.heading(), ft, gx + 176, gy + 20, COL_WHITE, c1w - 252);
            text_.draw(text_.small(), fisS ? tr("Série / Anime", "Series / Anime") : tr("Filme", "Movie"),
                       gx + 176, gy + 54, accent_);
            char fMeta[80];
            std::snprintf(fMeta, sizeof(fMeta), "★ %.1f   •   %s   •   %d %s",
                          frt, fyr.c_str(), std::max(1, fep), tr("eps", "eps"));
            text_.draw(text_.small(), fMeta, gx + 176, gy + 82, SDL_Color{174, 182, 202, 255});
            text_.draw(text_.small(), tr("Seda Animada (60 FPS)", "Live Silk Speed (60 FPS)"),
                       gx + 176, gy + 124, SDL_Color{148, 156, 174, 255});
            // Sleek Veltrium Range Slider bar
            fillRoundedRect(renderer_, gx + 176, gy + 150, 260, 6, 3, SDL_Color{255, 255, 255, 36});
            fillRoundedRect(renderer_, gx + 176, gy + 150, 178, 6, 3, accent_);
            fillCircle(renderer_, gx + 176 + 178, gy + 153, 8, COL_WHITE);

            fillRoundedRect(renderer_, gx + 176, gy + 180, 186, 40, 20, accent_);
            text_.draw(text_.small(), tr("▶ Assistir Agora [A]", "▶ Watch Now [A]"),
                       gx + 176 + 93, gy + 191, SDL_Color{12, 14, 20, 255}, 0, true);

            // Bottom section inside Left Card: Frosted Status Strip
            fillRect(renderer_, gx + 18, gy + 242, c1w - 36, 1, SDL_Color{255, 255, 255, 24});
            text_.draw(text_.small(), tr("Vidro Fosco Translúcido • Ondas de Seda ao Vivo",
                                         "Translucent Frosted Glass • Live Silk Waves"),
                       gx + 20, gy + 258, SDL_Color{158, 166, 184, 255});
            text_.draw(text_.small(), tr("Use [◀/▶] p/ navegar   •   [ZL/ZR] muda cor da seda!",
                                         "Use [◀/▶] to browse   •   [ZL/ZR] swaps silk color!"),
                       gx + 20, gy + 286, accent_);

            // Card 2 (Right Frosted Card): Catálogo & Histórico Translúcido
            const int c2x = gx + c1w + 18, c2w = 472, c2h = 334;
            fillRoundedRect(renderer_, c2x, gy, c2w, c2h, 14, SDL_Color{14, 16, 23, 184});
            strokeRoundedRect(renderer_, c2x, gy, c2w, c2h, 14, SDL_Color{255, 255, 255, 38});
            SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 58);
            SDL_RenderDrawLine(renderer_, c2x + 16, gy + 1, c2x + c2w - 16, gy + 1);
            text_.draw(text_.heading(), tr("Catálogo & Onde Parei", "Catalog & Continue Watching"),
                       c2x + 20, gy + 16, COL_WHITE);
            fillRect(renderer_, c2x + 18, gy + 50, c2w - 36, 1, SDL_Color{255, 255, 255, 24});

            for (int row = 0; row < 4; ++row) {
                int idx = customLayoutIdx_ + row;
                std::string rt2, rs2, ru2, ryr2; bool risS = true; float rrt = 8.8f; int rep = 12;
                getItemInfo(idx, rt2, rs2, ru2, risS, rrt, rep, ryr2);
                int ry = gy + 62 + row * 64;
                bool sel = (row == 0);
                fillRoundedRect(renderer_, c2x + 16, ry, c2w - 32, 56, 10,
                                sel ? SDL_Color{255, 255, 255, 26} : SDL_Color{255, 255, 255, 10});
                if (sel) strokeRoundedRect(renderer_, c2x + 16, ry, c2w - 32, 56, 10, accent_);
                drawItemPoster(idx, c2x + 24, ry + 6, 36, 44, 6, true);
                text_.draw(text_.body(), rt2, c2x + 72, ry + 8, COL_WHITE, c2w - 175);
                text_.draw(text_.small(), ryr2 + " • " + std::to_string(std::max(1, rep)) + " eps",
                           c2x + 72, ry + 32, SDL_Color{156, 166, 184, 255});
                char rb[16]; std::snprintf(rb, sizeof(rb), "★ %.1f", rrt);
                text_.draw(text_.small(), rb, c2x + c2w - 74, ry + 18, accent_);
            }

            // Bottom Frosted Glass Poster Carousel Card (5 titles spanning full right width!)
            const int bcy = gy + c1h + 16, bcw = c1w + 18 + c2w, bch = 152;
            fillRoundedRect(renderer_, gx, bcy, bcw, bch, 14, SDL_Color{14, 16, 23, 176});
            strokeRoundedRect(renderer_, gx, bcy, bcw, bch, 14, SDL_Color{255, 255, 255, 34});
            for (int i = 0; i < 5; ++i) {
                int idx = customLayoutIdx_ + i;
                int ix = gx + 18 + i * 186;
                int iy = bcy + 14;
                bool sel = (i == 0);
                drawItemPoster(idx, ix, iy, 172, 124, 10, true);
                if (sel) {
                    strokeRoundedRect(renderer_, ix, iy, 172, 124, 10, accent_);
                    strokeRoundedRect(renderer_, ix + 1, iy + 1, 170, 122, 9, accent_);
                }
            }
        }

        renderFooter(std::string(tr("Layout: ", "Layout: ")) +
                         (isEn() ? UI_LAYOUTS[lay].nameEn : UI_LAYOUTS[lay].namePt) +
                         tr("   [◀/▶] Passar   [A] Abrir   [Y] Fav   [-] Próximo Layout   [X] Menu",
                            "   [◀/▶] Browse   [A] Open   [Y] Fav   [-] Next Layout   [X] Menu"),
                     "HajinTV v5.1.1");
    }

    // SaimoTV "On Demand" inspired unified Catalog tab ("Catálogo")!
    void renderCatalogTab(Uint32 now) {
        if (config_.uiLayout > 0) {
            renderCustomCatalogLayout(now);
            return;
        }
        Uint32 tabEl = now - tabAnimStartTick_;
        double tabT = (tabEl < 260) ? easeOutCubic(static_cast<double>(tabEl) / 260.0) : 1.0;
        int slideX = static_cast<int>((1.0 - tabT) * 24.0) * tabSlideDir_;
        double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(now) / 240.0);

        // 1. Header Banner: "Catálogo" + total titles count + personalized Switch time-of-day greeting pill!
        int totalVod = movieCount_ + static_cast<int>(allSeries_.size());
        text_.draw(text_.hero(), tr("Catálogo", "Catalog"), 28 + slideX, 82, COL_TEXT);
        std::string totalTxt = std::to_string(totalVod) + tr(" títulos", " titles");
        text_.draw(text_.small(), totalTxt, 28 + slideX, 118, accentBright_);
        text_.draw(text_.small(),
                   tr("Filmes, séries, animes, doramas, novelas e kids. Lançamentos, clássicos e produções completas.",
                      "Movies, series, anime, dramas, novelas and kids. New releases, classics and complete shows."),
                   148 + slideX, 118, COL_TEXT_MUTED, 780);

        // Floating personalized greeting pill ("☀ Bom dia, <SwitchUsername>" — or Matcha Aris Avatar + LOVELY/CUTE!)
        {
            std::time_t nowT = std::time(nullptr);
            struct std::tm lt{};
#ifdef _WIN32
            localtime_s(&lt, &nowT);
#else
            localtime_r(&nowT, &lt);
#endif
            int hr = lt.tm_hour;
            const char* todGreeting = (hr >= 5 && hr < 12)
                                          ? tr("Bom dia, ", "Good Morning, ")
                                          : ((hr >= 12 && hr < 18) ? tr("Boa tarde, ", "Good Afternoon, ")
                                                                   : tr("Boa noite, ", "Good Evening, "));
            std::string greetLine = std::string(todGreeting) + displaySwitchUsername();
            if (g_themePreset == 10) {
                ensureArisAssetsLoaded();
                int gw = std::clamp(text_.measureWidth(text_.small(), greetLine) + 178, 286, 420);
                int gx = SCREEN_W - 28 - gw;
                int gy = 80;
                drawSoftCardShadow(renderer_, gx, gy, gw, 46, 23);
                fillRoundedRect(renderer_, gx, gy, gw, 46, 23, COL_WHITE);
                strokeRoundedRect(renderer_, gx, gy, gw, 46, 23, SDL_Color{142, 152, 108, 255});
                if (arisAvatarTex_) {
                    fillCircle(renderer_, gx + 25, gy + 23, 19, SDL_Color{142, 152, 108, 255});
                    SDL_Rect av{gx + 8, gy + 6, 34, 34};
                    SDL_RenderCopy(renderer_, arisAvatarTex_, nullptr, &av);
                    fillCircle(renderer_, gx + 39, gy + 10, 7, SDL_Color{128, 138, 96, 255});
                    text_.draw(text_.small(), "+", gx + 39, gy + 2, COL_WHITE, 0, true);
                }
                text_.draw(text_.small(), greetLine, gx + 52, gy + 14, SDL_Color{44, 52, 32, 255}, gw - 166);
                fillRoundedRect(renderer_, gx + gw - 108, gy + 6, 48, 16, 8, SDL_Color{148, 166, 106, 255});
                text_.draw(text_.small(), "LOVELY", gx + gw - 84, gy + 5, COL_WHITE, 0, true);
                fillRoundedRect(renderer_, gx + gw - 56, gy + 24, 44, 16, 8, SDL_Color{236, 245, 214, 255});
                text_.draw(text_.small(), "CUTE", gx + gw - 34, gy + 23, SDL_Color{116, 128, 82, 255}, 0, true);
            } else {
                int gw = std::clamp(text_.measureWidth(text_.small(), greetLine) + 52, 160, 320);
                int gx = SCREEN_W - 28 - gw;
                int gy = 86;
                drawSoftCardShadow(renderer_, gx, gy, gw, 32, 16);
                fillRoundedRect(renderer_, gx, gy, gw, 32, 16, COL_SURFACE);
                strokeRoundedRect(renderer_, gx, gy, gw, 32, 16, COL_BORDER);
                SDL_Color dotCol = (hr >= 5 && hr < 18) ? SDL_Color{250, 176, 36, 255} : accent_;
                fillCircle(renderer_, gx + 18, gy + 16, 6, dotCol);
                text_.draw(text_.small(), greetLine, gx + 32, gy + 7, COL_TEXT, gw - 44);
            }
        }

        // 2. Scrollable 12-Theme Bar (Destaques | ★ Melhores | 2026 | Séries | Filmes | Desenho | Terror | Comédia | Ação | Animes | Doramas | Novelas)
        fillRoundedRect(renderer_, 28, 150, SCREEN_W - 56, 44, 22, COL_SURFACE);
        strokeRoundedRect(renderer_, 28, 150, SCREEN_W - 56, 44, 22, COL_BORDER);

        int subStart = std::clamp(static_cast<int>(catalogSubView_) - 3, 0, NUM_CATALOG_SUBS - 8);
        int px = 36;
        for (int k = 0; k < 8; ++k) {
            int i = subStart + k;
            auto sub = static_cast<CatalogSubView>(i);
            bool active = (catalogSubView_ == sub);
            int pw = 114;
            SDL_Color actCol = (sub == CatalogSubView::TopRanked) ? COL_GOLD : accent_;
            fillRoundedRect(renderer_, px, 157, pw, 30, 15, active ? actCol : COL_PANEL);
            if (!active) strokeRoundedRect(renderer_, px, 157, pw, 30, 15, COL_BORDER);
            text_.draw(text_.small(), catalogSubLabel(sub), px + pw / 2, 163,
                       active ? COL_WHITE : COL_TEXT_MUTED, pw - 10, true);
            px += pw + 5;
        }

        // Right pill inside Theme Bar: Search (in Hub) OR Vitrine 3D / Lista toggle (inside any Theme!)
        bool inHub = (catalogSubView_ == CatalogSubView::Hub && searchQuery_.empty());
        if (inHub) {
            fillRoundedRect(renderer_, 996, 157, 246, 30, 15, searchQuery_.empty() ? COL_CARD : accentSoft_);
            strokeRoundedRect(renderer_, 996, 157, 246, 30, 15, searchQuery_.empty() ? COL_BORDER : accentBright_);
            text_.draw(text_.small(),
                       searchQuery_.empty() ? tr("Buscar título... [X]", "Search title... [X]") : searchQuery_,
                       1008, 163, searchQuery_.empty() ? COL_TEXT_DIM : COL_TEXT, 222);
        } else {
            fillRoundedRect(renderer_, 996, 157, 246, 30, 15, catalogShowcaseMode_ ? accentSoft_ : COL_CARD);
            strokeRoundedRect(renderer_, 996, 157, 246, 30, 15, catalogShowcaseMode_ ? accent_ : COL_BORDER);
            text_.draw(text_.small(),
                       catalogShowcaseMode_ ? tr("◈ Vitrine 3D  [-] Lista", "◈ 3D Showcase  [-] List")
                                            : tr("☰ Lista  [-] Vitrine 3D", "☰ List  [-] 3D Showcase"),
                       996 + 123, 163, catalogShowcaseMode_ ? accentBright_ : COL_TEXT_MUTED, 232, true);
        }

        if (inHub) {
            // ROW 0 (LOGO EM CIMA!): Histórico — O que já vi & Onde parei (APENAS Filmes, Séries, Animes & Doramas!)
            const auto& contList = getContinueWatchingIndices();
            int nextRowY = 202;
            if (!contList.empty()) {
                text_.draw(text_.body(),
                           tr("Histórico — O que já vi & Onde parei", "History — Watched & Where You Stopped"),
                           28, nextRowY, COL_TEXT);
                constexpr int visCont = 6;
                int cardY = nextRowY + 26;
                for (int i = 0; i < visCont; ++i) {
                    int idx = catalogContScroll_ + i;
                    if (idx >= static_cast<int>(contList.size())) break;
                    const auto& e = history_[contList[idx]];
                    bool sel = (catalogHubRow_ == 0 && catalogContIdx_ == idx);
                    int cx = 28 + i * 206;
                    int cy = cardY - (sel ? uiLift(6) : 0);
                    int cw = 194;
                    int chH = 132;

                    drawSoftCardShadow(renderer_, cx, cy, cw, chH, 16);
                    fillRoundedRect(renderer_, cx, cy, cw, chH, 16, sel ? COL_CARD_FOCUS : COL_CARD);
                    if (sel) {
                        drawFocusEffect(renderer_, cx, cy, cw, chH, 16, accent_, accentBright_, uiPulse(now, 220.0));
                    } else {
                        strokeRoundedRect(renderer_, cx, cy, cw, chH, 16, COL_BORDER);
                    }

                    // Top rounded art + real cover image + progress bar (or ✓ Visto badge!)
                    fillRoundedRect(renderer_, cx + 6, cy + 6, cw - 12, 72, 12, sel ? accentSoft_ : COL_PANEL);
                    {
                        std::string pKey = (!e.seriesName.empty()) ? ("s:" + e.seriesName) : ("m:" + e.title);
                        std::string pUrl;
                        if (!e.seriesName.empty()) {
                            std::string ns = hajin::normalizeSearch(e.seriesName);
                            for (const auto& sg : allSeries_) {
                                if (!sg.poster.empty() && hajin::normalizeSearch(sg.name).find(ns) == 0) {
                                    pUrl = sg.poster; break;
                                }
                            }
                        } else {
                            for (const auto& ch : channels_) {
                                if (ch.url == e.url && !ch.logo.empty()) { pUrl = ch.logo; break; }
                            }
                        }
                        int pw = 0, ph = 0;
                        SDL_Texture* pTex = posterCache_.getOrRequest(
                            pKey, pUrl, e.seriesName, (e.category == hajin::MediaCategory::Series), pw, ph);
                        if (pTex) {
                            drawCoverPoster(renderer_, pTex, pw, ph, cx + 6, cy + 6, cw - 12, 72, false);
                            strokeRoundedRect(renderer_, cx + 6, cy + 6, cw - 12, 72, 12, sel ? accent_ : COL_BORDER);
                        }
                    }
                    if (e.completed) {
                        int bx = cx + 10;
                        drawBadge(renderer_, text_, tr("✓ VISTO", "✓ WATCHED"), bx, cy + 10, COL_GREEN, COL_WHITE, bx);
                    }
                    if (sel) {
                        fillCircle(renderer_, cx + cw / 2, cy + 42, 18, SDL_Color{accent_.r, accent_.g, accent_.b, 228});
                        drawPlayIcon(renderer_, cx + cw / 2, cy + 42, 12, COL_WHITE);
                    }
                    if (e.completed) {
                        fillRoundedRect(renderer_, cx + 10, cy + 70, cw - 20, 4, 2, COL_GREEN);
                    } else if (e.durationSec > 0.0) {
                        double frac = std::clamp(e.positionSec / e.durationSec, 0.0, 1.0);
                        fillRoundedRect(renderer_, cx + 10, cy + 70, cw - 20, 4, 2, SDL_Color{10, 13, 20, 180});
                        int pwFill = std::max(4, static_cast<int>((cw - 20) * frac));
                        fillRoundedRect(renderer_, cx + 10, cy + 70, pwFill, 4, 2, accent_);
                    }

                    std::string dispTitle = (!e.seriesName.empty()) ? e.seriesName : e.title;
                    std::string dispSub = e.completed ? tr("Já visto • Rever", "Watched • Replay") : formatTimeSec(e.positionSec);
                    if (e.category == hajin::MediaCategory::Series && e.episode > 0) {
                        char epBuf[32];
                        std::snprintf(epBuf, sizeof(epBuf), "%s%d E%02d • ",
                                      tr("T", "S"), std::max(1, e.season), e.episode);
                        dispSub = std::string(epBuf) + dispSub;
                    }
                    text_.draw(text_.small(), dispTitle, cx + 10, cy + 84, COL_TEXT, cw - 20);
                    text_.draw(text_.small(), dispSub, cx + 10, cy + 105, e.completed ? COL_GREEN : accentBright_, cw - 20);
                }
                nextRowY = 368;
            } else {
                // Clean compact top banner showing where Watch History will appear above the Catalog
                fillRoundedRect(renderer_, 28, nextRowY, SCREEN_W - 56, 36, 14, COL_SURFACE);
                strokeRoundedRect(renderer_, 28, nextRowY, SCREEN_W - 56, 36, 14, COL_BORDER);
                text_.draw(text_.small(),
                           tr("Histórico — Seus filmes e séries assistidos e exatamente onde você parou aparecerão aqui em cima!",
                              "History — Your watched movies & series and where you stopped will appear right here at the top!"),
                           44, nextRowY + 9, COL_TEXT_MUTED, SCREEN_W - 88);
                nextRowY = 246;
            }

            // ROW 1 (LOGO ABAIXO!): Todo o Catálogo — Temas & Ranking (12 categorias: Filmes, Séries, 2026, Desenho, Terror, Comédia...)
            text_.draw(text_.body(), tr("Catálogo — Temas & Ranking (12 categorias com [ZL/ZR])", "Catalog — Themes & Ranking (12 themes w/ [ZL/ZR])"), 28, nextRowY, COL_TEXT);

            struct CatCardSpec { const char* pt; const char* en; const char* icon; SDL_Color tint; };
            static const CatCardSpec specs[6] = {
                {"★ Melhores",  "★ Top Rated", "★",  {214, 158,  52, 255}},
                {"Séries 2026", "2026 Picks",  "26", { 84, 152, 232, 255}},
                {"Séries",      "Series",      "S",  {136, 118, 224, 255}},
                {"Desenho",     "Cartoons",    "D",  {224, 128, 112, 255}},
                {"Terror",      "Horror",      "T",  {184,  88, 102, 255}},
                {"Comédia",     "Comedy",      "C",  { 68, 174, 154, 255}}
            };

            int catCardY = nextRowY + 26;
            for (int i = 0; i < 6; ++i) {
                int cx = 28 + i * 206;
                int cy = catCardY;
                int cw = 194;
                int chH = 82;
                bool sel = (catalogHubRow_ == 1 && catalogCatCardIdx_ == i);

                if (sel) cy -= uiLift(5);
                drawSoftCardShadow(renderer_, cx, cy, cw, chH, 18);
                SDL_Color subtleBg = sel
                    ? mixColor(COL_CARD_FOCUS, specs[i].tint, g_lightTheme ? 0.12 : 0.20)
                    : mixColor(COL_CARD, specs[i].tint, g_lightTheme ? 0.04 : 0.08);
                fillRoundedRect(renderer_, cx, cy, cw, chH, 18, subtleBg);

                if (sel) {
                    drawFocusEffect(renderer_, cx, cy, cw, chH, 18, accent_, accentBright_, uiPulse(now, 220.0));
                } else {
                    strokeRoundedRect(renderer_, cx, cy, cw, chH, 18, COL_BORDER);
                }

                // Subtle thin muted left indicator bar + soft pastel circular icon badge
                SDL_Color softTone = mixColor(specs[i].tint, accent_, 0.25);
                fillRoundedRect(renderer_, cx + 10, cy + 20, 3, chH - 40, 2,
                                sel ? accent_ : mixColor(COL_BORDER, softTone, 0.55));
                SDL_Color badgeBg = mixColor(COL_PANEL, softTone, g_lightTheme ? 0.20 : 0.30);
                SDL_Color iconFg  = g_lightTheme ? mixColor(softTone, COL_TEXT, 0.32) : mixColor(softTone, COL_WHITE, 0.35);
                fillCircle(renderer_, cx + 38, cy + chH / 2, 18, badgeBg);
                text_.draw(text_.small(), specs[i].icon, cx + 38, cy + chH / 2 - 9, iconFg, 0, true);

                text_.draw(text_.body(), isEn() ? specs[i].en : specs[i].pt, cx + 64, cy + 20, COL_TEXT, cw - 72);
                std::string cnt = std::to_string(catCounts_[i]) + tr(" títulos", " titles");
                text_.draw(text_.small(), cnt, cx + 64, cy + 48, COL_TEXT_DIM, cw - 72);
            }
            nextRowY = catCardY + 96;

            // ROW 2 (LOGO ABAIXO!): Em alta — Filmes & Séries (Apenas VOD!)
            text_.draw(text_.body(), tr("Em alta — Filmes & Séries", "Trending — Movies & Series"), 28, nextRowY, COL_TEXT);
            if (catalogTrending_.empty()) {
                text_.draw(text_.small(),
                           tr("Carregue um catálogo na aba Config para ver os destaques aqui.",
                              "Load a catalog in Config tab to see trending titles here."),
                           28, nextRowY + 34, COL_TEXT_DIM);
            } else {
                constexpr int visTrend = 6;
                int cardY = nextRowY + 26;
                int cardH = std::min(156, SCREEN_H - 58 - cardY);
                for (int i = 0; i < visTrend; ++i) {
                    int idx = catalogTrendScroll_ + i;
                    if (idx >= static_cast<int>(catalogTrending_.size())) break;
                    const auto& it = catalogTrending_[idx];
                    bool sel = (catalogHubRow_ == 2 && catalogTrendIdx_ == idx);
                    int cx = 28 + i * 206;
                    int cy = cardY - (sel ? uiLift(7) : 0);
                    int cw = 194;

                    drawSoftCardShadow(renderer_, cx, cy, cw, cardH, 16);
                    fillRoundedRect(renderer_, cx, cy, cw, cardH, 16, sel ? COL_CARD_FOCUS : COL_CARD);
                    if (sel) {
                        drawFocusEffect(renderer_, cx, cy, cw, cardH, 16, accent_, accentBright_, uiPulse(now, 220.0));
                    } else {
                        strokeRoundedRect(renderer_, cx, cy, cw, cardH, 16, COL_BORDER);
                    }

                    int artH = std::max(54, cardH - 56);
                    fillRoundedRect(renderer_, cx + 6, cy + 6, cw - 12, artH, 12, sel ? accentSoft_ : COL_PANEL);

                    std::string ttl = it.isSeries ? allSeries_[it.index].name : channels_[it.index].title;
                    std::string grp = it.isSeries ? allSeries_[it.index].group : channels_[it.index].group;
                    {
                        std::string pUrl = it.isSeries ? allSeries_[it.index].poster : channels_[it.index].logo;
                        std::string pKey = (it.isSeries ? "s:" : "m:") + ttl;
                        int pw = 0, ph = 0;
                        SDL_Texture* pTex = posterCache_.getOrRequest(pKey, pUrl, ttl, it.isSeries, pw, ph);
                        if (pTex) {
                            drawCoverPoster(renderer_, pTex, pw, ph, cx + 6, cy + 6, cw - 12, artH, false);
                            strokeRoundedRect(renderer_, cx + 6, cy + 6, cw - 12, artH, 12, sel ? accent_ : COL_BORDER);
                        }
                    }
                    if (sel) {
                        fillCircle(renderer_, cx + cw / 2, cy + 6 + artH / 2, 18, SDL_Color{accent_.r, accent_.g, accent_.b, 228});
                        drawPlayIcon(renderer_, cx + cw / 2, cy + 6 + artH / 2, 12, COL_WHITE);
                    }
                    int bx = cx + 12;
                    drawBadge(renderer_, text_,
                              it.isSeries ? tr("SÉRIE", "SERIES") : tr("FILME", "MOVIE"),
                              bx, cy + 12, it.isSeries ? accent_ : SDL_Color{0, 152, 168, 255}, COL_WHITE, bx);

                    text_.draw(text_.small(), ttl, cx + 10, cy + artH + 12, COL_TEXT, cw - 20);
                    text_.draw(text_.small(), grp, cx + 10, cy + artH + 32, sel ? accentBright_ : COL_TEXT_DIM, cw - 20);
                }
                drawCarouselDots(renderer_, SCREEN_W / 2, cardY + cardH + 6,
                                 static_cast<int>(catalogTrending_.size()), catalogTrendIdx_, accent_);
            }

            renderFooter(tr("[Setas] Navegar   [A] Abrir   [Y] Favorito/Remover   [ZL/ZR] Categorias   [X] Buscar   [L/R] Abas",
                            "[D-Pad] Browse   [A] Open   [Y] Fav/Remove   [ZL/ZR] Categories   [X] Search   [L/R] Tabs"),
                         "HajinTV v5.1.1");
            return;
        }

        // SUB-CATEGORY / THEME VITRINE 3D (HORIZONTAL ZOOM COVERFLOW + RIGHT DETAIL SIDEBAR!)
        int totalItems = static_cast<int>(catalogSubItems_.size());
        if (catalogShowcaseMode_) {
            // Left 3D Coverflow Stage (x: 28..768, y: 204..664)
            const int stX = 28, stY = 204, stW = 740, stH = 460;
            drawSoftCardShadow(renderer_, stX, stY, stW, stH, 20);
            fillRoundedRect(renderer_, stX, stY, stW, stH, 20, COL_SURFACE);
            strokeRoundedRect(renderer_, stX, stY, stW, stH, 20, COL_BORDER);
            drawFloatingParticles(renderer_, stX, stY, stW, stH, now, accent_);

            // Right Animated Detail Sidebar (x: 784..1252, y: 204..664)
            const int rpX = 784, rpY = 204, rpW = 468, rpH = 460;
            drawSoftCardShadow(renderer_, rpX, rpY, rpW, rpH, 20);
            fillRoundedRect(renderer_, rpX, rpY, rpW, rpH, 20, COL_SURFACE);
            strokeRoundedRect(renderer_, rpX, rpY, rpW, rpH, 20, accent_);

            if (totalItems == 0) {
                text_.draw(text_.heading(), tr("Nenhum título neste tema", "No titles in this theme"),
                           stX + stW / 2, stY + 195, COL_TEXT_MUTED, 0, true);
                text_.draw(text_.small(), tr("Use [ZL/ZR] para trocar de tema ou [B] para voltar.",
                                             "Use [ZL/ZR] to switch theme or [B] to go back."),
                           stX + stW / 2, stY + 232, COL_TEXT_DIM, 0, true);
            } else {
                catalogListIdx_ = std::clamp(catalogListIdx_, 0, totalItems - 1);
                Uint32 fEl = now - seriesFocusTick_;
                double zoomT = (g_effectsMode == 0 || fEl >= 220)
                                   ? 1.0
                                   : easeOutBack(static_cast<double>(fEl) / 220.0);
                double panelSlide = (g_effectsMode == 0 || fEl >= 200)
                                        ? 1.0
                                        : easeOutCubic(static_cast<double>(fEl) / 200.0);

                // Theme header inside Left Stage
                std::string stageHdr = std::string(catalogSubLabel(catalogSubView_)) + "  •  " +
                                       std::to_string(catalogListIdx_ + 1) + " / " + std::to_string(totalItems);
                text_.draw(text_.small(), stageHdr, stX + 20, stY + 14, accentBright_);
                text_.draw(text_.small(), tr("◀  [Setas] Passar lateralmente  ▶", "◀  [D-Pad] Browse Sideways  ▶"),
                           stX + stW - 224, stY + 14, COL_TEXT_DIM);

                // Draw 5 layered depth slots: back-to-front (-2, +2, -1, +1, 0 = ZOOMED HERO!)
                static constexpr int kSlotOrder[5] = {-2, 2, -1, 1, 0};
                const int stageCx = stX + stW / 2;
                const int stageCy = stY + 230;

                for (int s = 0; s < 5; ++s) {
                    int rel = kSlotOrder[s];
                    if (totalItems < 3 && std::abs(rel) > 1) continue;
                    if (totalItems < 2 && rel != 0) continue;
                    int idx = (catalogListIdx_ + rel + totalItems * 4) % totalItems;
                    const auto& it = catalogSubItems_[idx];

                    bool isCenter = (rel == 0);
                    int baseW = isCenter ? 214 : (std::abs(rel) == 1 ? 146 : 108);
                    int baseH = isCenter ? 314 : (std::abs(rel) == 1 ? 214 : 158);
                    if (isCenter) {
                        double sc = 0.88 + 0.12 * std::clamp(zoomT, 0.0, 1.08);
                        baseW = static_cast<int>(baseW * sc);
                        baseH = static_cast<int>(baseH * sc);
                    }
                    int offX = (rel == 0) ? 0 : (rel == -1 ? -194 : (rel == 1 ? 194 : (rel == -2 ? -304 : 304)));
                    int pxC = stageCx + offX - baseW / 2;
                    int pyC = stageCy - baseH / 2 - (isCenter ? uiLift(8) : 0);
                    if (isCenter && g_effectsMode == 3) {
                        applyChicleteSquash(fEl, pxC, pyC, baseW, baseH, 0.95);
                    }

                    drawSoftCardShadow(renderer_, pxC, pyC, baseW, baseH, isCenter ? 18 : 14);
                    fillRoundedRect(renderer_, pxC, pyC, baseW, baseH, isCenter ? 18 : 14,
                                    isCenter ? COL_CARD_FOCUS : COL_CARD);

                    std::string pTitle = it.isSeries ? allSeries_[it.index].name : channels_[it.index].title;
                    std::string pUrl   = it.isSeries ? allSeries_[it.index].poster : channels_[it.index].logo;
                    std::string pKey   = (it.isSeries ? "s:" : "m:") + pTitle;
                    int tw = 0, th = 0;
                    SDL_Texture* pTex = posterCache_.getOrRequest(pKey, pUrl, pTitle, it.isSeries, tw, th);
                    if (pTex) {
                        drawCoverPoster(renderer_, pTex, tw, th, pxC + 4, pyC + 4, baseW - 8, baseH - 8, false);
                    } else {
                        fillGradientRoundedRect(renderer_, pxC + 4, pyC + 4, baseW - 8, baseH - 8,
                                                isCenter ? 14 : 10,
                                                it.isSeries ? accentSoft_ : COL_PANEL, COL_SURFACE);
                        text_.draw(text_.small(), pTitle, pxC + baseW / 2, pyC + baseH / 2 - 10,
                                   COL_TEXT, baseW - 20, true);
                    }

                    // Depth veil on recessed side cards so the zoomed center poster pops unmistakably!
                    if (!isCenter) {
                        Uint8 veilA = (std::abs(rel) == 1) ? Uint8(75) : Uint8(135);
                        fillRoundedRect(renderer_, pxC + 4, pyC + 4, baseW - 8, baseH - 8, 10,
                                        SDL_Color{8, 10, 18, veilA});
                        strokeRoundedRect(renderer_, pxC, pyC, baseW, baseH, 14, COL_BORDER);
                    } else {
                        drawFocusEffect(renderer_, pxC, pyC, baseW, baseH, 18, accent_, accentBright_, pulse);
                        // Top-left Rank/Score pill on zoomed hero poster!
                        float rScore = computeItemRating(it.isSeries, it.index);
                        char sb[32];
                        if (catalogSubView_ == CatalogSubView::TopRanked) {
                            std::snprintf(sb, sizeof(sb), "#%d  ★ %.1f", idx + 1, rScore);
                        } else {
                            std::snprintf(sb, sizeof(sb), "★ %.1f", rScore);
                        }
                        int rbw = text_.measureWidth(text_.small(), sb) + 20;
                        fillRoundedRect(renderer_, pxC + 10, pyC + 10, rbw, 26, 13, SDL_Color{12, 16, 26, 228});
                        strokeRoundedRect(renderer_, pxC + 10, pyC + 10, rbw, 26, 13, COL_GOLD);
                        text_.draw(text_.small(), sb, pxC + 10 + rbw / 2, pyC + 15, COL_GOLD, 0, true);
                    }
                }

                // Bottom carousel title & pagination dots on Left Stage
                const auto& selIt = catalogSubItems_[catalogListIdx_];
                std::string selName = selIt.isSeries ? allSeries_[selIt.index].name : channels_[selIt.index].title;
                text_.draw(text_.body(), selName, stageCx, stY + stH - 54, COL_TEXT, stW - 60, true);
                drawCarouselDots(renderer_, stageCx, stY + stH - 22, totalItems, catalogListIdx_, accent_);

                // =====================================================================
                // RIGHT SLIDING DETAIL SIDEBAR (Descrição, Temporadas, Episódios, Ano, Ranking & Favoritar!)
                // =====================================================================
                int slideOff = static_cast<int>((1.0 - panelSlide) * 26.0);
                int rx = rpX + 22 + slideOff;
                int rw = rpW - 44;

                bool isFav = selIt.isSeries ? isSeriesFavorite(allSeries_[selIt.index])
                                            : channels_[selIt.index].isFavorite;
                float rScore = computeItemRating(selIt.isSeries, selIt.index);
                std::string grp = selIt.isSeries ? allSeries_[selIt.index].group : channels_[selIt.index].group;
                std::string yr = selIt.isSeries ? allSeries_[selIt.index].year
                                                : hajin::extractYearFromTitle(channels_[selIt.index].title);
                PosterCache::MediaMeta meta;
                bool hasMeta = selIt.isSeries && posterCache_.getMeta("s:" + selName, meta);
                if (yr.empty() && hasMeta && !meta.year.empty()) yr = meta.year;
                if (yr.empty()) yr = tr("Clássico", "Classic");

                int epCount = 0;
                int seasonCount = 1;
                if (selIt.isSeries) {
                    const auto& sg = allSeries_[selIt.index];
                    epCount = sg.episodesLoaded ? static_cast<int>(sg.episodeIndices.size()) : sg.remoteEpisodeCount;
                    if (sg.episodesLoaded && !sg.seasons.empty()) {
                        seasonCount = static_cast<int>(sg.seasons.size());
                    } else if (epCount > 0) {
                        seasonCount = std::max(1, (epCount + 11) / 12);
                    }
                }

                // 1) Top Badges Row: Type + Ranking ★ + Favorite star
                int bxx = rx;
                drawBadge(renderer_, text_,
                          selIt.isSeries ? tr("SÉRIE", "SERIES") : tr("FILME", "MOVIE"),
                          bxx, rpY + 18, selIt.isSeries ? accent_ : SDL_Color{0, 152, 168, 255}, COL_WHITE, bxx);
                char rankTxt[32];
                std::snprintf(rankTxt, sizeof(rankTxt), "★ %.1f / 10", rScore);
                drawBadge(renderer_, text_, rankTxt, bxx, rpY + 18, SDL_Color{56, 44, 12, 255}, COL_GOLD, bxx);
                if (isFav) {
                    drawBadge(renderer_, text_, tr("★ FAVORITO", "★ SAVED"), bxx, rpY + 18, COL_GOLD, SDL_Color{16, 14, 10, 255}, bxx);
                }

                // 2) Title (wrapped up to 2 crisp lines)
                int titleLines = drawWrappedText(text_.heading(), selName, rx, rpY + 56, rw, 26, 2, COL_TEXT);
                int metaY = rpY + 66 + titleLines * 26;

                // 3) 3 Clean Metadata Stat Boxes (Lançamento | Temporadas | Episódios)
                int boxW = (rw - 16) / 3;
                struct StatBox { const char* lbl; std::string val; };
                StatBox stats[3] = {
                    {tr("LANÇAMENTO", "RELEASE"), yr},
                    {selIt.isSeries ? tr("TEMPORADAS", "SEASONS") : tr("FORMATO", "FORMAT"),
                     selIt.isSeries ? (std::to_string(seasonCount) + (seasonCount == 1 ? " temp." : " temps."))
                                    : tr("Filme HD", "HD Movie")},
                    {selIt.isSeries ? tr("EPISÓDIOS", "EPISODES") : tr("CATEGORIA", "GENRE"),
                     selIt.isSeries ? (epCount > 0 ? (std::to_string(epCount) + " eps") : tr("Sob demanda", "On demand"))
                                    : grp}
                };
                for (int b = 0; b < 3; ++b) {
                    int sbx = rx + b * (boxW + 8);
                    fillRoundedRect(renderer_, sbx, metaY, boxW, 56, 12, COL_PANEL);
                    strokeRoundedRect(renderer_, sbx, metaY, boxW, 56, 12, COL_BORDER);
                    text_.draw(text_.small(), stats[b].lbl, sbx + 10, metaY + 8, COL_TEXT_DIM, boxW - 16);
                    text_.draw(text_.body(), stats[b].val, sbx + 10, metaY + 28,
                               b == 0 ? accentBright_ : COL_TEXT, boxW - 16);
                }

                // 4) Description / Synopsis Card
                int descY = metaY + 68;
                int descH = 384 - (descY - rpY);
                fillRoundedRect(renderer_, rx, descY, rw, descH, 14, COL_PANEL);
                strokeRoundedRect(renderer_, rx, descY, rw, descH, 14, COL_BORDER);
                text_.draw(text_.small(), tr("DESCRIÇÃO & SINOPSE", "DESCRIPTION & SYNOPSIS"),
                           rx + 14, descY + 10, accentBright_);

                std::string syn;
                if (hasMeta && !meta.summary.empty()) {
                    syn = meta.summary;
                } else if (selIt.isSeries) {
                    syn = isEn()
                              ? (selName + " (" + yr + ") — " + grp + " series with " + std::to_string(seasonCount) +
                                 " season(s) and " + std::to_string(std::max(1, epCount)) +
                                 " episodes ready to stream on Nintendo Switch. Favorite with [Y] to boost its Ranking!")
                              : (selName + " (" + yr + ") — Série de " + grp + " com " + std::to_string(seasonCount) +
                                 (seasonCount == 1 ? " temporada e " : " temporadas e ") +
                                 std::to_string(std::max(1, epCount)) +
                                 " episódios prontos no Switch. Aperte [Y] para favoritar e subir no Ranking!");
                } else {
                    syn = isEn()
                              ? (selName + " (" + yr + ") — Full " + grp +
                                 " feature ready for instant playback on HajinTV Switch. Favorite with [Y] to boost its Ranking!")
                              : (selName + " (" + yr + ") — Filme completo da categoria " + grp +
                                 " pronto para assistir em tela cheia no HajinTV. Aperte [Y] para favoritar e subir no Ranking!");
                }
                int maxDescLines = std::max(3, (descH - 40) / 22);
                drawWrappedText(text_.small(), syn, rx + 14, descY + 34, rw - 28, 22, maxDescLines, COL_TEXT_MUTED);

                // 5) Bottom Interactive Buttons inside Right Detail Sidebar
                int actY = rpY + rpH - 64;
                int btnW = (rw - 12) / 2;
                fillRoundedRect(renderer_, rx, actY, btnW, 48, 24, accent_);
                text_.draw(text_.body(),
                           selIt.isSeries ? tr("▶ [A] Episódios", "▶ [A] Episodes") : tr("▶ [A] Assistir", "▶ [A] Watch"),
                           rx + btnW / 2, actY + 12, COL_WHITE, btnW - 14, true);

                fillRoundedRect(renderer_, rx + btnW + 12, actY, btnW, 48, 24,
                                isFav ? SDL_Color{66, 52, 14, 255} : COL_CARD);
                strokeRoundedRect(renderer_, rx + btnW + 12, actY, btnW, 48, 24, isFav ? COL_GOLD : COL_BORDER);
                text_.draw(text_.small(),
                           isFav ? tr("★ Favorito [Y]", "★ Saved [Y]") : tr("☆ Favoritar [Y]", "☆ Favorite [Y]"),
                           rx + btnW + 12 + btnW / 2, actY + 15, isFav ? COL_GOLD : COL_TEXT, btnW - 14, true);
            }

            renderFooter(tr("[◀/▶] Passar lateral   [A] Abrir/Assistir   [Y] Favoritar (+Rank)   [ZL/ZR] 12 Temas   [-] Lista   [B] Voltar",
                            "[◀/▶] Browse Sideways   [A] Open/Watch   [Y] Favorite (+Rank)   [ZL/ZR] 12 Themes   [-] List   [B] Back"),
                         "HajinTV v5.1.1");
            return;
        }

        // SUB-CATEGORY / SEARCH RESULTS LIST VIEW
        int listX = 28, listY = 204, listW = SCREEN_W - 56, listH = 466;
        fillRoundedRect(renderer_, listX, listY, listW, listH, 20, COL_SURFACE);
        strokeRoundedRect(renderer_, listX, listY, listW, listH, 20, accent_);
        if (totalItems == 0) {
            text_.draw(text_.heading(),
                       tr("Nenhum título encontrado", "No titles found"),
                       SCREEN_W / 2, listY + 190, COL_TEXT_MUTED, 0, true);
            text_.draw(text_.small(),
                       tr("Pressione [B] para voltar ao Catálogo ou [-] para limpar a busca.",
                          "Press [B] to return to Catalog or [-] to clear search."),
                       SCREEN_W / 2, listY + 226, COL_TEXT_DIM, 0, true);
        } else {
            constexpr int maxRows = 8;
            int ry = listY + 10;
            for (int i = 0; i < maxRows; ++i) {
                int idx = catalogListScroll_ + i;
                if (idx >= totalItems) break;
                const auto& it = catalogSubItems_[idx];
                bool sel = (idx == catalogListIdx_);

                int rx = listX + 12, rw = listW - 32, rh = 50;
                if (sel) {
                    Uint8 glowA = static_cast<Uint8>(45 + pulse * 55);
                    strokeRoundedRect(renderer_, rx - 2, ry - 2, rw + 4, rh + 4, 16,
                                      SDL_Color{accent_.r, accent_.g, accent_.b, glowA});
                }
                fillRoundedRect(renderer_, rx, ry, rw, rh, 14, sel ? COL_CARD_FOCUS : COL_CARD);
                strokeRoundedRect(renderer_, rx, ry, rw, rh, 14, sel ? accentBright_ : COL_BORDER);
                if (sel) {
                    fillRoundedRect(renderer_, rx + 4, ry + 8, 4, rh - 16, 2, accent_);
                    Uint32 fEl = now - seriesFocusTick_;
                    if (fEl < 380) {
                        double shT = static_cast<double>(fEl) / 380.0;
                        int shX = rx + 8 + static_cast<int>(shT * (rw - 76));
                        fillRoundedRect(renderer_, shX, ry + 4, 60, rh - 8, 10,
                                        SDL_Color{255, 255, 255, static_cast<Uint8>((1.0 - shT) * 70.0)});
                    }
                }

                if (it.isSeries) {
                    const auto& sg = allSeries_[it.index];
                    int pw = 0, ph = 0;
                    SDL_Texture* pTex = posterCache_.getOrRequest("s:" + sg.name, sg.poster, sg.name, true, pw, ph);
                    int bx = rx + 14;
                    if (pTex) {
                        drawCoverPoster(renderer_, pTex, pw, ph, rx + 12, ry + 5, 30, 40, false);
                        strokeRoundedRect(renderer_, rx + 12, ry + 5, 30, 40, 6, sel ? accent_ : COL_BORDER);
                        bx = rx + 50;
                    }
                    drawBadge(renderer_, text_, tr("SÉRIE", "SERIES"), bx, ry + 14, accent_, COL_WHITE, bx);
                    text_.draw(text_.body(), sg.name, bx + 4, ry + 6, COL_TEXT, rw - 380);
                    std::string sub = sg.group + "  •  " +
                                      std::to_string(sg.episodesLoaded ? sg.episodeIndices.size()
                                                                       : static_cast<size_t>(sg.remoteEpisodeCount)) +
                                      tr(" episódios", " episodes");
                    text_.draw(text_.small(), sub, bx + 4, ry + 28, COL_TEXT_MUTED, rw - 340);

                    int rbx = rx + rw - 210;
                    if (isSeriesFavorite(sg)) {
                        drawBadge(renderer_, text_, "★ FAV", rbx, ry + 14, {66, 52, 14, 255}, COL_GOLD, rbx);
                    }
                    drawBadge(renderer_, text_, tr("EPISÓDIOS", "EPISODES"), rbx, ry + 14, accentSoft_, COL_TEXT, rbx);
                } else {
                    const auto& ch = channels_[it.index];
                    int bx = rx + 14;
                    if (!ch.logo.empty()) {
                        int pw = 0, ph = 0;
                        SDL_Texture* pTex = posterCache_.getOrRequest("m:" + ch.title, ch.logo, "", false, pw, ph);
                        if (pTex) {
                            drawCoverPoster(renderer_, pTex, pw, ph, rx + 12, ry + 5, 30, 40, false);
                            strokeRoundedRect(renderer_, rx + 12, ry + 5, 30, 40, 6, sel ? accent_ : COL_BORDER);
                            bx = rx + 50;
                        }
                    }
                    drawBadge(renderer_, text_, tr("FILME", "MOVIE"), bx, ry + 14, {0, 142, 158, 255}, COL_WHITE, bx);
                    text_.draw(text_.body(), ch.title, bx + 4, ry + 6, COL_TEXT, rw - 380);
                    text_.draw(text_.small(), ch.group, bx + 4, ry + 28, COL_TEXT_MUTED, rw - 380);

                    int rbx = rx + rw - 220;
                    const auto* hist = findHistoryByUrl(ch.url);
                    if (hist) {
                        if (hist->completed) {
                            drawBadge(renderer_, text_, tr("✓ VISTO", "✓ SEEN"), rbx, ry + 14,
                                      {20, 62, 42, 255}, COL_GREEN, rbx);
                        } else if (hist->positionSec >= 5.0) {
                            drawBadge(renderer_, text_, formatTimeSec(hist->positionSec), rbx, ry + 14,
                                      accentSoft_, accentBright_, rbx);
                            if (hist->durationSec > 0.0) {
                                double frac = std::clamp(hist->positionSec / hist->durationSec, 0.0, 1.0);
                                fillRoundedRect(renderer_, rx + 12, ry + rh - 5, rw - 24, 3, 1, COL_PANEL);
                                fillRoundedRect(renderer_, rx + 12, ry + rh - 5,
                                                std::max(3, static_cast<int>((rw - 24) * frac)), 3, 1, accent_);
                            }
                        }
                    }
                    if (ch.isFavorite) {
                        drawBadge(renderer_, text_, "★ FAV", rbx, ry + 14, {66, 52, 14, 255}, COL_GOLD, rbx);
                    }
                }

                ry += 56;
            }

            if (totalItems > maxRows) {
                int trackH = maxRows * 56 - 6;
                int thumbH = std::max(28, (trackH * maxRows) / totalItems);
                int maxScroll = totalItems - maxRows;
                int thumbY = listY + 10 + ((trackH - thumbH) * catalogListScroll_) / std::max(1, maxScroll);
                fillRoundedRect(renderer_, listX + listW - 12, listY + 10, 6, trackH, 3, COL_PANEL);
                fillRoundedRect(renderer_, listX + listW - 12, thumbY, 6, thumbH, 3, accent_);
            }
        }

        renderFooter(tr("[A] Abrir/Assistir   [Y] Favorito   [Esq/Dir] Página   [ZL/ZR] Categoria   [X] Buscar   [B] Voltar",
                        "[A] Open/Watch   [Y] Favorite   [Left/Right] Page   [ZL/ZR] Category   [X] Search   [B] Back"),
                     std::to_string(totalItems) + tr(" resultados", " results"));
    }

    // SaimoTV-inspired Live TV Tab: Live Video playing full-bleed behind translucent "Canais" drawer + bottom bar!
    void renderLiveTvTab(Uint32 now) {
        SDL_Rect fullRect{0, 0, SCREEN_W, SCREEN_H};
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, {5, 7, 12, 255});

        bool renderedVideo = false;
        hajin::PlayerState st = player_.state();
        hajin::StreamInfo info = player_.getInfo();
        if (liveInlinePlaying_) {
            renderedVideo = player_.render(renderer_, fullRect, aspectMode_);
        }

        if (!renderedVideo) {
            int centerAreaX = liveFullscreen_ ? (SCREEN_W / 2) : 810;
            if (liveInlinePlaying_ && st == hajin::PlayerState::Opening) {
                fillRoundedRect(renderer_, centerAreaX - 240, 290, 480, 140, 20, SDL_Color{12, 16, 26, 232});
                strokeRoundedRect(renderer_, centerAreaX - 240, 290, 480, 140, 20, accent_);
                int dots = (now / 320) % 4;
                std::string ld = std::string(tr("Sintonizando canal", "Tuning channel")) +
                                 std::string(static_cast<size_t>(dots), '.');
                text_.draw(text_.heading(), ld, centerAreaX, 322, mixColor(accent_, COL_WHITE, 0.35), 0, true);
                text_.draw(text_.body(), info.title, centerAreaX, 366, COL_WHITE, 440, true);
            } else if (liveInlinePlaying_ && st == hajin::PlayerState::Error) {
                fillRoundedRect(renderer_, centerAreaX - 260, 285, 520, 155, 20, SDL_Color{24, 15, 22, 240});
                strokeRoundedRect(renderer_, centerAreaX - 260, 285, 520, 155, 20, COL_LIVE_RED);
                text_.draw(text_.heading(), tr("Sinal indisponível", "Stream unavailable"),
                           centerAreaX, 312, COL_LIVE_RED, 0, true);
                text_.draw(text_.small(), info.errorMessage, centerAreaX, 354, SDL_Color{200, 210, 226, 255}, 480, true);
                text_.draw(text_.small(),
                           liveTotalSources_ > 1
                               ? tr("Pressione [-] para tentar outra fonte ou escolha outro canal",
                                    "Press [-] to try another source or select another channel")
                               : tr("Escolha outro canal na lista à esquerda",
                                    "Select another channel from the list on the left"),
                           centerAreaX, 392, mixColor(accent_, COL_WHITE, 0.35), 480, true);
            } else if (!liveInlinePlaying_) {
                text_.draw(text_.heading(),
                           liveFilteredIndices_.empty()
                               ? tr("Nenhum canal ao vivo carregado", "No live channels loaded")
                               : tr("Selecione um canal na lista ao lado", "Select a channel on the left"),
                           centerAreaX, 336, SDL_Color{180, 192, 210, 255}, 0, true);
            }
        }

        int64_t liveNowTs = static_cast<int64_t>(std::time(nullptr));
        bool showFsHud = (now < liveHudUntil_) || (st == hajin::PlayerState::Paused);
        if (!liveFullscreen_) {
            renderTopBar(now);
        } else if (showFsHud && livePlayingChannelIdx_ >= 0 &&
                   livePlayingChannelIdx_ < static_cast<int>(channels_.size())) {
            const auto& ch = channels_[livePlayingChannelIdx_];
            const auto* curProg = getCurrentEpgProgramForChannel(static_cast<size_t>(livePlayingChannelIdx_), liveNowTs);
            fillRoundedRect(renderer_, 14, 10, SCREEN_W - 28, 66, 18, SDL_Color{8, 11, 18, 215});
            strokeRoundedRect(renderer_, 14, 10, SCREEN_W - 28, 66, 18, SDL_Color{accent_.r, accent_.g, accent_.b, 120});
            int bx = 28;
            drawBadge(renderer_, text_, tr("● AGORA", "● LIVE"), bx, 18, COL_LIVE_RED, COL_WHITE, bx);
            text_.draw(text_.heading(), curProg ? curProg->title : ch.title, bx + 4, 16, COL_WHITE, 640);
            std::string subNow = ch.title + "  •  " + ch.group;
            if (curProg) {
                subNow = formatClockHHMM(curProg->startUnix) + " - " + formatClockHHMM(curProg->endUnix) +
                         "  •  " + ch.title;
            }
            text_.draw(text_.small(), subNow, 28, 46, SDL_Color{186, 198, 218, 255}, 620);
            std::string fsHint = tr("[B] Mostrar Canais   [Cima/Baixo] Trocar Canal   [-] Trocar Fonte",
                                    "[B] Show Channels   [Up/Down] Switch Channel   [-] Switch Source");
            int fhw = text_.measureWidth(text_.small(), fsHint);
            text_.draw(text_.small(), fsHint, SCREEN_W - 30 - fhw, 28, SDL_Color{186, 198, 218, 255});
        }

        // Left Translucent "Canais" Drawer (adapts cleanly to Light & Dark theme!)
        if (!liveFullscreen_ && liveSidebarOpen_) {
            const int sx = 14, sy = 82, sw = 326, sh = 576;
            SDL_Color drawerBg = g_lightTheme ? SDL_Color{247, 248, 250, 238} : SDL_Color{8, 9, 13, 238};
            SDL_Color drawerBd = g_lightTheme ? COL_BORDER : SDL_Color{38, 44, 58, 210};
            fillRoundedRect(renderer_, sx, sy, sw, sh, 16, drawerBg);
            strokeRoundedRect(renderer_, sx, sy, sw, sh, 16, drawerBd);

            text_.draw(text_.title(), tr("Canais", "Channels"), sx + 16, sy + 12, COL_TEXT);
            int totalCh = static_cast<int>(liveFilteredIndices_.size());
            int curNum = (totalCh > 0) ? (liveSelectedIdx_ + 1) : 0;
            std::string totStr = " / " + std::to_string(totalCh);
            std::string curStr = std::to_string(curNum);
            int totW = text_.measureWidth(text_.small(), totStr);
            int curW = text_.measureWidth(text_.small(), curStr);
            text_.draw(text_.small(), totStr, sx + sw - 16 - totW, sy + 20, COL_TEXT_DIM);
            text_.draw(text_.small(), curStr, sx + sw - 16 - totW - curW, sy + 20, accentBright_);

            fillRoundedRect(renderer_, sx + 12, sy + 46, sw - 24, 30, 15, COL_CARD);
            strokeRoundedRect(renderer_, sx + 12, sy + 46, sw - 24, 30, 15, COL_BORDER);
            std::string sTxt = searchQuery_.empty()
                                   ? tr("Buscar canal... [-]", "Search channel... [-]")
                                   : searchQuery_;
            text_.draw(text_.small(), sTxt, sx + 22, sy + 52,
                       searchQuery_.empty() ? COL_TEXT_DIM : COL_TEXT, sw - 44);

            int px = sx + 12;
            int py = sy + 84;
            for (int i = liveCatScroll_; i < static_cast<int>(liveCategories_.size()); ++i) {
                bool active = (i == liveCatIdx_);
                std::string lbl = liveCategories_[i];
                int pw = std::min(112, text_.measureWidth(text_.small(), lbl) + 20);
                if (px + pw > sx + sw - 10) break;
                fillRoundedRect(renderer_, px, py, pw, 26, 13, active ? accent_ : COL_PANEL);
                if (!active) strokeRoundedRect(renderer_, px, py, pw, 26, 13, COL_BORDER);
                text_.draw(text_.small(), lbl, px + pw / 2, py + 4,
                           active ? COL_WHITE : COL_TEXT_MUTED, pw - 8, true);
                px += pw + 6;
            }

            constexpr int maxVisible = 9;
            int rowY = sy + 120;
            for (int i = 0; i < maxVisible; ++i) {
                int idx = liveScroll_ + i;
                if (idx >= totalCh) break;
                size_t chIdx = liveFilteredIndices_[idx];
                const auto& ch = channels_[chIdx];
                bool sel = (idx == liveSelectedIdx_);
                bool playingNow = liveInlinePlaying_ && (static_cast<int>(chIdx) == livePlayingChannelIdx_);

                if (sel) {
                    fillRoundedRect(renderer_, sx + 10, rowY, sw - 20, 46, 10, COL_CARD_FOCUS);
                    strokeRoundedRect(renderer_, sx + 10, rowY, sw - 20, 46, 10, accent_);
                } else if (playingNow) {
                    fillRoundedRect(renderer_, sx + 10, rowY, sw - 20, 46, 10, COL_PANEL);
                }

                char numBuf[12];
                std::snprintf(numBuf, sizeof(numBuf), "%d", idx + 1);
                text_.draw(text_.small(), numBuf, sx + 18, rowY + 14,
                           (sel || playingNow) ? accentBright_ : COL_TEXT_DIM);

                int icx = sx + 64, icy = rowY + 23;
                fillCircle(renderer_, icx, icy, 14, sel ? accentSoft_ : COL_PANEL);
                strokeCircle(renderer_, icx, icy, 14, 1, (sel || playingNow) ? accent_ : COL_BORDER);
                if (!ch.logo.empty()) {
                    int lw = 0, lh = 0;
                    SDL_Texture* lTex = posterCache_.getOrRequest("c:" + ch.title, ch.logo, "", false, lw, lh);
                    if (lTex) {
                        drawCoverPoster(renderer_, lTex, lw, lh, icx - 11, icy - 11, 22, 22, true);
                    }
                }
                std::string initTxt = ch.title.size() >= 2 ? ch.title.substr(0, 2) : ch.title;
                text_.draw(text_.small(), initTxt, icx, icy - 9, COL_TEXT, 0, true);

                const auto* curProg = getCurrentEpgProgramForChannel(chIdx, liveNowTs);
                text_.draw(text_.small(), ch.title, sx + 86, rowY + 6, COL_TEXT, sw - 122);
                text_.draw(text_.small(),
                           curProg ? curProg->title : (playingNow ? tr("Ao vivo agora", "Live now") : ch.group),
                           sx + 86, rowY + 23,
                           playingNow ? accentBright_ : COL_TEXT_DIM, sw - 122);

                double epgFrac = playingNow ? 1.0 : 0.33;
                if (curProg && curProg->endUnix > curProg->startUnix) {
                    epgFrac = std::clamp(
                        static_cast<double>(liveNowTs - curProg->startUnix) /
                            static_cast<double>(curProg->endUnix - curProg->startUnix),
                        0.05, 1.0);
                }
                fillRect(renderer_, sx + 86, rowY + 41, sw - 112, 2, {34, 44, 66, 200});
                fillRect(renderer_, sx + 86, rowY + 41,
                         static_cast<int>((sw - 112) * epgFrac), 2,
                         (sel || playingNow) ? accent_ : SDL_Color{70, 92, 128, 180});

                if (ch.isFavorite) {
                    text_.draw(text_.small(), "★", sx + sw - 28, rowY + 13, COL_GOLD);
                }

                rowY += 49;
            }
        }

        // Bottom Live Control Bar (adapts cleanly to Light & Dark theme)
        if (!liveFullscreen_ || showFsHud) {
            SDL_Color barBg = g_lightTheme ? SDL_Color{247, 248, 250, 240} : SDL_Color{6, 8, 11, 234};
            fillRect(renderer_, 0, SCREEN_H - 54, SCREEN_W, 54, barBg);
            fillRect(renderer_, 0, SCREEN_H - 54, SCREEN_W, 1, COL_BORDER);

            fillRoundedRect(renderer_, 18, SCREEN_H - 42, 48, 30, 12, !liveFullscreen_ ? accentSoft_ : COL_PANEL);
            strokeRoundedRect(renderer_, 18, SCREEN_H - 42, 48, 30, 12, !liveFullscreen_ ? accent_ : COL_BORDER);
            fillRect(renderer_, 32, SCREEN_H - 34, 20, 2, COL_TEXT);
            fillRect(renderer_, 32, SCREEN_H - 28, 20, 2, COL_TEXT);
            fillRect(renderer_, 32, SCREEN_H - 22, 20, 2, COL_TEXT);

            fillRoundedRect(renderer_, 76, SCREEN_H - 42, 46, 30, 12, COL_PANEL);
            strokeRoundedRect(renderer_, 76, SCREEN_H - 42, 46, 30, 12, COL_BORDER);
            if (st == hajin::PlayerState::Paused) drawPlayIcon(renderer_, 99, SCREEN_H - 27, 12, COL_TEXT);
            else drawPauseIcon(renderer_, 99, SCREEN_H - 27, 12, COL_TEXT);

            fillRoundedRect(renderer_, 130, SCREEN_H - 42, 46, 30, 12, COL_PANEL);
            strokeRoundedRect(renderer_, 130, SCREEN_H - 42, 46, 30, 12, COL_BORDER);
            text_.draw(text_.small(), ">>", 153, SCREEN_H - 36, COL_TEXT, 0, true);

            int bx = 192;
            std::string qual = (info.height > 0) ? (std::to_string(info.height) + "p") : "HD";
            drawBadge(renderer_, text_, qual, bx, SCREEN_H - 38, COL_PANEL, COL_TEXT, bx);

            std::string srcBadge = std::string(tr("Fonte ", "Src ")) +
                                   std::to_string(liveActiveSourceIdx_ + 1) + "/" +
                                   std::to_string(std::max(1, liveTotalSources_));
            drawBadge(renderer_, text_, srcBadge, bx, SCREEN_H - 38, COL_PANEL, COL_TEXT_MUTED, bx);

            drawBadge(renderer_, text_, tr("● AO VIVO", "● LIVE"), bx, SCREEN_H - 38,
                      {18, 56, 40, 255}, COL_GREEN, bx);

            std::string volTxt = player_.isMuted()
                                     ? tr("Mudo", "Muted")
                                     : (std::to_string(player_.volumePercent()) + "%");
            text_.draw(text_.small(), volTxt, bx + 8, SCREEN_H - 35, COL_TEXT_MUTED);
            int vbX = bx + 56, vbY = SCREEN_H - 28, vbW = 76;
            fillRoundedRect(renderer_, vbX, vbY, vbW, 6, 3, COL_PANEL);
            int volFill = (vbW * (player_.isMuted() ? 0 : player_.volumePercent())) / 100;
            if (volFill > 0) fillRoundedRect(renderer_, vbX, vbY, std::max(6, volFill), 6, 3, COL_TEXT);

            std::string rHint = liveFullscreen_
                                    ? tr("[B] Canais   [Cima/Baixo] Zapping   [-] Fonte",
                                         "[B] Channels   [Up/Down] Zap   [-] Source")
                                    : tr("[A] Assistir/Tela Cheia   [ZL/ZR] Categoria   [Y] Fav   [-] Fonte",
                                         "[A] Watch/Fullscreen   [ZL/ZR] Category   [Y] Fav   [-] Source");
            int rhw = text_.measureWidth(text_.small(), rHint);
            text_.draw(text_.small(), rHint, SCREEN_W - 156 - rhw, SCREEN_H - 35, COL_TEXT_DIM);

            fillRoundedRect(renderer_, SCREEN_W - 140, SCREEN_H - 42, 122, 30, 15, accentSoft_);
            strokeRoundedRect(renderer_, SCREEN_W - 140, SCREEN_H - 42, 122, 30, 15, accent_);
            text_.draw(text_.small(),
                       liveFullscreen_ ? tr("Canais [B]", "List [B]") : tr("Tela Cheia", "Fullscreen"),
                       SCREEN_W - 79, SCREEN_H - 35, COL_TEXT, 0, true);
        }
    }

    // SaimoTV-inspired Favorites Tab: Hero Banner + Filter Pills + Vertical Poster Row!
    void renderFavoritesTab(Uint32 now) {
        fillRect(renderer_, 0, 72, SCREEN_W, 204, COL_SURFACE);
        fillRect(renderer_, 0, 72, 6, 204, accent_);
        fillCircle(renderer_, SCREEN_W - 180, 175, 190, SDL_Color{accent_.r, accent_.g, accent_.b, 26});
        fillCircle(renderer_, SCREEN_W - 180, 175, 115, SDL_Color{accentBright_.r, accentBright_.g, accentBright_.b, 22});
        fillRect(renderer_, 0, 275, SCREEN_W, 1, COL_BORDER);

        if (!favoriteItems_.empty() && selectedFavIdx_ >= 0 &&
            selectedFavIdx_ < static_cast<int>(favoriteItems_.size())) {
            const auto& selItem = favoriteItems_[selectedFavIdx_];
            int bx = 36;
            std::string heroTitle;
            std::string heroDesc;

            if (selItem.isSeries) {
                const auto& sg = allSeries_[selItem.index];
                drawBadge(renderer_, text_, tr("Série", "Series"), bx, 96, accent_, COL_TEXT, bx);
                drawBadge(renderer_, text_, "★ FAV", bx, 96, {66, 52, 14, 255}, COL_GOLD, bx);
                if (!sg.year.empty()) {
                    drawBadge(renderer_, text_, sg.year, bx, 96, COL_PANEL, COL_TEXT_MUTED, bx);
                }
                std::string epBadge = sg.episodesLoaded
                                          ? (std::to_string(sg.seasons.size()) +
                                             (sg.seasons.size() == 1 ? tr(" temporada", " season") : tr(" temporadas", " seasons")))
                                          : (std::to_string(sg.remoteEpisodeCount) + tr(" episódios", " episodes"));
                drawBadge(renderer_, text_, epBadge, bx, 96, COL_PANEL, COL_TEXT_MUTED, bx);
                drawBadge(renderer_, text_, sg.group, bx, 96, COL_PANEL, accentBright_, bx);

                heroTitle = sg.name;
                heroDesc = tr("Série salva nos seus Favoritos. Pressione [A] para ver temporadas e episódios.",
                              "Saved in your Favorites. Press [A] to browse seasons and episodes.");
            } else {
                const auto& ch = channels_[selItem.index];
                bool isLive = (ch.category == hajin::MediaCategory::Live);
                drawBadge(renderer_, text_,
                          isLive ? tr("Ao Vivo", "Live TV") : tr("Filme", "Movie"),
                          bx, 96, isLive ? COL_LIVE_RED : accent_, COL_TEXT, bx);
                drawBadge(renderer_, text_, "★ FAV", bx, 96, {66, 52, 14, 255}, COL_GOLD, bx);
                drawBadge(renderer_, text_, ch.group, bx, 96, COL_PANEL, accentBright_, bx);

                heroTitle = ch.title;
                const auto* hist = findHistoryByUrl(ch.url);
                if (hist && !hist->completed && hist->positionSec >= 5.0) {
                    heroDesc = std::string(tr("Continuar exatamente de onde parou em ",
                                              "Resume right where you left off at ")) +
                               formatTimeSec(hist->positionSec) + ".";
                } else {
                    heroDesc = tr("Salvo nos seus Favoritos. Pressione [A] para assistir agora.",
                                  "Saved in your Favorites. Press [A] to watch now.");
                }
            }

            text_.draw(text_.hero(), heroTitle, 36, 128, COL_TEXT, 960);
            text_.draw(text_.body(), heroDesc, 36, 174, COL_TEXT_MUTED, 920);

            fillRoundedRect(renderer_, 36, 212, 214, 42, 21, accent_);
            drawPlayIcon(renderer_, 62, 233, 15, COL_WHITE);
            text_.draw(text_.body(),
                       selItem.isSeries ? tr("Abrir Série", "Open Series") : tr("Assistir Agora", "Watch Now"),
                       82, 222, COL_WHITE);

            fillRoundedRect(renderer_, 264, 212, 216, 42, 21, COL_PANEL);
            strokeRoundedRect(renderer_, 264, 212, 216, 42, 21, COL_BORDER);
            text_.draw(text_.small(), tr("[Y] Remover dos Favoritos", "[Y] Remove Favorite"),
                       372, 224, COL_TEXT_MUTED, 0, true);
        } else {
            text_.draw(text_.hero(), tr("Seus Favoritos", "Your Favorites"), 36, 118, COL_TEXT);
            text_.draw(text_.body(),
                       tr("Pressione [Y] em qualquer série, filme ou canal para guardar aqui igual ao SaimoTV.",
                          "Press [Y] on any series, movie or channel to save it here just like SaimoTV."),
                       36, 168, COL_TEXT_MUTED, 980);
        }

        text_.draw(text_.title(), tr("Favoritos", "Favorites"), 36, 286, COL_TEXT);
        std::string countsStr = std::to_string(favChannelCount_) +
                                tr(" canais • ", " channels • ") +
                                std::to_string(favVodCount_) +
                                tr(" filmes e séries", " movies & series");
        text_.draw(text_.small(), countsStr, 174, 296, COL_TEXT_MUTED);

        const char* pillLabels[3] = {
            tr("Tudo", "All"),
            tr("Canais", "Channels"),
            tr("Filmes e séries", "Movies & Series")
        };
        const int pillW[3] = {96, 114, 174};
        int px = 36;
        for (int i = 0; i < 3; ++i) {
            bool active = (selectedFavFilter_ == i);
            fillRoundedRect(renderer_, px, 334, pillW[i], 34, 17, active ? accentSoft_ : COL_PANEL);
            strokeRoundedRect(renderer_, px, 334, pillW[i], 34, 17, active ? accentBright_ : COL_BORDER);
            text_.draw(text_.small(), pillLabels[i], px + pillW[i] / 2, 342,
                       active ? COL_TEXT : COL_TEXT_MUTED, 0, true);
            px += pillW[i] + 10;
        }
        text_.draw(text_.small(), tr("[ZL/ZR] Filtrar", "[ZL/ZR] Filter"), px + 12, 342, COL_TEXT_DIM);

        if (favoriteItems_.empty()) {
            fillRoundedRect(renderer_, 36, 396, SCREEN_W - 72, 240, 20, COL_SURFACE);
            strokeRoundedRect(renderer_, 36, 396, SCREEN_W - 72, 240, 20, COL_BORDER);
            text_.draw(text_.heading(),
                       tr("Nenhum favorito neste filtro ainda", "No favorites in this filter yet"),
                       SCREEN_W / 2, 480, COL_TEXT_MUTED, 0, true);
            text_.draw(text_.small(),
                       tr("Vá até Séries ou Filmes e aperte [Y] para adicionar sua série favorita aqui!",
                          "Go to Series or Movies and press [Y] to add your favorite series here!"),
                       SCREEN_W / 2, 520, COL_TEXT_DIM, 0, true);
        } else {
            text_.draw(text_.small(),
                       selectedFavFilter_ == 1 ? tr("Canais favoritos", "Favorite channels")
                                               : tr("Filmes e séries", "Movies & series"),
                       36, 380, COL_TEXT_DIM);

            constexpr int visiblePosters = 5;
            int favCnt = static_cast<int>(favoriteItems_.size());
            int cardW = 228;
            int cardH = 248;
            int baseY = 408;
            double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(now) / 240.0);

            for (int i = 0; i < visiblePosters; ++i) {
                int idx = favScroll_ + i;
                if (idx >= favCnt) break;

                const auto& item = favoriteItems_[idx];
                bool sel = (idx == selectedFavIdx_);
                int cx = 36 + i * (cardW + 16);

                int liftY = 0;
                if (sel) {
                    Uint32 fEl = now - favFocusTick_;
                    double lt = (fEl < 180) ? easeOutBack(static_cast<double>(fEl) / 180.0) : 1.0;
                    liftY = -static_cast<int>(lt * 9.0);
                }
                int cy = baseY + liftY;

                if (sel) {
                    Uint8 glowA = static_cast<Uint8>(60 + pulse * 75);
                    strokeRoundedRect(renderer_, cx - 3, cy - 3, cardW + 6, cardH + 6, 21,
                                      SDL_Color{accent_.r, accent_.g, accent_.b, glowA});
                }

                fillRoundedRect(renderer_, cx, cy, cardW, cardH, 18, sel ? COL_CARD_FOCUS : COL_CARD);
                strokeRoundedRect(renderer_, cx, cy, cardW, cardH, 18, sel ? accentBright_ : COL_BORDER);

                SDL_Color artBg = sel ? accentSoft_ : COL_PANEL;
                fillRoundedRect(renderer_, cx + 8, cy + 8, cardW - 16, 166, 14, artBg);
                {
                    std::string fTitle = item.isSeries ? allSeries_[item.index].name : channels_[item.index].title;
                    std::string fUrl   = item.isSeries ? allSeries_[item.index].poster : channels_[item.index].logo;
                    bool fLive = (!item.isSeries && channels_[item.index].category == hajin::MediaCategory::Live);
                    std::string fKey = (item.isSeries ? "s:" : (fLive ? "c:" : "m:")) + fTitle;
                    int pw = 0, ph = 0;
                    SDL_Texture* pTex = posterCache_.getOrRequest(fKey, fUrl, fTitle, item.isSeries, pw, ph);
                    if (pTex) {
                        drawCoverPoster(renderer_, pTex, pw, ph, cx + 8, cy + 8, cardW - 16, 166, fLive);
                        strokeRoundedRect(renderer_, cx + 8, cy + 8, cardW - 16, 166, 14, sel ? accent_ : COL_BORDER);
                    } else {
                        fillCircle(renderer_, cx + cardW / 2, cy + 92, 46,
                                   SDL_Color{accent_.r, accent_.g, accent_.b, sel ? Uint8(75) : Uint8(36)});
                    }
                }
                if (sel) {
                    fillCircle(renderer_, cx + cardW / 2, cy + 92, 24, SDL_Color{accent_.r, accent_.g, accent_.b, 230});
                    drawPlayIcon(renderer_, cx + cardW / 2, cy + 92, 16, COL_WHITE);
                }

                std::string pTitle;
                std::string pType;
                std::string pBadge;
                SDL_Color badgeCol = accent_;

                if (item.isSeries) {
                    const auto& sg = allSeries_[item.index];
                    pTitle = sg.name;
                    pType = tr("Série", "Series");
                    pBadge = tr("SÉRIE", "SERIES");
                    badgeCol = accent_;
                } else {
                    const auto& ch = channels_[item.index];
                    bool isLive = (ch.category == hajin::MediaCategory::Live);
                    pTitle = ch.title;
                    pType = isLive ? tr("Ao Vivo", "Live TV") : tr("Filme", "Movie");
                    pBadge = isLive ? tr("AO VIVO", "LIVE") : tr("FILME", "MOVIE");
                    badgeCol = isLive ? COL_LIVE_RED : accent_;

                    const auto* hist = findHistoryByUrl(ch.url);
                    if (hist && hist->durationSec > 0.0) {
                        double frac = hist->completed ? 1.0 : std::clamp(hist->positionSec / hist->durationSec, 0.0, 1.0);
                        fillRoundedRect(renderer_, cx + 14, cy + 164, cardW - 28, 5, 2, SDL_Color{10, 13, 20, 190});
                        fillRoundedRect(renderer_, cx + 14, cy + 164,
                                        std::max(5, static_cast<int>((cardW - 28) * frac)), 5, 2,
                                        hist->completed ? COL_GREEN : accent_);
                    }
                }

                int bx = cx + 16;
                drawBadge(renderer_, text_, pBadge, bx, cy + 16, badgeCol, COL_WHITE, bx);
                drawBadge(renderer_, text_, "★", cx + cardW - 40, cy + 16, {66, 52, 14, 235}, COL_GOLD, bx);

                if (!sel && !pTitle.empty()) {
                    text_.draw(text_.body(), pTitle, cx + cardW / 2, cy + 80, COL_TEXT, cardW - 36, true);
                }

                text_.draw(text_.body(), pTitle, cx + 12, cy + 186, COL_TEXT, cardW - 24);
                text_.draw(text_.small(), pType, cx + 12, cy + 214, sel ? accentBright_ : COL_TEXT_MUTED, cardW - 24);
            }

            if (favCnt > visiblePosters) {
                std::string posStr = std::to_string(selectedFavIdx_ + 1) + " / " + std::to_string(favCnt);
                int pw = text_.measureWidth(text_.small(), posStr);
                text_.draw(text_.small(), posStr, SCREEN_W - 36 - pw, 380, COL_TEXT_MUTED);
            }
        }

        renderFooter(tr("[Esq/Dir] Navegar   [A] Abrir/Assistir   [Y] Remover favorito   [ZL/ZR] Filtro   [L/R] Abas",
                        "[Left/Right] Browse   [A] Open/Watch   [Y] Remove favorite   [ZL/ZR] Filter   [L/R] Tabs"),
                     "HajinTV v5.1.1");
    }

    void renderHistoryTab() {
        const int sideX = 24, sideY = 86, sideW = 294, sideH = 578;
        fillRoundedRect(renderer_, sideX, sideY, sideW, sideH, 20, COL_SURFACE);
        strokeRoundedRect(renderer_, sideX, sideY, sideW, sideH, 20,
                          focusPane_ == FocusPane::Groups ? accent_ : COL_BORDER);

        text_.draw(text_.small(), tr("HISTÓRICO", "WATCH HISTORY"), sideX + 16, sideY + 10, COL_TEXT_DIM);

        int continueCnt = 0, watchedCnt = 0;
        for (const auto& e : history_) {
            if (e.completed) ++watchedCnt;
            else if (e.category != hajin::MediaCategory::Live && e.positionSec >= 5.0) ++continueCnt;
        }

        const char* filterLabels[3] = {
            tr("Continuar Assistindo", "Continue Watching"),
            tr("Todo o Histórico", "All History"),
            tr("Já Assistidos", "Watched")
        };
        int filterCounts[3] = {continueCnt, static_cast<int>(history_.size()), watchedCnt};

        int fy = sideY + 38;
        for (int i = 0; i < 3; ++i) {
            bool sel = (selectedHistoryFilter_ == i);
            bool foc = sel && (focusPane_ == FocusPane::Groups);
            fillRoundedRect(renderer_, sideX + 10, fy, sideW - 20, 48, 12,
                            foc ? COL_CARD_FOCUS : (sel ? accentSoft_ : COL_CARD));
            if (sel) {
                strokeRoundedRect(renderer_, sideX + 10, fy, sideW - 20, 48, 12, foc ? accentBright_ : accent_);
            }
            std::string cntStr = std::to_string(filterCounts[i]);
            int cw = text_.measureWidth(text_.small(), cntStr);
            text_.draw(text_.body(), filterLabels[i], sideX + 22, fy + 13,
                       sel ? COL_TEXT : COL_TEXT_MUTED, sideW - 52 - cw);
            text_.draw(text_.small(), cntStr, sideX + sideW - 20 - cw, fy + 15,
                       sel ? accentBright_ : COL_TEXT_DIM);
            fy += 56;
        }

        // Info card explaining auto-resume
        int tipY = fy + 24;
        fillRoundedRect(renderer_, sideX + 12, tipY, sideW - 24, 152, 16, COL_PANEL);
        strokeRoundedRect(renderer_, sideX + 12, tipY, sideW - 24, 152, 16, COL_BORDER);
        text_.draw(text_.small(), tr("Salvo automaticamente", "Auto-saved progress"),
                   sideX + 24, tipY + 14, accentBright_);
        text_.draw(text_.small(),
                   tr("Seu progresso em filmes e séries", "Your movie and series progress"),
                   sideX + 24, tipY + 42, COL_TEXT_MUTED, sideW - 48);
        text_.draw(text_.small(),
                   tr("é salvo a cada 10s no cartão SD.", "is saved every 10s on SD card."),
                   sideX + 24, tipY + 64, COL_TEXT_MUTED, sideW - 48);
        text_.draw(text_.small(),
                   tr("[A] Retoma de onde parou", "[A] Resumes where you left off"),
                   sideX + 24, tipY + 96, COL_TEXT, sideW - 48);
        text_.draw(text_.small(),
                   tr("[Y] Assiste desde o início", "[Y] Starts from 00:00"),
                   sideX + 24, tipY + 120, COL_TEXT_DIM, sideW - 48);

        // Right Pane: History items with Netflix/Prime Video progress bars
        const int mainX = 334, mainY = 86, mainW = 922, mainH = 578;
        fillRoundedRect(renderer_, mainX, mainY, mainW, mainH, 20, COL_SURFACE);
        strokeRoundedRect(renderer_, mainX, mainY, mainW, mainH, 20,
                          focusPane_ == FocusPane::Items ? accent_ : COL_BORDER);

        text_.draw(text_.small(), filterLabels[selectedHistoryFilter_], mainX + 18, mainY + 10, accentBright_);
        std::string cntInfo = std::to_string(filteredHistoryIndices_.size()) + tr(" item(ns)", " item(s)");
        int ciw = text_.measureWidth(text_.small(), cntInfo);
        text_.draw(text_.small(), cntInfo, mainX + mainW - 18 - ciw, mainY + 10, COL_TEXT_DIM);

        if (filteredHistoryIndices_.empty()) {
            text_.draw(text_.heading(),
                       tr("Nenhum histórico encontrado ainda", "No watch history yet"),
                       mainX + mainW / 2, mainY + 230, COL_TEXT_MUTED, 0, true);
            text_.draw(text_.small(),
                       tr("Assista a um filme ou série para continuar exatamente de onde parou.",
                          "Watch a movie or series to resume right where you left off."),
                       mainX + mainW / 2, mainY + 266, COL_TEXT_DIM, 0, true);
        } else {
            constexpr int maxVisible = 7;
            int iy = mainY + 36;
            for (int i = 0; i < maxVisible; ++i) {
                int idx = historyScroll_ + i;
                if (idx >= static_cast<int>(filteredHistoryIndices_.size())) break;

                const auto& e = history_[filteredHistoryIndices_[idx]];
                bool isSel = (idx == selectedHistoryIdx_) && (focusPane_ == FocusPane::Items);

                fillRoundedRect(renderer_, mainX + 12, iy, mainW - 32, 68, 14, isSel ? COL_CARD_FOCUS : COL_CARD);
                if (isSel) {
                    fillRoundedRect(renderer_, mainX + 16, iy + 10, 4, 48, 2, accent_);
                    strokeRoundedRect(renderer_, mainX + 12, iy, mainW - 32, 68, 14, accent_);
                } else {
                    strokeRoundedRect(renderer_, mainX + 12, iy, mainW - 32, 68, 14, COL_BORDER);
                }

                // Title line (for series show "Series Name • T1 E02")
                std::string mainTitle = e.title;
                std::string subLine = e.group;
                if (e.category == hajin::MediaCategory::Series && !e.seriesName.empty()) {
                    char code[32];
                    std::snprintf(code, sizeof(code), "  •  %s%d E%02d",
                                  tr("T", "S"), std::max(1, e.season), e.episode);
                    mainTitle = e.seriesName + code;
                    subLine = e.title;
                }

                text_.draw(text_.body(), mainTitle, mainX + 28, iy + 8, COL_TEXT, mainW - 290);
                text_.draw(text_.small(), subLine, mainX + 28, iy + 31, COL_TEXT_MUTED, mainW - 310);

                // Status / time remaining on right
                int bx = mainX + mainW - 245;
                if (e.completed) {
                    drawBadge(renderer_, text_, tr("✓ ASSISTIDO", "✓ WATCHED"),
                              bx, iy + 12, {20, 62, 42, 255}, COL_GREEN, bx);
                } else if (e.category == hajin::MediaCategory::Live) {
                    drawBadge(renderer_, text_, tr("AO VIVO", "LIVE"),
                              bx, iy + 12, COL_LIVE_RED, COL_TEXT, bx);
                } else {
                    std::string timeMeta = std::string(tr("Parou em ", "Stopped at ")) + formatTimeSec(e.positionSec);
                    if (e.durationSec > e.positionSec + 60.0) {
                        int remMin = static_cast<int>((e.durationSec - e.positionSec) / 60.0);
                        timeMeta += isEn() ? (" • " + std::to_string(remMin) + "m left")
                                           : (" • Faltam " + std::to_string(remMin) + "m");
                    }
                    int tmw = text_.measureWidth(text_.small(), timeMeta);
                    text_.draw(text_.small(), timeMeta, mainX + mainW - 32 - tmw, iy + 14, accentBright_);
                }

                // Visual rounded progress bar along bottom of card
                if (e.category != hajin::MediaCategory::Live && e.durationSec > 0.0) {
                    int pbX = mainX + 28, pbY = iy + 55, pbW = mainW - 68, pbH = 6;
                    fillRoundedRect(renderer_, pbX, pbY, pbW, pbH, 3, COL_PANEL);
                    double frac = e.completed ? 1.0 : std::clamp(e.positionSec / e.durationSec, 0.0, 1.0);
                    fillRoundedRect(renderer_, pbX, pbY, std::max(6, static_cast<int>(pbW * frac)), pbH, 3,
                                    e.completed ? COL_GREEN : accent_);
                }

                iy += 76;
            }
        }

        renderFooter(tr("[A] Continuar assistindo   [Y] Assistir do início   [-] Remover   [L/R] Abas   [+] Sair",
                        "[A] Resume watching   [Y] Play from start   [-] Remove   [L/R] Tabs   [+] Exit"),
                     "HajinTV v5.1.1");
    }

    void renderVisualTab(Uint32 now) {
        double pulse = uiPulse(now, 230.0);
        int lift = uiLift(4);

        // =====================================================================
        // LEFT PANE: Nintendo Switch System Settings Sidebar ("DESIGN SWITCH")
        // =====================================================================
        const int sx = 24, sy = 86, sw = 290, sh = 578;
        drawSoftCardShadow(renderer_, sx, sy, sw, sh, 20);
        fillRoundedRect(renderer_, sx, sy, sw, sh, 20, COL_SURFACE);
        strokeRoundedRect(renderer_, sx, sy, sw, sh, 20,
                          focusPane_ == FocusPane::Groups ? accent_ : COL_BORDER);

        text_.draw(text_.small(), tr("TEMA & CORES", "THEME & COLORS"), sx + 20, sy + 12, accentBright_);

        int curSplash = std::clamp(config_.splashStyle, 0, NUM_WELCOME_STYLES - 1);
        int curLay = std::clamp(config_.uiLayout, 0, NUM_UI_LAYOUTS - 1);
        const char* secTitlePt[7] = {"Tema & Fundo", "Cores do Sistema", "Cantos & Efeitos", "Abertura (Welcome)", "Idioma", "Restaurar Padrão", "Layouts UI (9)"};
        const char* secTitleEn[7] = {"Theme & Mode", "System Colors", "Corners & Effects", "Welcome Splash", "Language", "Reset Defaults", "UI Layouts (9)"};
        const char* secSubPt[7] = {
            THEME_PRESETS[g_themePreset].namePt,
            "Roda HSV + 8 cores",
            g_effectsMode == 3 ? "Efeito Chiclete" : (g_effectsMode == 2 ? "Arredondado • Efeitos" : (g_effectsMode == 1 ? "Efeitos suaves" : "Sem animações")),
            WELCOME_STYLES[curSplash].namePt,
            isEn() ? "English (US)" : "Português (BR)",
            "Neumórfico 3D",
            UI_LAYOUTS[curLay].namePt
        };
        const char* secSubEn[7] = {
            THEME_PRESETS[g_themePreset].nameEn,
            "HSV Wheel + 8 colors",
            g_effectsMode == 3 ? "Bubblegum Elastic" : (g_effectsMode == 2 ? "Rounded • Full FX" : (g_effectsMode == 1 ? "Subtle FX" : "No animations")),
            WELCOME_STYLES[curSplash].nameEn,
            isEn() ? "English (US)" : "Português (BR)",
            "3D Neumorphic",
            UI_LAYOUTS[curLay].nameEn
        };

        for (int i = 0; i < 7; ++i) {
            int rx = sx + 12;
            int ry = 114 + i * 50;
            int rw = sw - 24;
            int rh = 45;
            bool sel = (designSection_ == i);
            bool foc = sel && (focusPane_ == FocusPane::Groups);

            fillRoundedRect(renderer_, rx, ry, rw, rh, 13,
                            sel ? (foc ? COL_CARD_FOCUS : accentSoft_) : COL_CARD);
            if (foc) {
                drawFocusEffect(renderer_, rx, ry, rw, rh, 13, accent_, accentBright_, pulse);
            } else {
                strokeRoundedRect(renderer_, rx, ry, rw, rh, 13, sel ? accent_ : COL_BORDER);
            }
            if (sel) {
                fillRoundedRect(renderer_, rx + 6, ry + 8, 4, rh - 16, 2, accent_);
            }

            text_.draw(text_.small(), isEn() ? secTitleEn[i] : secTitlePt[i],
                       rx + 18, ry + 4, sel ? COL_TEXT : COL_TEXT_MUTED, rw - 28);
            text_.draw(text_.small(), isEn() ? secSubEn[i] : secSubPt[i],
                       rx + 18, ry + 23, sel ? accentBright_ : COL_TEXT_DIM, rw - 28);
        }

        // Bottom summary card inside Left Sidebar
        fillRoundedRect(renderer_, sx + 12, 476, sw - 24, 174, 16, COL_PANEL);
        strokeRoundedRect(renderer_, sx + 12, 476, sw - 24, 174, 16, COL_BORDER);
        text_.draw(text_.small(), tr("ESTILO ATUAL", "ACTIVE STYLE"), sx + 26, 488, accentBright_);
        fillCircle(renderer_, sx + 40, 526, 11, accent_);
        strokeCircle(renderer_, sx + 40, 526, 11, 1, COL_TEXT);
        text_.draw(text_.body(), colorToHex(accent_), sx + 60, 516, COL_TEXT);

        const char* cornerNamesPt[3] = {"Suave", "Arredondado", "Ultra Redondo"};
        const char* cornerNamesEn[3] = {"Subtle", "Rounded", "Ultra Round"};
        const char* fxNamesPt[4]     = {"Desligados", "Suaves", "Completos", "Chiclete"};
        const char* fxNamesEn[4]     = {"Off", "Subtle", "Full", "Bubblegum"};
        text_.draw(text_.small(),
                   std::string(tr("Tema: ", "Theme: ")) +
                       (isEn() ? THEME_PRESETS[g_themePreset].nameEn : THEME_PRESETS[g_themePreset].namePt),
                   sx + 26, 550, COL_TEXT_MUTED, sw - 52);
        text_.draw(text_.small(),
                   std::string(tr("Abertura: ", "Splash: ")) +
                       (isEn() ? WELCOME_STYLES[curSplash].nameEn : WELCOME_STYLES[curSplash].namePt),
                   sx + 26, 574, COL_TEXT_MUTED, sw - 52);
        const char* dispNames[4] = {"Auto", "Lite 5.5\"", "V1 / V2", "OLED 7\""};
        bool dockedNow = (appletGetOperationMode() == AppletOperationMode_Console);
        text_.draw(text_.small(),
                   std::string(tr("Efeitos: ", "Effects: ")) +
                       (isEn() ? fxNamesEn[g_effectsMode] : fxNamesPt[g_effectsMode]),
                   sx + 26, 598, COL_TEXT_MUTED, sw - 52);
        text_.draw(text_.small(),
                   std::string("Switch: ") + dispNames[g_displayProfile] +
                       (dockedNow ? " (TV)" : tr(" (Portátil)", " (Handheld)")),
                   sx + 26, 622, accentBright_, sw - 52);

        // =====================================================================
        // RIGHT PANE: Nintendo Switch Detail Workspace + Live Preview Strip
        // =====================================================================
        const int px = 330, py = 86, pw = 926, ph = 578;
        drawSoftCardShadow(renderer_, px, py, pw, ph, 20);
        fillRoundedRect(renderer_, px, py, pw, ph, 20, COL_SURFACE);
        strokeRoundedRect(renderer_, px, py, pw, ph, 20,
                          focusPane_ == FocusPane::Items ? accent_ : COL_BORDER);

        bool rightFocused = (focusPane_ == FocusPane::Items);

        if (designSection_ == 0) {
            // SECTION 0: GALERIA 4x4 DE 13 ESTILOS (Neumórfico 3D Padrão + 12 Estilos incl. Matcha Aris & Veltrium Silk Glass!)
            ensureArisAssetsLoaded();
            ensureVeltriumSilkLoaded();
            text_.draw(text_.heading(), tr("Estilos de Design & Temas (13 Opções)", "Design Styles & Themes (13 Presets)"),
                       px + 28, py + 12, COL_TEXT);
            text_.draw(text_.small(),
                       tr("Inclui Neumórfico 3D, Matcha Aris e o novo Veltrium Silk Glass! Escolha com [Setas]+[A] ou toque:",
                          "Includes 3D Neumorphic, Matcha Aris & new Veltrium Silk Glass! Pick with [D-Pad]+[A] or touch:"),
                       px + 28, py + 40, COL_TEXT_MUTED, pw - 56);

            for (int i = 0; i < NUM_THEME_PRESETS; ++i) {
                const auto& pr = THEME_PRESETS[i];
                int col = i % 4;
                int row = i / 4;
                bool active = (g_themePreset == i);
                bool cursor = rightFocused && (designThemeCursor_ == i);

                int cx = 352 + col * 223;
                int cy = 148 + row * 74 - (cursor ? lift : 0);
                int cw = 212;
                int ch = 68;

                drawSoftCardShadow(renderer_, cx, cy, cw, ch, 14);
                fillRoundedRect(renderer_, cx, cy, cw, ch, 14,
                                SDL_Color{pr.surface.r, pr.surface.g, pr.surface.b, 255});
                if (cursor) {
                    drawFocusEffect(renderer_, cx, cy, cw, ch, 14, pr.accent, accentBright_, pulse);
                } else if (g_themePreset != 0 || active) {
                    strokeRoundedRect(renderer_, cx, cy, cw, ch, 14, active ? pr.accent : pr.border);
                    if (active) strokeRoundedRect(renderer_, cx + 1, cy + 1, cw - 2, ch - 2, 13, pr.accent);
                }

                // Left compact mini visual swatch + right title/subtitle
                int swX = cx + 7, swY = cy + 7, swW = 54, swH = 54;
                fillRoundedRect(renderer_, swX, swY, swW, swH, 10, pr.bg);
                if (i == 0) {
                    drawNeuCircleRaised(renderer_, swX + 18, swY + 18, 9, SDL_Color{234, 238, 244, 255});
                    drawNeuToggle(renderer_, swX + 8, swY + 33, 38, 15, true, pr.accent);
                } else if (i == 8) {
                    fillCircle(renderer_, swX + 24, swY + 28, 14, SDL_Color{124, 92, 255, 220});
                    fillCircle(renderer_, swX + 34, swY + 22, 10, SDL_Color{244, 86, 182, 210});
                } else if (i == 9) {
                    drawFuturistic3DWireframe(renderer_, swX + 27, swY + 27, 15, now, pr.accent, pr.accent2);
                } else if (i == 10 && arisHeroTex_) {
                    SDL_Rect hDst{swX + 3, swY + 3, 48, 48};
                    SDL_RenderCopy(renderer_, arisHeroTex_, nullptr, &hDst);
                } else if (i == 12 && veltriumSilkTex_) {
                    SDL_Rect sDst{swX + 2, swY + 2, 50, 50};
                    SDL_RenderCopy(renderer_, veltriumSilkTex_, nullptr, &sDst);
                    strokeRoundedRect(renderer_, swX + 2, swY + 2, 50, 50, 8, SDL_Color{255, 255, 255, 70});
                } else {
                    fillGradientRoundedRect(renderer_, swX + 5, swY + 6, swW - 10, 26, 7, pr.accent, pr.accent2);
                    fillCircle(renderer_, swX + 14, swY + 42, 5, pr.accent);
                    fillCircle(renderer_, swX + 27, swY + 42, 5, pr.accent2);
                    fillCircle(renderer_, swX + 40, swY + 42, 5, pr.text);
                }
                text_.draw(text_.small(), isEn() ? pr.nameEn : pr.namePt, cx + 68, cy + 12, pr.text, cw - 92);
                text_.draw(text_.small(), isEn() ? pr.subEn : pr.subPt, cx + 68, cy + 36, pr.muted, cw - 76);
                if (active) {
                    fillCircle(renderer_, cx + cw - 15, cy + 18, 9, pr.accent);
                    text_.draw(text_.small(), "✓", cx + cw - 15, cy + 10, (i == 12) ? SDL_Color{12, 14, 20, 255} : COL_WHITE, 0, true);
                }
            }

        } else if (designSection_ == 1) {
            // SECTION 1: CORES DO SISTEMA (Roda de Cores HSV + 8 Cores Rápidas)
            text_.draw(text_.heading(), tr("Cores do Sistema", "System Accent Colors"),
                       px + 28, py + 20, COL_TEXT);
            text_.draw(text_.small(),
                       tr("Mova a bolinha na roda com analógico/D-Pad ou toque. Use [ZL/ZR] para ir nas 8 cores rápidas.",
                          "Move the dot with stick/D-Pad or touch. Press [ZL/ZR] to jump to the 8 quick colors."),
                       px + 28, py + 52, COL_TEXT_MUTED, pw - 56);

            bool wheelFocused = rightFocused && (visualFocus_ == VisualFocus::ColorWheel);
            int wfX = WHEEL_CX - WHEEL_RADIUS - 14;
            int wfY = WHEEL_CY - WHEEL_RADIUS - 14;
            int wfS = (WHEEL_RADIUS + 14) * 2;
            fillRoundedRect(renderer_, wfX, wfY, wfS, wfS, 24, COL_PANEL);
            if (wheelFocused) {
                drawFocusEffect(renderer_, wfX, wfY, wfS, wfS, 24, accent_, accentBright_, pulse);
            } else {
                strokeRoundedRect(renderer_, wfX, wfY, wfS, wfS, 24, COL_BORDER);
            }

            if (colorWheelTex_) {
                SDL_Rect wheelRect{WHEEL_CX - WHEEL_DIAMETER / 2, WHEEL_CY - WHEEL_DIAMETER / 2,
                                   WHEEL_DIAMETER, WHEEL_DIAMETER};
                SDL_RenderCopy(renderer_, colorWheelTex_, nullptr, &wheelRect);
            }

            int ballX = WHEEL_CX + static_cast<int>(wheelNormX_ * WHEEL_RADIUS);
            int ballY = WHEEL_CY + static_cast<int>(wheelNormY_ * WHEEL_RADIUS);
            fillCircle(renderer_, ballX, ballY, 13, COL_WHITE);
            fillCircle(renderer_, ballX, ballY, 9, accent_);
            strokeCircle(renderer_, ballX, ballY, 13, 2, SDL_Color{10, 13, 20, 255});

            // Right side: Color Info + 8 Quick Presets
            int infoX = 626, infoY = 172, infoW = 598, infoH = 228;
            fillRoundedRect(renderer_, infoX, infoY, infoW, infoH, 18, COL_PANEL);
            strokeRoundedRect(renderer_, infoX, infoY, infoW, infoH, 18, COL_BORDER);

            fillCircle(renderer_, infoX + 46, infoY + 48, 24, accent_);
            strokeCircle(renderer_, infoX + 46, infoY + 48, 24, 2, COL_TEXT);
            text_.draw(text_.heading(), colorToHex(accent_), infoX + 86, infoY + 26, COL_TEXT);
            char rgbBuf[40];
            std::snprintf(rgbBuf, sizeof(rgbBuf), "RGB(%u, %u, %u)", accent_.r, accent_.g, accent_.b);
            text_.draw(text_.small(), rgbBuf, infoX + 86, infoY + 56, COL_TEXT_MUTED);
            text_.draw(text_.small(), tr("[A] Salvar cor • [ZL/ZR] Alternar", "[A] Save color • [ZL/ZR] Switch"),
                       infoX + 290, infoY + 40, accentBright_);

            bool presetsFocused = rightFocused && (visualFocus_ == VisualFocus::Presets);
            text_.draw(text_.small(),
                       tr("CORES RÁPIDAS", "QUICK COLORS"),
                       infoX + 24, infoY + 106, presetsFocused ? accentBright_ : COL_TEXT_DIM);
            if (presetsFocused) {
                const auto& pr = COLOR_PRESETS[selectedPresetIdx_];
                text_.draw(text_.small(), isEn() ? pr.nameEn : pr.namePt, infoX + 170, infoY + 106, COL_TEXT);
            }

            for (int i = 0; i < NUM_COLOR_PRESETS; ++i) {
                const auto& pr = COLOR_PRESETS[i];
                int cx = 656 + i * 64;
                int cy = 344;
                bool sel = presetsFocused && (selectedPresetIdx_ == i);
                if (sel) {
                    fillCircle(renderer_, cx, cy, 23, COL_TEXT);
                }
                fillCircle(renderer_, cx, cy, 18, SDL_Color{pr.r, pr.g, pr.b, 255});
                if (pr.r == config_.accentR && pr.g == config_.accentG && pr.b == config_.accentB) {
                    strokeCircle(renderer_, cx, cy, 21, 2, COL_TEXT);
                }
            }

        } else if (designSection_ == 2) {
            // SECTION 2: CANTOS, EFEITOS, FOCO & TELA SWITCH (V1 / Lite / V2 / OLED)
            text_.draw(text_.heading(), tr("Cantos, Efeitos & Tela do Switch", "Corners, Effects & Switch Display"),
                       px + 28, py + 16, COL_TEXT);
            text_.draw(text_.small(),
                       tr("Personalize arredondamento, animações, brilho e otimização para Switch V1, Lite, V2 e OLED.",
                          "Customize corners, animations, focus glow and tuning for Switch V1, Lite, V2 & OLED."),
                       px + 28, py + 46, COL_TEXT_MUTED, pw - 56);

            struct RowSpec {
                const char* titlePt; const char* titleEn;
                const char* subPt;   const char* subEn;
                const char* optPt[4]; const char* optEn[4];
                int optCount;
                int current;
            };
            RowSpec rows[4] = {
                {"Cantos da Interface", "Interface Corners",
                 "Arredondamento de cards e botões", "Roundness of cards & buttons",
                 {"Suave", "Arredondado ★", "Ultra Redondo", ""},
                 {"Subtle", "Rounded ★", "Ultra Round", ""},
                 3, config_.cornerStyle},
                {"Efeitos & Animações", "Effects & Animations",
                 "Sombras, morph e efeito chiclete", "Shadows, morph & bubblegum elastic",
                 {"Desligados", "Suaves", "Completos", "Chiclete ★"},
                 {"Off", "Subtle", "Full", "Bubblegum ★"},
                 4, config_.effectsMode},
                {"Brilho de Foco", "Focus Highlight",
                 "Estilo ao navegar no Switch", "Joy-Con focus style",
                 {"Pulso Switch ★", "Borda Limpa", "Sombra 3D", ""},
                 {"Switch Pulse ★", "Clean Border", "3D Shadow", ""},
                 3, config_.focusStyle},
                {"Tela do Switch", "Switch Model",
                 "Otimização V1, Lite, V2 e OLED", "V1, Lite, V2 & OLED tuning",
                 {"Auto ★", "Lite 5.5\"", "V1 / V2", "OLED 7\""},
                 {"Auto ★", "Lite 5.5\"", "V1 / V2", "OLED 7\""},
                 4, config_.displayProfile}
            };

            const int rowYs[4] = {166, 236, 306, 376};
            for (int r = 0; r < 4; ++r) {
                bool rowFoc = rightFocused && (designEffectRow_ == r);
                int ry = rowYs[r];
                fillRoundedRect(renderer_, px + 24, ry - 8, pw - 48, 60, 16, rowFoc ? COL_CARD_FOCUS : COL_PANEL);
                strokeRoundedRect(renderer_, px + 24, ry - 8, pw - 48, 60, 16, rowFoc ? accent_ : COL_BORDER);

                text_.draw(text_.body(), isEn() ? rows[r].titleEn : rows[r].titlePt, px + 40, ry, COL_TEXT);
                text_.draw(text_.small(), isEn() ? rows[r].subEn : rows[r].subPt, px + 40, ry + 24, COL_TEXT_MUTED);

                int optW = (rows[r].optCount == 4) ? 136 : 182;
                int optStep = (rows[r].optCount == 4) ? 144 : 194;
                for (int c = 0; c < rows[r].optCount; ++c) {
                    int bx = 640 + c * optStep;
                    int bh = 40;
                    bool act = (rows[r].current == c);
                    fillRoundedRect(renderer_, bx, ry + 2, optW, bh, 20, act ? accent_ : COL_CARD);
                    if (act && rowFoc) {
                        drawFocusEffect(renderer_, bx, ry + 2, optW, bh, 20, accent_, accentBright_, pulse);
                    } else {
                        strokeRoundedRect(renderer_, bx, ry + 2, optW, bh, 20, act ? accentBright_ : COL_BORDER);
                    }
                    text_.draw(text_.small(), isEn() ? rows[r].optEn[c] : rows[r].optPt[c],
                               bx + optW / 2, ry + 13, act ? COL_WHITE : COL_TEXT_MUTED, optW - 10, true);
                }
            }

        } else if (designSection_ == 3) {
            // SECTION 3: ABERTURA WELCOME (10 ESTILOS ANIME + SWITCH CLEAN + NOME DO SWITCH!)
            text_.draw(text_.heading(),
                       tr("Abertura Welcome com Seu Nome (10 Estilos)", "Personalized Welcome Splash (10 Styles)"),
                       px + 28, py + 14, COL_TEXT);
            text_.draw(text_.small(),
                       std::string(tr("Perfil Switch: ", "Switch Profile: ")) + displaySwitchUsername() +
                           tr("  •  Escolha um estilo [Setas]+[A] ou aperte [Y] para testar!",
                              "  •  Pick a style [D-Pad]+[A] or press [Y] to preview!"),
                       px + 28, py + 44, COL_TEXT_MUTED, pw - 290);

            // Top-right quick replay button "[Y] Testar Abertura"
            int tbX = px + pw - 248, tbY = py + 12, tbW = 224, tbH = 38;
            fillRoundedRect(renderer_, tbX, tbY, tbW, tbH, 19, accent_);
            text_.draw(text_.small(), tr("[Y] Testar Abertura", "[Y] Replay Splash"),
                       tbX + tbW / 2, tbY + 10, COL_WHITE, 0, true);

            for (int i = 0; i < NUM_WELCOME_STYLES; ++i) {
                const auto& ws = WELCOME_STYLES[i];
                int col = i % 5;
                int row = i / 5;
                bool active = (curSplash == i);
                bool cursor = rightFocused && (designSplashCursor_ == i);

                int cx = 352 + col * 178;
                int cy = 158 + row * 142 - (cursor ? lift : 0);
                int cw = 168;
                int ch = 130;

                drawSoftCardShadow(renderer_, cx, cy, cw, ch, 16);
                fillRoundedRect(renderer_, cx, cy, cw, ch, 16, ws.darkBg ? SDL_Color{22, 22, 30, 255} : COL_CARD);
                if (cursor) {
                    drawFocusEffect(renderer_, cx, cy, cw, ch, 16, ws.accent, accentBright_, pulse);
                } else {
                    strokeRoundedRect(renderer_, cx, cy, cw, ch, 16, active ? ws.accent : COL_BORDER);
                    if (active) strokeRoundedRect(renderer_, cx + 1, cy + 1, cw - 2, ch - 2, 15, ws.accent);
                }

                // Mini stylized welcome art card swatch
                fillGradientRoundedRect(renderer_, cx + 8, cy + 8, cw - 16, 66, 11, ws.bgTop, ws.bgBot);
                if (i == 0) {
                    fillRoundedRect(renderer_, cx + 44, cy + 22, 80, 14, 7, ws.fillCol);
                    fillRoundedRect(renderer_, cx + 56, cy + 42, 56, 10, 5, ws.userCol);
                } else {
                    int charX = ws.textOnLeft ? (cx + cw - 36) : (cx + 36);
                    int barX  = ws.textOnLeft ? (cx + 16) : (cx + 68);
                    fillCircle(renderer_, charX, cy + 40, 21, ws.accent);
                    fillCircle(renderer_, charX, cy + 35, 11, COL_WHITE);
                    fillRoundedRect(renderer_, barX, cy + 20, 80, 16, 8, ws.fillCol);
                    strokeRoundedRect(renderer_, barX, cy + 20, 80, 16, 8, ws.borderCol);
                    fillRoundedRect(renderer_, barX + 10, cy + 42, 60, 11, 5, ws.userCol);
                }

                // Style # badge
                char numBuf[12];
                std::snprintf(numBuf, sizeof(numBuf), "#%d", i + 1);
                fillRoundedRect(renderer_, cx + 12, cy + 12, 28, 18, 9,
                                ws.darkBg ? SDL_Color{18, 18, 26, 220} : SDL_Color{255, 255, 255, 225});
                text_.draw(text_.small(), numBuf, cx + 26, cy + 12, ws.borderCol, 0, true);

                // Style name & subtitle
                SDL_Color lblCol = ws.darkBg ? COL_WHITE : COL_TEXT;
                SDL_Color subCol = ws.darkBg ? SDL_Color{180, 184, 198, 255} : COL_TEXT_MUTED;
                text_.draw(text_.small(), isEn() ? ws.nameEn : ws.namePt, cx + 10, cy + 82, lblCol, cw - 36);
                text_.draw(text_.small(), isEn() ? ws.subEn : ws.subPt, cx + 10, cy + 103, subCol, cw - 20);
                if (active) {
                    fillCircle(renderer_, cx + cw - 17, cy + 91, 10, ws.accent);
                    text_.draw(text_.small(), "✓", cx + cw - 17, cy + 83, COL_WHITE, 0, true);
                }
            }

        } else if (designSection_ == 4) {
            // SECTION 4: IDIOMA
            text_.draw(text_.heading(), tr("Idioma / Language", "Language / Idioma"),
                       px + 28, py + 20, COL_TEXT);
            text_.draw(text_.small(),
                       tr("Escolha o idioma de todos os menus, abas e notificações do HajinTV.",
                          "Choose the language for all HajinTV menus, tabs and notifications."),
                       px + 28, py + 52, COL_TEXT_MUTED, pw - 56);

            auto drawLangCard = [&](int cx, const char* title, const char* sub, bool active) {
                int cy = 196 - (active && rightFocused ? lift : 0);
                int cw = 420, ch = 124;
                fillRoundedRect(renderer_, cx, cy, cw, ch, 18, active ? COL_CARD_FOCUS : COL_PANEL);
                if (active && rightFocused) {
                    drawFocusEffect(renderer_, cx, cy, cw, ch, 18, accent_, accentBright_, pulse);
                } else {
                    strokeRoundedRect(renderer_, cx, cy, cw, ch, 18, active ? accent_ : COL_BORDER);
                }
                text_.draw(text_.heading(), title, cx + 26, cy + 28, COL_TEXT);
                text_.draw(text_.small(), sub, cx + 26, cy + 68, COL_TEXT_MUTED);
                if (active) {
                    int bxx = cx + cw - 102;
                    drawBadge(renderer_, text_, tr("✓ ATIVO", "✓ ACTIVE"), bxx, cy + 32, accent_, COL_WHITE, bxx);
                }
            };
            drawLangCard(358, "Português (Brasil)", "Interface completa em Português do Brasil", !isEn());
            drawLangCard(796, "English (US)", "Complete interface in US English", isEn());

        } else if (designSection_ == 5) {
            // SECTION 5: RESTAURAR PADRÃO NEUMÓRFICO 3D
            text_.draw(text_.heading(), tr("Restaurar Padrão Neumórfico 3D", "Restore 3D Neumorphic Defaults"),
                       px + 28, py + 20, COL_TEXT);
            text_.draw(text_.small(),
                       tr("Volta todas as opções de design e layout para o padrão inicial do HajinTV.",
                          "Resets all design & layout options back to the HajinTV initial defaults."),
                       px + 28, py + 52, COL_TEXT_MUTED, pw - 56);

            fillRoundedRect(renderer_, px + 28, 178, pw - 56, 128, 18, COL_PANEL);
            strokeRoundedRect(renderer_, px + 28, 178, pw - 56, 128, 18, COL_BORDER);
            text_.draw(text_.body(), tr("Configuração Padrão Inicial:", "Default Startup Preset:"),
                       px + 48, 194, accentBright_);
            text_.draw(text_.small(),
                       tr("• Tema Neumórfico 3D (#E8ECF2) + Azul Periwinkle (#7FA8F8) + Layout Vitrine 3D",
                          "• 3D Neumorphic Theme (#E8ECF2) + Periwinkle Blue (#7FA8F8) + 3D Showcase"),
                       px + 48, 228, COL_TEXT_MUTED, pw - 96);
            text_.draw(text_.small(),
                       tr("• Cantos Arredondados + Efeitos Completos + Abertura Neumórfica 3D",
                          "• Rounded Corners + Full Effects + 3D Neumorphic Welcome Splash"),
                       px + 48, 258, COL_TEXT_MUTED, pw - 96);

            fillRoundedRect(renderer_, 358, 326, 360, 52, 26, accent_);
            if (rightFocused) {
                drawFocusEffect(renderer_, 358, 326, 360, 52, 26, accent_, accentBright_, pulse);
            }
            text_.draw(text_.body(), tr("[A] Restaurar Padrão Agora", "[A] Restore Defaults Now"),
                       358 + 180, 340, COL_WHITE, 0, true);
        } else {
            // SECTION 6: GALERIA 4x3 DE 10 LAYOUTS UI COMPLETOS (INCL. VELTRIUM SILK GLASS!)
            ensureLayoutAssetsLoaded();
            ensureVeltriumSilkLoaded();
            text_.draw(text_.heading(), tr("Layouts UI Completos (10 Interfaces Exclusivas)", "Complete UI Layouts (10 Full Interfaces)"),
                       px + 28, py + 14, COL_TEXT);
            text_.draw(text_.small(),
                       tr("Troca o layout INTEIRO do Catálogo (incl. Veltrium Silk Glass)! Escolha com [Setas]+[A] ou toque:",
                          "Switches the ENTIRE Catalog layout (incl. Veltrium Silk Glass)! Pick with [D-Pad]+[A] or touch:"),
                       px + 28, py + 44, COL_TEXT_MUTED, pw - 56);

            for (int i = 0; i < NUM_UI_LAYOUTS; ++i) {
                const auto& sp = UI_LAYOUTS[i];
                int col = i % 4;
                int row = i / 4;
                bool active = (config_.uiLayout == i);
                bool cursor = rightFocused && (designLayoutCursor_ == i);

                int cx = 352 + col * 223;
                int cy = 152 + row * 100 - (cursor ? lift : 0);
                int cw = 212;
                int ch = 92;

                drawSoftCardShadow(renderer_, cx, cy, cw, ch, 16);
                fillRoundedRect(renderer_, cx, cy, cw, ch, 16, active ? COL_CARD_FOCUS : COL_CARD);
                if (cursor) {
                    drawFocusEffect(renderer_, cx, cy, cw, ch, 16, accent_, accentBright_, pulse);
                } else {
                    strokeRoundedRect(renderer_, cx, cy, cw, ch, 16, active ? accent_ : COL_BORDER);
                }

                int swX = cx + 8, swY = cy + 10, swW = 60, swH = 72;
                fillGradientRoundedRect(renderer_, swX, swY, swW, swH, 10, sp.colA, sp.colB);
                if (i == 3) {
                    fillRect(renderer_, swX + 4,  swY + 8, 13, 56, SDL_Color{11, 99, 184, 255});
                    fillRect(renderer_, swX + 17, swY + 8, 13, 56, SDL_Color{246, 198, 39, 255});
                    fillRect(renderer_, swX + 30, swY + 8, 13, 56, SDL_Color{200, 30, 36, 255});
                    fillRect(renderer_, swX + 43, swY + 8, 13, 56, SDL_Color{13, 107, 68, 255});
                } else if (i == 5 && layoutBladeTex_[0]) {
                    SDL_Rect mDst{swX + 3, swY + 4, swW - 6, swH - 8};
                    SDL_RenderCopy(renderer_, layoutBladeTex_[0], nullptr, &mDst);
                } else if (i == 4 && layoutHorizonTex_) {
                    SDL_Rect mDst{swX + 3, swY + 4, swW - 6, swH - 8};
                    SDL_RenderCopy(renderer_, layoutHorizonTex_, nullptr, &mDst);
                } else if (i == 9 && veltriumSilkTex_) {
                    SDL_Rect mDst{swX + 2, swY + 3, swW - 4, swH - 6};
                    SDL_RenderCopy(renderer_, veltriumSilkTex_, nullptr, &mDst);
                    fillRoundedRect(renderer_, swX + 6, swY + 10, swW - 12, 52, 6, SDL_Color{14, 16, 22, 168});
                    strokeRoundedRect(renderer_, swX + 6, swY + 10, swW - 12, 52, 6, SDL_Color{255, 255, 255, 76});
                } else if (i == 6) {
                    fillRect(renderer_, swX + 4,  swY + 8, 13, 56, SDL_Color{141, 165, 196, 255});
                    fillRect(renderer_, swX + 17, swY + 8, 13, 56, SDL_Color{242, 172, 168, 255});
                    fillRect(renderer_, swX + 30, swY + 8, 13, 56, SDL_Color{169, 183, 162, 255});
                    fillRect(renderer_, swX + 43, swY + 8, 13, 56, SDL_Color{181, 174, 219, 255});
                } else {
                    fillRoundedRect(renderer_, swX + 6, swY + 12, swW - 12, 22, 6, SDL_Color{255, 255, 255, 90});
                    fillRoundedRect(renderer_, swX + 6, swY + 40, 22, 20, 5, SDL_Color{255, 255, 255, 65});
                    fillRoundedRect(renderer_, swX + 32, swY + 40, 22, 20, 5, SDL_Color{255, 255, 255, 65});
                }

                text_.draw(text_.small(), isEn() ? sp.nameEn : sp.namePt, cx + 76, cy + 16, COL_TEXT, cw - 98);
                text_.draw(text_.small(), isEn() ? sp.subEn : sp.subPt, cx + 76, cy + 44, COL_TEXT_MUTED, cw - 84);
                if (active) {
                    fillCircle(renderer_, cx + cw - 18, cy + 22, 10, accent_);
                    text_.draw(text_.small(), "✓", cx + cw - 18, cy + 14, COL_WHITE, 0, true);
                }
            }
        }

        // =====================================================================
        // ALWAYS-VISIBLE LIVE PREVIEW STRIP (Bottom of Right Pane)
        // =====================================================================
        int pvX = px + 24, pvY = 456, pvW = pw - 48, pvH = 192;
        fillRoundedRect(renderer_, pvX, pvY, pvW, pvH, 18, COL_BG);
        strokeRoundedRect(renderer_, pvX, pvY, pvW, pvH, 18, COL_BORDER);

        if (designSection_ == 3) {
            // LIVE WELCOME SPLASH PREVIEW (Shows the REAL anime artwork + Switch username in sticker font!)
            int previewIdx = rightFocused ? std::clamp(designSplashCursor_, 0, NUM_WELCOME_STYLES - 1) : curSplash;
            const auto& pws = WELCOME_STYLES[previewIdx];
            ensureSplashBgLoaded(previewIdx);

            int imgX = pvX + 12, imgY = pvY + 10, imgW = 306, imgH = 172;
            fillGradientRoundedRect(renderer_, imgX, imgY, imgW, imgH, 12, pws.bgTop, pws.bgBot);
            if (previewIdx > 0 && splashBgTex_) {
                SDL_Rect dst{imgX, imgY, imgW, imgH};
                SDL_RenderCopy(renderer_, splashBgTex_, nullptr, &dst);
            }
            strokeRoundedRect(renderer_, imgX, imgY, imgW, imgH, 12, pws.accent);

            // Overlay live miniature chunky sticker "Bem-vindo" + Switch Username!
            int mCx = (previewIdx == 0) ? (imgX + imgW / 2)
                                        : (pws.textOnLeft ? (imgX + 86) : (imgX + 214));
            SDL_Color mPuff = pws.darkBg ? SDL_Color{248, 240, 212, 0} : COL_WHITE;
            text_.drawStickerText(text_.heading(), isEn() ? "Welcome" : "Bem-vindo",
                                  mCx, imgY + 56, pws.fillCol, pws.borderCol, mPuff, 150, 255, true);
            text_.drawStickerText(text_.body(), displaySwitchUsername(),
                                  mCx, imgY + 90, pws.userCol, pws.userBorder, mPuff, 148, 255, true);

            // Right details + big Replay button
            int dx = imgX + imgW + 24;
            text_.draw(text_.heading(),
                       std::string(isEn() ? pws.nameEn : pws.namePt) +
                           (previewIdx == curSplash ? tr("  (Ativo)", "  (Active)") : ""),
                       dx, pvY + 18, COL_TEXT, pvW - imgW - 56);
            text_.draw(text_.small(),
                       std::string(tr("Saudação: \"", "Greeting: \"")) +
                           (isEn() ? "Welcome " : "Bem-vindo ") + displaySwitchUsername() + "\"",
                       dx, pvY + 52, accentBright_, pvW - imgW - 56);
            text_.draw(text_.small(),
                       tr("Pega automaticamente o nome do usuário ativo do Nintendo Switch ao abrir o app.",
                          "Automatically reads your active Nintendo Switch user profile name on launch."),
                       dx, pvY + 78, COL_TEXT_MUTED, pvW - imgW - 56);

            fillRoundedRect(renderer_, dx, pvY + 114, 340, 48, 24, pws.accent);
            text_.draw(text_.body(), tr("[Y] Testar Abertura em Tela Cheia", "[Y] Test Full-Screen Splash"),
                       dx + 170, pvY + 126, COL_WHITE, 0, true);
            if (previewIdx != curSplash) {
                text_.draw(text_.small(), tr("Aperte [A] para salvar este estilo", "Press [A] to save this style"),
                           dx + 358, pvY + 130, COL_TEXT_MUTED);
            }

            renderFooter(tr("[Setas] Escolher Estilo   [A] Aplicar Abertura   [Y] Testar Tela Cheia   [B] Voltar   [-] Padrão   [X] Menu",
                            "[D-Pad] Browse Styles   [A] Apply Splash   [Y] Test Fullscreen   [B] Back   [-] Defaults   [X] Menu"),
                         "HajinTV v5.1.1");
            return;
        }

        if (g_themePreset == 0) {
            // LIVE NEUMORPHIC UI ELEMENTS SHOWCASE (EXACT recreation of all 9 elements from the reference kit!)
            text_.draw(text_.body(), tr("NEUMORPHIC UI ELEMENTS  •  CLEAN • MODERN • VERSATILE",
                                        "NEUMORPHIC UI ELEMENTS  •  CLEAN • MODERN • VERSATILE"),
                       pvX + 18, pvY + 10, COL_TEXT);
            double demoAnim = 0.5 + 0.35 * std::sin(static_cast<double>(now) / 900.0);

            // 1. 3D Rotary Knob with dot arc (left)
            drawNeuKnob(renderer_, pvX + 68, pvY + 84, 30, demoAnim, accent_);
            text_.draw(text_.small(), "KNOB", pvX + 68, pvY + 132, COL_TEXT_DIM, 0, true);

            // 2. Toggle OFF + Toggle ON + Home Icon Button (top-mid)
            drawNeuToggle(renderer_, pvX + 136, pvY + 52, 74, 34, false, accent_);
            text_.draw(text_.small(), "OFF", pvX + 173, pvY + 91, COL_TEXT_DIM, 0, true);
            drawNeuToggle(renderer_, pvX + 226, pvY + 52, 74, 34, true, accent_);
            text_.draw(text_.small(), "ON", pvX + 263, pvY + 91, accentBright_, 0, true);
            drawNeuRaisedBox(renderer_, pvX + 318, pvY + 46, 46, 46, 13, COL_SURFACE);
            drawGridIcon(renderer_, pvX + 341, pvY + 69, COL_TEXT);

            // 3. Horizontal Slider (bottom-left-mid)
            drawNeuSlider(renderer_, pvX + 136, pvY + 128, 228, 12, demoAnim, accent_);
            text_.draw(text_.small(), "SLIDER", pvX + 250, pvY + 150, COL_TEXT_DIM, 0, true);

            // 4. Primary Button (Periwinkle Blue) + Secondary Button (Matte Clay)
            drawNeuRaisedBox(renderer_, pvX + 388, pvY + 46, 138, 44, 14, accent_);
            text_.draw(text_.body(), "Primary", pvX + 457, pvY + 57, COL_WHITE, 0, true);
            drawNeuRaisedBox(renderer_, pvX + 542, pvY + 46, 138, 44, 14, COL_SURFACE);
            text_.draw(text_.body(), "Secondary", pvX + 611, pvY + 57, COL_TEXT, 0, true);

            // 5. Bottom Row: Heart Circle Button + Concave Search Bar + Checkbox ✓
            drawNeuCircleRaised(renderer_, pvX + 412, pvY + 134, 22, COL_SURFACE);
            drawHeartIcon(renderer_, pvX + 412, pvY + 134, COL_TEXT_MUTED);
            drawNeuInsetBox(renderer_, pvX + 450, pvY + 114, 170, 40, 14, COL_PANEL);
            drawSearchIcon(renderer_, pvX + 468, pvY + 133, 6, COL_TEXT_DIM);
            text_.draw(text_.small(), "Search...", pvX + 484, pvY + 125, COL_TEXT_DIM);
            drawNeuCheckbox(renderer_, pvX + 636, pvY + 114, 42, true, accent_);

            // 6. Right Card Element with 3 Bars Icon
            int ceX = pvX + 700, ceY = pvY + 46, ceW = pvW - 718, ceH = 114;
            drawNeuRaisedBox(renderer_, ceX, ceY, ceW, ceH, 18, COL_SURFACE);
            drawNeuCardBarsIcon(renderer_, ceX + ceW / 2, ceY + 38, COL_TEXT_MUTED);
            text_.draw(text_.small(), "Card Element", ceX + ceW / 2, ceY + 64, COL_TEXT, ceW - 14, true);
            text_.draw(text_.small(), "Clean • Modern", ceX + ceW / 2, ceY + 86, COL_TEXT_DIM, ceW - 14, true);

            renderFooter(tr("[Setas] Navegar   [A] Aplicar   [X] Menu Neumórfico   [Y] Claro/Preto   [-] Padrão",
                            "[D-Pad] Browse   [A] Apply   [X] Neumorphic Menu   [Y] Light/Dark   [-] Defaults"),
                         "HajinTV v5.1.1");
            return;
        }

        if (g_themePreset == 10) {
            // LIVE MATCHA ARIS ✿ MINI SHOWCASE inside Design Live Preview!
            ensureArisAssetsLoaded();
            text_.draw(text_.body(), tr("Pré-visualização ao Vivo — Tema Matcha Aris ✿ (Personagem Completa)",
                                        "Live Preview — Matcha Aris ✿ Theme (Full Character)"),
                       pvX + 18, pvY + 12, COL_TEXT);
            int pY = pvY + 44;
            if (arisHeroTex_) {
                fillRoundedRect(renderer_, pvX + 18, pY, 134, 134, 18, SDL_Color{128, 138, 96, 255});
                SDL_Rect hD{pvX + 22, pY + 4, 126, 126};
                drawLiveAnimeCharacter(renderer_, arisHeroTex_, hD, now, 0, 0.50, 2.2, SDL_Color{250, 230, 218, 255});
            }
            if (arisAvatarTex_) {
                fillCircle(renderer_, pvX + 36, pY + 18, 20, COL_WHITE);
                SDL_Rect aD{pvX + 18, pY, 36, 36};
                SDL_RenderCopy(renderer_, arisAvatarTex_, nullptr, &aD);
                fillCircle(renderer_, pvX + 51, pY + 5, 8, SDL_Color{128, 138, 96, 255});
                text_.draw(text_.small(), "+", pvX + 51, pY - 3, COL_WHITE, 0, true);
            }
            // Sage Search pill + 3 bars + LOVELY / CUTE
            fillRoundedRect(renderer_, pvX + 168, pY + 2, 180, 28, 14, SDL_Color{164, 186, 124, 255});
            text_.draw(text_.small(), "Search...", pvX + 182, pY + 7, COL_WHITE);
            fillRoundedRect(renderer_, pvX + 180, pY + 36, 166, 6, 3, SDL_Color{206, 226, 188, 255});
            fillRoundedRect(renderer_, pvX + 168, pY + 46, 178, 7, 3, SDL_Color{128, 138, 96, 255});
            fillRoundedRect(renderer_, pvX + 168, pY + 62, 84, 26, 13, SDL_Color{148, 166, 106, 255});
            text_.draw(text_.small(), "LOVELY", pvX + 210, pY + 66, COL_WHITE, 0, true);
            fillRoundedRect(renderer_, pvX + 258, pY + 62, 74, 26, 13, COL_WHITE);
            strokeRoundedRect(renderer_, pvX + 258, pY + 62, 74, 26, 13, SDL_Color{148, 166, 106, 255});
            text_.draw(text_.small(), "CUTE", pvX + 295, pY + 66, SDL_Color{116, 128, 82, 255}, 0, true);

            // Eye strip + Dual Mini Photos
            if (arisEyesStripTex_) {
                fillRoundedRect(renderer_, pvX + 168, pY + 96, 168, 36, 18, COL_WHITE);
                SDL_Rect esD{pvX + 171, pY + 99, 162, 30};
                SDL_RenderCopy(renderer_, arisEyesStripTex_, nullptr, &esD);
            }
            fillRoundedRect(renderer_, pvX + 366, pY + 12, 160, 86, 14, SDL_Color{128, 138, 96, 255});
            if (arisMini1Tex_) { SDL_Rect m1{pvX + 372, pY + 18, 72, 72}; SDL_RenderCopy(renderer_, arisMini1Tex_, nullptr, &m1); }
            if (arisMini2Tex_) { SDL_Rect m2{pvX + 448, pY + 18, 72, 72}; SDL_RenderCopy(renderer_, arisMini2Tex_, nullptr, &m2); }
            text_.draw(text_.small(), tr("Aperte [X] Menu para ver o quadro completo!", "Press [X] Menu for the full character board!"),
                       pvX + 366, pY + 108, SDL_Color{96, 108, 74, 255}, 340);

            // 3-Dot Matcha Capsule + Aris 06. tag on right
            int cx3 = pvX + pvW - 148;
            fillRoundedRect(renderer_, cx3, pY + 8, 34, 98, 17, COL_WHITE);
            strokeRoundedRect(renderer_, cx3, pY + 8, 34, 98, 17, SDL_Color{128, 138, 96, 255});
            fillCircle(renderer_, cx3 + 17, pY + 26, 11, SDL_Color{212, 218, 182, 255});
            fillCircle(renderer_, cx3 + 17, pY + 57, 11, SDL_Color{142, 152, 108, 255});
            fillCircle(renderer_, cx3 + 17, pY + 88, 11, SDL_Color{206, 226, 188, 255});

            fillRoundedRect(renderer_, cx3 + 50, pY + 22, 74, 74, 16, COL_WHITE);
            strokeRoundedRect(renderer_, cx3 + 50, pY + 22, 74, 74, 16, SDL_Color{212, 218, 182, 255});
            text_.draw(text_.heading(), "Aris", cx3 + 87, pY + 34, SDL_Color{148, 174, 106, 255}, 0, true);
            text_.draw(text_.small(), "06.", cx3 + 87, pY + 66, SDL_Color{128, 138, 96, 255}, 0, true);

            renderFooter(tr("[Setas] Navegar   [A] Aplicar   [X] Ver Quadro Aris no Menu   [Y] Branco/Preto   [-] Padrão",
                            "[D-Pad] Browse   [A] Apply   [X] See Full Aris Board in Menu   [Y] White/Black   [-] Defaults"),
                         "HajinTV v5.1.1");
            return;
        }

        text_.draw(text_.body(), tr("Pré-visualização ao Vivo (Layout Switch)", "Live Preview (Switch Layout)"),
                   pvX + 18, pvY + 14, COL_TEXT);
        std::string badgeTxt = std::string(config_.lightTheme ? tr("Branco", "White") : tr("Preto", "Black")) +
                               " • " + (isEn() ? cornerNamesEn[g_cornerStyle] : cornerNamesPt[g_cornerStyle]) +
                               " • " + colorToHex(accent_);
        int bwBadge = text_.measureWidth(text_.small(), badgeTxt) + 26;
        fillRoundedRect(renderer_, pvX + pvW - 18 - bwBadge, pvY + 12, bwBadge, 28, 14, accentSoft_);
        strokeRoundedRect(renderer_, pvX + pvW - 18 - bwBadge, pvY + 12, bwBadge, 28, 14, accent_);
        text_.draw(text_.small(), badgeTxt, pvX + pvW - 18 - bwBadge / 2, pvY + 17, accentBright_, 0, true);

        // 1) Live Focused Switch Card (demonstrates Theme + Corners + Lift + Focus Effect!)
        int mcX = pvX + 18, mcY = pvY + 56 - lift, mcW = 248, mcH = 118;
        fillRoundedRect(renderer_, mcX, mcY, mcW, mcH, 16, COL_CARD_FOCUS);
        drawFocusEffect(renderer_, mcX, mcY, mcW, mcH, 16, accent_, accentBright_, pulse);
        fillRoundedRect(renderer_, mcX + 12, mcY + 12, 62, 22, 11, accent_);
        text_.draw(text_.small(), tr("SÉRIE", "SERIES"), mcX + 43, mcY + 14, COL_WHITE, 0, true);
        text_.draw(text_.body(), "Hajin Originals", mcX + 12, mcY + 46, COL_TEXT, mcW - 24);
        text_.draw(text_.small(), tr("Card focado com efeito", "Focused card w/ effect"),
                   mcX + 12, mcY + 74, COL_TEXT_MUTED, mcW - 24);
        fillRoundedRect(renderer_, mcX + 12, mcY + 102, mcW - 24, 5, 2, COL_PANEL);
        fillRoundedRect(renderer_, mcX + 12, mcY + 102, (mcW - 24) * 65 / 100, 5, 2, accent_);

        // 2) Live Switch Buttons & Pills
        int mbX = pvX + 286, mbY = pvY + 56;
        fillRoundedRect(renderer_, mbX, mbY, 240, 44, 22, accent_);
        drawPlayIcon(renderer_, mbX + 28, mbY + 22, 14, COL_WHITE);
        text_.draw(text_.body(), tr("Assistir Agora", "Watch Now"), mbX + 52, mbY + 11, COL_WHITE);

        fillRoundedRect(renderer_, mbX, mbY + 58, 114, 40, 16, COL_CARD);
        strokeRoundedRect(renderer_, mbX, mbY + 58, 114, 40, 16, COL_BORDER);
        text_.draw(text_.small(), tr("★ Favorito", "★ Favorite"), mbX + 57, mbY + 69, COL_TEXT, 0, true);

        fillRoundedRect(renderer_, mbX + 126, mbY + 58, 114, 40, 16, COL_PANEL);
        strokeRoundedRect(renderer_, mbX + 126, mbY + 58, 114, 40, 16, accent_);
        text_.draw(text_.small(), tr("Episódios", "Episodes"), mbX + 183, mbY + 69, accentBright_, 0, true);

        // 3) Live Mini Clean Player Preview
        int mpX = pvX + 546, mpY = pvY + 52, mpW = pvW - 564, mpH = 124;
        fillRoundedRect(renderer_, mpX, mpY, mpW, mpH, 16, SDL_Color{8, 10, 15, 255});
        strokeRoundedRect(renderer_, mpX, mpY, mpW, mpH, 16, accent_);
        text_.draw(text_.small(), "HAJIN PLAYER • T1 E01", mpX + 14, mpY + 10, COL_WHITE);
        fillCircle(renderer_, mpX + 54, mpY + 64, 20, accent_);
        drawPlayIcon(renderer_, mpX + 54, mpY + 64, 14, COL_WHITE);
        fillRoundedRect(renderer_, mpX + mpW - 144, mpY + 48, 130, 30, 15, SDL_Color{16, 20, 30, 238});
        strokeRoundedRect(renderer_, mpX + mpW - 144, mpY + 48, 130, 30, 15, accent_);
        text_.draw(text_.small(), tr("Pular Abertura", "Skip Intro"), mpX + mpW - 79, mpY + 55, COL_WHITE, 0, true);
        fillRoundedRect(renderer_, mpX + 14, mpY + 104, mpW - 28, 6, 3, SDL_Color{42, 48, 62, 255});
        fillRoundedRect(renderer_, mpX + 14, mpY + 104, (mpW - 28) * 48 / 100, 6, 3, accent_);
        fillCircle(renderer_, mpX + 14 + (mpW - 28) * 48 / 100, mpY + 107, 5, COL_WHITE);

        renderFooter(tr("[Setas] Navegar   [A] Editar/Aplicar   [B] Voltar Menu   [Y] Branco/Preto   [-] Padrão   [X] Menu",
                        "[D-Pad] Browse   [A] Edit/Apply   [B] Back   [Y] White/Black   [-] Defaults   [X] Menu"),
                     "HajinTV v5.1.1");
    }

    void renderMediaTab(Uint32 now) {
        // Smooth horizontal slide-in effect when switching tabs (e.g., passing into Series!)
        Uint32 tabElapsed = now - tabAnimStartTick_;
        double tabT = (tabElapsed < 260) ? easeOutCubic(static_cast<double>(tabElapsed) / 260.0) : 1.0;
        int slideX = static_cast<int>((1.0 - tabT) * 28.0) * tabSlideDir_;

        const int sideX = 24 + slideX, sideY = 86, sideW = 294, sideH = 578;
        fillRoundedRect(renderer_, sideX, sideY, sideW, sideH, 20, COL_SURFACE);
        strokeRoundedRect(renderer_, sideX, sideY, sideW, sideH, 20,
                          focusPane_ == FocusPane::Groups ? accent_ : COL_BORDER);

        text_.draw(text_.small(), tr("CATEGORIAS", "CATEGORIES"), sideX + 16, sideY + 10, COL_TEXT_DIM);

        constexpr int maxVisibleGroups = 11;
        int rowY = sideY + 34;
        for (int i = 0; i < maxVisibleGroups; ++i) {
            int idx = groupScroll_ + i;
            if (idx >= static_cast<int>(groups_.size())) break;

            bool isSelected = (idx == selectedGroupIdx_);
            bool isFocused = isSelected && (focusPane_ == FocusPane::Groups);

            SDL_Color bg = isFocused ? COL_CARD_FOCUS : (isSelected ? accentSoft_ : COL_SURFACE);
            fillRoundedRect(renderer_, sideX + 8, rowY, sideW - 16, 44, 12, bg);
            if (isSelected) {
                fillRoundedRect(renderer_, sideX + 12, rowY + 8, 4, 28, 2, isFocused ? accentBright_ : accent_);
            }

            const auto& grp = groups_[idx];
            std::string cntStr = std::to_string(grp.second);
            int cntW = text_.measureWidth(text_.small(), cntStr);

            text_.draw(text_.body(), grp.first, sideX + 22, rowY + 11,
                       isSelected ? COL_TEXT : COL_TEXT_MUTED, sideW - 50 - cntW);
            text_.draw(text_.small(), cntStr, sideX + sideW - 18 - cntW, rowY + 13,
                       isSelected ? accentBright_ : COL_TEXT_DIM);
            rowY += 48;
        }

        const int mainX = 334 + slideX, mainY = 86, mainW = 922, mainH = 578;
        fillRoundedRect(renderer_, mainX, mainY, mainW, mainH, 20, COL_SURFACE);
        strokeRoundedRect(renderer_, mainX, mainY, mainW, mainH, 20,
                          focusPane_ == FocusPane::Items ? accent_ : COL_BORDER);

        // Subtle luminous top sweep line when entering the Series tab!
        if ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series) && tabElapsed < 420) {
            double st = easeOutCubic(static_cast<double>(tabElapsed) / 420.0);
            int lineW = static_cast<int>((mainW - 36) * st);
            if (lineW > 4) fillRoundedRect(renderer_, mainX + 18, mainY + 2, lineW, 3, 1, accent_);
        }

        std::string headerTitle = std::string(tabLabel(currentTab_));
        if (selectedGroupIdx_ > 0 && selectedGroupIdx_ < static_cast<int>(groups_.size())) {
            headerTitle += "  /  " + groups_[selectedGroupIdx_].first;
        }
        int itemCount = activeBrowserItemCount();
        std::string countInfo = std::to_string(itemCount) +
                                ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series)
                                     ? tr(" séries", " series")
                                     : tr(" itens", " items"));
        if (!activePlaylistName_.empty()) {
            countInfo = activePlaylistName_ + "  •  " + countInfo;
        }
        text_.draw(text_.small(), headerTitle, mainX + 18, mainY + 10, accentBright_, 520);
        int ciW = text_.measureWidth(text_.small(), countInfo);
        text_.draw(text_.small(), countInfo, mainX + mainW - 18 - ciW, mainY + 10, COL_TEXT_DIM);

        if (itemCount == 0) {
            std::string emptyTitle = channels_.empty()
                                         ? tr("Nenhuma lista M3U carregada", "No M3U playlist loaded")
                                         : tr("Nenhum item encontrado nesta aba", "No items found in this tab");
            std::string emptySub = channels_.empty()
                                       ? tr("Use [R] para ir à aba Listas e adicionar um link ou ler do cartão SD.",
                                            "Press [R] to go to Lists tab and add a link or read from SD card.")
                                       : (searchQuery_.empty()
                                              ? tr("Experimente outra aba ou adicione favoritos com [Y].",
                                                   "Try another tab or add favorites with [Y].")
                                              : tr("Pressione [-] para limpar a pesquisa atual.",
                                                   "Press [-] to clear the current search."));
            text_.draw(text_.heading(), emptyTitle, mainX + mainW / 2, mainY + 230, COL_TEXT_MUTED, 0, true);
            text_.draw(text_.small(), emptySub, mainX + mainW / 2, mainY + 266, COL_TEXT_DIM, 0, true);
        } else {
            constexpr int maxVisibleItems = 9;
            int iy = mainY + 34;
            for (int i = 0; i < maxVisibleItems; ++i) {
                int idx = itemScroll_ + i;
                if (idx >= itemCount) break;

                bool isSel = (idx == selectedItemIdx_) && (focusPane_ == FocusPane::Items);
                int cardX = mainX + 12;
                int cardW = mainW - 32;
                int cardY = iy;
                int cardH = 54;

                // Animated pop-out + breathing glow + shimmer sweep when selecting a Series (or item)!
                if (isSel) {
                    Uint32 fEl = now - seriesFocusTick_;
                    double popT = (fEl < 200) ? easeOutBack(static_cast<double>(fEl) / 200.0) : 1.0;
                    int expand = static_cast<int>(popT * 4.0);
                    cardX -= expand;
                    cardW += expand * 2;
                    cardY -= 1;
                    cardH += 2;

                    double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(now) / 240.0);
                    Uint8 glowA = static_cast<Uint8>(40 + pulse * 55);
                    strokeRoundedRect(renderer_, cardX - 2, cardY - 2, cardW + 4, cardH + 4, 16,
                                      SDL_Color{accent_.r, accent_.g, accent_.b, glowA});
                }

                fillRoundedRect(renderer_, cardX, cardY, cardW, cardH, 14, isSel ? COL_CARD_FOCUS : COL_CARD);
                if (isSel) {
                    fillRoundedRect(renderer_, cardX + 5, cardY + 8, 4, cardH - 16, 2, accent_);
                    strokeRoundedRect(renderer_, cardX, cardY, cardW, cardH, 14, accentBright_);
                    // Smooth highlight shimmer across selected Series card
                    Uint32 fEl = now - seriesFocusTick_;
                    if (fEl < 420) {
                        double shT = static_cast<double>(fEl) / 420.0;
                        int shX = cardX + 10 + static_cast<int>(shT * (cardW - 80));
                        Uint8 shA = static_cast<Uint8>((1.0 - shT) * 75.0);
                        fillRoundedRect(renderer_, shX, cardY + 4, 60, cardH - 8, 10, SDL_Color{255, 255, 255, shA});
                    }
                } else {
                    strokeRoundedRect(renderer_, cardX, cardY, cardW, cardH, 14, COL_BORDER);
                }

                if ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series)) {
                    const auto& sg = allSeries_[filteredSeriesIndices_[idx]];
                    fillCircle(renderer_, mainX + 31, iy + 27, 5, accentBright_);
                    text_.draw(text_.body(), sg.name, mainX + 48, iy + 7, COL_TEXT, mainW - 280);
                    std::string meta;
                    if (sg.isRemoteSaimo && !sg.episodesLoaded) {
                        meta = sg.group + "  •  " + std::to_string(sg.remoteEpisodeCount) +
                               tr(" Episódios disponíveis", " Episodes available");
                    } else {
                        meta = sg.group + "  •  " +
                               std::to_string(sg.seasons.size()) +
                               (sg.seasons.size() == 1 ? tr(" Temporada", " Season") : tr(" Temporadas", " Seasons")) +
                               "  •  " + std::to_string(sg.episodeIndices.size()) +
                               tr(" Episódios", " Episodes");
                    }
                    text_.draw(text_.small(), meta, mainX + 48, iy + 30, COL_TEXT_MUTED, mainW - 290);

                    int bx = mainX + mainW - 225;
                    if (isSeriesFavorite(sg)) {
                        drawBadge(renderer_, text_, "★ FAV", bx, iy + 16, {66, 52, 14, 255}, COL_GOLD, bx);
                    }
                    drawBadge(renderer_, text_, tr("EPISÓDIOS", "EPISODES"), bx, iy + 16, accentSoft_, COL_TEXT, bx);
                } else {
                    const auto& ch = channels_[filteredIndices_[idx]];
                    SDL_Color dotCol = COL_LIVE_RED;
                    if (ch.category == hajin::MediaCategory::Movies) dotCol = accent_;
                    else if (ch.category == hajin::MediaCategory::Series) dotCol = accentBright_;
                    fillCircle(renderer_, mainX + 31, iy + 27, 5, dotCol);

                    text_.draw(text_.body(), ch.title, mainX + 48, iy + 7, COL_TEXT, mainW - 260);
                    text_.draw(text_.small(), ch.group, mainX + 48, iy + 30, COL_TEXT_MUTED, mainW - 280);

                    int badgeX = mainX + mainW - 230;
                    const auto* hist = findHistoryByUrl(ch.url);
                    if (hist && ch.category != hajin::MediaCategory::Live) {
                        if (hist->completed) {
                            drawBadge(renderer_, text_, tr("✓ VISTO", "✓ SEEN"),
                                      badgeX, iy + 16, {20, 62, 42, 255}, COL_GREEN, badgeX);
                        } else if (hist->positionSec >= 5.0) {
                            drawBadge(renderer_, text_, formatTimeSec(hist->positionSec),
                                      badgeX, iy + 16, accentSoft_, accentBright_, badgeX);
                            if (hist->durationSec > 0.0) {
                                double frac = std::clamp(hist->positionSec / hist->durationSec, 0.0, 1.0);
                                fillRoundedRect(renderer_, mainX + 20, iy + 48, mainW - 48, 4, 2, COL_PANEL);
                                fillRoundedRect(renderer_, mainX + 20, iy + 48,
                                                std::max(4, static_cast<int>((mainW - 48) * frac)), 4, 2, accent_);
                            }
                        }
                    }
                    if (ch.isFavorite) {
                        drawBadge(renderer_, text_, "FAV", badgeX, iy + 16, {66, 52, 14, 255}, COL_GOLD, badgeX);
                    }
                    if (!ch.userAgent.empty()) {
                        drawBadge(renderer_, text_, "UA", badgeX, iy + 16, COL_BADGE_BG, COL_BADGE_TXT, badgeX);
                    }
                    if (!ch.referer.empty()) {
                        drawBadge(renderer_, text_, "REF", badgeX, iy + 16, COL_BADGE_BG, COL_BADGE_TXT, badgeX);
                    }
                }

                iy += 60;
            }

            if (itemCount > maxVisibleItems) {
                int trackH = maxVisibleItems * 60 - 6;
                int thumbH = std::max(28, (trackH * maxVisibleItems) / itemCount);
                int maxScroll = itemCount - maxVisibleItems;
                int thumbY = mainY + 34 + ((trackH - thumbH) * itemScroll_) / std::max(1, maxScroll);
                fillRoundedRect(renderer_, mainX + mainW - 12, mainY + 34, 6, trackH, 3, COL_PANEL);
                fillRoundedRect(renderer_, mainX + mainW - 12, thumbY, 6, thumbH, 3, accent_);
            }
        }

        std::string hints = ((currentTab_ == AppTab::Catalog && catalogSubView_ == CatalogSubView::Series))
                                ? tr("[A] Abrir Série   [Y] Favorito   [X] Pesquisar   [L/R] Abas   [+] Sair",
                                     "[A] Open Series   [Y] Favorite   [X] Search   [L/R] Tabs   [+] Exit")
                                : tr("[A] Reproduzir   [Y] Favorito   [X] Pesquisar   [L/R] Abas   [+] Sair",
                                     "[A] Play   [Y] Favorite   [X] Search   [L/R] Tabs   [+] Exit");
        if (!searchQuery_.empty()) hints += tr("   [-] Limpar busca", "   [-] Clear search");
        renderFooter(hints, std::string(tr("Filmes: ", "Movies: ")) + std::to_string(movieCount_) +
                            tr(" | Séries: ", " | Series: ") + std::to_string(allSeries_.size()) +
                            tr(" | Ao Vivo: ", " | Live: ") + std::to_string(liveCount_));
    }

    // Prime Video inspired Series Page: Series Name Bar at Top + Animated Cascade Episodes Strip at Bottom!
    void renderSeriesDetail(Uint32 now) {
        if (activeSeriesIdx_ < 0 || activeSeriesIdx_ >= static_cast<int>(allSeries_.size())) return;
        const auto& sg = allSeries_[activeSeriesIdx_];

        Uint32 enterEl = now - seriesEnterTick_;
        double heroT = (enterEl < 340) ? easeOutCubic(static_cast<double>(enterEl) / 340.0) : 1.0;
        int heroSlideX = static_cast<int>((1.0 - heroT) * -36.0);

        // Top Series Title Bar (Prime Video style) with animated accent sweep
        fillRect(renderer_, 0, 0, SCREEN_W, 82, COL_SURFACE);
        int topSweepW = static_cast<int>(SCREEN_W * heroT);
        fillRect(renderer_, 0, 80, topSweepW, 2, accent_);

        fillRoundedRect(renderer_, 28, 22, 118, 38, 19, COL_PANEL);
        strokeRoundedRect(renderer_, 28, 22, 118, 38, 19, COL_BORDER);
        text_.draw(text_.small(), tr("[B] Voltar", "[B] Back"), 87, 32, COL_TEXT, 0, true);

        text_.draw(text_.title(), sg.name, 168 + heroSlideX, 24, COL_TEXT, 780);
        std::string topBadge = sg.group;
        int tbw = text_.measureWidth(text_.small(), topBadge);
        text_.draw(text_.small(), topBadge, SCREEN_W - 28 - tbw, 32, accentBright_);

        // Hero Banner Section with subtle ambient glow
        fillRect(renderer_, 0, 82, SCREEN_W, 222, COL_SURFACE);
        fillRect(renderer_, 0, 82, 6, 222, accent_);
        if (enterEl < 500) {
            double flashT = 1.0 - (static_cast<double>(enterEl) / 500.0);
            fillRect(renderer_, 6, 82, SCREEN_W - 6, 222,
                     SDL_Color{accent_.r, accent_.g, accent_.b, static_cast<Uint8>(flashT * 38.0)});
        }

        // Right Hero Cover Poster Card for this Series (automatic TMDB / M3U / TVMaze cover!)
        {
            int pcX = SCREEN_W - 180, pcY = 94, pcW = 148, pcH = 198;
            drawSoftCardShadow(renderer_, pcX, pcY, pcW, pcH, 16);
            fillRoundedRect(renderer_, pcX, pcY, pcW, pcH, 16, COL_PANEL);
            int pw = 0, ph = 0;
            SDL_Texture* pTex = posterCache_.getOrRequest("s:" + sg.name, sg.poster, sg.name, true, pw, ph);
            if (pTex) {
                drawCoverPoster(renderer_, pTex, pw, ph, pcX + 3, pcY + 3, pcW - 6, pcH - 6, false);
            } else {
                fillCircle(renderer_, pcX + pcW / 2, pcY + pcH / 2 - 10, 30, accentSoft_);
                drawPlayIcon(renderer_, pcX + pcW / 2, pcY + pcH / 2 - 10, 18, accent_);
                text_.draw(text_.small(), tr("CAPA", "COVER"), pcX + pcW / 2, pcY + pcH - 34, COL_TEXT_DIM, pcW - 16, true);
            }
            strokeRoundedRect(renderer_, pcX, pcY, pcW, pcH, 16, accent_);
        }

        text_.draw(text_.hero(), sg.name, 36 + heroSlideX, 108, COL_TEXT, 940);
        std::string stats = std::to_string(sg.seasons.size()) +
                            (sg.seasons.size() == 1 ? tr(" Temporada", " Season") : tr(" Temporadas", " Seasons")) +
                            "  •  " + std::to_string(sg.episodeIndices.size()) +
                            tr(" Episódios", " Episodes") + "  •  " + sg.group;
        text_.draw(text_.body(), stats, 36 + heroSlideX, 158, COL_TEXT_MUTED, 900);

        // Selected episode preview summary
        if (!seasonEpisodeChannels_.empty() && selectedEpIdx_ < static_cast<int>(seasonEpisodeChannels_.size())) {
            const auto& ep = channels_[seasonEpisodeChannels_[selectedEpIdx_]];
            char epPrefix[48];
            std::snprintf(epPrefix, sizeof(epPrefix), "%s%d %s%02d  •  ",
                          tr("T", "S"), std::max(1, ep.season), "E", ep.episode);
            text_.draw(text_.body(), std::string(epPrefix) + ep.episodeTitle,
                       36 + heroSlideX, 194, accentBright_, 960);
        }

        // Primary Prime-style Play / Resume button
        std::string playBtnText = tr("Assistir Episódio", "Watch Episode");
        if (!seasonEpisodeChannels_.empty() && selectedEpIdx_ < static_cast<int>(seasonEpisodeChannels_.size())) {
            const auto& ep = channels_[seasonEpisodeChannels_[selectedEpIdx_]];
            const auto* hist = findHistoryByUrl(ep.url);
            if (hist && !hist->completed && hist->positionSec > 5.0) {
                playBtnText = std::string(tr("Continuar ", "Resume ")) + formatTimeSec(hist->positionSec);
            }
        }
        fillRoundedRect(renderer_, 36 + heroSlideX, 236, 252, 48, 24, accent_);
        drawPlayIcon(renderer_, 66 + heroSlideX, 260, 18, COL_WHITE);
        text_.draw(text_.body(), playBtnText, 90 + heroSlideX, 249, COL_WHITE);

        // Favorite Series button right next to Play button (Prime Video / SaimoTV style!)
        bool seriesFav = isSeriesFavorite(sg);
        fillRoundedRect(renderer_, 302 + heroSlideX, 236, 234, 48, 24, seriesFav ? SDL_Color{66, 52, 14, 255} : COL_PANEL);
        strokeRoundedRect(renderer_, 302 + heroSlideX, 236, 234, 48, 24, seriesFav ? COL_GOLD : COL_BORDER);
        text_.draw(text_.body(),
                   seriesFav ? tr("★ Nos Favoritos [Y]", "★ Favorited [Y]")
                             : tr("☆ Favoritar Série [Y]", "☆ Favorite Series [Y]"),
                   419 + heroSlideX, 249, seriesFav ? COL_GOLD : COL_TEXT, 0, true);

        // Comments toggle button right next to Favorite button!
        int commCount = 0;
        bool isAdmUser = (loggedInUserIdx_ >= 0 && loggedInUserIdx_ < static_cast<int>(users_.size()) && users_[loggedInUserIdx_].isAdmin);
        for (const auto& cm : comments_) {
            if (cm.seriesKey == sg.name && (!cm.pendingReview || isAdmUser)) ++commCount;
        }
        fillRoundedRect(renderer_, 550 + heroSlideX, 236, 246, 48, 24, seriesShowComments_ ? accent_ : COL_PANEL);
        strokeRoundedRect(renderer_, 550 + heroSlideX, 236, 246, 48, 24, accent_);
        text_.draw(text_.body(),
                   std::string(tr("💬 Comentários (", "💬 Comments (")) + std::to_string(commCount) + ") [ZR]",
                   673 + heroSlideX, 249, seriesShowComments_ ? COL_WHITE : COL_TEXT, 230, true);

        if (seriesShowComments_) {
            fillRect(renderer_, 0, 304, SCREEN_W, SCREEN_H - 304, COL_BG);
            text_.draw(text_.heading(), tr("Comentários da Série (use ||trecho|| p/ Spoiler parcial)",
                                           "Series Comments (use ||part|| for partial Spoiler)"),
                       28, 318, COL_TEXT);
            fillRoundedRect(renderer_, SCREEN_W - 280, 314, 252, 38, 19, accent_);
            text_.draw(text_.small(), tr("[Y] + Novo Comentário", "[Y] + New Comment"),
                       SCREEN_W - 154, 323, COL_WHITE, 0, true);

            std::vector<size_t> vis;
            for (size_t i = 0; i < comments_.size(); ++i) {
                if (comments_[i].seriesKey == sg.name && (!comments_[i].pendingReview || isAdmUser)) vis.push_back(i);
            }
            if (vis.empty()) {
                text_.draw(text_.body(), tr("Nenhum comentário ainda. Aperte [Y] (ou [A]) para ser o primeiro!",
                                            "No comments yet. Press [Y] (or [A]) to be the first!"),
                           SCREEN_W / 2, 460, COL_TEXT_DIM, 0, true);
            } else {
                int start = std::max(0, seriesCommentIdx_ - 1);
                for (int r = 0; r < 3 && start + r < static_cast<int>(vis.size()); ++r) {
                    const auto& cm = comments_[vis[start + r]];
                    bool sel = (start + r == seriesCommentIdx_);
                    int ry = 368 + r * 100;
                    fillRoundedRect(renderer_, 28, ry, SCREEN_W - 56, 90, 16, sel ? COL_CARD_FOCUS : COL_SURFACE);
                    strokeRoundedRect(renderer_, 28, ry, SCREEN_W - 56, 90, 16, sel ? accent_ : COL_BORDER);
                    int bx = 44;
                    text_.draw(text_.small(), cm.author, bx, ry + 10, accentBright_);
                    bx += text_.measureWidth(text_.small(), cm.author) + 12;
                    if (const auto* au = findAccountByName(cm.author)) {
                        if (!au->tag.empty()) drawBadge(renderer_, text_, au->tag, bx, ry + 8, accentSoft_, accentBright_, bx);
                    }
                    if (!cm.tag.empty()) drawBadge(renderer_, text_, cm.tag, bx, ry + 8, accent_, COL_WHITE, bx);
                    bool revealed = (revealedSpoilers_.find(cm.id) != revealedSpoilers_.end());
                    bool hasPart = hajin::commentHasPartialSpoiler(cm.text);
                    if (cm.wholeSpoiler && !revealed) {
                        fillRoundedRect(renderer_, 44, ry + 34, 520, 26, 8, COL_PANEL);
                        text_.draw(text_.small(), tr("▓▓▓ SPOILER EMBAÇADO — Aperte [A] para ver aviso ▓▓▓",
                                                     "▓▓▓ BLURRED SPOILER — Press [A] to confirm ▓▓▓"),
                                   56, ry + 39, COL_GOLD);
                    } else if (hasPart && !revealed) {
                        auto segs = hajin::parseSpoilerSegments(cm.text);
                        int txCursor = 44;
                        for (const auto& sgPart : segs) {
                            if (sgPart.isSpoiler) {
                                std::string mask = tr("[▓▓ SPOILER [A] ▓▓]", "[▓▓ SPOILER [A] ▓▓]");
                                int mw = text_.measureWidth(text_.small(), mask) + 14;
                                fillRoundedRect(renderer_, txCursor, ry + 34, mw, 24, 6, SDL_Color{76, 56, 18, 220});
                                text_.draw(text_.small(), mask, txCursor + 7, ry + 38, COL_GOLD);
                                txCursor += mw + 6;
                            } else {
                                text_.draw(text_.small(), sgPart.text, txCursor, ry + 38, COL_TEXT, SCREEN_W - txCursor - 56);
                                txCursor += text_.measureWidth(text_.small(), sgPart.text) + 4;
                            }
                            if (txCursor > SCREEN_W - 140) break;
                        }
                    } else {
                        std::string cleanTxt = cm.text;
                        size_t p = 0;
                        while ((p = cleanTxt.find("||", p)) != std::string::npos) cleanTxt.erase(p, 2);
                        text_.draw(text_.body(), cleanTxt, 44, ry + 34, COL_TEXT, SCREEN_W - 92);
                    }
                    // Bottom Report Spoiler & Report Abuse actions right under every comment!
                    text_.draw(text_.small(), tr("[X] 🙈 Denunciar Spoiler    •    [-] 🚩 Denunciar    •    [A] Ver Spoiler",
                                                 "[X] 🙈 Report Spoiler    •    [-] 🚩 Report    •    [A] Reveal Spoiler"),
                               44, ry + 66, COL_TEXT_DIM);
                }
            }
            renderFooter(tr("[Y] Comentar   [A] Abrir Spoiler   [X] 🙈 Denunciar Spoiler   [-] 🚩 Denunciar   [ZR/B] Episódios",
                            "[Y] Comment   [A] Open Spoiler   [X] 🙈 Report Spoiler   [-] 🚩 Report   [ZR/B] Episodes"), "HajinTV v5.1.1");
            return;
        }

        // Season Selector Pills
        fillRect(renderer_, 0, 304, SCREEN_W, 74, COL_BG);
        text_.draw(text_.small(), tr("EPISÓDIOS", "EPISODES"), 28, 314, COL_TEXT_DIM);

        int sx = 28;
        for (size_t i = 0; i < sg.seasons.size(); ++i) {
            bool active = (static_cast<int>(i) == selectedSeasonIdx_);
            int sw = 136;
            fillRoundedRect(renderer_, sx, 336, sw, 36, 18, active ? accentSoft_ : COL_PANEL);
            strokeRoundedRect(renderer_, sx, 336, sw, 36, 18, active ? accent_ : COL_BORDER);
            std::string sLbl = std::string(tr("Temporada ", "Season ")) + std::to_string(sg.seasons[i]);
            text_.draw(text_.small(), sLbl, sx + sw / 2, 345, active ? COL_TEXT : COL_TEXT_MUTED, 0, true);
            sx += sw + 10;
            if (sx > SCREEN_W - 160) break;
        }

        // Prime Video Bottom Horizontal Episode Cards with Staggered Cascade Entry + Hover Lift!
        constexpr int visibleCards = 4;
        int epCount = static_cast<int>(seasonEpisodeChannels_.size());
        int baseCardY = 404;
        int cardW = 294;
        int cardH = 236;
        double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(now) / 240.0);

        for (int i = 0; i < visibleCards; ++i) {
            int idx = epScroll_ + i;
            if (idx >= epCount) break;

            const auto& ep = channels_[seasonEpisodeChannels_[idx]];
            bool sel = (idx == selectedEpIdx_);
            int cx = 28 + i * (cardW + 14);

            // Staggered slide-up cascade when entering Series page
            int staggerDelay = i * 55;
            double cardEnterT = (static_cast<int>(enterEl) > staggerDelay)
                                    ? easeOutCubic(std::min(1.0, static_cast<double>(static_cast<int>(enterEl) - staggerDelay) / 260.0))
                                    : 0.0;
            int cascadeOffset = static_cast<int>((1.0 - cardEnterT) * 46.0);

            // Smooth lift-up effect on selected episode card
            int liftY = 0;
            if (sel) {
                Uint32 epEl = now - epFocusTick_;
                double liftT = (epEl < 180) ? easeOutBack(static_cast<double>(epEl) / 180.0) : 1.0;
                liftY = -static_cast<int>(liftT * 10.0);
            }
            int cardY = baseCardY + cascadeOffset + liftY;

            if (sel) {
                Uint8 glowA = static_cast<Uint8>(55 + pulse * 70);
                strokeRoundedRect(renderer_, cx - 3, cardY - 3, cardW + 6, cardH + 6, 21,
                                  SDL_Color{accent_.r, accent_.g, accent_.b, glowA});
            }

            fillRoundedRect(renderer_, cx, cardY, cardW, cardH, 18, sel ? COL_CARD_FOCUS : COL_CARD);
            strokeRoundedRect(renderer_, cx, cardY, cardW, cardH, 18, sel ? accentBright_ : COL_BORDER);
            if (sel) {
                strokeRoundedRect(renderer_, cx + 1, cardY + 1, cardW - 2, cardH - 2, 17, accent_);
            }

            // Styled rounded episode thumbnail top box
            fillRoundedRect(renderer_, cx + 10, cardY + 12, cardW - 20, 118, 14, sel ? accentSoft_ : COL_PANEL);
            fillCircle(renderer_, cx + cardW / 2, cardY + 71, 24, sel ? accent_ : SDL_Color{32, 42, 64, 255});
            drawPlayIcon(renderer_, cx + cardW / 2, cardY + 71, 16, COL_WHITE);

            char epCode[32];
            std::snprintf(epCode, sizeof(epCode), "%s%d • E%02d",
                          tr("T", "S"), std::max(1, ep.season), ep.episode);
            int bx = cx + 18;
            drawBadge(renderer_, text_, epCode, bx, cardY + 20, {10, 13, 20, 210}, COL_WHITE, bx);
            if (ep.isFavorite) {
                drawBadge(renderer_, text_, "FAV", cx + cardW - 56, cardY + 20, {66, 52, 14, 230}, COL_GOLD, bx);
            }

            // Episode rounded progress bar on thumbnail bottom (Prime Video / Netflix style!)
            const auto* epHist = findHistoryByUrl(ep.url);
            if (epHist && epHist->durationSec > 0.0) {
                double frac = epHist->completed ? 1.0 : std::clamp(epHist->positionSec / epHist->durationSec, 0.0, 1.0);
                fillRoundedRect(renderer_, cx + 16, cardY + 120, cardW - 32, 5, 2, SDL_Color{10, 13, 20, 195});
                fillRoundedRect(renderer_, cx + 16, cardY + 120,
                                std::max(5, static_cast<int>((cardW - 32) * frac)), 5, 2,
                                epHist->completed ? COL_GREEN : accent_);
            }

            // Episode title & info below thumbnail
            text_.draw(text_.body(), ep.episodeTitle, cx + 14, cardY + 142, COL_TEXT, cardW - 28);
            text_.draw(text_.small(), sg.name, cx + 14, cardY + 172, COL_TEXT_MUTED, cardW - 28);
            std::string epStatus = sel ? tr("Pressione [A] para assistir", "Press [A] to watch")
                                       : tr("Episódio completo", "Full episode");
            SDL_Color epStatusCol = sel ? accentBright_ : COL_TEXT_DIM;
            if (epHist) {
                if (epHist->completed) {
                    epStatus = tr("✓ Assistido", "✓ Watched");
                    epStatusCol = COL_GREEN;
                } else if (epHist->positionSec >= 5.0) {
                    epStatus = std::string(tr("Parou em ", "Stopped at ")) + formatTimeSec(epHist->positionSec);
                    epStatusCol = accentBright_;
                }
            }
            text_.draw(text_.small(), epStatus, cx + 14, cardY + 202, epStatusCol, cardW - 28);
        }

        // Scroll indicator
        if (epCount > visibleCards) {
            std::string pageInfo = std::to_string(selectedEpIdx_ + 1) + " / " + std::to_string(epCount);
            int pw = text_.measureWidth(text_.small(), pageInfo);
            text_.draw(text_.small(), pageInfo, SCREEN_W - 28 - pw, 382, COL_TEXT_MUTED);
        }

        renderFooter(tr("[Esq/Dir] Escolher episódio   [A] Assistir   [L/R] Trocar temporada   [Y] Favorito   [B] Voltar",
                        "[Left/Right] Select episode   [A] Watch   [L/R] Switch season   [Y] Favorite   [B] Back"),
                     sg.name);
    }

    void renderListsTab(Uint32 now) {
        double pulse = uiPulse(now, 230.0);

        // 1. Unified NX-Mod-Manager Dedicated GlobalHeader (Floating Title Capsule + Floating Status Capsule)
        fillRect(renderer_, 0, 0, SCREEN_W, 74, COL_BG);
        fillRect(renderer_, 24, 73, SCREEN_W - 48, 1, COL_BORDER);
        renderDedicatedTitleCapsule("CF", tr("Configurar Listas", "Manage Sources"));
        renderGlobalStatusCapsule(SCREEN_W - 24, 37);

        // LEFT CARD: Switch Settings "| Fontes (Canais & Filmes/Séries)" — starts 100% BLANK!
        const int lx = 24, ly = 86, lw = 626, lh = 556;
        drawSoftCardShadow(renderer_, lx, ly, lw, lh, 16);
        fillRoundedRect(renderer_, lx, ly, lw, lh, 16, COL_SURFACE);
        strokeRoundedRect(renderer_, lx, ly, lw, lh, 16,
                          focusPane_ == FocusPane::Groups ? accent_ : COL_BORDER);

        fillRoundedRect(renderer_, lx + 24, ly + 18, 3, 24, 1, COL_TEXT_MUTED);
        text_.draw(text_.heading(), tr("Fontes de Conteúdo", "Content Sources"), lx + 36, ly + 16, COL_TEXT);
        text_.draw(text_.small(),
                   tr("Cole qualquer link .m3u / .m3u8 ou portal (.txt/.json). Começa em branco!",
                      "Paste any .m3u / .m3u8 or portal (.txt/.json) link. Starts blank!"),
                   lx + 24, ly + 48, COL_TEXT_MUTED, lw - 48);

        // Field 0: Link de Canais
        bool f0 = (focusPane_ == FocusPane::Groups) && (selectedListAction_ == 0);
        text_.draw(text_.body(), tr("Link de Canais", "Channels URL"), lx + 24, 180, COL_TEXT);
        fillRoundedRect(renderer_, lx + lw - 108, 178, 84, 26, 13, COL_PANEL);
        strokeRoundedRect(renderer_, lx + lw - 108, 178, 84, 26, 13, COL_BORDER);
        text_.draw(text_.small(), tr("Limpar [Y]", "Clear [Y]"), lx + lw - 66, 182, COL_LIVE_RED, 0, true);

        fillRoundedRect(renderer_, lx + 24, 210, lw - 48, 42, 12, f0 ? accentSoft_ : COL_PANEL);
        if (f0) drawFocusEffect(renderer_, lx + 24, 210, lw - 48, 42, 12, accent_, accentBright_, pulse);
        else strokeRoundedRect(renderer_, lx + 24, 210, lw - 48, 42, 12, COL_BORDER);
        text_.draw(text_.body(),
                   config_.channelsSourceUrl.empty()
                       ? tr("(em branco — pressione [A] para colar seu link)",
                            "(blank — press [A] to enter your link)")
                       : config_.channelsSourceUrl,
                   lx + 38, 220,
                   config_.channelsSourceUrl.empty() ? COL_TEXT_DIM : COL_TEXT,
                   lw - 76);
        text_.draw(text_.small(),
                   tr("Aceita qualquer lista .m3u / .m3u8 de canais ao vivo ou portal web",
                      "Accepts any .m3u / .m3u8 live TV playlist or web portal"),
                   lx + 24, 257, COL_TEXT_DIM, lw - 48);

        // Field 1: Link de Filmes e Séries
        bool f1 = (focusPane_ == FocusPane::Groups) && (selectedListAction_ == 1);
        text_.draw(text_.body(), tr("Link de Filmes e Séries", "Movies & Series URL"), lx + 24, 290, COL_TEXT);
        fillRoundedRect(renderer_, lx + lw - 108, 288, 84, 26, 13, COL_PANEL);
        strokeRoundedRect(renderer_, lx + lw - 108, 288, 84, 26, 13, COL_BORDER);
        text_.draw(text_.small(), tr("Limpar [Y]", "Clear [Y]"), lx + lw - 66, 292, COL_LIVE_RED, 0, true);

        fillRoundedRect(renderer_, lx + 24, 320, lw - 48, 42, 12, f1 ? accentSoft_ : COL_PANEL);
        if (f1) drawFocusEffect(renderer_, lx + 24, 320, lw - 48, 42, 12, accent_, accentBright_, pulse);
        else strokeRoundedRect(renderer_, lx + 24, 320, lw - 48, 42, 12, COL_BORDER);
        text_.draw(text_.body(),
                   config_.vodSourceUrl.empty()
                       ? tr("(em branco — pressione [A] para colar seu link)",
                            "(blank — press [A] to enter your link)")
                       : config_.vodSourceUrl,
                   lx + 38, 330,
                   config_.vodSourceUrl.empty() ? COL_TEXT_DIM : COL_TEXT,
                   lw - 76);
        text_.draw(text_.small(),
                   tr("Aceita qualquer .m3u / .m3u8 de filmes e séries (agrupa temporadas auto!)",
                      "Accepts any movies & series .m3u / .m3u8 (auto-groups seasons!)"),
                   lx + 24, 367, COL_TEXT_DIM, lw - 48);

        // Action 2: Salvar e Carregar  &  Action 3: Limpar Links
        bool f2 = (focusPane_ == FocusPane::Groups) && (selectedListAction_ == 2);
        fillRoundedRect(renderer_, lx + 24, 398, 268, 44, 14, accent_);
        if (f2) drawFocusEffect(renderer_, lx + 24, 398, 268, 44, 14, accent_, accentBright_, pulse);
        text_.draw(text_.body(), tr("Salvar e Carregar", "Save & Load"),
                   lx + 158, 409, COL_WHITE, 0, true);

        bool f3 = (focusPane_ == FocusPane::Groups) && (selectedListAction_ == 3);
        fillRoundedRect(renderer_, lx + 308, 398, 294, 44, 14, f3 ? accentSoft_ : COL_PANEL);
        if (f3) drawFocusEffect(renderer_, lx + 308, 398, 294, 44, 14, accent_, accentBright_, pulse);
        else strokeRoundedRect(renderer_, lx + 308, 398, 294, 44, 14, COL_BORDER);
        text_.draw(text_.body(), tr("Limpar Links", "Clear Links"),
                   lx + 455, 409, f3 ? COL_TEXT : COL_TEXT_MUTED, 0, true);

        // Divider + Extra M3U & Header tools (Actions 4..7 in a clean 2x2 Switch grid)
        fillRect(renderer_, lx + 24, 458, lw - 48, 1, COL_BORDER);
        fillRoundedRect(renderer_, lx + 24, 468, 3, 16, 1, COL_TEXT_MUTED);
        text_.draw(text_.small(), tr("Ferramentas M3U, Cartão SD & Cabeçalhos", "M3U Tools, SD Card & Headers"),
                   lx + 34, 466, COL_TEXT_MUTED);

        const char* extraLabels[4] = {
            tr("+ Adicionar link M3U", "+ Add M3U Link"),
            tr("Ler arquivos do SD", "Scan SD Card"),
            tr("User-Agent HTTP", "HTTP User-Agent"),
            tr("Referer HTTP", "HTTP Referer")
        };
        const std::string extraSub[4] = {
            tr("Qualquer URL .m3u / .m3u8", "Any .m3u / .m3u8 URL"),
            "sdmc:/switch/HajinTV/lists/",
            config_.defaultUserAgent,
            config_.defaultReferer.empty() ? tr("(em branco)", "(blank)") : config_.defaultReferer
        };

        for (int i = 0; i < 4; ++i) {
            int actId = 4 + i;
            bool sel = (focusPane_ == FocusPane::Groups) && (selectedListAction_ == actId);
            int col = i % 2;
            int row = i / 2;
            int bx = lx + 24 + col * 296;
            int by = 492 + row * 72;
            int bw = 282;
            int bh = 60;
            fillRoundedRect(renderer_, bx, by, bw, bh, 12, sel ? accentSoft_ : COL_CARD);
            if (sel) drawFocusEffect(renderer_, bx, by, bw, bh, 12, accent_, accentBright_, pulse);
            else strokeRoundedRect(renderer_, bx, by, bw, bh, 12, COL_BORDER);
            text_.draw(text_.body(), extraLabels[i], bx + 14, by + 9, sel ? COL_TEXT : COL_TEXT_MUTED, bw - 24);
            text_.draw(text_.small(), extraSub[i], bx + 14, by + 33, COL_TEXT_DIM, bw - 24);
        }

        // RIGHT CARD: Switch Settings "| Minhas Listas M3U & Cartão SD"
        const int rx = 670, ry = 86, rw = 586, rh = 556;
        drawSoftCardShadow(renderer_, rx, ry, rw, rh, 16);
        fillRoundedRect(renderer_, rx, ry, rw, rh, 16, COL_SURFACE);
        strokeRoundedRect(renderer_, rx, ry, rw, rh, 16,
                          focusPane_ == FocusPane::Items ? accent_ : COL_BORDER);

        fillRoundedRect(renderer_, rx + 20, ry + 18, 3, 24, 1, COL_TEXT_MUTED);
        text_.draw(text_.heading(), tr("Minhas Listas M3U & SD", "My M3U & SD Lists"), rx + 32, ry + 16, COL_TEXT);
        std::string totalStr = std::to_string(playlists_.size()) + tr(" lista(s)", " list(s)");
        int tw = text_.measureWidth(text_.small(), totalStr);
        text_.draw(text_.small(), totalStr, rx + rw - 20 - tw, ry + 22, COL_TEXT_DIM);

        if (playlists_.empty()) {
            text_.draw(text_.body(), tr("Nenhuma lista adicionada ainda", "No playlists added yet"),
                       rx + rw / 2, ry + 215, COL_TEXT_MUTED, 0, true);
            text_.draw(text_.small(),
                       tr("Cole seu link à esquerda ou salve arquivos .m3u em sdmc:/switch/HajinTV/lists/",
                          "Paste your link on the left or place .m3u files in sdmc:/switch/HajinTV/lists/"),
                       rx + rw / 2, ry + 248, COL_TEXT_DIM, rw - 56, true);
        } else {
            constexpr int maxVisibleLists = 7;
            int lyRow = ry + 56;
            for (int i = 0; i < maxVisibleLists; ++i) {
                int idx = listScroll_ + i;
                if (idx >= static_cast<int>(playlists_.size())) break;

                const auto& p = playlists_[idx];
                bool isSel = (focusPane_ == FocusPane::Items) && (idx == selectedListIdx_);
                bool isActive = (!activePlaylistLocation_.empty() && p.location == activePlaylistLocation_);

                fillRoundedRect(renderer_, rx + 16, lyRow, rw - 32, 56, 12, isSel ? accentSoft_ : COL_CARD);
                if (isSel) {
                    drawFocusEffect(renderer_, rx + 16, lyRow, rw - 32, 56, 12, accent_, accentBright_, pulse);
                } else {
                    strokeRoundedRect(renderer_, rx + 16, lyRow, rw - 32, 56, 12, isActive ? accentBright_ : COL_BORDER);
                }

                int bx = rx + 26;
                drawBadge(renderer_, text_,
                          p.isLocal ? "SD" : "URL",
                          bx, lyRow + 7,
                          p.isLocal ? SDL_Color{22, 64, 52, 255} : accentSoft_,
                          p.isLocal ? COL_GREEN : COL_TEXT,
                          bx);
                if (isActive) {
                    drawBadge(renderer_, text_, tr("ATIVA", "ACTIVE"), bx, lyRow + 7, accent_, COL_WHITE, bx);
                }
                int rightReserve = p.isLocal ? 24 : 132;
                text_.draw(text_.body(), p.name, bx + 4, lyRow + 7, COL_TEXT, rx + rw - bx - rightReserve);
                text_.draw(text_.small(), p.location, rx + 26, lyRow + 32, COL_TEXT_MUTED, rw - rightReserve - 16);

                // Clear clickable red "Excluir [Y]" button on every saved URL list!
                if (!p.isLocal) {
                    int dx = rx + rw - 126;
                    int dy = lyRow + 12;
                    int dw = 100;
                    int dh = 32;
                    fillRoundedRect(renderer_, dx, dy, dw, dh, 16,
                                    isSel ? COL_LIVE_RED : SDL_Color{235, 64, 64, 34});
                    strokeRoundedRect(renderer_, dx, dy, dw, dh, 16, COL_LIVE_RED);
                    text_.draw(text_.small(), tr("Excluir [Y]", "Delete [Y]"),
                               dx + dw / 2, dy + 7, isSel ? COL_WHITE : COL_LIVE_RED, dw - 8, true);
                }

                lyRow += 64;
            }
        }

        // Bottom-Left hint pill + Bottom-Right "(B) Voltar" pill (matching Switch app!)
        drawSoftCardShadow(renderer_, 24, 654, 490, 42, 12);
        fillRoundedRect(renderer_, 24, 654, 490, 42, 12, COL_SURFACE);
        strokeRoundedRect(renderer_, 24, 654, 490, 42, 12, COL_BORDER);
        text_.draw(text_.small(), tr("[A] Editar / Carregar   •   [Y] Limpar / Excluir   •   [X] Menu",
                                     "[A] Edit / Load   •   [Y] Clear / Delete   •   [X] Menu"),
                   42, 666, COL_TEXT_MUTED, 460);

        drawSoftCardShadow(renderer_, SCREEN_W - 172, 654, 148, 42, 21);
        fillRoundedRect(renderer_, SCREEN_W - 172, 654, 148, 42, 21, COL_SURFACE);
        strokeRoundedRect(renderer_, SCREEN_W - 172, 654, 148, 42, 21, COL_BORDER);
        fillCircle(renderer_, SCREEN_W - 144, 675, 12, COL_TEXT);
        text_.draw(text_.small(), "B", SCREEN_W - 144, 666, COL_SURFACE, 0, true);
        text_.draw(text_.body(), tr("Voltar", "Back"), SCREEN_W - 122, 663, COL_TEXT);
    }

    // Clean Prime Video style Video Player!
    void renderPlayer(Uint32 now) {
        SDL_Rect fullRect{0, 0, SCREEN_W, SCREEN_H};
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, {0, 0, 0, 255});

        bool renderedVideo = player_.render(renderer_, fullRect, aspectMode_);
        hajin::PlayerState st = player_.state();
        hajin::StreamInfo info = player_.getInfo();

        if (!renderedVideo) {
            if (st == hajin::PlayerState::Opening) {
                fillRoundedRect(renderer_, 330, 260, 620, 185, 22, SDL_Color{14, 18, 28, 240});
                strokeRoundedRect(renderer_, 330, 260, 620, 185, 22, accent_);
                int dots = (now / 350) % 4;
                std::string loading = std::string(tr("Carregando vídeo", "Loading stream")) +
                                      std::string(static_cast<size_t>(dots), '.');
                text_.draw(text_.heading(), loading, SCREEN_W / 2, 298, mixColor(accent_, COL_WHITE, 0.35), 0, true);
                text_.draw(text_.body(), info.title, SCREEN_W / 2, 340, COL_WHITE, 560, true);
                text_.draw(text_.small(), tr("Pressione [B] para cancelar", "Press [B] to cancel"),
                           SCREEN_W / 2, 394, SDL_Color{180, 192, 212, 255}, 0, true);
            } else if (st == hajin::PlayerState::Error) {
                fillRoundedRect(renderer_, 260, 240, 760, 225, 22, SDL_Color{24, 17, 26, 245});
                strokeRoundedRect(renderer_, 260, 240, 760, 225, 22, COL_LIVE_RED);
                text_.draw(text_.heading(), tr("Erro na reprodução", "Playback error"),
                           SCREEN_W / 2, 272, COL_LIVE_RED, 0, true);
                text_.draw(text_.body(), info.title, SCREEN_W / 2, 312, COL_WHITE, 700, true);
                text_.draw(text_.small(), info.errorMessage, SCREEN_W / 2, 354, SDL_Color{200, 210, 226, 255}, 700, true);
                text_.draw(text_.small(),
                           tr("[A] Tentar novamente     [B] Voltar", "[A] Retry     [B] Back"),
                           SCREEN_W / 2, 412, mixColor(accent_, COL_WHITE, 0.35), 0, true);
            } else if (st == hajin::PlayerState::Playing || st == hajin::PlayerState::Paused) {
                fillRoundedRect(renderer_, 340, 250, 600, 200, 22, COL_SURFACE);
                strokeRoundedRect(renderer_, 340, 250, 600, 200, 22, accent_);
                text_.draw(text_.heading(),
                           info.hasAudio ? tr("Reproduzindo áudio", "Playing audio")
                                         : tr("Aguardando vídeo...", "Waiting for video..."),
                           SCREEN_W / 2, 290, accentBright_, 0, true);
                text_.draw(text_.title(), info.title, SCREEN_W / 2, 336, COL_TEXT, 540, true);
                text_.draw(text_.small(), info.group, SCREEN_W / 2, 388, COL_TEXT_MUTED, 540, true);
            } else if (st == hajin::PlayerState::Ended) {
                fillRoundedRect(renderer_, 340, 260, 600, 170, 22, COL_SURFACE);
                strokeRoundedRect(renderer_, 340, 260, 600, 170, 22, COL_BORDER);
                text_.draw(text_.heading(), tr("Reprodução concluída", "Playback ended"),
                           SCREEN_W / 2, 298, COL_TEXT, 0, true);
                text_.draw(text_.small(),
                           tr("[A] Assistir novamente     [B] Voltar", "[A] Replay     [B] Back"),
                           SCREEN_W / 2, 360, accentBright_, 0, true);
            }
        }

        // Screen Locked Overlay (only shows minimal circular padlock button on the left side!)
        if (screenLocked_) {
            if (now < showLockHintUntil_) {
                const int lx = 64, ly = 360, lr = 32;
                fillCircle(renderer_, lx, ly, lr + 5, SDL_Color{accent_.r, accent_.g, accent_.b, 55});
                fillCircle(renderer_, lx, ly, lr, SDL_Color{12, 16, 26, 232});
                strokeCircle(renderer_, lx, ly, lr, 2, accent_);
                drawLockIcon(renderer_, lx, ly, true, accent_);
                if (bHoldStart_ > 0) {
                    double frac = std::clamp(static_cast<double>(now - bHoldStart_) / 800.0, 0.0, 1.0);
                    fillRoundedRect(renderer_, lx - 24, ly + lr + 10, 48, 5, 2, SDL_Color{32, 38, 54, 210});
                    fillRoundedRect(renderer_, lx - 24, ly + lr + 10, static_cast<int>(48 * frac), 5, 2, accent_);
                }
            }
            return;
        }

        // Contextual Skip Recap / Skip Intro floating pill button (appears ONLY during recap/intro, vanishes once used!)
        if (st == hajin::PlayerState::Playing || st == hajin::PlayerState::Paused) {
            bool showRecap = canShowSkipRecap(info);
            bool showIntro = !showRecap && canShowSkipIntro(info);
            if (showRecap || showIntro) {
                int sx = 980, sy = playerEpisodesOpen_ ? 396 : 518, sw = 272, sh = 50;
                fillRoundedRect(renderer_, sx, sy, sw, sh, 25, {12, 16, 26, 235});
                strokeRoundedRect(renderer_, sx, sy, sw, sh, 25, accent_);
                strokeRoundedRect(renderer_, sx + 1, sy + 1, sw - 2, sh - 2, 24, accent_);
                std::string skipLabel = showRecap
                                            ? tr("Pular Resumo  [ZR]", "Skip Recap  [ZR]")
                                            : tr("Pular Abertura  [ZR]", "Skip Intro  [ZR]");
                text_.draw(text_.body(), skipLabel, sx + sw / 2, sy + 14, COL_WHITE, 0, true);
            }
        }

        bool showHud = (now < showHudUntil_) || (st == hajin::PlayerState::Paused) || playerEpisodesOpen_;
        if (!showHud || st == hajin::PlayerState::Error) return;

        // TOP BAR — Floating rounded Prime Video style with Series Name tab at top!
        fillRoundedRect(renderer_, 14, 8, SCREEN_W - 28, 72, 18, SDL_Color{8, 11, 18, 212});
        strokeRoundedRect(renderer_, 14, 8, SCREEN_W - 28, 72, 18, SDL_Color{accent_.r, accent_.g, accent_.b, 120});

        bool isSeriesPlaying = (playingSeriesIdx_ >= 0 && playingSeriesIdx_ < static_cast<int>(allSeries_.size()));
        if (isSeriesPlaying) {
            const auto& sg = allSeries_[playingSeriesIdx_];
            // Top Series Name Pill/Tab
            int tabW = std::min(560, text_.measureWidth(text_.heading(), sg.name) + 36);
            fillRoundedRect(renderer_, 28, 12, tabW, 34, 17, accent_);
            text_.draw(text_.heading(), sg.name, 46, 16, COL_WHITE, tabW - 28);

            if (playingChannelIdx_ >= 0 && playingChannelIdx_ < static_cast<int>(channels_.size())) {
                const auto& ep = channels_[playingChannelIdx_];
                char epSub[64];
                std::snprintf(epSub, sizeof(epSub), "%s%d E%02d  •  ",
                              tr("T", "S"), std::max(1, ep.season), ep.episode);
                text_.draw(text_.small(), std::string(epSub) + ep.episodeTitle,
                           28, 52, {186, 198, 218, 255}, 760);
            }
        } else {
            int bx = 28;
            if (info.isLive) {
                drawBadge(renderer_, text_, tr("AO VIVO", "LIVE"), bx, 18, COL_LIVE_RED, COL_WHITE, bx);
            } else {
                drawBadge(renderer_, text_, tr("FILME", "MOVIE"), bx, 18, accent_, COL_WHITE, bx);
            }
            text_.draw(text_.heading(), info.title, bx + 4, 16, COL_WHITE, 720);
            text_.draw(text_.small(), info.group, 28, 52, {186, 198, 218, 255}, 720);
        }

        // Subtle tech specs on top-right
        std::string specs;
        if (info.width > 0 && info.height > 0) specs += std::to_string(info.height) + "p";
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
            text_.draw(text_.small(), specs, SCREEN_W - 28 - sw, 20, COL_TEXT_MUTED);
        }
        std::string volMeta = player_.isMuted()
                                  ? tr("Mudo", "Muted")
                                  : (std::to_string(player_.volumePercent()) + "%");
        std::string topRight2 = volMeta + "  •  " + aspectModeLabel(aspectMode_);
        int tr2w = text_.measureWidth(text_.small(), topRight2);
        text_.draw(text_.small(), topRight2, SCREEN_W - 28 - tr2w, 46, accentBright_);

        // PRIME VIDEO FLOATING ROUNDED BOTTOM EPISODES DRAWER (when open)
        if (playerEpisodesOpen_ && isSeriesPlaying) {
            const auto& sg = allSeries_[playingSeriesIdx_];
            fillRoundedRect(renderer_, 14, 454, SCREEN_W - 28, 256, 22, SDL_Color{9, 12, 19, 240});
            strokeRoundedRect(renderer_, 14, 454, SCREEN_W - 28, 256, 22, accent_);

            std::string drawerTitle = sg.name + "  •  " + tr("Temporada ", "Season ") +
                                      std::to_string(sg.seasons[selectedSeasonIdx_]);
            text_.draw(text_.heading(), drawerTitle, 36, 474, COL_WHITE, 700);
            std::string drawerHint = tr("[Esq/Dir] Episódios   [L/R] Temporada   [A] Assistir   [Cima/B] Fechar",
                                        "[Left/Right] Episodes   [L/R] Season   [A] Watch   [Up/B] Close");
            int dhw = text_.measureWidth(text_.small(), drawerHint);
            text_.draw(text_.small(), drawerHint, SCREEN_W - 36 - dhw, 480, SDL_Color{180, 192, 212, 255});

            constexpr int visibleCards = 4;
            int epCount = static_cast<int>(seasonEpisodeChannels_.size());
            for (int i = 0; i < visibleCards; ++i) {
                int idx = playerEpScroll_ + i;
                if (idx >= epCount) break;
                size_t chIdx = seasonEpisodeChannels_[idx];
                const auto& ep = channels_[chIdx];
                bool focused = (idx == playerEpCursor_);
                bool playingNow = (static_cast<int>(chIdx) == playingChannelIdx_);

                int cx = 36 + i * 304;
                int cy = 520;
                int cw = 290;
                int chH = 166;

                fillRoundedRect(renderer_, cx, cy, cw, chH, 16, focused ? COL_CARD_FOCUS : COL_CARD);
                strokeRoundedRect(renderer_, cx, cy, cw, chH, 16, focused ? accent_ : (playingNow ? accentBright_ : COL_BORDER));
                if (focused) strokeRoundedRect(renderer_, cx + 1, cy + 1, cw - 2, chH - 2, 15, accent_);

                fillRoundedRect(renderer_, cx + 10, cy + 12, cw - 20, 74, 12, playingNow ? accentSoft_ : COL_PANEL);
                fillCircle(renderer_, cx + cw / 2, cy + 49, 18, focused ? accent_ : SDL_Color{34, 46, 72, 255});
                drawPlayIcon(renderer_, cx + cw / 2, cy + 49, 12, COL_WHITE);

                char code[24];
                std::snprintf(code, sizeof(code), "E%02d", ep.episode);
                int bx = cx + 18;
                drawBadge(renderer_, text_, code, bx, cy + 18, {10, 13, 20, 220}, COL_WHITE, bx);
                if (playingNow) {
                    drawBadge(renderer_, text_, tr("NO AR", "NOW"), bx, cy + 18, accent_, COL_WHITE, bx);
                }

                const auto* epHist = findHistoryByUrl(ep.url);
                if (epHist && epHist->durationSec > 0.0) {
                    double frac = epHist->completed ? 1.0 : std::clamp(epHist->positionSec / epHist->durationSec, 0.0, 1.0);
                    fillRoundedRect(renderer_, cx + 16, cy + 78, cw - 32, 4, 2, SDL_Color{10, 13, 20, 200});
                    fillRoundedRect(renderer_, cx + 16, cy + 78,
                                    std::max(4, static_cast<int>((cw - 32) * frac)), 4, 2,
                                    epHist->completed ? COL_GREEN : accent_);
                }

                text_.draw(text_.body(), ep.episodeTitle, cx + 12, cy + 98, COL_TEXT, cw - 24);
                std::string cardSub = playingNow ? tr("Assistindo agora", "Watching now")
                                                 : tr("Pressione [A] para reproduzir", "Press [A] to play");
                SDL_Color cardSubCol = playingNow ? accentBright_ : COL_TEXT_DIM;
                if (!playingNow && epHist) {
                    if (epHist->completed) {
                        cardSub = tr("✓ Assistido", "✓ Watched");
                        cardSubCol = COL_GREEN;
                    } else if (epHist->positionSec >= 5.0) {
                        cardSub = std::string(tr("Parou em ", "Resume ")) + formatTimeSec(epHist->positionSec);
                        cardSubCol = accentBright_;
                    }
                }
                text_.draw(text_.small(), cardSub, cx + 12, cy + 130, cardSubCol, cw - 24);
            }
            return;
        }

        // CENTER CLEAN PLAYER BUTTONS (-10s | Play/Pause | +10s)
        auto drawCenterCircleBtn = [&](int cx, int cy, int rad, PlayerControlBtn btn) {
            bool foc = (focusedPlayerBtn_ == static_cast<int>(btn));
            SDL_Color bg = foc ? accent_ : SDL_Color{14, 18, 28, 210};
            fillCircle(renderer_, cx, cy, rad, bg);
            strokeCircle(renderer_, cx, cy, rad, 2, foc ? COL_WHITE : SDL_Color{255, 255, 255, 110});
        };

        drawCenterCircleBtn(510, 360, 34, PlayerControlBtn::Rewind);
        text_.draw(text_.body(), "-10s", 510, 350, COL_WHITE, 0, true);

        drawCenterCircleBtn(640, 360, 44, PlayerControlBtn::PlayPause);
        if (st == hajin::PlayerState::Paused) {
            drawPlayIcon(renderer_, 640, 360, 26, COL_WHITE);
        } else {
            drawPauseIcon(renderer_, 640, 360, 26, COL_WHITE);
        }

        drawCenterCircleBtn(770, 360, 34, PlayerControlBtn::Forward);
        text_.draw(text_.body(), "+10s", 770, 350, COL_WHITE, 0, true);

        // FLOATING ROUNDED BOTTOM CONTROL BAR (Progress + Clean Action Buttons)
        fillRoundedRect(renderer_, 14, 582, SCREEN_W - 28, 128, 22, SDL_Color{8, 11, 18, 220});
        strokeRoundedRect(renderer_, 14, 582, SCREEN_W - 28, 128, 22, SDL_Color{accent_.r, accent_.g, accent_.b, 90});

        // Clean Rounded Progress Bar
        int barX = 36, barY = 608, barW = SCREEN_W - 72, barH = 6;
        fillRoundedRect(renderer_, barX, barY, barW, barH, 3, SDL_Color{52, 62, 86, 220});
        if (!info.isLive && info.durationSec > 0.0) {
            double frac = std::clamp(info.positionSec / info.durationSec, 0.0, 1.0);
            int filled = static_cast<int>(barW * frac);
            if (filled > 0) fillRoundedRect(renderer_, barX, barY, std::max(6, filled), barH, 3, accent_);
            fillCircle(renderer_, barX + filled, barY + 3, 7, COL_WHITE);

            text_.draw(text_.small(), formatTimeSec(info.positionSec), barX, barY + 14, COL_WHITE);
            std::string totalT = formatTimeSec(info.durationSec);
            int tw = text_.measureWidth(text_.small(), totalT);
            text_.draw(text_.small(), totalT, barX + barW - tw, barY + 14, {186, 198, 218, 255});
        } else {
            fillRoundedRect(renderer_, barX, barY, barW, barH, 3, COL_LIVE_RED);
            text_.draw(text_.small(),
                       std::string(tr("Ao vivo  •  ", "Live  •  ")) + formatTimeSec(info.positionSec),
                       barX, barY + 14, COL_WHITE);
        }

        // Floating circular Padlock button on the left side (pure round icon, no text!)
        {
            const int lx = 64, ly = 360, lr = 28;
            bool lockFoc = (focusedPlayerBtn_ == static_cast<int>(PlayerControlBtn::Lock));
            if (lockFoc) {
                fillCircle(renderer_, lx, ly, lr + 5, SDL_Color{accent_.r, accent_.g, accent_.b, 65});
            }
            fillCircle(renderer_, lx, ly, lr, lockFoc ? accent_ : SDL_Color{16, 20, 32, 215});
            strokeCircle(renderer_, lx, ly, lr, 2, lockFoc ? COL_WHITE : SDL_Color{82, 96, 126, 220});
            drawLockIcon(renderer_, lx, ly, true, lockFoc ? COL_WHITE : accent_);
        }

        // Bottom Action Buttons Row (6 clean buttons: Episodes | Next | Audio | Aspect | Fav | Back)
        struct BtnSpec { PlayerControlBtn id; std::string label; };
        bool isFav = (playingChannelIdx_ >= 0 && playingChannelIdx_ < static_cast<int>(channels_.size()) &&
                      channels_[playingChannelIdx_].isFavorite);

        BtnSpec rowBtns[6] = {
            {PlayerControlBtn::Episodes, tr("Episódios [v]", "Episodes [v]")},
            {PlayerControlBtn::Next,     tr("Próximo", "Next")},
            {PlayerControlBtn::Audio,    player_.isMuted() ? tr("Sem Som", "Muted") : tr("Som [L/R]", "Audio [L/R]")},
            {PlayerControlBtn::Aspect,   aspectModeLabel(aspectMode_)},
            {PlayerControlBtn::Favorite, isFav ? tr("★ Favorito", "★ Saved") : tr("☆ Favorito", "☆ Favorite")},
            {PlayerControlBtn::Back,     tr("Voltar [B]", "Back [B]")}
        };

        int bx = 28;
        for (int i = 0; i < 6; ++i) {
            int bw = 194;
            int by = 650;
            int bh = 46;
            bool foc = (focusedPlayerBtn_ == static_cast<int>(rowBtns[i].id));
            bool dim = (rowBtns[i].id == PlayerControlBtn::Episodes && !isSeriesPlaying);

            fillRoundedRect(renderer_, bx, by, bw, bh, 20, foc ? accent_ : SDL_Color{18, 24, 38, 210});
            strokeRoundedRect(renderer_, bx, by, bw, bh, 20, foc ? COL_WHITE : SDL_Color{56, 70, 98, 220});

            SDL_Color tc = dim ? SDL_Color{110, 122, 145, 255}
                               : (foc ? COL_WHITE : SDL_Color{210, 218, 232, 255});
            text_.draw(text_.small(), rowBtns[i].label, bx + bw / 2, by + 14, tc, bw - 14, true);
            bx += bw + 12;
        }
    }

    // =========================================================================
    // MANDATORY UPDATE MODAL (Exact match to Reference Video #1 0:06-0:27!)
    // =========================================================================
    void renderUpdateModal(Uint32 now) {
        double pulse = uiPulse(now, 210.0);
        // Dimmed backdrop over entire app
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, SDL_Color{0, 0, 0, 140});

        if (updatePhase_ == UpdatePhase::Downloading) {
            // Exact Video #1 0:20-0:27 "Downloading update" centered Switch dialog!
            const int mx = 280, my = 228, mw = 720, mh = 256;
            fillRoundedRect(renderer_, mx + 6, my + 8, mw, mh, 22, SDL_Color{0, 0, 0, 65});
            fillRoundedRect(renderer_, mx, my, mw, mh, 22, COL_SURFACE);
            strokeRoundedRect(renderer_, mx, my, mw, mh, 22, COL_BORDER);

            text_.draw(text_.title(), tr("Baixando atualização", "Downloading update"),
                       SCREEN_W / 2, my + 42, COL_TEXT, 0, true);

            int64_t dl = updateWorker_.dlProgress.downloadedBytes.load();
            int64_t tot = updateWorker_.dlProgress.totalBytes.load();
            double bps = updateWorker_.dlProgress.speedBps.load();
            int eta = updateWorker_.dlProgress.etaSeconds.load();

            std::string leftStats;
            std::string pctStr = "0.0%";
            std::string etaStr = formatEtaHMS(eta);
            double frac = 0.0;

            if (dl <= 0) {
                leftStats = tr("Calculando...", "Calculating...");
            } else {
                leftStats = formatBytesReadable(static_cast<int64_t>(bps)) + "/s   " +
                            formatBytesReadable(dl) + " / " +
                            (tot > 0 ? formatBytesReadable(tot) : "...");
                if (tot > 0) {
                    frac = std::clamp(static_cast<double>(dl) / static_cast<double>(tot), 0.0, 1.0);
                    char pb[24];
                    std::snprintf(pb, sizeof(pb), "%.1f%%", frac * 100.0);
                    pctStr = pb;
                }
            }

            const int barX = mx + 48, barY = my + 148, barW = mw - 96, barH = 18;
            text_.draw(text_.small(), leftStats, barX, barY - 28, COL_TEXT_MUTED);
            text_.draw(text_.small(), pctStr, SCREEN_W / 2, barY - 28, COL_TEXT, 0, true);
            int ew = text_.measureWidth(text_.small(), etaStr);
            text_.draw(text_.small(), etaStr, barX + barW - ew, barY - 28, COL_TEXT_MUTED);

            fillRoundedRect(renderer_, barX, barY, barW, barH, 9, COL_PANEL);
            if (frac > 0.005) {
                fillRoundedRect(renderer_, barX, barY, std::max(18, static_cast<int>(barW * frac)), barH, 9, accent_);
            } else {
                int indW = 140;
                int indX = barX + static_cast<int>(((now / 6) % static_cast<Uint32>(barW - indW)));
                fillRoundedRect(renderer_, indX, barY, indW, barH, 9, accent_);
            }

            text_.draw(text_.small(),
                       std::string(tr("Versão v", "Version v")) + latestManifest_.latestVersion +
                           tr("  •  Não feche o console durante a atualização", "  •  Do not close console during update"),
                       SCREEN_W / 2, my + 202, COL_TEXT_DIM, mw - 64, true);
            return;
        }

        if (updatePhase_ == UpdatePhase::ReadyToRestart) {
            const int mx = 290, my = 216, mw = 700, mh = 280;
            fillRoundedRect(renderer_, mx + 6, my + 8, mw, mh, 22, SDL_Color{0, 0, 0, 65});
            fillRoundedRect(renderer_, mx, my, mw, mh, 22, COL_SURFACE);
            strokeRoundedRect(renderer_, mx, my, mw, mh, 22, accent_);

            fillCircle(renderer_, SCREEN_W / 2, my + 62, 26, COL_GREEN);
            text_.draw(text_.heading(), "✓", SCREEN_W / 2, my + 48, COL_WHITE, 0, true);
            text_.draw(text_.title(),
                       std::string(tr("Atualização v", "Update v")) + latestManifest_.latestVersion +
                           tr(" instalada!", " installed!"),
                       SCREEN_W / 2, my + 104, COL_TEXT, 0, true);
            text_.draw(text_.small(),
                       tr("O novo HajinTV.nro foi verificado e salvo com sucesso no cartão SD.",
                          "The new HajinTV.nro was verified and saved to your SD card."),
                       SCREEN_W / 2, my + 146, COL_TEXT_MUTED, mw - 60, true);

            fillRoundedRect(renderer_, 370, my + 196, 540, 56, 28, accent_);
            drawFocusEffect(renderer_, 370, my + 196, 540, 56, 28, accent_, accentBright_, pulse);
            text_.draw(text_.body(), tr("[A] Reiniciar HajinTV Agora", "[A] Restart HajinTV Now"),
                       SCREEN_W / 2, my + 213, COL_WHITE, 0, true);
            return;
        }

        // Main Update Available / Error Switch Dialog (Exact Video #1 0:06-0:09 layout!)
        const int mx = 270, my = 108, mw = 740, mh = 504;
        fillRoundedRect(renderer_, mx + 6, my + 8, mw, mh, 22, SDL_Color{0, 0, 0, 70});
        fillRoundedRect(renderer_, mx, my, mw, mh, 22, COL_SURFACE);
        strokeRoundedRect(renderer_, mx, my, mw, mh, 22, COL_BORDER);

        // Title + Date + Mandatory badge
        std::string verTitle = std::string(tr("Nova Versão Disponível v", "New Version Available v")) +
                               (latestManifest_.latestVersion.empty() ? hajin::APP_CURRENT_VERSION : latestManifest_.latestVersion);
        text_.draw(text_.title(), verTitle, mx + 36, my + 28, COL_TEXT, mw - 210);
        if (updateMandatory_) {
            int bx = mx + mw - 160;
            drawBadge(renderer_, text_, tr("OBRIGATÓRIA", "REQUIRED"), bx, my + 32, COL_LIVE_RED, COL_WHITE, bx);
        }

        std::string pubLine = std::string(tr("Publicado em ", "Published ")) +
                              (latestManifest_.publishedAt.empty() ? "2026" : latestManifest_.publishedAt) +
                              tr("  •  Atual: v", "  •  Current: v") + hajin::APP_CURRENT_VERSION;
        text_.draw(text_.small(), pubLine, mx + 36, my + 66, COL_TEXT_MUTED);
        text_.draw(text_.small(),
                   updateMandatory_
                       ? tr("Atualização necessária para continuar usando o HajinTV. Veja as novidades e correções:",
                            "Update required to continue using HajinTV. See new features & fixes below:")
                       : tr("Veja as novidades e erros corrigidos desta atualização:",
                            "See the changelog and fixes in this release:"),
                   mx + 36, my + 90, accentBright_, mw - 72);

        // Scrollable Changelog Card inside the dialog (Novidades + Erros Corrigidos)
        const int cbX = mx + 32, cbY = my + 122, cbW = mw - 64, cbH = 282;
        fillRoundedRect(renderer_, cbX, cbY, cbW, cbH, 16, COL_PANEL);
        strokeRoundedRect(renderer_, cbX, cbY, cbW, cbH, 16, COL_BORDER);

        if (updatePhase_ == UpdatePhase::Error && !updateErrorMsg_.empty()) {
            text_.draw(text_.heading(), tr("Erro ao baixar atualização", "Error downloading update"),
                       cbX + 20, cbY + 24, COL_LIVE_RED);
            text_.draw(text_.body(), updateErrorMsg_, cbX + 20, cbY + 64, COL_TEXT, cbW - 40);
            text_.draw(text_.small(),
                       tr("Verifique o Wi-Fi do Switch e clique em 'Atualizar' para tentar novamente, ou 'Fechar' para sair.",
                          "Check Switch Wi-Fi and press 'Update' to retry, or 'Exit' to close."),
                       cbX + 20, cbY + 114, COL_TEXT_MUTED, cbW - 40);
        } else {
            struct LineRow { bool header; int kind; std::string text; }; // kind: 0=novidade, 1=correcao, 2=diagnostico
            std::vector<LineRow> lines;
            const hajin::ReleaseNoteEntry* topRel = !latestManifest_.releases.empty()
                                                        ? &latestManifest_.releases[0]
                                                        : (!releaseHistory_.empty() ? &releaseHistory_[0] : nullptr);
            if (topRel) {
                if (!topRel->title.empty()) {
                    lines.push_back({true, 0, topRel->title});
                }
                if (!topRel->novidades.empty()) {
                    lines.push_back({true, 0, tr("✦ Novidades", "✦ What's New")});
                    for (const auto& s : topRel->novidades) lines.push_back({false, 0, "• " + s});
                }
                if (!topRel->correcoes.empty()) {
                    lines.push_back({true, 1, tr("✔ Erros Corrigidos", "✔ Bug Fixes")});
                    for (const auto& s : topRel->correcoes) lines.push_back({false, 1, "• " + s});
                }
                if (!topRel->diagnostico.empty()) {
                    lines.push_back({true, 2, tr("◆ Diagnóstico do que alterou", "◆ Change Diagnostics")});
                    for (const auto& s : topRel->diagnostico) lines.push_back({false, 2, "• " + s});
                }
            }
            constexpr int maxLines = 9;
            int maxScroll = std::max(0, static_cast<int>(lines.size()) - maxLines);
            updateModalScroll_ = std::clamp(updateModalScroll_, 0, maxScroll);
            int ly = cbY + 14;
            for (int i = 0; i < maxLines; ++i) {
                int idx = updateModalScroll_ + i;
                if (idx >= static_cast<int>(lines.size())) break;
                const auto& ln = lines[idx];
                SDL_Color col = COL_TEXT;
                if (ln.header) {
                    if (ln.kind == 1) col = COL_GREEN;
                    else if (ln.kind == 2) col = COL_GOLD;
                    else col = accentBright_;
                }
                text_.draw(ln.header ? text_.body() : text_.small(), ln.text, cbX + 18, ly, col, cbW - 36);
                ly += 29;
            }
            if (maxScroll > 0) {
                text_.draw(text_.small(), tr("↕ [Cima/Baixo] Rolar", "↕ [Up/Down] Scroll"),
                           cbX + cbW - 165, cbY + cbH - 22, COL_TEXT_DIM);
            }
        }

        // Bottom horizontal divider + 2 Nintendo Switch Dialog Buttons ("Fechar" | "Atualizar")
        fillRect(renderer_, mx + 24, my + 416, mw - 48, 1, COL_BORDER);
        const int btnY = my + 428, btnH = 60, btnW = 338;
        int leftX = mx + 24;
        int rightX = mx + mw - 24 - btnW;

        // Left button: Fechar (Full-pill Switch dialog button — Nano Banana Design #3!)
        bool leftFoc = (updateModalBtn_ == 0);
        drawSoftCardShadow(renderer_, leftX, btnY, btnW, btnH, 30);
        fillRoundedRect(renderer_, leftX, btnY, btnW, btnH, 30, leftFoc ? COL_CARD_FOCUS : COL_CARD);
        if (leftFoc) {
            drawFocusEffect(renderer_, leftX, btnY, btnW, btnH, 30, accent_, accentBright_, pulse);
        } else {
            strokeRoundedRect(renderer_, leftX, btnY, btnW, btnH, 30, COL_BORDER);
        }
        text_.draw(text_.heading(), tr("Fechar", "Exit"),
                   leftX + btnW / 2, btnY + 17, leftFoc ? accentBright_ : COL_TEXT_MUTED, 0, true);

        // Right button: Atualizar (Full-pill glowing Switch Cyan button — Nano Banana Design #3!)
        bool rightFoc = (updateModalBtn_ == 1);
        drawSoftCardShadow(renderer_, rightX, btnY, btnW, btnH, 30);
        fillRoundedRect(renderer_, rightX, btnY, btnW, btnH, 30, rightFoc ? accent_ : COL_CARD);
        if (rightFoc) {
            drawFocusEffect(renderer_, rightX, btnY, btnW, btnH, 30, accent_, accentBright_, pulse);
        } else {
            strokeRoundedRect(renderer_, rightX, btnY, btnW, btnH, 30, COL_BORDER);
        }
        text_.draw(text_.heading(),
                   updatePhase_ == UpdatePhase::Error ? tr("Tentar Novamente", "Retry Update") : tr("Atualizar", "Update"),
                   rightX + btnW / 2, btnY + 17, rightFoc ? COL_WHITE : accentBright_, 0, true);
    }

    // =========================================================================
    // TAB: HISTÓRICO DE VERSÕES & UPDATES (EXACT MATCH TO REFERENCE VIDEO!)
    // Clean dedicated header (NO circular top nav), 6 centered version pills on
    // the left + "1 / N" counter, full clean "| vX.Y.Z / | Changelog" card on
    // the right, and "(B) Voltar" pill in the bottom right!
    // =========================================================================
    void renderWhatsNewTab(Uint32 now) {
        double pulse = uiPulse(now, 230.0);

        // 1. Unified NX-Mod-Manager Dedicated GlobalHeader (Floating Title Capsule + Floating Status Capsule)
        fillRect(renderer_, 0, 0, SCREEN_W, 74, COL_BG);
        fillRect(renderer_, 24, 73, SCREEN_W - 48, 1, COL_BORDER);
        renderDedicatedTitleCapsule("v", tr("Versões Anteriores", "Version History"));
        renderGlobalStatusCapsule(SCREEN_W - 24, 37);

        // 2. LEFT COLUMN: 6 Clean Centered Version Pills (v4.4.5, v4.4.4, v4.4.3...) + "1 / N" bottom-left pill
        int cnt = static_cast<int>(releaseHistory_.size());
        constexpr int maxVis = 6;
        for (int i = 0; i < maxVis; ++i) {
            int idx = whatsNewScroll_ + i;
            if (idx >= cnt) break;
            const auto& rel = releaseHistory_[idx];
            bool sel = (idx == whatsNewSelectedIdx_);

            int rx = 28, ry = 92 + i * 78, rw = 284, rh = 66;
            if (sel) {
                fillRoundedRect(renderer_, rx, ry, rw, rh, 12, accentSoft_);
                drawFocusEffect(renderer_, rx, ry, rw, rh, 12, accent_, accentBright_, pulse);
            } else {
                fillRoundedRect(renderer_, rx, ry, rw, rh, 12, COL_SURFACE);
                strokeRoundedRect(renderer_, rx, ry, rw, rh, 12, COL_BORDER);
            }
            text_.draw(text_.heading(), std::string("v") + rel.version, rx + rw / 2, ry + 20,
                       COL_TEXT, rw - 24, true);
        }

        // Bottom-Left Version Counter Pill ("1 / 18") — exact match to reference video!
        std::string cntPill = std::to_string(cnt > 0 ? (whatsNewSelectedIdx_ + 1) : 0) + " / " + std::to_string(cnt);
        drawSoftCardShadow(renderer_, 28, 654, 118, 42, 12);
        fillRoundedRect(renderer_, 28, 654, 118, 42, 12, COL_SURFACE);
        strokeRoundedRect(renderer_, 28, 654, 118, 42, 12, COL_BORDER);
        text_.draw(text_.body(), cntPill, 28 + 59, 663, COL_TEXT, 100, true);

        // 3. RIGHT PANEL: Single Clean Full-Height Changelog Card ("| vX.Y.Z", "Publicado em ...", "| Changelog", "- ...")
        const int px = 332, py = 92, pw = 920, ph = 548;
        drawSoftCardShadow(renderer_, px, py, pw, ph, 16);
        fillRoundedRect(renderer_, px, py, pw, ph, 16, COL_SURFACE);
        strokeRoundedRect(renderer_, px, py, pw, ph, 16, COL_BORDER);

        if (cnt > 0 && whatsNewSelectedIdx_ >= 0 && whatsNewSelectedIdx_ < cnt) {
            const auto& rel = releaseHistory_[whatsNewSelectedIdx_];

            // Top-Left inside card: "| v4.4.5"
            fillRoundedRect(renderer_, px + 30, py + 28, 3, 24, 1, COL_TEXT_MUTED);
            text_.draw(text_.heading(), std::string("v") + rel.version, px + 44, py + 26, COL_TEXT);

            // Top-Right inside card: Inline OTA Update / Check button (no extra modal/circle!)
            std::string updBtnTxt;
            SDL_Color updBg = COL_PANEL;
            SDL_Color updFg = COL_TEXT;
            if (updatePhase_ == UpdatePhase::Checking) {
                updBtnTxt = tr("Verificando GitHub...", "Checking GitHub...");
                updBg = accentSoft_; updFg = accentBright_;
            } else if (updatePhase_ == UpdatePhase::UpdateAvailable) {
                updBtnTxt = tr("⬆ Atualizar Agora [A]", "⬆ Update Now [A]");
                updBg = accent_; updFg = COL_WHITE;
            } else if (updatePhase_ == UpdatePhase::UpToDate) {
                updBtnTxt = tr("✓ Atualizado  •  [A] Checar", "✓ Up to date  •  [A] Check");
                updBg = COL_PANEL; updFg = COL_GREEN;
            } else {
                updBtnTxt = tr("↻ Procurar Atualização [A]", "↻ Check Updates [A]");
                updBg = COL_PANEL; updFg = COL_TEXT;
            }
            int ubW = std::clamp(text_.measureWidth(text_.small(), updBtnTxt) + 34, 200, 290);
            int ubX = px + pw - 28 - ubW;
            fillRoundedRect(renderer_, ubX, py + 20, ubW, 38, 19, updBg);
            strokeRoundedRect(renderer_, ubX, py + 20, ubW, 38, 19,
                              updatePhase_ == UpdatePhase::UpdateAvailable ? accent_ : COL_BORDER);
            text_.draw(text_.small(), updBtnTxt, ubX + ubW / 2, py + 30, updFg, ubW - 16, true);

            // Subtitle: "Publicado em 2026-12-07" (just like "Published 1 d ago" in the video!)
            std::string pubLine = std::string(tr("Publicado em ", "Published ")) +
                                  (rel.date.empty() ? "2026-12-07" : rel.date);
            if (hajin::compareSemVer(rel.version, hajin::APP_CURRENT_VERSION) == 0) {
                pubLine += tr("   •   Versão instalada no Switch", "   •   Installed on Switch");
            }
            text_.draw(text_.small(), pubLine, px + 30, py + 62, COL_TEXT_DIM, pw - 60);

            // Section Title: "| Changelog"
            fillRoundedRect(renderer_, px + 30, py + 98, 3, 22, 1, COL_TEXT_MUTED);
            text_.draw(text_.heading(), tr("Changelog", "Changelog"), px + 44, py + 96, COL_TEXT);

            // Clean Hyphenated Changelog Lines ("- ...") covering Added, Changed, Fixed, Removed!
            int ly = py + 136;
            const int maxY = py + ph - 24;
            const int textW = pw - 68;
            auto drawBullet = [&](const std::string& line, SDL_Color col) {
                if (ly >= maxY - 18) return;
                int availLines = std::max(1, (maxY - ly) / 24);
                int used = drawWrappedText(text_.small(), line, px + 34, ly, textW, 24, std::min(3, availLines), col);
                ly += used * 24 + 6;
            };

            if (!rel.title.empty()) {
                drawBullet("- " + rel.title, COL_TEXT);
            }
            for (const auto& n : rel.novidades) {
                drawBullet(std::string("- [Adicionado] ") + n, COL_TEXT);
            }
            for (const auto& c : rel.correcoes) {
                drawBullet(std::string("- [Corrigido / Ajustado] ") + c, COL_TEXT_MUTED);
            }
            for (const auto& d : rel.diagnostico) {
                drawBullet(std::string("- [Alterado / Removido] ") + d, COL_TEXT_DIM);
            }
        }

        // 4. Bottom-Right Floating "(B) Voltar" Pill — EXACT match to reference video 00:09!
        drawSoftCardShadow(renderer_, SCREEN_W - 172, 654, 144, 42, 21);
        fillRoundedRect(renderer_, SCREEN_W - 172, 654, 144, 42, 21, COL_SURFACE);
        strokeRoundedRect(renderer_, SCREEN_W - 172, 654, 144, 42, 21, COL_BORDER);
        fillCircle(renderer_, SCREEN_W - 144, 675, 12, COL_TEXT);
        text_.draw(text_.small(), "B", SCREEN_W - 144, 666, COL_SURFACE, 0, true);
        text_.draw(text_.body(), tr("Voltar", "Back"), SCREEN_W - 122, 663, COL_TEXT);
    }

    void renderLoadingOverlay(Uint32 now) {
        fillRect(renderer_, 0, 0, SCREEN_W, SCREEN_H, {6, 9, 15, 195});
        fillRoundedRect(renderer_, 340, 270, 600, 175, 18, COL_SURFACE);
        strokeRoundedRect(renderer_, 340, 270, 600, 175, 18, accent_);

        std::string prog;
        {
            std::lock_guard<std::mutex> lock(loader_.mtx);
            prog = loader_.progressText;
        }
        if (prog.empty()) {
            prog = tr("Organizando filmes, séries e episódios...",
                      "Organizing movies, series and episodes...");
        }

        int dots = (now / 300) % 4;
        std::string title = std::string(loader_.isSeriesEpisodeLoad
                                            ? tr("Carregando episódios", "Loading episodes")
                                            : tr("Carregando catálogo", "Loading catalog")) +
                            std::string(static_cast<size_t>(dots), '.');
        text_.draw(text_.heading(), title, SCREEN_W / 2, 304, accentBright_, 0, true);
        text_.draw(text_.body(), loader_.sourceName, SCREEN_W / 2, 348, COL_TEXT, 540, true);
        text_.draw(text_.small(), prog, SCREEN_W / 2, 392, COL_TEXT_MUTED, 540, true);
    }

    void renderToast() {
        int tw = text_.measureWidth(text_.small(), toastMsg_);
        int boxW = std::min(SCREEN_W - 80, tw + 48);
        int boxX = (SCREEN_W - boxW) / 2;
        int boxY = SCREEN_H - 104;
        fillRoundedRect(renderer_, boxX, boxY, boxW, 40, 20, COL_CARD);
        strokeRoundedRect(renderer_, boxX, boxY, boxW, 40, 20, accent_);
        text_.draw(text_.small(), toastMsg_, boxX + boxW / 2, boxY + 11, COL_TEXT, boxW - 24, true);
    }

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* colorWheelTex_ = nullptr;
    TextRenderer text_;
    PosterCache posterCache_;
    hajin::MediaPlayer player_;
    PadState pad_{};
    RepeatTimer repeat_;

    hajin::AppConfig config_;
    SDL_Color accent_       = {124, 92, 255, 255};
    SDL_Color accentSoft_   = {48, 38, 96, 255};
    SDL_Color accentBright_ = {168, 146, 255, 255};
    double wheelNormX_ = 0.0;
    double wheelNormY_ = 0.0;
    bool colorDirty_ = false;
    VisualFocus visualFocus_ = VisualFocus::ColorWheel;
    int selectedPresetIdx_ = 0;
    int designSection_ = 0;      // 0=Tema, 1=Cores, 2=Cantos&Efeitos, 3=Abertura(Welcome), 4=Idioma, 5=Restaurar
    int designEffectRow_ = 0;    // 0=Cantos, 1=Efeitos, 2=Brilho de Foco, 3=Tela Switch
    int designThemeCursor_ = 0;  // 0..7 in 4x2 Theme Gallery
    int designSplashCursor_ = 1; // 0..9 in 5x2 Welcome Opening Gallery
    std::string switchUsername_;
    SDL_Texture* splashBgTex_ = nullptr;
    int splashBgLoadedStyle_ = -1;
    bool arisAssetsLoaded_ = false;
    SDL_Texture* arisSunburstTex_ = nullptr;
    SDL_Texture* arisHeroTex_ = nullptr;
    SDL_Texture* arisAvatarTex_ = nullptr;
    SDL_Texture* arisEyeZoomTex_ = nullptr;
    SDL_Texture* arisEyesStripTex_ = nullptr;
    SDL_Texture* arisMini1Tex_ = nullptr;
    SDL_Texture* arisMini2Tex_ = nullptr;
    bool layoutAssetsLoaded_ = false;
    SDL_Texture* layoutBladeTex_[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    SDL_Texture* layoutHorizonTex_ = nullptr;
    SDL_Texture* layoutVisionHeroTex_ = nullptr;
    SDL_Texture* layoutSpatialHeroTex_ = nullptr;
    bool veltriumSilkLoaded_ = false;
    SDL_Texture* veltriumSilkTex_ = nullptr;
    int veltriumAccentIdx_ = 0;
    int designLayoutCursor_ = 0;
    int customLayoutIdx_ = 0;

    // Community, Accounts, Comments, Spoiler Confirmation & Admin Moderation State (v4.4.0)
    std::vector<hajin::UserAccount> users_;
    std::vector<hajin::SeriesComment> comments_;
    std::unordered_set<int64_t> revealedSpoilers_;
    int64_t nextCommentId_ = 1001;
    int loggedInUserIdx_ = -1;
    bool authModalOpen_ = false;
    int authMode_ = 0; // 0=Login, 1=Register, 2=Admin Login
    int authRow_ = 0;
    std::string authUserDraft_;
    std::string authPassDraft_;
    std::string authEmailDraft_;
    int64_t spoilerConfirmCommentId_ = 0;
    bool seriesShowComments_ = false;
    int seriesCommentIdx_ = 0;
    int adminTab_ = 0; // 0=Verification/Comments, 1=Users/Penalties/Ban
    int adminSelectedIdx_ = 0;
    int adminPenaltyStep_ = 0;

    std::unordered_set<std::string> favorites_;
    std::vector<FavoriteItem> favoriteItems_;
    int selectedFavFilter_ = 0; // 0 = All, 1 = Live Channels, 2 = Movies & Series
    int selectedFavIdx_ = 0;
    int favScroll_ = 0;
    int favChannelCount_ = 0;
    int favVodCount_ = 0;
    Uint32 favFocusTick_ = 0;
    std::vector<hajin::WatchHistoryEntry> history_;
    std::unordered_map<std::string, size_t> historyByUrl_;
    std::vector<size_t> filteredHistoryIndices_;
    int selectedHistoryFilter_ = 0; // 0 = Continue Watching, 1 = All, 2 = Watched
    int selectedHistoryIdx_ = 0;
    int historyScroll_ = 0;

    std::vector<hajin::PlaylistSource> remotePlaylists_;
    std::vector<hajin::PlaylistSource> localPlaylists_;
    std::vector<hajin::PlaylistSource> playlists_;

    std::string activePlaylistName_;
    std::string activePlaylistLocation_;
    std::vector<hajin::Channel> channels_;
    hajin::SaimoVodIndex vodIndex_;
    std::vector<SeriesGroup> allSeries_;
    int liveCount_ = 0;
    int movieCount_ = 0;
    int seriesCount_ = 0;
    int favCount_ = 0;

    AppMode mode_ = AppMode::Browser;
    AppMode playerReturnMode_ = AppMode::Browser;
    AppTab currentTab_ = AppTab::Catalog;
    FocusPane focusPane_ = FocusPane::Groups;

    // Unified Catalog ("Catálogo" / On Demand) state
    bool catalogStatsDirty_ = true;
    std::vector<const std::vector<hajin::EpgProgram>*> channelEpgPtr_;
    std::vector<size_t> continueWatchingCache_;
    CatalogSubView catalogSubView_ = CatalogSubView::Hub;
    int catalogHubRow_ = 0; // 0 = Categories, 1 = Continue watching, 2 = Trending
    int catalogCatCardIdx_ = 0;
    int catCounts_[6] = {0, 0, 0, 0, 0, 0};
    std::vector<CatalogItem> catalogTrending_;
    int catalogTrendIdx_ = 0;
    int catalogTrendScroll_ = 0;
    int catalogContIdx_ = 0;
    int catalogContScroll_ = 0;
    std::vector<CatalogItem> catalogSubItems_;
    int catalogListIdx_ = 0;
    int catalogListScroll_ = 0;
    Uint32 catalogFocusTick_ = 0;

    std::string searchQuery_;
    std::vector<std::pair<std::string, int>> groups_;
    std::vector<size_t> filteredIndices_;
    std::vector<size_t> filteredSeriesIndices_;

    int selectedGroupIdx_ = 0;
    int groupScroll_ = 0;
    int selectedItemIdx_ = 0;
    int itemScroll_ = 0;

    int selectedListAction_ = 0;
    int selectedListIdx_ = 0;
    int listScroll_ = 0;

    // SaimoTV-style Live TV inline player + translucent Canais sidebar state
    std::vector<std::string> liveCategories_;
    std::vector<size_t> liveFilteredIndices_;
    int liveCatIdx_ = 0;
    int liveCatScroll_ = 0;
    int liveSelectedIdx_ = 0;
    int liveScroll_ = 0;
    int livePlayingChannelIdx_ = -1;
    int liveActiveSourceIdx_ = 0;
    int liveTotalSources_ = 1;
    bool liveInlinePlaying_ = false;
    bool liveSidebarOpen_ = true;
    bool liveFullscreen_ = false;
    Uint32 liveHudUntil_ = 0;

    // Interactive Feedback / Rating ("Avaliar") tab state
    std::vector<hajin::FeedbackEntry> feedbacks_;
    int feedbackPane_ = 0;        // 0 = Left form, 1 = Right saved reviews list
    int feedbackRow_ = 0;         // 0 = Stars, 1 = Kind, 2 = Area, 3 = Comment, 4 = Buttons
    int feedbackRating_ = 5;      // 1..5 stars
    int feedbackKindIdx_ = 0;     // 0=good, 1=tip, 2=bug, 3=feature
    int feedbackAreaIdx_ = 0;     // 0=Geral, 1=Player, 2=Catalogo, 3=Ao Vivo, 4=Visual
    int feedbackBtnIdx_ = 0;      // 0=Submit, 1=Clear
    std::string feedbackDraftMessage_;
    int feedbackSelectedIdx_ = 0;
    int feedbackScroll_ = 0;
    Uint32 feedbackFocusTick_ = 0;
    std::thread feedbackWorker_;

    // SaimoTV-style Global Search ("Buscar") state
    std::string globalSearchQuery_;
    std::vector<std::string> recentSearches_;
    std::vector<SearchResultItem> searchAllResults_;
    std::vector<SearchResultItem> searchFilteredResults_;
    int searchCounts_[6] = {0, 0, 0, 0, 0, 0};
    int searchFilter_ = 0; // 0=All, 1=Movies, 2=Series, 3=Channels, 4=Events, 5=Top Ranked Series
    bool catalogShowcaseMode_ = true; // true = Vitrine 3D Coverflow + Painel Lateral de Detalhes, false = Lista
    int searchFocusZone_ = 0; // 0=Search bar, 1=Recent chips, 2=Results grid
    int searchRecentIdx_ = 0;
    int searchSelectedIdx_ = 0;
    int searchScrollRow_ = 0;
    Uint32 searchFocusTick_ = 0;

    // SaimoTV-style Sports Events ("Eventos") state
    std::vector<hajin::LiveSportEvent> allEvents_;
    std::vector<size_t> eventsLive_;
    std::vector<size_t> eventsToday_;
    std::vector<size_t> eventsTomorrow_;
    int eventsRow_ = 0;
    int eventsCursor_[3] = {0, 0, 0};
    int eventsScroll_[3] = {0, 0, 0};
    Uint32 eventsFocusTick_ = 0;

    // Series detail & Prime Video episodes drawer state
    int activeSeriesIdx_ = -1;
    int selectedSeasonIdx_ = 0;
    std::vector<size_t> seasonEpisodeChannels_;
    int selectedEpIdx_ = 0;
    int epScroll_ = 0;

    // Player state
    hajin::Channel playingChannelSnapshot_;
    std::vector<size_t> playingQueue_;
    int playingQueuePos_ = -1;
    int playingChannelIdx_ = -1;
    int playingSeriesIdx_ = -1;
    hajin::AspectMode aspectMode_ = hajin::AspectMode::Fit;
    Uint32 showHudUntil_ = 0;
    Uint32 nextHistorySaveTick_ = 0;
    bool endedHistorySaved_ = false;
    int focusedPlayerBtn_ = static_cast<int>(PlayerControlBtn::PlayPause);

    bool screenLocked_ = false;
    Uint32 showLockHintUntil_ = 0;
    Uint32 bHoldStart_ = 0;
    bool recapSkipped_ = false;
    bool introSkipped_ = false;
    bool playerEpisodesOpen_ = false;
    int playerEpCursor_ = 0;
    int playerEpScroll_ = 0;

    AsyncPlaylistLoad loader_;
    std::string toastMsg_;
    Uint32 toastUntil_ = 0;

    // UI Animation states (Splash intro, tab slide/sweep, series focus & cascade, hidden slide-out Menu, FPS & Battery)
    bool menuOpen_ = false;
    double menuAnim_ = 0.0;
    double menuVel_ = 0.0;
    int menuSelectedIdx_ = 0;
    Uint32 menuFocusTick_ = 0;
    std::vector<MenuStackEntry> menuStack_;
    std::vector<AppTab> tabBackStack_;
    int aboutSelectedIdx_ = 0;
    double navPillX_ = 0.0;
    Uint32 navShakeStartTick_ = 0;
    int navShakeDir_ = 1;
    uint32_t memUsedMB_ = 0;
    uint32_t memTotalMB_ = 0;
    Uint32 nextMemTick_ = 0;
    void pollSwitchMemory() {
        u64 used = 0;
        u64 total = 0;
        if (R_SUCCEEDED(svcGetInfo(&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0))) {
            memUsedMB_ = static_cast<uint32_t>(used / (1024ULL * 1024ULL));
        }
        if (R_SUCCEEDED(svcGetInfo(&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0))) {
            memTotalMB_ = static_cast<uint32_t>(total / (1024ULL * 1024ULL));
        }
    }
    int fpsFrames_ = 0;
    Uint32 fpsLastTick_ = 0;
    int fpsDisplay_ = 60;
    void pollSwitchNetwork() {
        if (!nifmReady_) return;
        NifmInternetConnectionType connType = NifmInternetConnectionType_WiFi;
        u32 strength = 0;
        NifmInternetConnectionStatus connStatus = NifmInternetConnectionStatus_ConnectingUnknown1;
        if (R_SUCCEEDED(nifmGetInternetConnectionStatus(&connType, &strength, &connStatus))) {
            netConnected_ = (connStatus == NifmInternetConnectionStatus_Connected);
            netIsEthernet_ = (connType == NifmInternetConnectionType_Ethernet);
            netWifiStrength_ = netIsEthernet_ ? 3 : static_cast<int>(std::min<u32>(strength, 3));
        } else {
            netConnected_ = false;
            netIsEthernet_ = false;
            netWifiStrength_ = 0;
        }
    }

    void pollSwitchClock() {
        if (timeReady_) {
            u64 posixNow = 0;
            if (R_SUCCEEDED(timeGetCurrentTime(TimeType_UserSystemClock, &posixNow))) {
                TimeCalendarTime cal{};
                TimeCalendarAdditionalInfo addInfo{};
                if (R_SUCCEEDED(timeToCalendarTimeWithMyRule(posixNow, &cal, &addInfo))) {
                    char buf[16];
                    std::snprintf(buf, sizeof(buf), "%02u:%02u",
                                  static_cast<unsigned>(cal.hour),
                                  static_cast<unsigned>(cal.minute));
                    switchClockStr_ = buf;
                    return;
                }
            }
        }
        switchClockStr_ = formatClockHHMM(static_cast<int64_t>(std::time(nullptr)));
    }

    bool psmReady_ = false;
    bool nifmReady_ = false;
    bool timeReady_ = false;
    int batteryPct_ = 100;
    bool batteryCharging_ = false;
    bool netConnected_ = true;
    bool netIsEthernet_ = false;
    int netWifiStrength_ = 3;
    std::string switchClockStr_;
    Uint32 nextBatteryTick_ = 0;
    Uint32 nextNetTick_ = 0;
    Uint32 nextClockTick_ = 0;

    bool splashActive_ = false;
    Uint32 splashStartTick_ = 0;
    double tabIndicatorX_ = 172.0;
    Uint32 tabAnimStartTick_ = 0;
    int tabSlideDir_ = 1;
    struct UpdateWorker {
        std::thread worker;
        std::mutex mtx;
        std::atomic<bool> active{false};
        std::atomic<bool> done{false};
        std::atomic<bool> cancel{false};
        bool isDownloadJob = false;
        bool manualCheck = false;
        bool ok = false;
        std::string error;
        hajin::UpdateManifest manifest;
        hajin::UpdateDownloadProgress dlProgress;

        void cancelAndJoin() {
            cancel.store(true);
            if (worker.joinable()) worker.join();
            active.store(false);
            done.store(false);
            cancel.store(false);
        }
    };

    UpdateWorker updateWorker_;
    std::string selfNroPath_ = hajin::DEFAULT_NRO_PATH;
    std::vector<hajin::ReleaseNoteEntry> releaseHistory_;
    hajin::UpdateManifest latestManifest_;
    UpdatePhase updatePhase_ = UpdatePhase::Idle;
    bool updateModalOpen_ = false;
    bool updateMandatory_ = false;
    int updateModalBtn_ = 1; // 0 = Fechar, 1 = Atualizar
    int updateModalScroll_ = 0;
    bool updateRequestQuit_ = false;
    bool updateRelaunchRequested_ = false;
    int whatsNewSelectedIdx_ = 0;
    int whatsNewScroll_ = 0;
    std::string lastUpdateCheckTime_;
    std::string updateErrorMsg_;

    bool themeMorphActive_ = false;
    Uint32 themeMorphStartTick_ = 0;
    SDL_Color themeMorphPrevBg_ = {244, 246, 249, 255};
    Uint32 seriesFocusTick_ = 0;
    Uint32 seriesEnterTick_ = 0;
    Uint32 epFocusTick_ = 0;
};

} // namespace

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    socketInitializeDefault();
    plInitialize(PlServiceType_User);
    bool romfsOk = R_SUCCEEDED(romfsInit());
    curl_global_init(CURL_GLOBAL_DEFAULT);

        {
            HajinApp app;
            std::string selfPath = (argc > 0 && argv && argv[0]) ? std::string(argv[0]) : "";
            if (app.init(selfPath)) {
                app.run();
            }
            app.shutdown();
        }

    curl_global_cleanup();
    if (romfsOk) romfsExit();
    plExit();
    socketExit();
    return 0;
}
