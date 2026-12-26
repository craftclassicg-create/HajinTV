#pragma once

#include <curl/curl.h>
#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace hajin {

inline constexpr const char* BASE_DIR = "sdmc:/switch/HajinTV";
inline constexpr const char* LISTS_DIR = "sdmc:/switch/HajinTV/lists";
inline constexpr const char* CACHE_DIR = "sdmc:/switch/HajinTV/cache";
inline constexpr const char* POSTER_CACHE_DIR = "sdmc:/switch/HajinTV/cache/posters";
inline constexpr const char* PLAYLISTS_FILE = "sdmc:/switch/HajinTV/playlists.tsv";
inline constexpr const char* LINKS_TXT_FILE = "sdmc:/switch/HajinTV/lists.txt";
inline constexpr const char* FAVORITES_FILE = "sdmc:/switch/HajinTV/favorites.txt";
inline constexpr const char* HISTORY_FILE = "sdmc:/switch/HajinTV/history.tsv";
inline constexpr const char* CONFIG_FILE = "sdmc:/switch/HajinTV/config.ini";
inline constexpr const char* RECENT_SEARCHES_FILE = "sdmc:/switch/HajinTV/recent_searches.txt";
inline constexpr const char* FEEDBACK_FILE = "sdmc:/switch/HajinTV/feedback.tsv";
inline constexpr const char* USERS_FILE = "sdmc:/switch/HajinTV/users.tsv";
inline constexpr const char* COMMENTS_FILE = "sdmc:/switch/HajinTV/comments.tsv";
inline constexpr const char* DEFAULT_ADMIN_USER = "admin";
inline constexpr const char* DEFAULT_ADMIN_PASS = "hajin2026";
inline constexpr const char* DEFAULT_USER_AGENT = "HajinTV/1.4 (Nintendo Switch; IPTV)";
inline constexpr const char* DEFAULT_CHANNELS_SOURCE = "";
inline constexpr const char* DEFAULT_VOD_SOURCE = "";
inline constexpr size_t MAX_M3U_DOWNLOAD_BYTES = 24 * 1024 * 1024; // 24 MB Switch Applet-safe cap

inline constexpr uint32_t CAT_FLAG_ANIME   = 1u << 0;
inline constexpr uint32_t CAT_FLAG_DORAMA  = 1u << 1;
inline constexpr uint32_t CAT_FLAG_NOVELA  = 1u << 2;
inline constexpr uint32_t CAT_FLAG_KIDS    = 1u << 3;
inline constexpr uint32_t CAT_FLAG_2026    = 1u << 4;
inline constexpr uint32_t CAT_FLAG_HORROR  = 1u << 5;
inline constexpr uint32_t CAT_FLAG_COMEDY  = 1u << 6;
inline constexpr uint32_t CAT_FLAG_ACTION  = 1u << 7;
inline constexpr uint32_t CAT_FLAG_SCIFI   = 1u << 8;
inline constexpr uint32_t CAT_FLAG_ROMANCE = 1u << 9;

enum class MediaCategory {
    Live = 0,
    Movies = 1,
    Series = 2
};

struct Channel {
    std::string title;
    std::string url;
    std::vector<std::string> fallbackUrls;
    std::string group;
    std::string logo;
    std::string tvgId;
    std::string userAgent;
    std::string referer;
    std::string seriesName;
    std::string episodeTitle;
    int season = 0;
    int episode = 0;
    MediaCategory category = MediaCategory::Live;
    bool isFavorite = false;
    uint32_t specialCatFlags = 0;
    float baseRating = 7.5f;
};

struct SaimoVodRouting {
    std::string baseUrl;
    std::unordered_map<int, std::string> baseUrls;
};

struct SaimoSeriesRef {
    std::string name;
    std::string year;
    std::string letter; // "#" or "A".."Z"
    int shard = 0;
    int episodeCount = 0;
    std::string group;
    std::string poster;
    float baseRating = 7.6f;
};

struct EpgProgram {
    int64_t startUnix = 0;
    int64_t endUnix = 0;
    std::string title;
    std::string desc;
};

struct LiveSportEvent {
    std::string title;
    std::string teamA;
    std::string teamB;
    std::string league;
    std::string channelName;
    size_t channelIndex = 0;
    int64_t startUnix = 0;
    int64_t endUnix = 0;
};

struct SaimoVodIndex {
    std::string baseUrl;
    std::unordered_map<int, std::string> baseUrls;
    std::vector<SaimoSeriesRef> seriesRefs;
    std::unordered_map<std::string, std::vector<EpgProgram>> epgBySlug;
};

struct PlaylistSource {
    std::string name;
    std::string location; // http(s)://... or sdmc:/switch/HajinTV/...
    bool isLocal = false;
    std::string userAgent;
    std::string referer;
};

struct AppConfig {
    std::string defaultUserAgent = DEFAULT_USER_AGENT;
    std::string defaultReferer;
    std::string lastPlaylist;
    std::string channelsSourceUrl = DEFAULT_CHANNELS_SOURCE;
    std::string vodSourceUrl = DEFAULT_VOD_SOURCE;
    std::string feedbackWebhookUrl;
    std::string language = "pt-BR"; // "pt-BR" or "en"
    bool lightTheme = true;         // true = Tema Claro Neumórfico 3D (padrão), false = Tema Preto (OLED)
    int themePreset = 0;            // 0=Neumórfico 3D (Padrão), 1..11=Estilos, 12=Veltrium Silk Glass
    int uiLayout = 0;               // 0=Padrão Vitrine 3D, 1..8=Layouts, 9=Veltrium Silk Glass
    int cornerStyle = 1;            // 0 = Suave, 1 = Arredondado (padrão), 2 = Ultra Redondo
    int effectsMode = 3;            // 0 = Desligados, 1 = Suaves, 2 = Completos, 3 = Chiclete 🫧 (padrão)
    int focusStyle = 0;             // 0 = Brilho Pulsante (Switch), 1 = Borda Limpa, 2 = Sombra 3D
    int displayProfile = 0;         // 0 = Auto (V1/V2/Lite/OLED), 1 = Switch Lite, 2 = V1/V2, 3 = OLED
    int splashStyle = 0;            // 0 = Neumórfico 3D Clean (Padrão), 1..9 = 9 Telas de Abertura Anime Welcome
    uint8_t accentR = 127;          // Neumorphic Periwinkle Blue #7FA8F8
    uint8_t accentG = 168;
    uint8_t accentB = 248;
    bool showFps = true;            // NX-Mod-Manager GlobalHeader FPS readout
    bool showMem = false;           // NX-Mod-Manager GlobalHeader Heap/RAM readout
    bool showMenuHintCard = true;   // NX-Mod-Manager ContextMenu description HintCard
    bool liveAnimeEnabled = true;   // 60 FPS Live-Anime eye blink & hair breeze
    int catalogSortMode = 0;        // 0 = Padrão/Recentes, 1 = Título A-Z, 2 = Melhores (Ranking ★)
};

struct FeedbackEntry {
    int rating = 5;            // 1..5 stars
    std::string kind;          // "good" | "tip" | "bug" | "feature"
    std::string area;          // "Geral" | "Player" | "Catálogo" | "Ao Vivo" | "Visual"
    std::string message;       // User comment / improvement tip
    int64_t createdAt = 0;     // Unix timestamp
    bool sentOnline = false;   // True if successfully posted to optional webhook
};

struct WatchHistoryEntry {
    std::string url;
    std::string title;
    std::string group;
    std::string seriesName;
    int season = 0;
    int episode = 0;
    MediaCategory category = MediaCategory::Movies;
    double positionSec = 0.0;
    double durationSec = 0.0;
    int64_t updatedAt = 0;
    bool completed = false;
};

inline std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() &&
           (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start &&
           (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        --end;
    }
    return s.substr(start, end - start);
}

inline std::string toLowerAscii(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

// Lowercases ASCII and folds common Latin-1 UTF-8 accented chars (Portuguese/Spanish) for search and classification.
inline std::string normalizeSearch(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(std::tolower(c)));
        } else if (c == 0xC3 && i + 1 < s.size()) {
            unsigned char n = static_cast<unsigned char>(s[i + 1]);
            ++i;
            switch (n) {
                case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85:
                case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: case 0xA5:
                    out.push_back('a');
                    break;
                case 0x87: case 0xA7:
                    out.push_back('c');
                    break;
                case 0x88: case 0x89: case 0x8A: case 0x8B:
                case 0xA8: case 0xA9: case 0xAA: case 0xAB:
                    out.push_back('e');
                    break;
                case 0x8C: case 0x8D: case 0x8E: case 0x8F:
                case 0xAC: case 0xAD: case 0xAE: case 0xAF:
                    out.push_back('i');
                    break;
                case 0x91: case 0xB1:
                    out.push_back('n');
                    break;
                case 0x92: case 0x93: case 0x94: case 0x95: case 0x96:
                case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6:
                    out.push_back('o');
                    break;
                case 0x99: case 0x9A: case 0x9B: case 0x9C:
                case 0xB9: case 0xBA: case 0xBB: case 0xBC:
                    out.push_back('u');
                    break;
                default:
                    out.push_back(static_cast<char>(c));
                    out.push_back(static_cast<char>(n));
                    break;
            }
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

// Decodes one UTF-8 character from s[pos] into normalized lowercase ASCII (accent-stripped) without heap allocations.
inline unsigned char nextNormalizedChar(const std::string& s, size_t& pos) {
    unsigned char c = static_cast<unsigned char>(s[pos++]);
    if (c < 0x80) {
        return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c - 'A' + 'a') : c;
    }
    if (c == 0xC3 && pos < s.size()) {
        unsigned char n = static_cast<unsigned char>(s[pos++]);
        switch (n) {
            case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85:
            case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: case 0xA5: return 'a';
            case 0x87: case 0xA7: return 'c';
            case 0x88: case 0x89: case 0x8A: case 0x8B:
            case 0xA8: case 0xA9: case 0xAA: case 0xAB: return 'e';
            case 0x8C: case 0x8D: case 0x8E: case 0x8F:
            case 0xAC: case 0xAD: case 0xAE: case 0xAF: return 'i';
            case 0x91: case 0xB1: return 'n';
            case 0x92: case 0x93: case 0x94: case 0x95: case 0x96:
            case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: return 'o';
            case 0x99: case 0x9A: case 0x9B: case 0x9C:
            case 0xB9: case 0xBA: case 0xBB: case 0xBC: return 'u';
            default: return n;
        }
    }
    return c;
}

// Zero-allocation case/accent-insensitive relevance scorer against a pre-normalized needle.
// Returns: 100 exact, 60 prefix, 38 word-boundary, 20 substring, 0 no match.
inline int scoreSearchMatchNoAlloc(const std::string& haystack, const std::string& normNeedle) {
    if (normNeedle.empty()) return 20;
    if (haystack.empty()) return 0;

    // Fast stack buffer for normalized haystack (covers 99.9% of titles with zero heap allocations!)
    char stackBuf[256];
    size_t len = 0;
    size_t p = 0;
    while (p < haystack.size() && len < sizeof(stackBuf) - 1) {
        stackBuf[len++] = static_cast<char>(nextNormalizedChar(haystack, p));
    }
    stackBuf[len] = '\0';

    if (len < normNeedle.size()) return 0;

    const char* found = std::strstr(stackBuf, normNeedle.c_str());
    if (!found) {
        // Rare fallback for titles longer than 255 normalized bytes
        if (p < haystack.size()) {
            std::string full = normalizeSearch(haystack);
            if (full == normNeedle) return 100;
            size_t fp = full.find(normNeedle);
            if (fp == std::string::npos) return 0;
            if (fp == 0) return 60;
            char prev = full[fp - 1];
            return (prev == ' ' || prev == '-' || prev == ':') ? 38 : 20;
        }
        return 0;
    }

    size_t offset = static_cast<size_t>(found - stackBuf);
    if (offset == 0 && len == normNeedle.size() && p == haystack.size()) return 100;
    if (offset == 0) return 60;
    char prev = stackBuf[offset - 1];
    if (prev == ' ' || prev == '-' || prev == ':') return 38;
    return 20;
}

inline bool containsNormalizedNoAlloc(const std::string& haystack, const std::string& normNeedle) {
    return scoreSearchMatchNoAlloc(haystack, normNeedle) > 0;
}

inline std::string extractYearFromTitle(const std::string& title) {
    for (size_t i = 0; i + 5 < title.size(); ++i) {
        if (title[i] == '(' && title[i + 5] == ')' &&
            (title[i + 1] == '1' || title[i + 1] == '2') &&
            std::isdigit(static_cast<unsigned char>(title[i + 2])) &&
            std::isdigit(static_cast<unsigned char>(title[i + 3])) &&
            std::isdigit(static_cast<unsigned char>(title[i + 4]))) {
            return title.substr(i + 1, 4);
        }
    }
    return "";
}

inline uint32_t computeThemeFlags(const std::string& group,
                                  const std::string& title = "",
                                  const std::string& year = "") {
    std::string g = normalizeSearch(group);
    std::string t = normalizeSearch(title);
    uint32_t f = 0;

    auto hasAny = [&](const std::string& hay, std::initializer_list<const char*> kws) -> bool {
        if (hay.empty()) return false;
        for (const char* kw : kws) {
            if (hay.find(kw) != std::string::npos) return true;
        }
        return false;
    };

    if (hasAny(g, {"anime"})) f |= CAT_FLAG_ANIME;
    if (hasAny(g, {"dorama", "k-drama", "kdrama", "corean"})) f |= CAT_FLAG_DORAMA;
    if (hasAny(g, {"novela"})) f |= CAT_FLAG_NOVELA;
    if (hasAny(g, {"kid", "infantil", "desenho", "animac", "cartoon", "disney", "pixar"}) ||
        hasAny(t, {"desenho", "turma da", "bob esponja", "scooby", "peppa", "barbie", "shrek",
                   "minions", "pernalonga", "tom e jerry", "patrulha canina", "ben 10", "frozen",
                   "divertida mente", "toy story", "moana", "encanto", "carros", "madagascar"})) {
        f |= CAT_FLAG_KIDS;
    }
    if (year == "2026" || t.find("2026") != std::string::npos || g.find("2026") != std::string::npos ||
        hasAny(g, {"lancamento"})) {
        f |= CAT_FLAG_2026;
    }
    if (hasAny(g, {"terror", "horror", "suspense", "medo"}) ||
        hasAny(t, {"terror", "horror", "panico", "exorcis", "invocacao", "maldicao", "assombr",
                   "zumbi", "zombie", "vampir", "dracula", "halloween", "pesadelo", "chucky",
                   "jogos mortais", "scream", "alien", "predador", "sobrenatural", "fantasma",
                   "bruxa", "demon", "annabelle", "conjuring", "silent hill", "freddy", "walking dead",
                   "stranger things", "hora do diabo", "dexter"})) {
        f |= CAT_FLAG_HORROR;
    }
    if (hasAny(g, {"comedia", "comedy", "humor", "standup", "stand-up"}) ||
        hasAny(t, {"comedia", "comedy", "friends", "office", "brooklyn", "big bang", "simpsons",
                   "uma familia", "family guy", "chaves", "chapolin", "eu a patroa", "um maluco",
                   "se beber", "todo mundo", "as branquelas", "gente grande", "farofeiros",
                   "minha mae", "ted ", "modern family", "seinfeld", "american pie", "how i met",
                   "deadpool", "superbad", "debiloide", "shrek", "minions"})) {
        f |= CAT_FLAG_COMEDY;
    }
    if (hasAny(g, {"acao", "action", "aventura", "guerra", "policial", "luta"}) ||
        hasAny(t, {"velozes", "missao", "john wick", "batman", "vingadores", "homem-aranha",
                   "spider", "matrix", "exterminador", "rambo", "rocky", "godzilla", "kong",
                   "transformers", "jurassic", "piratas", "gladiador", "mercenarios", "resgate",
                   "esquadrao", "capitao", "thor", "wolverine", "reacher", "tulsa", "vikings",
                   "percy jackson", "senhor dos aneis", "odisseia", "jogos vorazes", "round 6"})) {
        f |= CAT_FLAG_ACTION;
    }
    if (hasAny(g, {"ficcao", "sci-fi", "scifi", "fantasia", "espaco"}) ||
        hasAny(t, {"star wars", "star trek", "dune", "duna", "avatar", "matrix", "interestelar",
                   "blade runner", "cyber", "futuro", "galaxia", "visionquest", "aneis de poder"})) {
        f |= CAT_FLAG_SCIFI;
    }
    if (hasAny(g, {"romance", "romantic", "drama"}) ||
        hasAny(t, {"amor", "paixao", "casamento", "coracao", "pride and prejudice", "orgulho e preconceito",
                   "diario de uma paixao", "titanic", "romeu", "sonho de ferias"})) {
        f |= CAT_FLAG_ROMANCE;
    }
    return f;
}

inline uint32_t computeSpecialCatFlags(const std::string& group) {
    return computeThemeFlags(group, "", "");
}

inline int hexDigitValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

inline std::string urlDecode(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '%' && i + 2 < input.size()) {
            int hi = hexDigitValue(input[i + 1]);
            int lo = hexDigitValue(input[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        } else if (input[i] == '+') {
            out.push_back(' ');
            continue;
        }
        out.push_back(input[i]);
    }
    return out;
}

inline bool startsWithIgnoreCase(const std::string& str, const char* prefix) {
    size_t len = std::strlen(prefix);
    if (str.size() < len) return false;
    for (size_t i = 0; i < len; ++i) {
        if (std::tolower(static_cast<unsigned char>(str[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

inline bool endsWithIgnoreCase(const std::string& str, const char* suffix) {
    size_t len = std::strlen(suffix);
    if (str.size() < len) return false;
    size_t off = str.size() - len;
    for (size_t i = 0; i < len; ++i) {
        if (std::tolower(static_cast<unsigned char>(str[off + i])) !=
            std::tolower(static_cast<unsigned char>(suffix[i]))) {
            return false;
        }
    }
    return true;
}

inline bool isHttpUrl(const std::string& loc) {
    size_t hostStart = 0;
    if (startsWithIgnoreCase(loc, "http://")) hostStart = 7;
    else if (startsWithIgnoreCase(loc, "https://")) hostStart = 8;
    else return false;
    if (loc.size() <= hostStart + 2) return false;
    size_t slash = loc.find('/', hostStart);
    std::string host = (slash == std::string::npos) ? loc.substr(hostStart) : loc.substr(hostStart, slash - hostStart);
    return host.find('.') != std::string::npos || host.find(':') != std::string::npos || host == "localhost";
}

inline void ensureDirectories() {
    mkdir("sdmc:/switch", 0777);
    mkdir(BASE_DIR, 0777);
    mkdir(LISTS_DIR, 0777);
    mkdir(CACHE_DIR, 0777);
    mkdir(POSTER_CACHE_DIR, 0777);
}

inline std::string sanitizeTsvField(const std::string& in) {
    std::string out = in;
    for (char& c : out) {
        if (c == '\t' || c == '\r' || c == '\n') c = ' ';
    }
    return trim(out);
}

inline std::string extractFilename(const std::string& path) {
    size_t pos = path.find_last_of("/\\");
    std::string base = (pos == std::string::npos) ? path : path.substr(pos + 1);
    size_t q = base.find('?');
    if (q != std::string::npos) base = base.substr(0, q);
    return base.empty() ? path : base;
}

inline std::string derivePlaylistName(const std::string& location) {
    std::string base = extractFilename(location);
    if (endsWithIgnoreCase(base, ".m3u8")) {
        base = base.substr(0, base.size() - 5);
    } else if (endsWithIgnoreCase(base, ".m3u")) {
        base = base.substr(0, base.size() - 4);
    }
    if (base.empty() || base == "get.php" || base == "playlist") {
        // Use host part for URLs like http://host/get.php
        size_t scheme = location.find("://");
        if (scheme != std::string::npos) {
            size_t hostStart = scheme + 3;
            size_t hostEnd = location.find('/', hostStart);
            std::string host = (hostEnd == std::string::npos)
                                   ? location.substr(hostStart)
                                   : location.substr(hostStart, hostEnd - hostStart);
            if (!host.empty()) return host;
        }
    }
    return base.empty() ? "Lista M3U" : base;
}

inline std::string extractAttr(const std::string& line, const char* attrName) {
    std::string lowerLine = toLowerAscii(line);
    std::string key = toLowerAscii(attrName);

    size_t pos = 0;
    while ((pos = lowerLine.find(key, pos)) != std::string::npos) {
        // Ensure boundary before key
        if (pos > 0) {
            char prev = lowerLine[pos - 1];
            if (std::isalnum(static_cast<unsigned char>(prev)) || prev == '-' || prev == '_') {
                pos += key.size();
                continue;
            }
        }
        size_t after = pos + key.size();
        while (after < line.size() && (line[after] == ' ' || line[after] == '\t')) ++after;
        if (after >= line.size() || line[after] != '=') {
            pos = after;
            continue;
        }
        ++after;
        while (after < line.size() && (line[after] == ' ' || line[after] == '\t')) ++after;
        if (after >= line.size()) return "";

        if (line[after] == '"' || line[after] == '\'') {
            char quote = line[after++];
            size_t end = line.find(quote, after);
            if (end == std::string::npos) return trim(line.substr(after));
            return trim(line.substr(after, end - after));
        } else {
            size_t end = after;
            while (end < line.size() && line[end] != ' ' && line[end] != '\t' && line[end] != ',') {
                ++end;
            }
            return trim(line.substr(after, end - after));
        }
    }
    return "";
}

inline std::string extractExtinfTitle(const std::string& line) {
    bool inQuote = false;
    char quoteChar = 0;
    size_t lastComma = std::string::npos;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuote) {
            if (c == quoteChar) inQuote = false;
        } else {
            if (c == '"' || c == '\'') {
                inQuote = true;
                quoteChar = c;
            } else if (c == ',') {
                lastComma = i;
            }
        }
    }
    if (lastComma == std::string::npos || lastComma + 1 >= line.size()) {
        return "";
    }
    return trim(line.substr(lastComma + 1));
}

inline void parseHeaderPairs(const std::string& rawHeaders, std::string& userAgent, std::string& referer) {
    size_t start = 0;
    while (start < rawHeaders.size()) {
        size_t sep = rawHeaders.find_first_of("&|", start);
        std::string token = (sep == std::string::npos)
                                ? rawHeaders.substr(start)
                                : rawHeaders.substr(start, sep - start);
        size_t eq = token.find('=');
        if (eq != std::string::npos) {
            std::string k = toLowerAscii(trim(token.substr(0, eq)));
            std::string v = trim(urlDecode(token.substr(eq + 1)));
            if (!v.empty()) {
                if (k == "user-agent" || k == "http-user-agent" || k == "useragent") {
                    userAgent = v;
                } else if (k == "referer" || k == "referrer" || k == "http-referer" || k == "http-referrer") {
                    referer = v;
                }
            }
        }
        if (sep == std::string::npos) break;
        start = sep + 1;
    }
}

inline bool hasSeriesEpisodePattern(const std::string& normalizedText) {
    const size_t n = normalizedText.size();
    for (size_t i = 0; i < n; ++i) {
        char c = normalizedText[i];
        // Patterns: s01e01, s01 e01, t01e01, t01 e01
        if ((c == 's' || c == 't') && i + 3 < n &&
            (i == 0 || !std::isalnum(static_cast<unsigned char>(normalizedText[i - 1])))) {
            size_t j = i + 1;
            int seasonDigits = 0;
            while (j < n && std::isdigit(static_cast<unsigned char>(normalizedText[j])) && seasonDigits < 3) {
                ++j;
                ++seasonDigits;
            }
            if (seasonDigits > 0 && j < n) {
                while (j < n && (normalizedText[j] == ' ' || normalizedText[j] == '-' || normalizedText[j] == '_')) {
                    ++j;
                }
                if (j + 1 < n && normalizedText[j] == 'e' &&
                    std::isdigit(static_cast<unsigned char>(normalizedText[j + 1]))) {
                    return true;
                }
            }
        }
        // Pattern: 1x01 or 01x02
        if (std::isdigit(static_cast<unsigned char>(c)) &&
            (i == 0 || !std::isalnum(static_cast<unsigned char>(normalizedText[i - 1])))) {
            size_t j = i;
            int d1 = 0;
            while (j < n && std::isdigit(static_cast<unsigned char>(normalizedText[j])) && d1 < 2) {
                ++j;
                ++d1;
            }
            if (d1 > 0 && j + 2 < n && normalizedText[j] == 'x' &&
                std::isdigit(static_cast<unsigned char>(normalizedText[j + 1]))) {
                size_t k = j + 1;
                int d2 = 0;
                while (k < n && std::isdigit(static_cast<unsigned char>(normalizedText[k])) && d2 < 3) {
                    ++k;
                    ++d2;
                }
                if (d2 >= 2 && (k == n || !std::isalnum(static_cast<unsigned char>(normalizedText[k])))) {
                    return true;
                }
            }
        }
    }
    return false;
}

inline bool containsAnyKeyword(const std::string& text, const char* const* keywords, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (text.find(keywords[i]) != std::string::npos) return true;
    }
    return false;
}

inline bool hasVodFileExtension(const std::string& url) {
    std::string clean = url;
    size_t q = clean.find('?');
    if (q != std::string::npos) clean = clean.substr(0, q);
    size_t h = clean.find('#');
    if (h != std::string::npos) clean = clean.substr(0, h);

    static const char* exts[] = {
        ".mp4", ".mkv", ".avi", ".mov", ".m4v", ".wmv", ".flv", ".webm"
    };
    for (const char* ext : exts) {
        if (endsWithIgnoreCase(clean, ext)) return true;
    }
    return false;
}

inline MediaCategory classifyCategory(const std::string& title,
                                      const std::string& group,
                                      const std::string& url) {
    std::string nTitle = normalizeSearch(title);
    std::string nGroup = normalizeSearch(group);
    std::string nUrl = toLowerAscii(url);

    // 1. Explicit URL hints (common in M3U playlists)
    if (nUrl.find("/series/") != std::string::npos) return MediaCategory::Series;
    if (nUrl.find("/movie/") != std::string::npos || nUrl.find("/movies/") != std::string::npos) {
        return MediaCategory::Movies;
    }

    // 2. Series detection by episode pattern or group keywords
    if (hasSeriesEpisodePattern(nTitle)) {
        return MediaCategory::Series;
    }

    static const char* seriesKeywords[] = {
        "serie", "series", "temporada", "episodio", "novela", "novelas",
        "dorama", "doramas", "anime", "animes", "minisserie", "sitcom", "tv show"
    };
    if (containsAnyKeyword(nGroup, seriesKeywords, sizeof(seriesKeywords) / sizeof(seriesKeywords[0]))) {
        return MediaCategory::Series;
    }

    // 3. Movies / VOD detection by group keywords or video file extension
    static const char* movieKeywords[] = {
        "filme", "filmes", "movie", "movies", "vod", "cinema",
        "lancamento", "lancamentos", "on demand", "ondemand",
        "dublado", "legendado", "colecao", "coletanea", "documentario"
    };
    if (containsAnyKeyword(nGroup, movieKeywords, sizeof(movieKeywords) / sizeof(movieKeywords[0]))) {
        return MediaCategory::Movies;
    }

    if (hasVodFileExtension(url)) {
        return MediaCategory::Movies;
    }

    return MediaCategory::Live;
}

inline void parseSeriesMetadata(Channel& ch) {
    if (ch.category != MediaCategory::Series) return;

    const std::string& raw = ch.title;
    std::string lower = toLowerAscii(raw);
    const size_t n = lower.size();

    size_t matchStart = std::string::npos;
    size_t matchEnd = std::string::npos;
    int foundSeason = 0;
    int foundEpisode = 0;

    for (size_t i = 0; i < n; ++i) {
        char c = lower[i];
        // Match S01E02 / S01 E02 / T01E02 / T01-E02
        if ((c == 's' || c == 't') && i + 3 < n &&
            (i == 0 || !std::isalnum(static_cast<unsigned char>(lower[i - 1])))) {
            size_t j = i + 1;
            int sVal = 0;
            int sDigits = 0;
            while (j < n && std::isdigit(static_cast<unsigned char>(lower[j])) && sDigits < 3) {
                sVal = sVal * 10 + (lower[j] - '0');
                ++j;
                ++sDigits;
            }
            if (sDigits > 0 && j < n) {
                size_t k = j;
                while (k < n && (lower[k] == ' ' || lower[k] == '-' || lower[k] == '_' || lower[k] == '.')) {
                    ++k;
                }
                if (k + 1 < n && lower[k] == 'e' && std::isdigit(static_cast<unsigned char>(lower[k + 1]))) {
                    ++k;
                    int eVal = 0;
                    int eDigits = 0;
                    while (k < n && std::isdigit(static_cast<unsigned char>(lower[k])) && eDigits < 4) {
                        eVal = eVal * 10 + (lower[k] - '0');
                        ++k;
                        ++eDigits;
                    }
                    if (eDigits > 0) {
                        matchStart = i;
                        matchEnd = k;
                        foundSeason = (sVal > 0) ? sVal : 1;
                        foundEpisode = eVal;
                        break;
                    }
                }
            }
        }
        // Match 1x02 / 01x05
        if (std::isdigit(static_cast<unsigned char>(c)) &&
            (i == 0 || !std::isalnum(static_cast<unsigned char>(lower[i - 1])))) {
            size_t j = i;
            int sVal = 0;
            int d1 = 0;
            while (j < n && std::isdigit(static_cast<unsigned char>(lower[j])) && d1 < 2) {
                sVal = sVal * 10 + (lower[j] - '0');
                ++j;
                ++d1;
            }
            if (d1 > 0 && j + 2 < n && lower[j] == 'x' && std::isdigit(static_cast<unsigned char>(lower[j + 1]))) {
                size_t k = j + 1;
                int eVal = 0;
                int d2 = 0;
                while (k < n && std::isdigit(static_cast<unsigned char>(lower[k])) && d2 < 3) {
                    eVal = eVal * 10 + (lower[k] - '0');
                    ++k;
                    ++d2;
                }
                if (d2 >= 2 && (k == n || !std::isalnum(static_cast<unsigned char>(lower[k])))) {
                    matchStart = i;
                    matchEnd = k;
                    foundSeason = (sVal > 0) ? sVal : 1;
                    foundEpisode = eVal;
                    break;
                }
            }
        }
    }

    auto stripSeparators = [](std::string s) {
        s = trim(s);
        while (!s.empty() && (s.back() == '-' || s.back() == '|' || s.back() == ':' || s.back() == '(' || s.back() == '[')) {
            s.pop_back();
            s = trim(s);
        }
        while (!s.empty() && (s.front() == '-' || s.front() == '|' || s.front() == ':' || s.front() == ')' || s.front() == ']')) {
            s.erase(0, 1);
            s = trim(s);
        }
        return s;
    };

    if (matchStart != std::string::npos) {
        ch.season = foundSeason;
        ch.episode = foundEpisode;
        ch.seriesName = stripSeparators(raw.substr(0, matchStart));
        ch.episodeTitle = stripSeparators(raw.substr(matchEnd));
        if (ch.seriesName.empty()) {
            ch.seriesName = !ch.group.empty() ? ch.group : raw;
        }
        if (ch.episodeTitle.empty()) {
            ch.episodeTitle = "Episodio " + std::to_string(foundEpisode);
        }
    } else {
        ch.season = 1;
        ch.episode = 0;
        ch.seriesName = !ch.group.empty() ? ch.group : raw;
        ch.episodeTitle = raw;
    }
}

inline std::vector<Channel> parseM3UContent(const std::string& content,
                                            const std::unordered_set<std::string>& favorites) {
    std::vector<Channel> channels;
    std::istringstream stream(content);
    std::string line;

    bool firstLine = true;
    bool hasPendingMeta = false;
    Channel pending;

    while (std::getline(stream, line)) {
        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }

        line = trim(line);
        if (line.empty()) continue;

        if (startsWithIgnoreCase(line, "#EXTM3U")) {
            continue;
        }

        if (startsWithIgnoreCase(line, "#EXTINF:")) {
            pending = Channel{};
            hasPendingMeta = true;

            pending.tvgId = extractAttr(line, "tvg-id");
            pending.logo = extractAttr(line, "tvg-logo");
            pending.group = extractAttr(line, "group-title");

            std::string ua = extractAttr(line, "user-agent");
            if (ua.empty()) ua = extractAttr(line, "http-user-agent");
            pending.userAgent = ua;

            std::string ref = extractAttr(line, "referer");
            if (ref.empty()) ref = extractAttr(line, "referrer");
            if (ref.empty()) ref = extractAttr(line, "http-referer");
            if (ref.empty()) ref = extractAttr(line, "http-referrer");
            pending.referer = ref;

            pending.title = extractExtinfTitle(line);
            if (pending.title.empty()) {
                pending.title = extractAttr(line, "tvg-name");
            }
            continue;
        }

        if (startsWithIgnoreCase(line, "#EXTGRP:")) {
            if (!hasPendingMeta) {
                pending = Channel{};
                hasPendingMeta = true;
            }
            if (pending.group.empty()) {
                pending.group = trim(line.substr(8));
            }
            continue;
        }

        if (startsWithIgnoreCase(line, "#EXTVLCOPT:")) {
            if (!hasPendingMeta) {
                pending = Channel{};
                hasPendingMeta = true;
            }
            std::string opt = trim(line.substr(11));
            if (startsWithIgnoreCase(opt, "http-user-agent=")) {
                pending.userAgent = trim(opt.substr(16));
            } else if (startsWithIgnoreCase(opt, "http-referrer=")) {
                pending.referer = trim(opt.substr(14));
            } else if (startsWithIgnoreCase(opt, "http-referer=")) {
                pending.referer = trim(opt.substr(13));
            }
            continue;
        }

        if (startsWithIgnoreCase(line, "#KODIPROP:")) {
            if (!hasPendingMeta) {
                pending = Channel{};
                hasPendingMeta = true;
            }
            std::string prop = trim(line.substr(10));
            const char* hdrKey = "inputstream.adaptive.stream_headers=";
            if (startsWithIgnoreCase(prop, hdrKey)) {
                parseHeaderPairs(prop.substr(std::strlen(hdrKey)), pending.userAgent, pending.referer);
            }
            continue;
        }

        if (line[0] == '#') {
            continue;
        }

        // URL line (supports optional Kodi/IPTV pipe headers: url|User-Agent=...&Referer=...)
        Channel ch = hasPendingMeta ? pending : Channel{};
        hasPendingMeta = false;
        pending = Channel{};

        size_t pipePos = line.find('|');
        if (pipePos != std::string::npos) {
            ch.url = trim(line.substr(0, pipePos));
            parseHeaderPairs(line.substr(pipePos + 1), ch.userAgent, ch.referer);
        } else {
            ch.url = line;
        }

        if (ch.url.empty()) continue;
        if (ch.title.empty()) ch.title = extractFilename(ch.url);
        if (ch.group.empty()) ch.group = "Geral";

        ch.category = classifyCategory(ch.title, ch.group, ch.url);
        parseSeriesMetadata(ch);
        std::string yr = extractYearFromTitle(ch.title);
        ch.specialCatFlags = computeThemeFlags(ch.group, ch.title, yr);
        ch.baseRating = (yr == "2026") ? 8.4f : (ch.logo.empty() ? 7.4f : 7.9f);
        ch.isFavorite = (favorites.find(ch.url) != favorites.end());
        channels.push_back(std::move(ch));
    }

    return channels;
}

inline bool readLocalFileToString(const std::string& path, std::string& out, std::string& errorOut) {
    std::ifstream file(path, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
        errorOut = "Nao foi possivel abrir o ficheiro local.";
        return false;
    }

    file.seekg(0, std::ios::end);
    std::streamoff sz = file.tellg();
    if (sz < 0) {
        errorOut = "Erro ao ler tamanho do ficheiro.";
        return false;
    }
    if (static_cast<size_t>(sz) > MAX_M3U_DOWNLOAD_BYTES) {
        errorOut = "Ficheiro M3U excede o limite de 24 MB.";
        return false;
    }

    file.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(sz));
    if (sz > 0) {
        file.read(&out[0], sz);
    }
    return true;
}

struct CurlWriteCtx {
    std::string* buffer = nullptr;
    bool overflow = false;
    const std::atomic<bool>* cancelFlag = nullptr;
};

inline size_t curlWriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total = size * nmemb;
    auto* ctx = static_cast<CurlWriteCtx*>(userp);
    if (!ctx || !ctx->buffer) return 0;
    if (ctx->cancelFlag && ctx->cancelFlag->load()) return 0;
    if (ctx->buffer->size() + total > MAX_M3U_DOWNLOAD_BYTES) {
        ctx->overflow = true;
        return 0;
    }
    ctx->buffer->append(static_cast<const char*>(contents), total);
    return total;
}

inline int curlProgressCallback(void* clientp, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    auto* cancelFlag = static_cast<const std::atomic<bool>*>(clientp);
    return (cancelFlag && cancelFlag->load()) ? 1 : 0;
}

inline bool fetchUrlToString(const std::string& url,
                             const std::string& userAgent,
                             const std::string& referer,
                             std::string& out,
                             std::string& errorOut,
                             const std::atomic<bool>* cancelFlag = nullptr) {
    out.clear();
    if (cancelFlag && cancelFlag->load()) {
        errorOut = "Cancelado.";
        return false;
    }
    CURL* curl = curl_easy_init();
    if (!curl) {
        errorOut = "Falha ao inicializar libcurl.";
        return false;
    }

    CurlWriteCtx ctx;
    ctx.buffer = &out;
    ctx.cancelFlag = cancelFlag;

    std::string effectiveUa = userAgent.empty() ? DEFAULT_USER_AGENT : userAgent;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 35L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1024L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 15L);
    curl_easy_setopt(curl, CURLOPT_TCP_KEEPALIVE, 1L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_USERAGENT, effectiveUa.c_str());
    if (cancelFlag) {
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curlProgressCallback);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, const_cast<std::atomic<bool>*>(cancelFlag));
    }
    if (!referer.empty()) {
        curl_easy_setopt(curl, CURLOPT_REFERER, referer.c_str());
    }

    CURLcode res = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_easy_cleanup(curl);

    if (cancelFlag && cancelFlag->load()) {
        errorOut = "Cancelado.";
        return false;
    }
    if (ctx.overflow) {
        errorOut = "Lista M3U remota excede o limite de 24 MB.";
        return false;
    }
    if (res != CURLE_OK) {
        errorOut = std::string("Erro de rede: ") + curl_easy_strerror(res);
        return false;
    }
    if (httpCode >= 400) {
        errorOut = "Servidor retornou HTTP " + std::to_string(httpCode) + ".";
        return false;
    }
    if (out.empty()) {
        errorOut = "A lista remota retornou vazia.";
        return false;
    }
    return true;
}

inline void scanDirectoryForM3U(const std::string& dirPath, std::vector<PlaylistSource>& out) {
    DIR* dir = opendir(dirPath.c_str());
    if (!dir) return;

    struct dirent* ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        std::string fname = ent->d_name;
        if (fname == "." || fname == "..") continue;
        if (endsWithIgnoreCase(fname, ".m3u") || endsWithIgnoreCase(fname, ".m3u8")) {
            PlaylistSource src;
            src.location = dirPath + "/" + fname;
            src.name = derivePlaylistName(fname);
            src.isLocal = true;
            out.push_back(std::move(src));
        }
    }
    closedir(dir);
}

inline std::vector<PlaylistSource> scanLocalPlaylists() {
    ensureDirectories();
    std::vector<PlaylistSource> result;
    scanDirectoryForM3U(BASE_DIR, result);
    scanDirectoryForM3U(LISTS_DIR, result);
    std::sort(result.begin(), result.end(), [](const PlaylistSource& a, const PlaylistSource& b) {
        return toLowerAscii(a.name) < toLowerAscii(b.name);
    });
    return result;
}

inline std::vector<PlaylistSource> loadSavedRemotePlaylists() {
    ensureDirectories();
    std::vector<PlaylistSource> result;
    std::unordered_set<std::string> seen;

    // 1. Structured TSV list managed by the app
    {
        std::ifstream f(PLAYLISTS_FILE);
        std::string line;
        while (std::getline(f, line)) {
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;

            std::vector<std::string> cols;
            size_t start = 0;
            while (true) {
                size_t tab = line.find('\t', start);
                if (tab == std::string::npos) {
                    cols.push_back(line.substr(start));
                    break;
                }
                cols.push_back(line.substr(start, tab - start));
                start = tab + 1;
            }
            if (cols.size() >= 2 && !cols[1].empty()) {
                PlaylistSource src;
                src.name = trim(cols[0]);
                src.location = trim(cols[1]);
                if (startsWithIgnoreCase(src.location, "http://") || startsWithIgnoreCase(src.location, "https://")) {
                    if (!isHttpUrl(src.location)) continue; // Auto-clean invalid bare "https://" entries!
                    src.isLocal = false;
                } else {
                    src.isLocal = true;
                }
                if (cols.size() >= 3) src.userAgent = trim(cols[2]);
                if (cols.size() >= 4) src.referer = trim(cols[3]);
                if (src.name.empty()) src.name = derivePlaylistName(src.location);
                if (seen.insert(src.location).second) {
                    result.push_back(std::move(src));
                }
            }
        }
    }

    // 2. Optional plain text file (sdmc:/switch/HajinTV/lists.txt) with one URL per line
    {
        std::ifstream f(LINKS_TXT_FILE);
        std::string line;
        while (std::getline(f, line)) {
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;

            PlaylistSource src;
            // Support optional "Name|URL" or plain "URL"
            size_t sep = line.find('|');
            if (sep != std::string::npos && !isHttpUrl(line.substr(0, sep))) {
                src.name = trim(line.substr(0, sep));
                src.location = trim(line.substr(sep + 1));
            } else {
                src.location = line;
                src.name = derivePlaylistName(line);
            }
            if (!src.location.empty() && isHttpUrl(src.location) && seen.insert(src.location).second) {
                src.isLocal = false;
                result.push_back(std::move(src));
            }
        }
    }

    return result;
}

inline bool saveRemotePlaylists(const std::vector<PlaylistSource>& remotes) {
    ensureDirectories();
    std::ofstream f(PLAYLISTS_FILE, std::ios::out | std::ios::trunc);
    if (!f.is_open()) return false;
    for (const auto& p : remotes) {
        if (p.isLocal || !isHttpUrl(p.location)) continue;
        f << sanitizeTsvField(p.name) << '\t'
          << sanitizeTsvField(p.location) << '\t'
          << sanitizeTsvField(p.userAgent) << '\t'
          << sanitizeTsvField(p.referer) << '\n';
    }
    return true;
}

inline void removeUrlFromLinksTxt(const std::string& targetUrl) {
    std::ifstream in(LINKS_TXT_FILE);
    if (!in.is_open()) return;
    std::vector<std::string> kept;
    std::string line;
    bool changed = false;
    while (std::getline(in, line)) {
        std::string t = trim(line);
        std::string loc = t;
        size_t sep = t.find('|');
        if (sep != std::string::npos && !isHttpUrl(t.substr(0, sep))) {
            loc = trim(t.substr(sep + 1));
        }
        if (loc == targetUrl) {
            changed = true;
            continue;
        }
        kept.push_back(line);
    }
    in.close();
    if (!changed) return;
    std::ofstream out(LINKS_TXT_FILE, std::ios::out | std::ios::trunc);
    for (const auto& k : kept) out << k << '\n';
}

inline std::string makeSeriesFavoriteKey(const std::string& seriesName) {
    return "series:" + normalizeSearch(seriesName);
}

inline std::unordered_set<std::string> loadFavorites() {
    ensureDirectories();
    std::unordered_set<std::string> favs;
    std::ifstream f(FAVORITES_FILE);
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (!line.empty()) favs.insert(line);
    }
    return favs;
}

inline bool saveFavorites(const std::unordered_set<std::string>& favs) {
    ensureDirectories();
    std::ofstream f(FAVORITES_FILE, std::ios::out | std::ios::trunc);
    if (!f.is_open()) return false;
    for (const auto& url : favs) {
        if (!url.empty()) f << url << '\n';
    }
    return true;
}

inline std::vector<std::string> loadRecentSearches() {
    ensureDirectories();
    std::vector<std::string> items;
    std::ifstream f(RECENT_SEARCHES_FILE);
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty()) continue;
        bool dup = false;
        std::string n = normalizeSearch(line);
        for (const auto& existing : items) {
            if (normalizeSearch(existing) == n) {
                dup = true;
                break;
            }
        }
        if (!dup) items.push_back(line);
        if (items.size() >= 10) break;
    }
    return items;
}

inline bool saveRecentSearches(const std::vector<std::string>& items) {
    ensureDirectories();
    std::ofstream f(RECENT_SEARCHES_FILE, std::ios::out | std::ios::trunc);
    if (!f.is_open()) return false;
    size_t count = 0;
    for (const auto& q : items) {
        std::string t = trim(q);
        if (t.empty()) continue;
        f << t << '\n';
        if (++count >= 10) break;
    }
    return true;
}

inline void addRecentSearch(std::vector<std::string>& items, const std::string& rawQuery) {
    std::string q = trim(rawQuery);
    if (q.empty()) return;
    std::string n = normalizeSearch(q);
    items.erase(std::remove_if(items.begin(), items.end(),
                               [&](const std::string& existing) {
                                   return normalizeSearch(existing) == n;
                               }),
                items.end());
    items.insert(items.begin(), q);
    if (items.size() > 10) items.resize(10);
    saveRecentSearches(items);
}

inline int parseIntClamped(const std::string& s, int fallback, int minVal, int maxVal) {
    if (s.empty()) return fallback;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str()) return fallback;
    if (v < minVal) v = minVal;
    if (v > maxVal) v = maxVal;
    return static_cast<int>(v);
}

inline double parseDoubleSafe(const std::string& s, double fallback) {
    if (s.empty()) return fallback;
    char* end = nullptr;
    double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str()) return fallback;
    return v;
}

inline int64_t parseInt64Safe(const std::string& s, int64_t fallback) {
    if (s.empty()) return fallback;
    char* end = nullptr;
    long long v = std::strtoll(s.c_str(), &end, 10);
    if (end == s.c_str()) return fallback;
    return static_cast<int64_t>(v);
}

inline std::vector<WatchHistoryEntry> loadWatchHistory() {
    ensureDirectories();
    std::vector<WatchHistoryEntry> list;
    std::ifstream f(HISTORY_FILE);
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        std::vector<std::string> cols;
        size_t start = 0;
        while (true) {
            size_t tab = line.find('\t', start);
            if (tab == std::string::npos) {
                cols.push_back(line.substr(start));
                break;
            }
            cols.push_back(line.substr(start, tab - start));
            start = tab + 1;
        }
        if (cols.size() >= 10 && !cols[0].empty()) {
            WatchHistoryEntry e;
            e.url = trim(cols[0]);
            e.title = trim(cols[1]);
            e.group = trim(cols[2]);
            e.seriesName = trim(cols[3]);
            e.season = parseIntClamped(cols[4], 0, 0, 999);
            e.episode = parseIntClamped(cols[5], 0, 0, 9999);
            int cat = parseIntClamped(cols[6], 1, 0, 2);
            e.category = static_cast<MediaCategory>(cat);
            e.positionSec = std::max(0.0, parseDoubleSafe(cols[7], 0.0));
            e.durationSec = std::max(0.0, parseDoubleSafe(cols[8], 0.0));
            e.updatedAt = parseInt64Safe(cols[9], 0);
            e.completed = (cols.size() >= 11) ? (trim(cols[10]) == "1") : false;
            list.push_back(std::move(e));
        }
    }

    std::sort(list.begin(), list.end(), [](const WatchHistoryEntry& a, const WatchHistoryEntry& b) {
        return a.updatedAt > b.updatedAt;
    });
    return list;
}

inline bool saveWatchHistory(const std::vector<WatchHistoryEntry>& list) {
    ensureDirectories();
    std::ofstream f(HISTORY_FILE, std::ios::out | std::ios::trunc);
    if (!f.is_open()) return false;
    size_t count = std::min<size_t>(list.size(), 250);
    for (size_t i = 0; i < count; ++i) {
        const auto& e = list[i];
        if (e.url.empty()) continue;
        f << sanitizeTsvField(e.url) << '\t'
          << sanitizeTsvField(e.title) << '\t'
          << sanitizeTsvField(e.group) << '\t'
          << sanitizeTsvField(e.seriesName) << '\t'
          << e.season << '\t'
          << e.episode << '\t'
          << static_cast<int>(e.category) << '\t'
          << static_cast<int64_t>(e.positionSec) << '\t'
          << static_cast<int64_t>(e.durationSec) << '\t'
          << e.updatedAt << '\t'
          << (e.completed ? 1 : 0) << '\n';
    }
    return true;
}

inline void upsertWatchHistory(std::vector<WatchHistoryEntry>& list,
                               const Channel& ch,
                               double positionSec,
                               double durationSec) {
    if (ch.url.empty()) return;
    if (positionSec < 0.0) positionSec = 0.0;
    if (durationSec < 0.0) durationSec = 0.0;

    bool completed = false;
    if (durationSec > 30.0 && (positionSec / durationSec) >= 0.92) {
        completed = true;
    }

    WatchHistoryEntry entry;
    entry.url = ch.url;
    entry.title = ch.title;
    entry.group = ch.group;
    entry.seriesName = ch.seriesName;
    entry.season = ch.season;
    entry.episode = ch.episode;
    entry.category = ch.category;
    entry.positionSec = positionSec;
    entry.durationSec = durationSec;
    entry.updatedAt = static_cast<int64_t>(std::time(nullptr));
    entry.completed = completed;

    list.erase(std::remove_if(list.begin(), list.end(),
                              [&](const WatchHistoryEntry& e) { return e.url == ch.url; }),
               list.end());
    list.insert(list.begin(), std::move(entry));
    if (list.size() > 250) list.resize(250);
    saveWatchHistory(list);
}

inline AppConfig loadConfig() {
    ensureDirectories();
    AppConfig cfg;
    std::ifstream f(CONFIG_FILE);
    std::string line;
    bool hasChannelsKey = false;
    bool hasVodKey = false;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = toLowerAscii(trim(line.substr(0, eq)));
        std::string v = trim(line.substr(eq + 1));
        if (k == "user_agent" && !v.empty()) {
            cfg.defaultUserAgent = v;
        } else if (k == "referer") {
            cfg.defaultReferer = v;
        } else if (k == "last_playlist") {
            cfg.lastPlaylist = v;
        } else if (k == "channels_source_url") {
            cfg.channelsSourceUrl = v;
            hasChannelsKey = true;
        } else if (k == "vod_source_url") {
            cfg.vodSourceUrl = v;
            hasVodKey = true;
        } else if (k == "feedback_webhook_url") {
            cfg.feedbackWebhookUrl = v;
        } else if (k == "language") {
            if (v == "en" || v == "pt-BR") cfg.language = v;
        } else if (k == "theme_mode") {
            std::string lv = toLowerAscii(v);
            cfg.lightTheme = (lv != "dark" && lv != "black" && lv != "preto");
            if (!cfg.lightTheme && cfg.themePreset == 0) cfg.themePreset = 1;
        } else if (k == "theme_preset") {
            cfg.themePreset = parseIntClamped(v, 0, 0, 12);
            cfg.lightTheme = (cfg.themePreset != 1 && cfg.themePreset != 9 && cfg.themePreset != 12);
        } else if (k == "ui_layout") {
            cfg.uiLayout = parseIntClamped(v, 0, 0, 9);
        } else if (k == "corner_style") {
            cfg.cornerStyle = parseIntClamped(v, 1, 0, 2);
        } else if (k == "effects_mode") {
            cfg.effectsMode = parseIntClamped(v, 3, 0, 3);
        } else if (k == "focus_style") {
            cfg.focusStyle = parseIntClamped(v, 0, 0, 2);
        } else if (k == "display_profile") {
            cfg.displayProfile = parseIntClamped(v, 0, 0, 3);
        } else if (k == "splash_style") {
            cfg.splashStyle = parseIntClamped(v, 1, 0, 9);
        } else if (k == "accent_r") {
            cfg.accentR = static_cast<uint8_t>(parseIntClamped(v, 16, 0, 255));
        } else if (k == "accent_g") {
            cfg.accentG = static_cast<uint8_t>(parseIntClamped(v, 184, 0, 255));
        } else if (k == "accent_b") {
            cfg.accentB = static_cast<uint8_t>(parseIntClamped(v, 200, 0, 255));
        } else if (k == "show_fps") {
            cfg.showFps = (v != "0" && toLowerAscii(v) != "false");
        } else if (k == "show_mem") {
            cfg.showMem = (v == "1" || toLowerAscii(v) == "true");
        } else if (k == "show_menu_hint_card") {
            cfg.showMenuHintCard = (v != "0" && toLowerAscii(v) != "false");
        } else if (k == "live_anime_enabled") {
            cfg.liveAnimeEnabled = (v != "0" && toLowerAscii(v) != "false");
        } else if (k == "catalog_sort_mode") {
            cfg.catalogSortMode = parseIntClamped(v, 0, 0, 2);
        }
    }
    (void)hasChannelsKey;
    (void)hasVodKey;
    return cfg;
}

inline bool saveConfig(const AppConfig& cfg) {
    ensureDirectories();
    std::ofstream f(CONFIG_FILE, std::ios::out | std::ios::trunc);
    if (!f.is_open()) return false;
    f << "user_agent=" << sanitizeTsvField(cfg.defaultUserAgent) << '\n';
    f << "referer=" << sanitizeTsvField(cfg.defaultReferer) << '\n';
    f << "last_playlist=" << sanitizeTsvField(cfg.lastPlaylist) << '\n';
    f << "channels_source_url=" << sanitizeTsvField(cfg.channelsSourceUrl) << '\n';
    f << "vod_source_url=" << sanitizeTsvField(cfg.vodSourceUrl) << '\n';
    f << "feedback_webhook_url=" << sanitizeTsvField(cfg.feedbackWebhookUrl) << '\n';
    f << "language=" << sanitizeTsvField(cfg.language) << '\n';
    f << "theme_mode=" << (cfg.lightTheme ? "light" : "dark") << '\n';
    f << "theme_preset=" << std::clamp(cfg.themePreset, 0, 12) << '\n';
    f << "ui_layout=" << std::clamp(cfg.uiLayout, 0, 9) << '\n';
    f << "corner_style=" << std::clamp(cfg.cornerStyle, 0, 2) << '\n';
    f << "effects_mode=" << std::clamp(cfg.effectsMode, 0, 3) << '\n';
    f << "focus_style=" << std::clamp(cfg.focusStyle, 0, 2) << '\n';
    f << "display_profile=" << std::clamp(cfg.displayProfile, 0, 3) << '\n';
    f << "splash_style=" << std::clamp(cfg.splashStyle, 0, 9) << '\n';
    f << "accent_r=" << static_cast<int>(cfg.accentR) << '\n';
    f << "accent_g=" << static_cast<int>(cfg.accentG) << '\n';
    f << "accent_b=" << static_cast<int>(cfg.accentB) << '\n';
    f << "show_fps=" << (cfg.showFps ? 1 : 0) << '\n';
    f << "show_mem=" << (cfg.showMem ? 1 : 0) << '\n';
    f << "show_menu_hint_card=" << (cfg.showMenuHintCard ? 1 : 0) << '\n';
    f << "live_anime_enabled=" << (cfg.liveAnimeEnabled ? 1 : 0) << '\n';
    f << "catalog_sort_mode=" << std::clamp(cfg.catalogSortMode, 0, 2) << '\n';
    return true;
}

inline std::string escapeJsonString(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 16);
    for (unsigned char c : input) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

inline std::vector<FeedbackEntry> loadFeedbackEntries(const std::string& path = FEEDBACK_FILE) {
    if (path == FEEDBACK_FILE) ensureDirectories();
    std::vector<FeedbackEntry> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty()) continue;
        std::vector<std::string> cols;
        size_t pos = 0;
        while (true) {
            size_t tb = line.find('\t', pos);
            if (tb == std::string::npos) {
                cols.push_back(line.substr(pos));
                break;
            }
            cols.push_back(line.substr(pos, tb - pos));
            pos = tb + 1;
        }
        if (cols.size() < 5) continue;
        FeedbackEntry e;
        e.rating = parseIntClamped(cols[0], 5, 1, 5);
        e.kind = trim(cols[1]);
        e.area = trim(cols[2]);
        e.message = trim(cols[3]);
        e.createdAt = static_cast<int64_t>(parseDoubleSafe(cols[4], 0.0));
        if (cols.size() >= 6) e.sentOnline = (parseIntClamped(cols[5], 0, 0, 1) != 0);
        out.push_back(std::move(e));
        if (out.size() >= 200) break;
    }
    return out;
}

inline bool saveFeedbackEntries(const std::vector<FeedbackEntry>& list,
                                const std::string& path = FEEDBACK_FILE) {
    if (path == FEEDBACK_FILE) ensureDirectories();
    std::ofstream f(path, std::ios::out | std::ios::trunc);
    if (!f.is_open()) return false;
    size_t maxCount = std::min<size_t>(list.size(), 200);
    for (size_t i = 0; i < maxCount; ++i) {
        const auto& e = list[i];
        int r = std::clamp(e.rating, 1, 5);
        f << r << '\t'
          << sanitizeTsvField(e.kind) << '\t'
          << sanitizeTsvField(e.area) << '\t'
          << sanitizeTsvField(e.message) << '\t'
          << e.createdAt << '\t'
          << (e.sentOnline ? 1 : 0) << '\n';
    }
    return true;
}

inline void addFeedbackEntry(std::vector<FeedbackEntry>& list,
                             int rating,
                             const std::string& kind,
                             const std::string& area,
                             const std::string& message,
                             bool sentOnline = false,
                             const std::string& path = FEEDBACK_FILE) {
    FeedbackEntry e;
    e.rating = std::clamp(rating, 1, 5);
    e.kind = sanitizeTsvField(kind.empty() ? "tip" : kind);
    e.area = sanitizeTsvField(area.empty() ? "Geral" : area);
    e.message = sanitizeTsvField(message);
    e.createdAt = static_cast<int64_t>(std::time(nullptr));
    e.sentOnline = sentOnline;
    list.insert(list.begin(), std::move(e));
    if (list.size() > 200) list.resize(200);
    saveFeedbackEntries(list, path);
}

inline std::string formatFeedbackWebhookJson(const FeedbackEntry& e) {
    std::string stars;
    int r = std::clamp(e.rating, 1, 5);
    for (int i = 0; i < r; ++i) stars += "★";
    for (int i = r; i < 5; ++i) stars += "☆";

    std::string content = "**HajinTV Feedback** (" + stars + " " + std::to_string(r) + "/5)\n" +
                          "**Tipo:** " + e.kind + " | **Área:** " + e.area + "\n" +
                          "**Mensagem:** " + (e.message.empty() ? "(sem comentário)" : e.message);

    // Compatible with Discord Webhooks ("content") and generic JSON endpoints!
    return std::string("{\"content\":\"") + escapeJsonString(content) +
           "\",\"rating\":" + std::to_string(r) +
           ",\"kind\":\"" + escapeJsonString(e.kind) +
           "\",\"area\":\"" + escapeJsonString(e.area) +
           "\",\"message\":\"" + escapeJsonString(e.message) + "\"}";
}

inline bool postFeedbackWebhook(const std::string& webhookUrl,
                                const FeedbackEntry& entry,
                                const std::string& userAgent) {
    if (!isHttpUrl(webhookUrl)) return false;
    CURL* curl = curl_easy_init();
    if (!curl) return false;

    std::string payload = formatFeedbackWebhookJson(entry);
    std::string resp;
    CurlWriteCtx ctx;
    ctx.buffer = &resp;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");

    std::string effectiveUa = userAgent.empty() ? DEFAULT_USER_AGENT : userAgent;
    curl_easy_setopt(curl, CURLOPT_URL, webhookUrl.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(payload.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 6L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, effectiveUa.c_str());

    CURLcode res = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    return (res == CURLE_OK && httpCode >= 200 && httpCode < 300);
}

inline std::string ensureTrailingSlash(std::string url) {
    url = trim(url);
    if (!url.empty() && url.back() != '/') url.push_back('/');
    return url;
}

inline std::string encodeLetterShard(const std::string& letter) {
    if (letter == "#") return "%23";
    return letter;
}

inline bool isUsableStreamUrl(const std::string& url) {
    if (url.empty()) return false;
    std::string low = toLowerAscii(url);
    if (low.find("desativado.invalid") != std::string::npos) return false;
    if (endsWithIgnoreCase(low, "error.txt")) return false;
    return isHttpUrl(url);
}

inline std::string expandSaimoSourceToken(const std::string& rawToken,
                                          const std::unordered_map<int, std::string>& baseUrls) {
    std::string tok = trim(rawToken);
    if (tok.empty()) return "";
    if (isHttpUrl(tok)) {
        return isUsableStreamUrl(tok) ? tok : "";
    }
    size_t colon = tok.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= tok.size()) return "";

    int baseId = parseIntClamped(tok.substr(0, colon), -1, -1, 999999);
    auto it = baseUrls.find(baseId);
    if (it == baseUrls.end() || !isUsableStreamUrl(it->second)) return "";

    std::string rest = trim(tok.substr(colon + 1));
    if (rest.empty()) return "";

    std::string full = it->second + rest;
    // Append .mp4 when path has no file extension and no query string
    size_t q = rest.find('?');
    std::string pathPart = (q == std::string::npos) ? rest : rest.substr(0, q);
    if (pathPart.find('.') == std::string::npos) {
        full += ".mp4";
    }
    return full;
}

inline bool fetchWithHandle(CURL* curl,
                            const std::string& url,
                            const std::string& userAgent,
                            const std::string& referer,
                            std::string& out,
                            std::string& errorOut,
                            const std::atomic<bool>* cancelFlag = nullptr) {
    out.clear();
    if (cancelFlag && cancelFlag->load()) {
        errorOut = "Cancelado.";
        return false;
    }
    if (!curl) {
        errorOut = "Handle curl invalido.";
        return false;
    }

    CurlWriteCtx ctx;
    ctx.buffer = &out;
    ctx.cancelFlag = cancelFlag;
    std::string effectiveUa = userAgent.empty() ? DEFAULT_USER_AGENT : userAgent;

    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 25L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1024L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 12L);
    curl_easy_setopt(curl, CURLOPT_TCP_KEEPALIVE, 1L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_USERAGENT, effectiveUa.c_str());
    if (cancelFlag) {
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curlProgressCallback);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, const_cast<std::atomic<bool>*>(cancelFlag));
    }
    if (!referer.empty()) {
        curl_easy_setopt(curl, CURLOPT_REFERER, referer.c_str());
    }

    CURLcode res = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);

    if (cancelFlag && cancelFlag->load()) {
        errorOut = "Cancelado.";
        return false;
    }

    if (ctx.overflow) {
        errorOut = "Resposta excede o limite de memoria.";
        return false;
    }
    if (res != CURLE_OK) {
        errorOut = std::string("Erro de rede: ") + curl_easy_strerror(res);
        return false;
    }
    if (httpCode >= 400) {
        errorOut = "HTTP " + std::to_string(httpCode);
        return false;
    }
    return !out.empty();
}

// Parses Saimo format canais.txt (key: value blocks)
inline std::vector<Channel> parseSaimoChannelsTxt(const std::string& content,
                                                  const std::unordered_set<std::string>& favorites) {
    struct RawSrc {
        std::string url;
        std::string referer;
        std::string ua;
    };

    std::vector<Channel> result;
    std::istringstream ss(content);
    std::string line;

    bool hasCurrent = false;
    std::string curName, curCat, curLogo;
    std::vector<RawSrc> curSources;

    auto flushChannel = [&]() {
        if (!hasCurrent || curName.empty()) return;
        Channel ch;
        ch.title = curName;
        ch.group = curCat.empty() ? "Canais" : curCat;
        ch.logo = curLogo;
        ch.category = MediaCategory::Live;

        for (const auto& s : curSources) {
            if (!isUsableStreamUrl(s.url)) continue;
            if (ch.url.empty()) {
                ch.url = s.url;
                ch.referer = s.referer;
                ch.userAgent = s.ua;
            } else if (ch.fallbackUrls.size() < 4) {
                ch.fallbackUrls.push_back(s.url);
            }
        }
        if (!ch.url.empty()) {
            ch.isFavorite = (favorites.find(ch.url) != favorites.end());
            result.push_back(std::move(ch));
        }
    };

    while (std::getline(ss, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        std::string key = toLowerAscii(trim(line.substr(0, colon)));
        std::string val = trim(line.substr(colon + 1));

        if (key == "canal") {
            flushChannel();
            hasCurrent = true;
            curName = val;
            curCat.clear();
            curLogo.clear();
            curSources.clear();
        } else if (hasCurrent) {
            if (key == "categoria") {
                curCat = val;
            } else if (key == "logo") {
                curLogo = val;
            } else if (key == "fonte") {
                RawSrc src;
                src.url = val;
                curSources.push_back(std::move(src));
            } else if (key == "referer" && !curSources.empty()) {
                curSources.back().referer = val;
            } else if ((key == "agente" || key == "user-agent") && !curSources.empty()) {
                curSources.back().ua = val;
            }
        }
    }
    flushChannel();
    return result;
}

inline std::string mapSaimoCategoryLabel(const std::string& rawCats, bool isSeries) {
    std::string low = toLowerAscii(rawCats);
    if (low.find("anime") != std::string::npos) return "Animes";
    if (low.find("dorama") != std::string::npos) return "Doramas";
    if (low.find("novela") != std::string::npos) return "Novelas";
    if (low.find("kids") != std::string::npos) return "Kids";
    return isSeries ? "Séries" : "Filmes";
}

inline void parseSaimoMovieSources(const std::string& col,
                                   const std::unordered_map<int, std::string>& baseUrls,
                                   std::vector<std::string>& outUrls) {
    size_t eq = col.find('=');
    std::string listStr = (eq == std::string::npos) ? col : col.substr(eq + 1);
    size_t start = 0;
    while (start < listStr.size()) {
        size_t comma = listStr.find(',', start);
        std::string tok = (comma == std::string::npos)
                              ? listStr.substr(start)
                              : listStr.substr(start, comma - start);
        std::string expanded = expandSaimoSourceToken(tok, baseUrls);
        if (!expanded.empty() && outUrls.size() < 5) {
            outUrls.push_back(std::move(expanded));
        }
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
}

inline std::string slugifyChannelName(const std::string& name) {
    std::string norm = normalizeSearch(name);
    std::string out;
    out.reserve(norm.size());
    bool lastDash = true;
    for (char c : norm) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            out.push_back(c);
            lastDash = false;
        } else if (!lastDash) {
            out.push_back('-');
            lastDash = true;
        }
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out;
}

inline std::string parseJsonStringAt(const std::string& s, size_t& pos) {
    std::string out;
    if (pos >= s.size() || s[pos] != '"') return out;
    ++pos;
    while (pos < s.size()) {
        char c = s[pos++];
        if (c == '"') break;
        if (c == '\\' && pos < s.size()) {
            char esc = s[pos++];
            switch (esc) {
                case '"':  out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/'); break;
                case 'n':  out.push_back(' '); break;
                case 'r':  break;
                case 't':  out.push_back(' '); break;
                case 'u': {
                    if (pos + 4 <= s.size()) {
                        unsigned int cp = 0;
                        bool ok = true;
                        for (int k = 0; k < 4; ++k) {
                            int d = hexDigitValue(s[pos + k]);
                            if (d < 0) { ok = false; break; }
                            cp = (cp << 4) | static_cast<unsigned int>(d);
                        }
                        if (ok) {
                            pos += 4;
                            if (cp < 0x80) {
                                out.push_back(static_cast<char>(cp));
                            } else if (cp < 0x800) {
                                out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                            } else if (cp < 0xD800 || cp > 0xDFFF) {
                                out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                            }
                        }
                    }
                    break;
                }
                default:
                    out.push_back(esc);
                    break;
            }
        } else {
            out.push_back(c);
        }
    }
    return out;
}

inline int64_t parseJsonInt64At(const std::string& s, size_t& pos) {
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\n' || s[pos] == '\r')) ++pos;
    bool neg = false;
    if (pos < s.size() && s[pos] == '-') { neg = true; ++pos; }
    int64_t val = 0;
    while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) {
        val = val * 10 + (s[pos] - '0');
        ++pos;
    }
    return neg ? -val : val;
}

inline void skipJsonWs(const std::string& s, size_t& pos) {
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == '\n' || s[pos] == '\r')) ++pos;
}

// Fast zero-dependency parser for Saimo epg.json: {"v":1,"gerado":...,"g":{"slug":[[start,end,"title","desc"],...]}}
inline void parseSaimoEpgJson(const std::string& json,
                              std::unordered_map<std::string, std::vector<EpgProgram>>& outBySlug) {
    outBySlug.clear();
    size_t gPos = json.find("\"g\"");
    if (gPos == std::string::npos) return;
    size_t pos = json.find('{', gPos);
    if (pos == std::string::npos) return;
    ++pos;

    int64_t nowTs = static_cast<int64_t>(std::time(nullptr));
    int64_t minKeep = nowTs - 6 * 3600;
    int64_t maxKeep = nowTs + 48 * 3600;

    while (pos < json.size()) {
        skipJsonWs(json, pos);
        if (pos >= json.size() || json[pos] == '}') break;
        if (json[pos] == ',') { ++pos; continue; }
        if (json[pos] != '"') break;

        std::string slug = parseJsonStringAt(json, pos);
        skipJsonWs(json, pos);
        if (pos >= json.size() || json[pos] != ':') break;
        ++pos;
        skipJsonWs(json, pos);
        if (pos >= json.size() || json[pos] != '[') break;
        ++pos;

        std::vector<EpgProgram> progs;
        while (pos < json.size()) {
            skipJsonWs(json, pos);
            if (pos >= json.size() || json[pos] == ']') {
                if (pos < json.size()) ++pos;
                break;
            }
            if (json[pos] == ',') { ++pos; continue; }
            if (json[pos] != '[') { ++pos; continue; }
            ++pos;

            int64_t st = parseJsonInt64At(json, pos);
            skipJsonWs(json, pos); if (pos < json.size() && json[pos] == ',') ++pos;
            int64_t en = parseJsonInt64At(json, pos);
            skipJsonWs(json, pos); if (pos < json.size() && json[pos] == ',') ++pos;
            std::string ttl = parseJsonStringAt(json, pos);
            skipJsonWs(json, pos);
            // Skip unused description string to save megabytes of Switch RAM!
            if (pos < json.size() && json[pos] == ',') {
                ++pos;
                skipJsonWs(json, pos);
                if (pos < json.size() && json[pos] == '"') {
                    // Fast skip string without allocating
                    ++pos;
                    while (pos < json.size()) {
                        char sc = json[pos++];
                        if (sc == '"') break;
                        if (sc == '\\' && pos < json.size()) ++pos;
                    }
                }
            }
            // Advance to closing ']' of this tuple
            while (pos < json.size() && json[pos] != ']') {
                if (json[pos] == '"') {
                    ++pos;
                    while (pos < json.size()) {
                        char sc = json[pos++];
                        if (sc == '"') break;
                        if (sc == '\\' && pos < json.size()) ++pos;
                    }
                } else {
                    ++pos;
                }
            }
            if (pos < json.size() && json[pos] == ']') ++pos;

            if (en >= minKeep && st <= maxKeep && !ttl.empty()) {
                EpgProgram p;
                p.startUnix = st;
                p.endUnix = en;
                p.title = std::move(ttl);
                progs.push_back(std::move(p));
            }
        }
        if (!slug.empty() && !progs.empty()) {
            std::sort(progs.begin(), progs.end(), [](const EpgProgram& a, const EpgProgram& b) {
                return a.startUnix < b.startUnix;
            });
            progs.shrink_to_fit();
            outBySlug[slug] = std::move(progs);
        }
    }
}

inline const EpgProgram* findCurrentEpgProgramBinary(const std::vector<EpgProgram>& progs, int64_t nowTs) {
    if (progs.empty()) return nullptr;
    auto it = std::upper_bound(progs.begin(), progs.end(), nowTs,
                               [](int64_t ts, const EpgProgram& p) { return ts < p.startUnix; });
    if (it == progs.begin()) return nullptr;
    --it;
    if (it->startUnix <= nowTs && nowTs < it->endUnix) return &(*it);
    return nullptr;
}

inline const std::vector<EpgProgram>* findChannelEpg(
    const std::string& channelTitle,
    const std::unordered_map<std::string, std::vector<EpgProgram>>& epgBySlug) {
    if (epgBySlug.empty()) return nullptr;
    std::string slug = slugifyChannelName(channelTitle);
    auto it = epgBySlug.find(slug);
    if (it != epgBySlug.end()) return &it->second;

    // Try stripping spaces/dashes (e.g., "sportynet" vs "sporty-net")
    std::string compact;
    for (char c : slug) if (c != '-') compact.push_back(c);
    it = epgBySlug.find(compact);
    if (it != epgBySlug.end()) return &it->second;
    return nullptr;
}

inline bool splitMatchupTeams(const std::string& rawTitle,
                              std::string& outTeamA,
                              std::string& outTeamB,
                              std::string& outLeague) {
    // Split optional " - League" suffix first
    std::string mainPart = rawTitle;
    size_t dashPos = rawTitle.find(" - ");
    if (dashPos != std::string::npos) {
        mainPart = trim(rawTitle.substr(0, dashPos));
        outLeague = trim(rawTitle.substr(dashPos + 3));
    } else {
        outLeague.clear();
    }

    // Remove prefix like "UFC: " or "NBA: " into league if present
    size_t colonPos = mainPart.find(": ");
    if (colonPos != std::string::npos && colonPos < 28) {
        if (outLeague.empty()) outLeague = trim(mainPart.substr(0, colonPos));
        mainPart = trim(mainPart.substr(colonPos + 2));
    }

    static const char* seps[] = {" x ", " X ", " vs ", " VS ", " Vs ", " × "};
    for (const char* sep : seps) {
        size_t p = mainPart.find(sep);
        if (p != std::string::npos && p > 0) {
            outTeamA = trim(mainPart.substr(0, p));
            outTeamB = trim(mainPart.substr(p + std::strlen(sep)));
            // Trim trailing " - ..." inside teamB if another dash existed
            size_t d2 = outTeamB.find(" - ");
            if (d2 != std::string::npos) {
                if (outLeague.empty()) outLeague = trim(outTeamB.substr(d2 + 3));
                outTeamB = trim(outTeamB.substr(0, d2));
            }
            if (!outTeamA.empty() && !outTeamB.empty() &&
                outTeamA.size() <= 42 && outTeamB.size() <= 42) {
                return true;
            }
        }
    }
    return false;
}

inline std::vector<LiveSportEvent> extractSportEvents(
    const std::vector<Channel>& channels,
    const std::unordered_map<std::string, std::vector<EpgProgram>>& epgBySlug) {
    std::vector<LiveSportEvent> events;
    int64_t nowTs = static_cast<int64_t>(std::time(nullptr));
    int64_t horizon = nowTs + 42 * 3600;

    std::unordered_set<std::string> dedup;

    for (size_t i = 0; i < channels.size(); ++i) {
        const auto& ch = channels[i];
        if (ch.category != MediaCategory::Live) continue;

        const auto* progs = findChannelEpg(ch.title, epgBySlug);
        if (!progs) continue;

        std::string grpNorm = normalizeSearch(ch.group);
        std::string chNorm = normalizeSearch(ch.title);
        bool isSportsChannel = (grpNorm.find("esport") != std::string::npos ||
                                grpNorm.find("sport") != std::string::npos ||
                                grpNorm.find("futebol") != std::string::npos ||
                                chNorm.find("espn") != std::string::npos ||
                                chNorm.find("sport") != std::string::npos ||
                                chNorm.find("premiere") != std::string::npos ||
                                chNorm.find("caze") != std::string::npos ||
                                chNorm.find("combate") != std::string::npos ||
                                chNorm.find("tnt sports") != std::string::npos ||
                                chNorm.find("prime video") != std::string::npos);

        for (const auto& p : *progs) {
            if (p.endUnix <= nowTs || p.startUnix > horizon) continue;

            std::string teamA, teamB, league;
            bool isMatchup = splitMatchupTeams(p.title, teamA, teamB, league);

            // Also include major live sports events on sports channels (F1, UFC, Superliga, NBA, etc.)
            bool isMajorSport = false;
            if (!isMatchup && isSportsChannel) {
                std::string tn = normalizeSearch(p.title);
                if (tn.find("ao vivo") != std::string::npos ||
                    tn.find("ufc") != std::string::npos ||
                    tn.find("formula 1") != std::string::npos ||
                    tn.find("f1 ") != std::string::npos ||
                    tn.find("nba") != std::string::npos ||
                    tn.find("nfl") != std::string::npos ||
                    tn.find("champions") != std::string::npos ||
                    tn.find("libertadores") != std::string::npos ||
                    tn.find("brasileirao") != std::string::npos ||
                    tn.find("copa ") != std::string::npos ||
                    tn.find("superliga") != std::string::npos) {
                    isMajorSport = true;
                }
            }

            if (!isMatchup && !isMajorSport) continue;

            // Avoid duplicate event on mirror channels (+1/+2) at same start time
            std::string dKey = normalizeSearch(isMatchup ? (teamA + "x" + teamB) : p.title) +
                               "|" + std::to_string(p.startUnix / 1800);
            if (!dedup.insert(dKey).second) continue;

            LiveSportEvent ev;
            ev.channelName = ch.title;
            ev.channelIndex = i;
            ev.startUnix = p.startUnix;
            ev.endUnix = p.endUnix;
            if (isMatchup) {
                ev.teamA = teamA;
                ev.teamB = teamB;
                ev.title = teamA + " x " + teamB;
                ev.league = !league.empty() ? league : ch.group;
            } else {
                ev.title = p.title;
                ev.league = ch.group;
            }
            events.push_back(std::move(ev));
        }
    }

    std::sort(events.begin(), events.end(), [](const LiveSportEvent& a, const LiveSportEvent& b) {
        if (a.startUnix != b.startUnix) return a.startUnix < b.startUnix;
        return a.title < b.title;
    });
    return events;
}

// Loads configured Saimo/M3U Sources (Canais + EPG/Eventos + Filmes e Séries) with live progress callback
inline bool loadConfiguredSources(const AppConfig& cfg,
                                  const std::unordered_set<std::string>& favorites,
                                  std::vector<Channel>& outChannels,
                                  SaimoVodIndex& outVodIndex,
                                  std::string& errorOut,
                                  const std::function<void(const std::string&)>& progressCb,
                                  const std::atomic<bool>* cancelFlag = nullptr) {
    outChannels.clear();
    outVodIndex = SaimoVodIndex{};

    if (cfg.channelsSourceUrl.empty() && cfg.vodSourceUrl.empty()) {
        errorOut = "Nenhum endereço de Canais ou Filmes/Séries configurado.";
        return false;
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
        errorOut = "Falha ao inicializar libcurl.";
        return false;
    }

    std::string raw;
    std::string err;

    // 1. Load Channels Source (supports direct .m3u/.m3u8/query URLs, Saimo canais.txt portal, AND smart fallback!)
    if (!cfg.channelsSourceUrl.empty() && isHttpUrl(cfg.channelsSourceUrl) &&
        !(cancelFlag && cancelFlag->load())) {
        if (progressCb) progressCb("Carregando canais ao vivo...");
        bool directM3u = endsWithIgnoreCase(cfg.channelsSourceUrl, ".m3u") ||
                         endsWithIgnoreCase(cfg.channelsSourceUrl, ".m3u8") ||
                         cfg.channelsSourceUrl.find('?') != std::string::npos;
        if (directM3u) {
            if (fetchWithHandle(curl, cfg.channelsSourceUrl, cfg.defaultUserAgent, cfg.defaultReferer, raw, err, cancelFlag)) {
                auto chs = parseM3UContent(raw, favorites);
                outChannels.reserve(outChannels.size() + chs.size());
                outChannels.insert(outChannels.end(),
                                   std::make_move_iterator(chs.begin()),
                                   std::make_move_iterator(chs.end()));
            }
        } else {
            std::string chUrl = endsWithIgnoreCase(cfg.channelsSourceUrl, ".txt")
                                    ? cfg.channelsSourceUrl
                                    : (ensureTrailingSlash(cfg.channelsSourceUrl) + "canais.txt");
            bool loadedCh = false;
            if (fetchWithHandle(curl, chUrl, cfg.defaultUserAgent, cfg.defaultReferer, raw, err, cancelFlag)) {
                auto chs = (raw.find("#EXTINF") != std::string::npos || raw.find("#EXTM3U") != std::string::npos)
                               ? parseM3UContent(raw, favorites)
                               : parseSaimoChannelsTxt(raw, favorites);
                if (!chs.empty()) {
                    loadedCh = true;
                    outChannels.reserve(outChannels.size() + chs.size());
                    outChannels.insert(outChannels.end(),
                                       std::make_move_iterator(chs.begin()),
                                       std::make_move_iterator(chs.end()));
                }
            }
            // Smart fallback for custom links/portals (including catalogo.txt, direct M3U, and https:// upgrade)
            if (!loadedCh && !(cancelFlag && cancelFlag->load())) {
                std::string base = ensureTrailingSlash(cfg.channelsSourceUrl);
                std::vector<std::string> fallbacks = {
                    cfg.channelsSourceUrl, base + "catalogo.txt", base + "lista.m3u",
                    base + "lista.m3u8", base + "canais.m3u", base + "tv.m3u"
                };
                if (startsWithIgnoreCase(cfg.channelsSourceUrl, "http://")) {
                    std::string httpsUrl = "https://" + cfg.channelsSourceUrl.substr(7);
                    std::string httpsBase = ensureTrailingSlash(httpsUrl);
                    fallbacks.push_back(httpsUrl);
                    fallbacks.push_back(httpsBase + "canais.txt");
                    fallbacks.push_back(httpsBase + "catalogo.txt");
                }
                for (const auto& fb : fallbacks) {
                    if (fb == chUrl) continue;
                    std::string fbRaw, fbErr;
                    if (fetchWithHandle(curl, fb, cfg.defaultUserAgent, cfg.defaultReferer, fbRaw, fbErr, cancelFlag)) {
                        auto chs = (fbRaw.find("#EXTINF") != std::string::npos || fbRaw.find("#EXTM3U") != std::string::npos)
                                       ? parseM3UContent(fbRaw, favorites)
                                       : parseSaimoChannelsTxt(fbRaw, favorites);
                        if (!chs.empty()) {
                            loadedCh = true;
                            err.clear();
                            outChannels.reserve(outChannels.size() + chs.size());
                            outChannels.insert(outChannels.end(),
                                               std::make_move_iterator(chs.begin()),
                                               std::make_move_iterator(chs.end()));
                            break;
                        }
                    }
                }
            }
            // Release canais.txt raw buffer before downloading epg.json
            std::string().swap(raw);

            // Also fetch EPG / Sports Events guide (epg.json) from the same Channels base!
            if (loadedCh && !endsWithIgnoreCase(cfg.channelsSourceUrl, ".txt") && !(cancelFlag && cancelFlag->load())) {
                if (progressCb) progressCb("Carregando guia de eventos e jogos ao vivo...");
                std::string epgRaw, epgErr;
                if (fetchWithHandle(curl, ensureTrailingSlash(cfg.channelsSourceUrl) + "epg.json",
                                    cfg.defaultUserAgent, cfg.defaultReferer, epgRaw, epgErr, cancelFlag)) {
                    parseSaimoEpgJson(epgRaw, outVodIndex.epgBySlug);
                }
                std::string().swap(epgRaw);
            }
        }
        std::string().swap(raw);
    }

    // 2. Load Movies & Series Source (supports direct .m3u/.m3u8/query URLs, Saimo indice.txt portal, AND smart fallback!)
    if (!cfg.vodSourceUrl.empty() && isHttpUrl(cfg.vodSourceUrl) &&
        !(cancelFlag && cancelFlag->load())) {
        bool directVodM3u = endsWithIgnoreCase(cfg.vodSourceUrl, ".m3u") ||
                            endsWithIgnoreCase(cfg.vodSourceUrl, ".m3u8") ||
                            cfg.vodSourceUrl.find('?') != std::string::npos;
        if (directVodM3u) {
            if (progressCb) progressCb("Carregando lista de filmes e séries...");
            if (fetchWithHandle(curl, cfg.vodSourceUrl, cfg.defaultUserAgent, cfg.defaultReferer, raw, err, cancelFlag)) {
                auto chs = parseM3UContent(raw, favorites);
                outChannels.reserve(outChannels.size() + chs.size());
                outChannels.insert(outChannels.end(),
                                   std::make_move_iterator(chs.begin()),
                                   std::make_move_iterator(chs.end()));
            }
            std::string().swap(raw);
        } else {
            std::string vodBase = ensureTrailingSlash(cfg.vodSourceUrl);
            outVodIndex.baseUrl = vodBase;

            if (progressCb) progressCb("Baixando índice do catálogo VOD...");
            std::string indexRaw;
            bool gotVodIndex = fetchWithHandle(curl, vodBase + "indice.txt", cfg.defaultUserAgent, cfg.defaultReferer, indexRaw, err, cancelFlag);
            if (!gotVodIndex && !(cancelFlag && cancelFlag->load())) {
                // Smart fallback: try direct M3U or common VOD filenames
                std::vector<std::string> vodFallbacks = {cfg.vodSourceUrl, vodBase + "filmes.m3u", vodBase + "lista.m3u", vodBase + "vod.m3u"};
                for (const auto& fb : vodFallbacks) {
                    std::string fbRaw, fbErr;
                    if (fetchWithHandle(curl, fb, cfg.defaultUserAgent, cfg.defaultReferer, fbRaw, fbErr, cancelFlag)) {
                        if (fbRaw.find("#EXTINF") != std::string::npos || fbRaw.find("#EXTM3U") != std::string::npos) {
                            auto chs = parseM3UContent(fbRaw, favorites);
                            if (!chs.empty()) {
                                err.clear();
                                outChannels.reserve(outChannels.size() + chs.size());
                                outChannels.insert(outChannels.end(),
                                                   std::make_move_iterator(chs.begin()),
                                                   std::make_move_iterator(chs.end()));
                                break;
                            }
                        }
                    }
                }
            }
            if (gotVodIndex) {
                std::vector<std::string> letters;
                size_t estMovies = 0;
                size_t estSeries = 0;
                std::istringstream iss(indexRaw);
                std::string line;
                while (std::getline(iss, line)) {
                    line = trim(line);
                    if (line.empty()) continue;
                    if (startsWithIgnoreCase(line, "base:")) {
                        std::string rest = trim(line.substr(5));
                        size_t sp = rest.find_first_of(" \t");
                        if (sp != std::string::npos) {
                            int id = parseIntClamped(rest.substr(0, sp), -1, -1, 999999);
                            std::string bUrl = trim(rest.substr(sp + 1));
                            if (id >= 0 && isUsableStreamUrl(bUrl)) {
                                outVodIndex.baseUrls[id] = ensureTrailingSlash(bUrl);
                            }
                        }
                    } else {
                        size_t tab = line.find('\t');
                        if (tab != std::string::npos) {
                            std::string letter = trim(line.substr(0, tab));
                            if (!letter.empty() && letter.size() <= 2) {
                                letters.push_back(letter);
                                // Parse optional movie & series counts to pre-reserve vectors once!
                                size_t tab2 = line.find('\t', tab + 1);
                                if (tab2 != std::string::npos) {
                                    estMovies += static_cast<size_t>(parseIntClamped(line.substr(tab + 1, tab2 - tab - 1), 0, 0, 200000));
                                    estSeries += static_cast<size_t>(parseIntClamped(line.substr(tab2 + 1), 0, 0, 200000));
                                }
                            }
                        }
                    }
                }
                std::string().swap(indexRaw);

                // Pre-reserve exact capacity to avoid vector doubling RAM spikes!
                if (estMovies > 0) outChannels.reserve(outChannels.size() + estMovies);
                if (estSeries > 0) outVodIndex.seriesRefs.reserve(estSeries);

                // Optional categories lookup (anime, dorama, novela, kids)
                std::unordered_map<std::string, std::string> catLookup;
                std::string catRaw;
                if (!(cancelFlag && cancelFlag->load())) {
                    if (progressCb) progressCb("Carregando categorias (Animes, Doramas, Kids)...");
                    if (fetchWithHandle(curl, vodBase + "categorias.txt", cfg.defaultUserAgent, cfg.defaultReferer, catRaw, err, cancelFlag)) {
                        catLookup.reserve(16384);
                        std::istringstream css(catRaw);
                        std::string cline;
                        while (std::getline(css, cline)) {
                            if (cline.empty() || cline[0] == '#') continue;
                            size_t t1 = cline.find('\t');
                            if (t1 == std::string::npos) continue;
                            size_t t2 = cline.find('\t', t1 + 1);
                            if (t2 == std::string::npos) continue;
                            std::string typ = trim(cline.substr(0, t1));
                            std::string ttl = trim(cline.substr(t1 + 1, t2 - t1 - 1));
                            std::string cats = trim(cline.substr(t2 + 1));
                            catLookup[typ + ":" + normalizeSearch(ttl)] = std::move(cats);
                        }
                    }
                    std::string().swap(catRaw);
                }

                // Optional TMDB cover art lookup from destaques.txt (real w342 movie & series covers!)
                std::unordered_map<std::string, std::string> posterLookup;
                std::string destRaw;
                if (!(cancelFlag && cancelFlag->load())) {
                    if (progressCb) progressCb("Carregando capas dos destaques...");
                    if (fetchWithHandle(curl, vodBase + "destaques.txt", cfg.defaultUserAgent, cfg.defaultReferer, destRaw, err, cancelFlag)) {
                        std::string capaBase = "https://image.tmdb.org/t/p/w342";
                        std::istringstream dss(destRaw);
                        std::string dline;
                        while (std::getline(dss, dline)) {
                            dline = trim(dline);
                            if (dline.empty() || dline[0] == '#') continue;
                            if (startsWithIgnoreCase(dline, "capa:")) {
                                std::string b = trim(dline.substr(5));
                                if (isHttpUrl(b)) capaBase = b;
                                continue;
                            }
                            if (dline.size() > 2 && (dline[0] == 'f' || dline[0] == 's') && dline[1] == '\t') {
                                std::vector<std::string> cols;
                                cols.reserve(5);
                                size_t pos = 0;
                                while (true) {
                                    size_t tb = dline.find('\t', pos);
                                    if (tb == std::string::npos) { cols.push_back(dline.substr(pos)); break; }
                                    cols.push_back(dline.substr(pos, tb - pos));
                                    pos = tb + 1;
                                }
                                if (cols.size() >= 5 && !cols[1].empty() && !cols[4].empty()) {
                                    std::string pPath = trim(cols[4]);
                                    std::string fullUrl = isHttpUrl(pPath) ? pPath : (capaBase + pPath);
                                    std::string key = cols[0] + ":" + normalizeSearch(trim(cols[1]));
                                    posterLookup[key] = std::move(fullUrl);
                                }
                            }
                        }
                    }
                    std::string().swap(destRaw);
                }

                // Reusable buffers across all 27 letters to prevent heap fragmentation!
                std::string sRaw;
                std::string mRaw;
                for (size_t li = 0; li < letters.size(); ++li) {
                    if (cancelFlag && cancelFlag->load()) break;
                    const std::string& letter = letters[li];
                    std::string enc = encodeLetterShard(letter);

                    if (progressCb) {
                        progressCb("Catálogo " + letter + " (" + std::to_string(li + 1) + "/" +
                                   std::to_string(letters.size()) + ")...");
                    }

                    // 2a. Series index for this letter
                    if (fetchWithHandle(curl, vodBase + "series-" + enc + ".txt",
                                        cfg.defaultUserAgent, cfg.defaultReferer, sRaw, err, cancelFlag)) {
                        std::istringstream sss(sRaw);
                        std::string sline;
                        while (std::getline(sss, sline)) {
                            sline = trim(sline);
                            if (sline.empty()) continue;
                            std::vector<std::string> cols;
                            cols.reserve(4);
                            size_t pos = 0;
                            while (true) {
                                size_t tb = sline.find('\t', pos);
                                if (tb == std::string::npos) {
                                    cols.push_back(sline.substr(pos));
                                    break;
                                }
                                cols.push_back(sline.substr(pos, tb - pos));
                                pos = tb + 1;
                            }
                            if (cols.size() >= 4 && !cols[0].empty()) {
                                SaimoSeriesRef ref;
                                ref.name = trim(cols[0]);
                                ref.year = trim(cols[1]);
                                ref.letter = letter;
                                ref.shard = parseIntClamped(cols[2], 0, 0, 999);
                                ref.episodeCount = parseIntClamped(cols[3], 1, 0, 99999);
                                auto cit = catLookup.find("s:" + normalizeSearch(ref.name));
                                ref.group = (cit != catLookup.end())
                                                ? mapSaimoCategoryLabel(cit->second, true)
                                                : "Séries";
                                auto pit = posterLookup.find("s:" + normalizeSearch(ref.name));
                                if (pit != posterLookup.end()) {
                                    ref.poster = pit->second;
                                    ref.baseRating = (ref.year == "2026") ? 9.3f : 8.9f;
                                } else {
                                    ref.baseRating = (ref.year == "2026") ? 8.3f : 7.6f;
                                }
                                outVodIndex.seriesRefs.push_back(std::move(ref));
                            }
                        }
                    }

                    if (cancelFlag && cancelFlag->load()) break;

                    // 2b. Movies for this letter
                    if (fetchWithHandle(curl, vodBase + "filmes-" + enc + ".txt",
                                        cfg.defaultUserAgent, cfg.defaultReferer, mRaw, err, cancelFlag)) {
                        std::istringstream mss(mRaw);
                        std::string mline;
                        while (std::getline(mss, mline)) {
                            mline = trim(mline);
                            if (mline.empty()) continue;
                            size_t t1 = mline.find('\t');
                            if (t1 == std::string::npos) continue;

                            std::string title = trim(mline.substr(0, t1));
                            if (title.empty()) continue;

                            std::vector<std::string> urls;
                            urls.reserve(2);
                            size_t pos = t1 + 1;
                            while (pos < mline.size()) {
                                size_t tb = mline.find('\t', pos);
                                std::string col = (tb == std::string::npos)
                                                      ? mline.substr(pos)
                                                      : mline.substr(pos, tb - pos);
                                parseSaimoMovieSources(col, outVodIndex.baseUrls, urls);
                                if (tb == std::string::npos) break;
                                pos = tb + 1;
                            }
                            if (urls.empty()) continue;

                            Channel ch;
                            ch.title = std::move(title);
                            ch.url = std::move(urls[0]);
                            if (urls.size() > 1) {
                                ch.fallbackUrls.reserve(urls.size() - 1);
                                for (size_t u = 1; u < urls.size(); ++u) {
                                    ch.fallbackUrls.push_back(std::move(urls[u]));
                                }
                            }
                            auto cit = catLookup.find("f:" + normalizeSearch(ch.title));
                            ch.group = (cit != catLookup.end())
                                           ? mapSaimoCategoryLabel(cit->second, false)
                                           : "Filmes";
                            auto pit = posterLookup.find("f:" + normalizeSearch(ch.title));
                            std::string mYr = extractYearFromTitle(ch.title);
                            if (pit != posterLookup.end()) {
                                ch.logo = pit->second;
                                ch.baseRating = (mYr == "2026") ? 9.2f : 8.8f;
                            } else {
                                ch.baseRating = (mYr == "2026") ? 8.2f : 7.5f;
                            }
                            ch.specialCatFlags = computeThemeFlags(ch.group, ch.title, mYr);
                            ch.category = MediaCategory::Movies;
                            ch.isFavorite = (favorites.find(ch.url) != favorites.end());
                            outChannels.push_back(std::move(ch));
                        }
                    }
                }
                std::string().swap(sRaw);
                std::string().swap(mRaw);
                catLookup.clear();
            }
        }
    }

    curl_easy_cleanup(curl);

    if (cancelFlag && cancelFlag->load()) {
        errorOut = "Cancelado.";
        return false;
    }

    outChannels.shrink_to_fit();
    outVodIndex.seriesRefs.shrink_to_fit();

    if (outChannels.empty() && outVodIndex.seriesRefs.empty()) {
        if (err.find("404") != std::string::npos) {
            errorOut = "Servidor sem lista pública ou protegido (HTTP 404). Use um link .m3u/.m3u8 direto ou arquivo no SD.";
        } else {
            errorOut = err.empty() ? "Nenhum conteúdo encontrado nos endereços informados." : err;
        }
        return false;
    }
    return true;
}

// Lightweight on-demand loader for a single Series shard (avoids copying 15k series + EPG!)
inline bool loadSaimoSeriesEpisodes(const SaimoVodRouting& routing,
                                    const SaimoSeriesRef& seriesRef,
                                    const AppConfig& cfg,
                                    const std::unordered_set<std::string>& favorites,
                                    std::vector<Channel>& outEpisodes,
                                    std::string& errorOut,
                                    const std::atomic<bool>* cancelFlag = nullptr) {
    outEpisodes.clear();
    if (routing.baseUrl.empty()) {
        errorOut = "Índice VOD não carregado.";
        return false;
    }

    std::string enc = encodeLetterShard(seriesRef.letter);
    std::string shardUrl = routing.baseUrl + "series-" + enc + "-" + std::to_string(seriesRef.shard) + ".txt";

    std::string raw;
    if (!fetchUrlToString(shardUrl, cfg.defaultUserAgent, cfg.defaultReferer, raw, errorOut, cancelFlag)) {
        return false;
    }

    std::string targetNameNorm = normalizeSearch(seriesRef.name);
    std::istringstream ss(raw);
    std::string line;
    bool inTarget = false;
    uint32_t sCatFlags = computeThemeFlags(seriesRef.group, seriesRef.name, seriesRef.year);

    while (std::getline(ss, line)) {
        line = trim(line);
        if (line.empty()) continue;
        if (line[0] == '@') {
            if (inTarget && !outEpisodes.empty()) break; // Done with our series block!
            size_t tb = line.find('\t');
            std::string blkName = (tb == std::string::npos) ? trim(line.substr(1)) : trim(line.substr(1, tb - 1));
            std::string blkYear = (tb == std::string::npos) ? "" : trim(line.substr(tb + 1));
            bool nameMatch = (normalizeSearch(blkName) == targetNameNorm);
            bool yearMatch = (seriesRef.year.empty() || blkYear.empty() || blkYear == seriesRef.year);
            inTarget = (nameMatch && yearMatch);
            continue;
        }
        if (!inTarget) continue;

        // Format: <season>\t<episode>\t<dub|leg>\t<src1,src2,...>
        std::vector<std::string> cols;
        cols.reserve(4);
        size_t pos = 0;
        while (true) {
            size_t tb = line.find('\t', pos);
            if (tb == std::string::npos) {
                cols.push_back(line.substr(pos));
                break;
            }
            cols.push_back(line.substr(pos, tb - pos));
            pos = tb + 1;
        }
        if (cols.size() < 4) continue;

        int sNum = parseIntClamped(cols[0], 1, 1, 999);
        int eNum = parseIntClamped(cols[1], 1, 0, 9999);
        std::string langTag = toLowerAscii(trim(cols[2]));

        std::vector<std::string> urls;
        parseSaimoMovieSources(cols[3], routing.baseUrls, urls);
        if (urls.empty()) continue;

        Channel ep;
        ep.seriesName = seriesRef.name;
        ep.season = sNum;
        ep.episode = eNum;
        ep.group = seriesRef.group;
        ep.specialCatFlags = sCatFlags;
        ep.category = MediaCategory::Series;
        ep.url = std::move(urls[0]);
        for (size_t u = 1; u < urls.size(); ++u) {
            ep.fallbackUrls.push_back(std::move(urls[u]));
        }

        std::string audioSuffix = (langTag == "leg") ? " (Legendado)" : " (Dublado)";
        ep.episodeTitle = "Episódio " + std::to_string(eNum) + audioSuffix;
        char fullTitle[256];
        std::snprintf(fullTitle, sizeof(fullTitle), "%s S%02dE%02d%s",
                      seriesRef.name.c_str(), sNum, eNum, audioSuffix.c_str());
        ep.title = fullTitle;
        ep.isFavorite = (favorites.find(ep.url) != favorites.end());
        outEpisodes.push_back(std::move(ep));
    }

    if (outEpisodes.empty()) {
        errorOut = "Nenhum episódio disponível para esta série.";
        return false;
    }
    return true;
}

inline bool loadPlaylistChannels(const PlaylistSource& src,
                                 const AppConfig& cfg,
                                 const std::unordered_set<std::string>& favorites,
                                 std::vector<Channel>& outChannels,
                                 std::string& errorOut,
                                 const std::atomic<bool>* cancelFlag = nullptr) {
    std::string raw;
    if (src.isLocal || !isHttpUrl(src.location)) {
        if (!readLocalFileToString(src.location, raw, errorOut)) {
            return false;
        }
    } else {
        std::string ua = !src.userAgent.empty() ? src.userAgent : cfg.defaultUserAgent;
        std::string ref = !src.referer.empty() ? src.referer : cfg.defaultReferer;
        if (!fetchUrlToString(src.location, ua, ref, raw, errorOut, cancelFlag)) {
            return false;
        }
    }

    outChannels = parseM3UContent(raw, favorites);
    if (outChannels.empty()) {
        errorOut = "Nenhum canal ou video encontrado na lista M3U.";
        return false;
    }

    // Propagate per-playlist header overrides to items that did not define their own headers.
    for (auto& ch : outChannels) {
        if (ch.userAgent.empty() && !src.userAgent.empty()) {
            ch.userAgent = src.userAgent;
        }
        if (ch.referer.empty() && !src.referer.empty()) {
            ch.referer = src.referer;
        }
    }
    return true;
}

// ============================================================================
// OTA Auto-Update System (Mandatory update check, live NRO download & changelog)
// ============================================================================
constexpr const char* APP_CURRENT_VERSION = "5.2.2";
constexpr const char* UPDATE_MANIFEST_URL =
    "https://raw.githubusercontent.com/craftclassicg-create/HajinTV/main/updates.json";
constexpr const char* DEFAULT_NRO_PATH = "sdmc:/switch/HajinTV/HajinTV.nro";

struct ReleaseNoteEntry {
    std::string version;
    std::string date;
    std::string title;
    std::vector<std::string> novidades;
    std::vector<std::string> correcoes;
    std::vector<std::string> diagnostico;
};

struct UpdateManifest {
    std::string latestVersion;
    bool required = true;
    std::string publishedAt;
    std::string downloadUrl;
    std::vector<ReleaseNoteEntry> releases;
};

struct UpdateDownloadProgress {
    std::atomic<int64_t> downloadedBytes{0};
    std::atomic<int64_t> totalBytes{0};
    std::atomic<double> speedBps{0.0};
    std::atomic<int> etaSeconds{-1};
};

inline void parseSemVerTriplet(const std::string& v, int& maj, int& min, int& pat) {
    maj = 0; min = 0; pat = 0;
    size_t i = 0;
    while (i < v.size() && (v[i] == 'v' || v[i] == 'V' || v[i] == ' ')) ++i;
    int* parts[3] = {&maj, &min, &pat};
    for (int p = 0; p < 3 && i < v.size(); ++p) {
        int val = 0;
        while (i < v.size() && v[i] >= '0' && v[i] <= '9') {
            val = val * 10 + (v[i] - '0');
            ++i;
        }
        *parts[p] = val;
        if (i < v.size() && v[i] == '.') ++i;
    }
}

inline int compareSemVer(const std::string& a, const std::string& b) {
    int aMaj, aMin, aPat, bMaj, bMin, bPat;
    parseSemVerTriplet(a, aMaj, aMin, aPat);
    parseSemVerTriplet(b, bMaj, bMin, bPat);
    if (aMaj != bMaj) return (aMaj < bMaj) ? -1 : 1;
    if (aMin != bMin) return (aMin < bMin) ? -1 : 1;
    if (aPat != bPat) return (aPat < bPat) ? -1 : 1;
    return 0;
}

inline void skipJsonValueAt(const std::string& s, size_t& pos, int depth = 0) {
    if (depth > 16) { pos = s.size(); return; }
    skipJsonWs(s, pos);
    if (pos >= s.size()) return;
    char c = s[pos];
    if (c == '"') {
        (void)parseJsonStringAt(s, pos);
    } else if (c == '{') {
        ++pos;
        while (pos < s.size()) {
            skipJsonWs(s, pos);
            if (pos < s.size() && s[pos] == '}') { ++pos; return; }
            if (pos < s.size() && s[pos] == '"') {
                (void)parseJsonStringAt(s, pos);
                skipJsonWs(s, pos);
                if (pos < s.size() && s[pos] == ':') ++pos;
                skipJsonValueAt(s, pos, depth + 1);
            } else {
                ++pos;
            }
            skipJsonWs(s, pos);
            if (pos < s.size() && s[pos] == ',') ++pos;
        }
    } else if (c == '[') {
        ++pos;
        while (pos < s.size()) {
            skipJsonWs(s, pos);
            if (pos < s.size() && s[pos] == ']') { ++pos; return; }
            skipJsonValueAt(s, pos, depth + 1);
            skipJsonWs(s, pos);
            if (pos < s.size() && s[pos] == ',') ++pos;
        }
    } else {
        while (pos < s.size() && s[pos] != ',' && s[pos] != '}' && s[pos] != ']' &&
               s[pos] != ' ' && s[pos] != '\n' && s[pos] != '\r' && s[pos] != '\t') {
            ++pos;
        }
    }
}

inline std::vector<std::string> parseJsonStringArrayAt(const std::string& s, size_t& pos) {
    std::vector<std::string> out;
    skipJsonWs(s, pos);
    if (pos >= s.size() || s[pos] != '[') {
        skipJsonValueAt(s, pos);
        return out;
    }
    ++pos;
    while (pos < s.size()) {
        skipJsonWs(s, pos);
        if (pos >= s.size()) break;
        if (s[pos] == ']') { ++pos; break; }
        if (s[pos] == '"') {
            out.push_back(parseJsonStringAt(s, pos));
        } else {
            skipJsonValueAt(s, pos);
        }
        skipJsonWs(s, pos);
        if (pos < s.size() && s[pos] == ',') ++pos;
    }
    return out;
}

inline bool parseUpdateManifestJson(const std::string& json, UpdateManifest& out) {
    out = UpdateManifest{};
    size_t pos = 0;
    skipJsonWs(json, pos);
    if (pos >= json.size() || json[pos] != '{') return false;
    ++pos;

    while (pos < json.size()) {
        skipJsonWs(json, pos);
        if (pos >= json.size()) break;
        if (json[pos] == '}') { ++pos; break; }
        if (json[pos] != '"') { ++pos; continue; }

        std::string key = parseJsonStringAt(json, pos);
        skipJsonWs(json, pos);
        if (pos < json.size() && json[pos] == ':') ++pos;
        skipJsonWs(json, pos);

        if (key == "latest_version" && pos < json.size() && json[pos] == '"') {
            out.latestVersion = parseJsonStringAt(json, pos);
        } else if (key == "published_at" && pos < json.size() && json[pos] == '"') {
            out.publishedAt = parseJsonStringAt(json, pos);
        } else if (key == "download_url" && pos < json.size() && json[pos] == '"') {
            out.downloadUrl = parseJsonStringAt(json, pos);
        } else if (key == "required") {
            if (json.compare(pos, 4, "true") == 0) {
                out.required = true;
                pos += 4;
            } else if (json.compare(pos, 5, "false") == 0) {
                out.required = false;
                pos += 5;
            } else {
                skipJsonValueAt(json, pos);
            }
        } else if (key == "releases" && pos < json.size() && json[pos] == '[') {
            ++pos;
            while (pos < json.size()) {
                skipJsonWs(json, pos);
                if (pos >= json.size()) break;
                if (json[pos] == ']') { ++pos; break; }
                if (json[pos] == '{') {
                    ++pos;
                    ReleaseNoteEntry entry;
                    while (pos < json.size()) {
                        skipJsonWs(json, pos);
                        if (pos >= json.size()) break;
                        if (json[pos] == '}') { ++pos; break; }
                        if (json[pos] != '"') { ++pos; continue; }
                        std::string rk = parseJsonStringAt(json, pos);
                        skipJsonWs(json, pos);
                        if (pos < json.size() && json[pos] == ':') ++pos;
                        skipJsonWs(json, pos);
                        if (rk == "version" && pos < json.size() && json[pos] == '"') {
                            entry.version = parseJsonStringAt(json, pos);
                        } else if (rk == "date" && pos < json.size() && json[pos] == '"') {
                            entry.date = parseJsonStringAt(json, pos);
                        } else if (rk == "title" && pos < json.size() && json[pos] == '"') {
                            entry.title = parseJsonStringAt(json, pos);
                        } else if (rk == "novidades" || rk == "features") {
                            entry.novidades = parseJsonStringArrayAt(json, pos);
                        } else if (rk == "correcoes" || rk == "fixes") {
                            entry.correcoes = parseJsonStringArrayAt(json, pos);
                        } else if (rk == "diagnostico" || rk == "diagnostics" || rk == "changes") {
                            entry.diagnostico = parseJsonStringArrayAt(json, pos);
                        } else {
                            skipJsonValueAt(json, pos);
                        }
                        skipJsonWs(json, pos);
                        if (pos < json.size() && json[pos] == ',') ++pos;
                    }
                    if (!entry.version.empty()) out.releases.push_back(std::move(entry));
                } else {
                    skipJsonValueAt(json, pos);
                }
                skipJsonWs(json, pos);
                if (pos < json.size() && json[pos] == ',') ++pos;
            }
        } else {
            skipJsonValueAt(json, pos);
        }
        skipJsonWs(json, pos);
        if (pos < json.size() && json[pos] == ',') ++pos;
    }
    return !out.latestVersion.empty();
}

inline std::vector<ReleaseNoteEntry> getBuiltInReleaseHistory() {
    return {
        {"5.2.2", "2026-12-26", "Layouts 100% com Capas & Títulos Reais das Suas Listas (Sem Wallpapers Fixos)",
         {"Todos os 10 Layouts do Catálogo agora exibem 100% os filmes, séries e capas reais dos links que você adicionar — removidos todos os wallpapers/títulos fixos de anime que sobrescreviam suas listas!",
          "Quando nenhuma lista estiver carregada ainda, os layouts exibem uma tela limpa com botão direto '[A] Configurar Listas Agora' em vez de títulos fictícios",
          "Carregador de links reforçado: fallback automático http->https, suporte a catalogo.txt aberto, links diretos .m3u/.m3u8, Xtream Codes e aviso claro quando um servidor é protegido (HTTP 404)"},
         {"Corrigidos Vision Pro, Spatial Cinema, ColorSplit, Horizonte e Lâminas Slash que exibiam imagens de anime fixas mesmo com lista carregada"},
         {"Arquivos alterados: source/main.cpp, source/m3u.hpp, updates.json, Makefile"}},
        {"5.2.1", "2026-12-26", "Correção Definitiva do Auto-Update OTA no Nintendo Switch (Liberação do RomFS)",
         {"Corrigido erro 'Não foi possível substituir o arquivo HajinTV.nro no cartão SD' durante o auto-update no Switch: agora o app desmonta o romfs (romfsExit) antes de trocar o .nro no SD e remonta em seguida!",
          "Substituição do HajinTV.nro reforçada com 3 métodos em cascata (rename com backup, remove+rename e gravação direta em blocos de 64 KB) + normalização automática do caminho sdmc:/ do argv[0]"},
         {"Corrigido bloqueio de arquivo (FsFile lock) do Horizon OS que impedia substituir o .nro enquanto o romfs estava montado"},
         {"Arquivos alterados: source/main.cpp, source/m3u.hpp, updates.json, Makefile"}},
        {"5.2.0", "2026-12-26", "Polimento Real Switch OLED: Imagens/Layouts 100%, Tema & Cores Limpo, Cantos & Fonte OLED + Auto-Update",
         {"Motor de imagens reescrito com std::fopen + decodificador FFmpeg direto: todas as artes romfs:/ (Matcha Aris, Veltrium Silk, 10 Layouts) e capas sdmc:/ agora carregam de verdade no Nintendo Switch (adeus quadrados vermelhos!)",
          "Aba 'Tema & Cores' limpa, espaçosa e suave: removidos o bloco redundante 'ESTILO ATUAL' e a faixa repetida de pré-visualização, ampliando os cards de Temas (13) e Layouts (10) no Switch OLED",
          "Tipografia otimizada para Switch OLED (fontes mais nítidas e legíveis) + cantos arredondados corrigidos em todos os botões e cards (sem falhas nas pontas no SDL2/deko3d)",
          "Novos efeitos táteis ao clicar/tocar (ondas de pulso 60 FPS) e transições direcionais suaves ao abrir ou voltar de páginas",
          "Sistema de Atualização OTA aprimorado: aviso automático ao reabrir o app (com retry quando o Wi-Fi conecta e anti-cache GitHub) + banner destacado 'NOVA ATUALIZAÇÃO DISPONÍVEL' e selo 'NOVA' em Versões Anteriores"},
         {"Removidos todos os símbolos/emojis que apareciam como caixinhas [X] na fonte padrão do Switch (Menu, Tema & Cores, Layouts e Atualizações)",
          "Todos os 10 Layouts do Catálogo agora respondem a [◀/▶] (títulos), [▲/▼] (categorias) e [A] (abre direto Configurar Listas se estiver sem lista)"},
         {"Arquivos alterados: source/main.cpp, source/m3u.hpp, updates.json, Makefile"}},
        {"5.1.1", "2026-12-25", "Capa Oficial no Switch (icon.jpg), Exclusão de Listas, Links Inteligentes & Categorias Sutis",
         {"Adicionada capa/ícone oficial do HajinTV (icon.jpg 256x256) embutida no HajinTV.nro para aparecer perfeitamente no Sphaira e Homebrew Menu!",
          "Botão visível 'Excluir [Y]' em cada lista salva em 'Minhas Listas M3U & SD' — funciona com 1 toque na tela ou apertando [Y] / [-] no Joy-Con!",
          "Carregamento inteligente de links: suporta URLs diretas .m3u/.m3u8, links Xtream com parâmetros (?username=...), portais e fallback automático + limpeza de links vazios ('https://')",
          "Cards de categorias do Catálogo (Melhores, Séries 2026, Séries, Desenho, Terror, Comédia) redesenhados com visual sutil, elegante e 100% harmonizado com o tema ativo"},
         {"Corrigido problema que impedia deletar listas salvas na lateral direita e filtrados links incompletos como 'https://'",
          "Mensagem clara quando um link digitado retorna HTTP 404 (endereço inexistente ou digitado incorretamente)"},
         {"Arquivos alterados: icon.jpg (novo 256x256 baseline), Makefile, source/m3u.hpp, source/main.cpp, updates.json"}},
        {"5.1.0", "2026-12-13", "Novo Tema & Layout Veltrium Silk Glass (Fundo de Seda Animado + Vidro Fosco)!",
         {"Novo Tema #13 'Veltrium Silk Glass ◈' em Tema & Cores e no Menu (X) -> Configurações Básicas: fundo de ondas de seda líquida gerado pelo Nano Banana (romfs/themes/veltrium_silk.jpg) animado a 60 FPS com tingimento em tempo real pela sua cor de destaque!",
          "Novo Layout #10 'Veltrium Silk Glass' no Catálogo: janela de vidro fosco translúcido sobre as ondas de seda com barra lateral CATÁLOGO/WORKSPACE, cards de vidro em 2 colunas e troca instantânea de cor (Chrome Branco, Ciano, Violeta, Carmesim ou HSV) no rodapé da barra lateral!",
          "Todos os cards, barras e menus ganham vidro fosco escuro com borda especular translúcida deixando o brilho da seda passar por trás"},
         {"Grades de Temas (13 opções) e Layouts (10 opções) ajustadas com suporte completo a Joy-Con e Touchscreen sem sobreposição"},
         {"Arquivos alterados: romfs/themes/veltrium_silk.jpg (51 KB), source/main.cpp (drawVeltriumSilkBackdrop, Tema #12, Layout #9), source/m3u.hpp, updates.json, Makefile"}},
        {"5.0.0", "2026-12-13", "Sistema de Menu & Navegação Switch (Estilo NX-Mod-Manager) para Filmes & Séries!",
         {"Novo GlobalHeader com Cápsulas Flutuantes estilo Switch OS: barra [ZL] ••• [ZR] com destaque deslizante animado + Cápsula de Título + Cápsula de Status (FPS, RAM, Hora, Wi-Fi, Bateria)",
          "Novo GlobalFooter com Cápsula de Índice (1 / N) à esquerda e Cápsulas Individuais de Botões (CapsuleHints) à direita",
          "Novo Menu Lateral ContextMenu (X) idêntico ao NX-Mod-Manager com Submenus Aninhados (Gerenciar Listas, Ordenação, Conta & Admin, Config. Básicas, Config. Avançadas, Utilitários), Switches ON/OFF, Botões Radio (Temas/Layouts/Idioma), Cartão de Dicas ao vivo e física Chiclete!",
          "Nova tela dedicada 'Sobre o HajinTV' (2 colunas estilo NX-Mod-Manager com tópicos à esquerda e painel '|' à direita) + pilha real de navegação no botão (B)"},
         {"Cartão de Dicas do Menu sempre exibe título + guia completo em português (e pode ser ligado/desligado em Config. Avançadas)",
          "Mantidos intactos: links em branco ao iniciar, 9 Layouts Nano Banana, 12 Temas, Live-Anime 60 FPS, Comentários c/ Spoiler parcial e Painel Admin"},
         {"Arquivos alterados: source/main.cpp (AppShell, GlobalHeader, GlobalFooter, ContextMenu com submenus/switches/radios, renderAboutTab, tabBackStack_), source/m3u.hpp, updates.json, Makefile"}},
        {"4.5.4", "2026-12-13", "Revisão Completa Pré-Switch: Correções de Touch, Modais e Estabilidade",
         {"Suporte completo a tela de toque (Touchscreen) nos modais de Login/Cadastro/Admin, Confirmação de Spoiler e tela Conta & Admin",
          "Proteção extra contra índice negativo em layouts customizados quando o catálogo inicia vazio"},
         {"Corrigido toque no botão '(B) Voltar' das telas Histórico de Versões e Configurar Listas que podia abrir o Menu (X) sem querer",
          "Corrigido toque fantasma no topo esquerdo das telas dedicadas (Histórico de Versões e Configurar Listas) e removida menção antiga a URL fixa na aba Eventos"},
         {"Auditoria completa de 23/23 assets no romfs/, libnx (psm/nifm/time), modais e navegação — pronto para testar no Nintendo Switch!"}},
        {"4.5.3", "2026-12-13", "Personagens Vivos (Live-Anime): Piscar Suave, Respiração & Balanço do Cabelo!",
         {"Motor Live-Anime a 60 FPS no Switch (drawLiveAnimeCharacter + drawSlantedBlade animado): todos os personagens agora respiram suavemente, têm balanço de cabelo com brisa em ondas e piscam os olhos de forma natural!",
          "Matcha Aris pisca sincronizada no retrato principal, bolha Eye-Zoom e faixa de olhos + balanço suave no cabelo matcha",
          "Todas as 5 personagens das Lâminas Anime Slash, ColorSplit, Vision AnimeHub e Spatial Cinema Pro ganham vida com piscar escalonado e vento suave"},
         {"Respeita automaticamente o modo Efeitos (Desligados = estático para economia de bateria; Suaves / Completos / Chiclete = movimento suave)"},
         {"Arquivos alterados: source/main.cpp (animeBlinkAmount, drawLiveAnimeCharacter, drawSlantedBlade animado, renderArisCharacterBoard), source/m3u.hpp, updates.json, Makefile"}},
        {"4.5.2", "2026-12-13", "Novo Efeito Chiclete (Elástico) no Menu (X) e nos Efeitos!",
         {"Novo modo 'Chiclete' em Tema & Cores -> Cantos & Efeitos (Desligados / Suaves / Completos / Chiclete)",
          "Menu (X) com física real de mola elástica (overshoot + esticamento tipo chiclete ao abrir e quique elástico em cada botão selecionado!)",
          "Efeito squash-and-stretch (estica e volta macio) na Vitrine 3D, abas, botões e navegação a 60 FPS no Nintendo Switch"},
         {"Persistência completa do modo Chiclete (effects_mode=3) em config.ini e testes automatizados atualizados"},
         {"Arquivos alterados: source/main.cpp (chicleteElasticWave, applyChicleteSquash, spring-damper no Menu (X) e Vitrine 3D), source/m3u.hpp, tests/stress_test.cpp, updates.json, Makefile"}},
        {"4.5.1", "2026-12-13", "Links em branco ao iniciar + Tela Configurar Listas estilo Switch",
         {"Todos os links de Canais e Filmes/Séries agora iniciam 100% em branco para você colar qualquer link (.m3u, .m3u8, portal .txt/.json ou Cartão SD)",
          "Tela Configurar Listas redesenhada no estilo limpo do aplicativo de Nintendo Switch: cabeçalho dedicado (sem barra de círculos), títulos com barra vertical '|', borda de foco ciano e botão flutuante '(B) Voltar'"},
         {"Botão 'Restaurar Padrão' substituído por 'Limpar Links' sem URLs pré-preenchidas"},
         {"Arquivos alterados: source/m3u.hpp (DEFAULT_CHANNELS_SOURCE/DEFAULT_VOD_SOURCE vazios), source/main.cpp (renderListsTab estilo Switch), updates.json, Makefile"}},
        {"4.5.0", "2026-12-13", "Pacote Completo de Artes Exclusivas Nano Banana para os 9 Layouts UI",
         {"8 artes exclusivas inéditas criadas pelo Nano Banana e otimizadas no romfs/layouts/ para rodar a 60 FPS no Switch:",
          "Banner Hero Seinen exclusivo para Vision AnimeHub (vision_hero.jpg) e Banner Cyber-Hero Neon para Spatial Cinema Pro (spatial_hero.jpg)",
          "Paisagem cinematográfica Nórdica com Aurora Boreal exclusiva para o Layout Horizonte Expedição (horizon_bg.jpg)",
          "5 personagens anime inéditas em estilo Action RPG para as 5 Lâminas Anime Slash (Valkyrie Prata, Maga Safira, Cyber Samurai, Cavaleira Dourada e Arqueira Esmeralda)"},
         {"Substituiu todos os fallbacks antigos por artes exclusivas dedicadas em romfs/layouts/ (total ultra-leve de ~518 KB)"},
         {"Arquivos alterados: romfs/layouts/ (8 artes exclusivas Nano Banana), source/main.cpp (layoutSpatialHeroTex_), source/m3u.hpp, updates.json, Makefile"}},
        {"4.4.5", "2026-12-07", "Tela Histórico de Versões & Updates idêntica à referência Switch",
         {"Nova tela dedicada 'Histórico de Versões' abrindo direto pelo Menu (X) sem círculos extras: lista limpa de versões centralizadas à esquerda com contador (1 / N) e cartão branco completo '| vX.Y.Z' + '| Changelog' à direita listando tudo o que mudou, adicionou e removeu",
          "Botão inline no topo direito para checar/baixar atualizações OTA e botão flutuante '(B) Voltar' no canto inferior direito"},
         {"Removida tela intermediária redundante ao abrir Atualizações/Versões pelo Menu (X)"},
         {"Arquivos alterados: source/main.cpp (renderWhatsNewTab, renderBrowser, handleBrowserInput, handleTouch), source/m3u.hpp, updates.json, Makefile"}},
        {"4.4.4", "2026-12-07", "Catálogo VOD: Histórico (O que já vi & Onde parei) no Topo + Catálogo abaixo",
         {"Catálogo dedicado exclusivamente a Filmes, Séries, Animes, Doramas, Desenhos e Novelas (sem canais ao vivo misturados)",
          "Logo no topo do Catálogo: faixa 'Histórico — O que já vi & Onde parei' com capa real, episódio, tempo exato onde parou, barra de progresso e selo ✓ VISTO para os já concluídos",
          "Logo abaixo do Histórico: todo o Catálogo organizado em 12 Temas, Ranking ★ Melhores, Em alta e Vitrine 3D com Zoom Lateral"},
         {"Navegação Joy-Con (↑/↓/←/→, A, Y) e tela de toque atualizadas para a nova ordem com Histórico no topo"},
         {"Arquivos alterados: source/main.cpp (rebuildHistoryLookup, renderCatalogTab, handleBrowserInput, handleTouch), source/m3u.hpp, updates.json, Makefile"}},
        {"4.4.3", "2026-12-07", "Telemetria Real do Switch: Wi-Fi (c/ X sem rede), Bateria, Horário & FPS",
         {"Rede real via libnx (nifmGetInternetConnectionStatus): mostra força real do sinal Wi-Fi (1-3 barras) e um ícone de Wi-Fi com X vermelho quando não estiver conectado à internet",
          "Bateria real do Switch via psmGetBatteryChargePercentage + detecção de carregador (raio ⚡ quando carregando ou no Dock)",
          "Horário real sincronizado direto com o Relógio de Sistema do Nintendo Switch (timeGetCurrentTime + timeToCalendarTimeWithMyRule)",
          "Contador de FPS real em tempo real na barra superior"},
         {"Polling leve e não-bloqueante (FPS 500ms, Relógio 1s, Rede 2s, Bateria 3s) sem perda de performance"},
         {"Arquivos alterados: source/main.cpp (nifmInitialize, timeInitialize, psmGetChargerType, drawWifiIcon c/ X offline, drawBatteryIcon c/ raio), source/m3u.hpp, updates.json, Makefile"}},
        {"4.4.2", "2026-12-07", "Menu (X) limpo sem quadrado lateral flutuante",
         {"Removido o quadrado flutuante lateral do Menu (X): agora abre apenas o menu limpo e ao escolher qualquer opção com [A] vai direto para a aba de configurações"},
         {"Elimina sobreposição visual indesejada ao navegar pelo Menu (X)"},
         {"Arquivos alterados: source/main.cpp (renderSlideOutMenu), source/m3u.hpp, updates.json, Makefile"}},
        {"4.4.1", "2026-12-07", "Menu renomeado para 'Tema & Cores'",
         {"Opção 'Design & Cores' no Menu (X), cabeçalho da aba e barra superior renomeada para 'Tema & Cores'"},
         {"Mantém 100% dos 12 Temas, 9 Layouts UI, Comentários com Spoiler Parcial, Denúncias e Painel Admin da v4.4.0"},
         {"Arquivos alterados: source/main.cpp, source/m3u.hpp, updates.json, Makefile"}},
        {"4.4.0", "2026-12-07", "Sistema de Contas (Login/Cadastro), Comentários em Séries com Spoiler Parcial, Denúncias, Filtro de Palavrões & Painel Admin",
         {"Cadastro e Login obrigatórios para comentar em Séries e enviar Feedback/Melhorias (quem não estiver logado abre automaticamente a tela de Login/Cadastro)",
          "Comentários interativos dentro da aba de Séries com marcação de Spoiler parcial (||trecho||): apenas a parte marcada fica embaçada e abre aviso 'Atenção: Spoiler! Ver ou Cancelar' ao tocar",
          "Botões 'Denunciar Spoiler' e 'Denunciar' embaixo de cada comentário acessíveis a qualquer usuário + filtro automático de palavrões que retém comentários suspeitos na fila do Administrador",
          "Painel exclusivo de Login de Administrador: aprove, exclua, marque spoiler, coloque tags (VIP/Verificado/Fixado), envie avisos, suspenda comentários por X dias (1/3/7/15/30d) ou bana dos comentários (usuário continua assistindo normalmente!)"},
         {"Mantém todos os 9 Layouts UI, 12 Temas (Neumórfico 3D padrão + Matcha Aris) e 10 Aberturas Welcome funcionando em conjunto com o perfil logado"},
         {"Arquivos alterados: source/m3u.hpp (UserAccount, SeriesComment, parseSpoilerSegments, detectProfanity, users.tsv & comments.tsv), source/main.cpp (Modal Login/Cadastro, Comentários na Série, Modal Confirmação Spoiler, Aba Painel Admin), updates.json, Makefile",
          "Filtro de palavrões com fronteira de palavra e normalização de acentos/repetições + persistência segura no SD (senhas com hash FNV-1a)"}},
        {"4.3.0", "2026-12-07", "9 Layouts UI Completos (Vision Pro AnimeHub, Spatial Cinema, ColorSplit, Horizonte, Lâminas Anime Slash, Pastel, Magazine & Glow 3D)",
         {"Nova seção 'Layouts UI (9 Interfaces)' em Design & Cores: troque o layout INTEIRO do Catálogo entre 9 interfaces copiadas fielmente das referências (além dos 12 temas de cores!)",
          "1. Vision AnimeHub Spatial (vidro Vision Pro + dock lateral roxo + Top 10 + Hero + You might like) e 2. Spatial Cinema Pro (janelas duplas obsidian + Who's Watching + Trending lateral)",
          "3. ColorSplit 4-Colunas (Azul/Amarelo/Vermelho/Verde expansível com painel direito branco), 4. Horizonte Expedição (aurora Borealis + cartões translúcidos + telemetria) e 5. Lâminas Anime Slash (5 lâminas diagonais com personagens anime Nano Banana)",
          "6. Pastel Accordion 4-Colunas expansível, 7. Poster Magazine Stack (títulos gigantes em cartões coloridos no palco preto) e 8. Cinema Glow 3D (carrossel com brilho ambiente dinâmico e notas ★ 9.1)"},
         {"Troca instantânea de layout também direto no Catálogo com botão [-] ou pela galeria visual 3x3 em Design & Cores"},
         {"Arquivos alterados: romfs/layouts/ (7 artes Nano Banana + horizonte aurora, 246 KB), source/m3u.hpp (ui_layout 0..8), source/main.cpp (8 renderizadores completos + drawSlantedBlade + Galeria 3x3 de Layouts), updates.json, Makefile",
          "Todos os 9 layouts funcionam com seus filmes, séries, capas reais (PosterCache), Ranking, Favoritos, Joy-Con e tela de toque no Switch"}},
        {"4.2.0", "2026-12-07", "Novo Design Padrão: Neumórfico 3D (Argila Suave #E8ECF2 + Luz/Sombra Real + Todos os Elementos)",
         {"Novo design padrão do HajinTV: Neumórfico 3D (Neumorphic UI) com superfície porcelana fosca #E8ECF2, luz branca superior-esquerda e sombra cinza-azulada inferior-direita em todos os cartões, botões e menus",
          "Todos os 9 elementos neumórficos nativos em 60 FPS no Switch: Knob rotativo 3D com arco de pontos, Toggles OFF/ON côncavos, Slider horizontal 3D, botões Primary (#7FA8F8) e Secondary, ícones circulares, Barra Search côncava, Checkbox com check azul e Card Element",
          "Abertura Welcome, Barra Superior, Menu Oculto (X), Catálogo Vitrine 3D, Buscar e Pré-visualização ao Vivo em Design totalmente esculpidos em Neumorfismo 3D",
          "Galeria 4x3 simétrica com 12 temas completos (mantendo Matcha Aris ✿, Switch Branco, Preto OLED, Futurista 3D e Vidro Iridescente sempre disponíveis)"},
         {"Persistência atualizada em config.ini para 12 temas (0..11) com padrão Neumórfico 3D (#7FA8F8) em Restaurar Padrão"},
         {"Arquivos alterados: source/main.cpp (motor de iluminação dupla Neumórfica, drawNeuRaisedBox, drawNeuInsetBox, drawNeuKnob, drawNeuToggle, drawNeuSlider, drawNeuCheckbox, Galeria 4x3 12 temas), source/m3u.hpp (padrão #7FA8F8 + 0..11), updates.json, Makefile",
          "Renderização 100% nativa em SDL2 sem alocação por frame mantendo 60 FPS estáveis no Nintendo Switch"}},
        {"4.1.0", "2026-12-07", "Novo Tema Completo 'Matcha Aris ✿' — Personagem Anime, Sunburst, Stickers LOVELY/CUTE & Dock Kawaii",
         {"Novo 11o estilo completo 'Matcha Aris ✿' em Design -> Tema & Fundo: fundo animado com raios Sunburst pastel matcha/creme e a personagem anime completa embutida no .nro (romfs)",
          "Quadro interativo completo da personagem Aris com moldura verde-oliva, avatar circular + botao (+), dock lateral branco vertical de icones kawaii, barra sage 'Search...' + 3 barras, selos 'LOVELY' e 'CUTE', capsula vertical de 3 cores matcha, coracao, bolha de olho, faixa de olhos, 2 mini fotos sorrindo e assinatura 'Aris 06.'",
          "Tela de abertura (Welcome) e Menu oculto (X) transformados com o quadro completo da personagem Matcha Aris quando o tema estiver ativo",
          "Galeria de Temas em grade 4x3 com cartao duplo em destaque para 'Matcha Aris ✿' mostrando a personagem ao vivo"},
         {"Mantem Switch Branco (Letras Pretas) como tema padrao inicial; persiste theme_preset=10 corretamente em config.ini"},
         {"Arquivos alterados: romfs/themes/matcha_aris/ (6 artes anime otimizadas, 119 KB total), source/main.cpp (createMatchaSunburstTexture, loadMaskedTextureFFmpeg, renderArisCharacterBoard, Galeria 4x3), source/m3u.hpp (theme_preset 0..10), updates.json, Makefile",
          "Raios Sunburst pre-renderizados em textura GPU + mascaras circulares anti-serrilhadas garantindo 60 FPS constantes no Nintendo Switch"}},
        {"4.0.0", "2026-12-06", "Vitrine 3D com Zoom Lateral + Painel de Sinopse + Ranking + Temas do Catálogo",
         {"Nova Vitrine 3D no Catálogo: passe séries e filmes lateralmente com o pôster selecionado dando zoom para frente e os demais empilhados nas laterais",
          "Painel lateral direito animado exibindo descrição/sinopse, ano de lançamento, quantidade de temporadas, episódios, nota de ranking e botão [Y] Favoritar",
          "Catálogo separado em 12 temas prontos: Destaques, ★ Melhores, 2026, Séries, Filmes, Desenho, Terror, Comédia, Ação, Animes, Doramas e Novelas",
          "Sistema de Ranking integrado aos Favoritos + novo filtro '★ Melhores Séries' e chips rápidos na aba Buscar"},
         {"Sinopse, ano e nota real carregados automaticamente do TVMaze quando disponíveis, com resumo em Português para uso offline"},
         {"Arquivos alterados: source/m3u.hpp (10 flags de temas, extração de ano e baseRating), source/main.cpp (Vitrine 3D Coverflow, Painel Lateral de Detalhes, Ranking e Busca Melhores Séries)",
          "Compatível com Joy-Con (Setas/ZL/ZR/A/Y) e toque direto nos pôsteres laterais e abas de temas"}},
        {"3.10.0", "2026-12-06", "Capas Reais Automáticas em Séries, Filmes e Canais (M3U, TMDB & TVMaze)",
         {"Download e exibição automática das capas reais nos cartões de Séries, Filmes, Em Alta, Continue Assistindo, Favoritos, Tela da Série e logos dos Canais Ao Vivo",
          "Suporte completo a capas tvg-logo de listas M3U/M3U8, logos de canais-saimo (canais.txt) e capas TMDB w342 de filmes-saimo (destaques.txt)",
          "Busca automática de capas de séries via TVMaze (gratuito, sem chave API) quando a lista não trouxer imagem",
          "Cache inteligente em disco no cartão SD (sdmc:/switch/HajinTV/cache/posters/) + cache LRU em RAM (máx 48 texturas) sem travar os 60 FPS"},
         {"Prioriza títulos com capa oficial na fileira 'Em alta' do Catálogo ao carregar suas fontes"},
         {"Arquivos alterados: source/m3u.hpp (destaques.txt + SaimoSeriesRef::poster + cache dir), source/main.cpp (PosterCache assíncrono curl+FFmpeg + renderização nas abas)",
          "Decodificação assíncrona em thread separada via FFmpeg (JPG/PNG/WebP) limitada a 2 uploads/frame para fluidez total no Switch"}},
        {"3.9.0", "2026-12-06", "Novo Design Futurista 3D UI/UX + Menu Espacial 3D (Galeria 10 Temas)",
         {"Novo 10o tema 'Futurista 3D' com grade espacial em perspectiva 3D animada, brilho neon ciano/violeta e retículos HUD",
          "Menu oculto (X) transformado em pilha espacial 3D: item focado salta para frente com base 3D neon e holograma 3D giratório",
          "Cartões com extrusão 3D luminosa e vidro espacial escuro em todas as abas do aplicativo",
          "Galeria de Temas expandida para grade simétrica 5x2 com 10 estilos completos (mantendo Switch Branco como padrão inicial)",
          "Portal 3D com cristal holográfico rotativo na abertura Clean quando o tema Futurista 3D estiver ativo"},
         {"Preserva múltiplos temas escuros (Preto OLED e Futurista 3D) corretamente em applyThemePalette e config.ini"},
         {"Arquivos alterados: source/main.cpp (drawFuturistic3DBackdrop, drawFuturistic3DWireframe, Menu 3D espacial, Galeria 5x2), source/m3u.hpp (theme_preset 0..9)",
          "Projeção 3D real em tempo real a 60 FPS sem alocação extra de memória no Switch"}},
        {"3.8.2", "2026-12-06", "Botão Circular Lateral de Bloqueio (Cadeado) no Player Clean",
         {"Botão de bloquear tela movido da barra inferior para um botão circular redondo flutuante com cadeado na lateral esquerda do player",
          "Barra inferior do Player Clean reorganizada com 6 botões simétricos e mais espaço (Episódios, Próximo, Som, Tela, Favorito e Voltar)",
          "Ao bloquear a tela, apenas o botão circular lateral com cadeado luminoso aparece para desbloquear sem poluir o vídeo"},
         {"Evita toques acidentais no bloqueio perto da barra de progresso durante a reprodução"},
         {"Arquivos alterados: source/main.cpp (renderPlayer, handleTouch com hitbox circular lateral 64,360), updates.json, Makefile"}},
        {"3.8.1", "2026-12-06", "Publicação Completa em Releases (GitHub) + Diagnóstico de Alterações no Switch",
         {"Notas de Release completas e automáticas no GitHub Releases com novidades, correções, diagnóstico técnico e SHA-256",
          "Nova seção 'Diagnóstico do que alterou' exibida no Menu de Atualização obrigatório e na aba 'O que tem de novo' no Switch",
          "Sincronização automática entre GitHub Releases, updates.json e a notificação de atualização dentro do aplicativo"},
         {"Corrigido texto genérico nas páginas de GitHub Releases anteriores (v3.4.0 a v3.8.0 agora com changelog detalhado)",
          "Garantido selo 'Latest' automático no GitHub Releases a cada nova versão lançada"},
         {"Arquivos alterados: .github/workflows/build.yml, updates.json, source/m3u.hpp, source/main.cpp, tests/stress_test.cpp",
          "Novo campo 'diagnostico' em ReleaseNoteEntry + painel dedicado no modal OTA e na aba Novidades"}},
        {"3.8.0", "2026-12-06", "Novo Estilo Vidro Iridescente 3D (Galeria 3x3) + Saudação Inteligente",
         {"Novo 9o estilo exclusivo 'Vidro Iridescente' inspirado em glassmorfismo espacial com orbes holográficos animados (violeta, rosa, ciano e pêssego)",
          "Superfícies em vidro fosco translúcido com brilho especular branco e sombras lavanda suaves em todas as abas",
          "Galeria de Temas evoluída para grade 3x3 (9 estilos completos, mantendo Switch Branco como padrão inicial)",
          "Pílula de saudação inteligente no Catálogo com horário real do Switch ('Bom dia / Boa tarde / Boa noite, <Usuário>')"},
         {"Preserva o brilho do fundo iridescente sem sobreposição opaca na barra superior e nas abas Avaliar/Buscar",
          "Compatibilidade total com config.ini anterior e todos os perfis de tela Switch V1, Lite, V2 e OLED"},
         {"Alterado: source/main.cpp (drawIridescentGlassBackdrop, drawIridescentLiquidOrb, Galeria 3x3) e source/m3u.hpp (theme_preset 0..8)",
          "Zero impacto de RAM: orbes 3D e vidro fosco renderizados proceduralmente em 60 FPS via SDL2"}},
        {"3.7.0", "2026-12-06", "Abertura Welcome Personalizada com Nome do Switch + 10 Estilos Anime",
         {"Leitura automática do nome de usuário do perfil do Nintendo Switch na abertura ('Bem-vindo' / 'Welcome')",
          "Fonte estilizada estilo sticker/bolha anime com borda branca espessa, contorno colorido e brilho",
          "10 estilos selecionáveis de abertura (Switch Branco Clean + 9 banners anime exclusivos embutidos no app)",
          "Nova seção 'Abertura (Welcome)' na aba Design com grade visual 5x2 e botão [Y] Testar Abertura"},
         {"Decodificação nativa via FFmpeg + ROMFS com liberação imediata de memória após a tela de abertura",
          "Fallback automático seguro caso o console esteja sem perfil pré-selecionado"},
         {"Adicionado: romfs/welcome/welcome_1..9.jpg (~640 KB total) + ROMFS ativado no Makefile",
          "Alterado: source/main.cpp (libnx account, loadImageTextureFFmpeg, drawStickerText, seção Abertura)"}},
        {"3.6.0", "2026-12-06", "6 Novos Estilos de Design Inspirados no Pinterest (Galeria 8 Temas)",
         {"Galeria visual 4x2 na aba Design -> Tema & Fundo com 8 estilos prontos (inicia sempre no Switch Branco)",
          "6 novos temas exclusivos: Neo-Apple, Vidro Aurora, Bento Pop, Creme & Pink, Sakura Rosa e Nuvem Azul",
          "Cada estilo aplica paleta própria, cor de destaque e brilho suave mantendo compatibilidade com a Roda de Cores"},
         {"Compatibilidade retroativa de config.ini mantendo Tema Branco (Letras Pretas) como padrão inicial",
          "Transição suave Day <-> Night ao alternar entre qualquer um dos 8 estilos de design"},
         {"Alterado: source/main.cpp (THEME_PRESETS + grade de temas) e source/m3u.hpp (chave theme_preset em config.ini)"}},
        {"3.5.0", "2026-12-06", "Design Nano Banana + Pinterest otimizado para Switch V1, Lite, V2 e OLED",
         {"Perfis dedicados de tela na aba Design: Auto, Switch Lite (5.5\" alto contraste), V1/V2 e OLED (Preto Puro #000000)",
          "Barra superior com pílulas flutuantes brancas (HAJIN TV e FPS/Hora/Wi-Fi/Bateria) e sombras macias",
          "Cards de categoria em degradê vibrante, pontos de carrossel estilo KAMUI e partículas ambientais",
          "Transição suave Day <-> Night ao alternar entre Tema Branco e Versão Preto (OLED)"},
         {"Escala bilinear nítida (SDL_HINT_RENDER_SCALE_QUALITY) garantindo nitidez no Modo Portátil e Dock 1080p",
          "Detecção em tempo real do modo Portátil vs TV (Dock) exibida na aba Design"},
         {"Alterado: source/main.cpp (drawSoftCardShadow, fillGradientRoundedRect, drawFloatingParticles, displayProfile 0..3)"}},
        {"3.4.0", "2026-12-06", "Auto-Update Obrigatório, Procurar Atualização e Novidades",
         {"Sistema de atualização automática obrigatória ao abrir o app (janela estilo Switch com Fechar ou Atualizar)",
          "Download OTA real do HajinTV.nro com barra de progresso, velocidade (KB/s), tamanho e ETA",
          "Nova aba 'Atualizar' para procurar novas versões manualmente a qualquer momento",
          "Nova aba 'Novidades' (O que tem de novo) listando o histórico completo de updates lançados"},
         {"Verificação de integridade do cabeçalho NRO0 antes de substituir o aplicativo no SD",
          "Fallback offline seguro: se o console estiver sem internet, o app abre normalmente"},
         {"Adicionado: updates.json + job publish-release no GitHub Actions + cliente OTA com libcurl em source/m3u.hpp e source/main.cpp"}},
        {"3.3.0", "2026-12-06", "Tema Branco Padrão (Letras Pretas) e Aba Design Switch",
         {"Aplicativo inicia no Tema Branco limpo com Letras Pretas, cantos arredondados e efeitos ativos",
          "Nova aba 'Design' no layout de Configurações do Nintendo Switch",
          "Controle de Cantos (Suave, Arredondado, Ultra Redondo), Efeitos e Brilho de Foco em tempo real"},
         {"Melhor contraste de textos e ícones no Tema Branco e na Versão Preto (OLED)",
          "Persistência completa das preferências de design em config.ini"},
         {"Alterado: source/main.cpp (nova aba Design Switch com pré-visualização ao vivo) e source/m3u.hpp"}},
        {"3.2.0", "2026-12-06", "Interface 100% Arredondada",
         {"Todos os painéis, cartões, pôsteres, listas, episódios, modais, barras de progresso e scrollbars arredondados",
          "Menu lateral (X) convertido em painel flutuante arredondado estilo Nintendo Switch"},
         {"Eliminadas bordas quadradas restantes em Favoritos, Eventos, Histórico, Config e Player Clean"},
         {"Alterado: source/main.cpp (substituição de strokeRect por fillRoundedRect / strokeRoundedRect)"}},
        {"3.1.0", "2026-12-06", "Visual Claro por Padrão + Versão Preto OLED",
         {"Tela de abertura (Splash Intro) adaptada automaticamente ao tema Claro ou Preto",
          "Alternância rápida Claro / Preto com [Y], D-Pad ou toque mantendo a Roda de Cores"},
         {"Corrigido contraste do mini player de preview no Modo Claro"},
         {"Alterado: source/main.cpp e source/m3u.hpp (lightTheme = true por padrão)"}},
        {"3.0.0", "2026-12-06", "Design Nintendo Switch OS Clean + Menu Oculto Animado",
         {"Barra superior minimalista com 5 ícones circulares, FPS:60, relógio, Wi-Fi e bateria real",
          "Menu oculto lateral (X) com animação suave, borda ciano pulsante e cartão flutuante",
          "Barra inferior com botões circulares nativos do Nintendo Switch"},
         {"Navegação unificada por Joy-Con e toque em todas as telas"},
         {"Alterado: source/main.cpp (barra superior estilo Switch OS + menu lateral deslizante animado)"}}
    };
}

struct CurlFileDownloadCtx {
    FILE* fp = nullptr;
    UpdateDownloadProgress* progress = nullptr;
    const std::atomic<bool>* cancelFlag = nullptr;
    std::chrono::steady_clock::time_point startTime;
};

inline size_t curlWriteFileCb(void* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* ctx = static_cast<CurlFileDownloadCtx*>(userdata);
    if (!ctx || !ctx->fp) return 0;
    if (ctx->cancelFlag && ctx->cancelFlag->load()) return 0;
    return std::fwrite(ptr, size, nmemb, ctx->fp);
}

inline int curlDownloadProgressCb(void* clientp,
                                  curl_off_t dltotal, curl_off_t dlnow,
                                  curl_off_t /*ultotal*/, curl_off_t /*ulnow*/) {
    auto* ctx = static_cast<CurlFileDownloadCtx*>(clientp);
    if (!ctx) return 0;
    if (ctx->cancelFlag && ctx->cancelFlag->load()) return 1;
    if (ctx->progress) {
        ctx->progress->downloadedBytes.store(static_cast<int64_t>(dlnow));
        ctx->progress->totalBytes.store(static_cast<int64_t>(dltotal));
        double elapsed = std::chrono::duration<double>(
                             std::chrono::steady_clock::now() - ctx->startTime)
                             .count();
        if (elapsed > 0.15 && dlnow > 0) {
            double bps = static_cast<double>(dlnow) / elapsed;
            ctx->progress->speedBps.store(bps);
            if (dltotal > dlnow && bps > 1.0) {
                int eta = static_cast<int>((static_cast<double>(dltotal - dlnow)) / bps);
                ctx->progress->etaSeconds.store(std::clamp(eta, 0, 35999));
            } else {
                ctx->progress->etaSeconds.store(0);
            }
        }
    }
    return 0;
}

inline bool downloadFileWithProgress(const std::string& url,
                                     const std::string& destPath,
                                     const std::string& userAgent,
                                     UpdateDownloadProgress& progress,
                                     const std::atomic<bool>* cancelFlag,
                                     std::string& errorOut) {
    ensureDirectories();
    progress.downloadedBytes.store(0);
    progress.totalBytes.store(0);
    progress.speedBps.store(0.0);
    progress.etaSeconds.store(-1);

    FILE* fp = std::fopen(destPath.c_str(), "wb");
    if (!fp) {
        errorOut = "Não foi possível criar arquivo temporário no cartão SD.";
        return false;
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
        std::fclose(fp);
        std::remove(destPath.c_str());
        errorOut = "Falha ao inicializar libcurl.";
        return false;
    }

    CurlFileDownloadCtx ctx;
    ctx.fp = fp;
    ctx.progress = &progress;
    ctx.cancelFlag = cancelFlag;
    ctx.startTime = std::chrono::steady_clock::now();

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteFileCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1024L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 25L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT,
                     userAgent.empty() ? DEFAULT_USER_AGENT : userAgent.c_str());
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curlDownloadProgressCb);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);

    CURLcode res = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_easy_cleanup(curl);
    std::fclose(fp);

    if (cancelFlag && cancelFlag->load()) {
        std::remove(destPath.c_str());
        errorOut = "Download cancelado.";
        return false;
    }
    if (res != CURLE_OK) {
        std::remove(destPath.c_str());
        errorOut = std::string("Erro de rede: ") + curl_easy_strerror(res);
        return false;
    }
    if (httpCode >= 400 || httpCode == 0) {
        std::remove(destPath.c_str());
        errorOut = "Servidor retornou HTTP " + std::to_string(httpCode);
        return false;
    }
    return true;
}

inline bool verifyNroBinaryFile(const std::string& path, std::string& errorOut) {
    FILE* fp = std::fopen(path.c_str(), "rb");
    if (!fp) {
        errorOut = "Arquivo baixado não encontrado.";
        return false;
    }
    std::fseek(fp, 0, SEEK_END);
    long sz = std::ftell(fp);
    if (sz < 65536L) {
        std::fclose(fp);
        errorOut = "Arquivo de atualização incompleto ou corrompido.";
        return false;
    }
    unsigned char hdr[24] = {};
    std::fseek(fp, 0, SEEK_SET);
    size_t got = std::fread(hdr, 1, sizeof(hdr), fp);
    std::fclose(fp);
    if (got < 20 || hdr[16] != 'N' || hdr[17] != 'R' || hdr[18] != 'O' || hdr[19] != '0') {
        errorOut = "Assinatura NRO0 inválida no arquivo baixado.";
        return false;
    }
    return true;
}

inline bool copyFileBinary(const std::string& srcPath, const std::string& dstPath) {
    FILE* in = std::fopen(srcPath.c_str(), "rb");
    if (!in) return false;
    FILE* out = std::fopen(dstPath.c_str(), "wb");
    if (!out) {
        std::fclose(in);
        return false;
    }
    std::vector<unsigned char> buf(65536);
    bool ok = true;
    while (true) {
        size_t n = std::fread(buf.data(), 1, buf.size(), in);
        if (n > 0) {
            if (std::fwrite(buf.data(), 1, n, out) != n) {
                ok = false;
                break;
            }
        }
        if (n < buf.size()) {
            if (std::ferror(in)) ok = false;
            break;
        }
    }
    if (std::fflush(out) != 0) ok = false;
    std::fclose(out);
    std::fclose(in);
    return ok;
}

inline bool installDownloadedNro(const std::string& tmpPath,
                                 const std::string& targetPath,
                                 std::string& errorOut) {
    if (!verifyNroBinaryFile(tmpPath, errorOut)) {
        std::remove(tmpPath.c_str());
        return false;
    }
    // 1. Atomic backup + rename (fastest path once RomFS lock is released)
    std::string backupPath = targetPath + ".bak";
    std::remove(backupPath.c_str());
    bool hadExisting = (std::rename(targetPath.c_str(), backupPath.c_str()) == 0);
    if (std::rename(tmpPath.c_str(), targetPath.c_str()) == 0) {
        if (hadExisting) std::remove(backupPath.c_str());
        return true;
    }
    // 2. Fallback: explicit remove + rename (for Switch FAT32/exFAT edge cases)
    if (!hadExisting) {
        std::remove(targetPath.c_str());
        if (std::rename(tmpPath.c_str(), targetPath.c_str()) == 0) {
            return true;
        }
    }
    // 3. Final fallback: direct binary stream copy over targetPath
    if (copyFileBinary(tmpPath, targetPath)) {
        std::remove(tmpPath.c_str());
        if (hadExisting) std::remove(backupPath.c_str());
        return true;
    }
    int lastErr = errno;
    if (hadExisting) std::rename(backupPath.c_str(), targetPath.c_str());
    std::remove(tmpPath.c_str());
    errorOut = std::string("Não foi possível substituir ") + targetPath +
               " (" + (lastErr != 0 ? std::strerror(lastErr) : "arquivo bloqueado") + ").";
    return false;
}

// ============================================================================
// Community Accounts, Series Comments, Partial ||Spoiler||, Profanity Filter &
// Exclusive Admin Moderation System (v4.4.0)
// ============================================================================

struct UserAccount {
    std::string username;
    std::string passwordHash;
    std::string email;
    bool isAdmin = false;
    std::string tag;          // Admin-assigned badge (e.g. "VIP ★", "Verificado ✓", "Apoiador")
    std::string warningMsg;   // Admin warning banner shown to user
    bool commentBanned = false; // Permanent comment ban (can still watch everything!)
    int64_t muteUntilUnix = 0;  // Timed suspension (X days blocked from comments, still watches!)
    int64_t createdAt = 0;
};

struct CommentSegment {
    std::string text;
    bool isSpoiler = false;
};

struct SeriesComment {
    int64_t id = 0;
    std::string seriesKey;
    std::string author;
    std::string text;          // Supports partial ||spoiler|| spans!
    std::string tag;           // Admin tag ("Fixado 📌", "Destaque ★", "Spoiler", "Verificado")
    bool wholeSpoiler = false; // True if entire comment is blurred as spoiler
    int spoilerReports = 0;
    int abuseReports = 0;
    std::string reportReason;
    bool flaggedProfanity = false;
    std::string flaggedWord;
    bool pendingReview = false; // Held in Admin Verification Queue!
    int64_t createdAt = 0;
};

inline std::string hashAccountPassword(const std::string& raw) {
    uint64_t h = 14695981039346656037ULL;
    const std::string salted = "HajinTV::v4::" + raw + "::SwitchSalt";
    for (unsigned char c : salted) {
        h ^= static_cast<uint64_t>(c);
        h *= 1099511628211ULL;
    }
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(h));
    return std::string(buf);
}

inline std::vector<CommentSegment> parseSpoilerSegments(const std::string& raw) {
    std::vector<CommentSegment> out;
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t open = raw.find("||", pos);
        if (open == std::string::npos) {
            if (pos < raw.size()) out.push_back({raw.substr(pos), false});
            break;
        }
        if (open > pos) out.push_back({raw.substr(pos, open - pos), false});
        size_t close = raw.find("||", open + 2);
        if (close == std::string::npos) {
            out.push_back({raw.substr(open), false});
            break;
        }
        if (close > open + 2) {
            out.push_back({raw.substr(open + 2, close - (open + 2)), true});
        }
        pos = close + 2;
    }
    if (out.empty() && !raw.empty()) out.push_back({raw, false});
    return out;
}

inline bool commentHasPartialSpoiler(const std::string& raw) {
    size_t open = raw.find("||");
    if (open == std::string::npos) return false;
    size_t close = raw.find("||", open + 2);
    return (close != std::string::npos && close > open + 2);
}

inline bool detectProfanity(const std::string& rawText, std::string& matchedOut) {
    matchedOut.clear();
    std::string norm = normalizeSearch(rawText);
    // Replace basic leetspeak & collapse repeated chars into clean tokens
    std::string cleaned;
    cleaned.reserve(norm.size() + 2);
    cleaned.push_back(' ');
    char prev = 0;
    int rep = 0;
    for (char c : norm) {
        if (c == '0') c = 'o';
        else if (c == '1') c = 'i';
        else if (c == '3') c = 'e';
        else if (c == '4' || c == '@') c = 'a';
        else if (c == '5' || c == '$') c = 's';
        if ((c >= 'a' && c <= 'z')) {
            if (c == prev) {
                if (++rep >= 2) continue;
            } else {
                prev = c;
                rep = 0;
            }
            cleaned.push_back(c);
        } else {
            prev = 0;
            rep = 0;
            if (cleaned.back() != ' ') cleaned.push_back(' ');
        }
    }
    if (cleaned.back() != ' ') cleaned.push_back(' ');

    static const char* const kBadWords[] = {
        "porra", "caralho", "krl", "merda", "bosta", "puta", "putaria", "fdp",
        "filhodaputa", "vsf", "vtnc", "arrombado", "arrombada", "babaca", "otario",
        "otaria", "idiota", "imbecil", "desgraca", "desgracado", "foda", "fodase",
        "foder", "fudido", "fudida", "cuzao", "cuzona", "buceta", "xoxota", "piroca",
        "pau no cu", "vai tomar no cu", "vai se foder", "viado", "corno", "vadia",
        "vagabunda", "vagabundo", "lixo humano", "retardado", "escrot", "fuck",
        "shit", "bitch", "asshole", "bastard", "dick", "motherfucker", "stfu"
    };
    for (const char* w : kBadWords) {
        std::string needle = std::string(" ") + w + " ";
        if (cleaned.find(needle) != std::string::npos) {
            matchedOut = w;
            return true;
        }
    }
    return false;
}

inline bool isUserBlockedFromComments(const UserAccount& u, int64_t nowUnix, int& daysLeftOut) {
    daysLeftOut = 0;
    if (u.isAdmin) return false;
    if (u.commentBanned) return true;
    if (u.muteUntilUnix > nowUnix) {
        int64_t rem = u.muteUntilUnix - nowUnix;
        daysLeftOut = static_cast<int>((rem + 86399) / 86400);
        if (daysLeftOut < 1) daysLeftOut = 1;
        return true;
    }
    return false;
}

inline std::vector<UserAccount> loadUserAccounts() {
    std::vector<UserAccount> out;
    std::ifstream f(USERS_FILE);
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty()) continue;
        std::vector<std::string> cols;
        size_t start = 0;
        while (true) {
            size_t tab = line.find('\t', start);
            if (tab == std::string::npos) { cols.push_back(line.substr(start)); break; }
            cols.push_back(line.substr(start, tab - start));
            start = tab + 1;
        }
        if (cols.size() < 2) continue;
        UserAccount u;
        u.username      = cols[0];
        u.passwordHash  = cols[1];
        if (cols.size() > 2) u.email         = cols[2];
        if (cols.size() > 3) u.isAdmin       = (cols[3] == "1");
        if (cols.size() > 4) u.tag           = cols[4];
        if (cols.size() > 5) u.warningMsg    = cols[5];
        if (cols.size() > 6) u.commentBanned = (cols[6] == "1");
        if (cols.size() > 7) u.muteUntilUnix = std::atoll(cols[7].c_str());
        if (cols.size() > 8) u.createdAt     = std::atoll(cols[8].c_str());
        if (!u.username.empty()) out.push_back(std::move(u));
    }
    bool hasAdmin = false;
    for (const auto& u : out) {
        if (u.isAdmin || toLowerAscii(u.username) == DEFAULT_ADMIN_USER) { hasAdmin = true; break; }
    }
    if (!hasAdmin) {
        UserAccount adm;
        adm.username = DEFAULT_ADMIN_USER;
        adm.passwordHash = hashAccountPassword(DEFAULT_ADMIN_PASS);
        adm.email = "admin@hajintv.local";
        adm.isAdmin = true;
        adm.tag = "ADMIN 🛡";
        adm.createdAt = static_cast<int64_t>(std::time(nullptr));
        out.insert(out.begin(), std::move(adm));
    }
    return out;
}

inline bool saveUserAccounts(const std::vector<UserAccount>& users) {
    ensureDirectories();
    std::ofstream f(USERS_FILE, std::ios::trunc);
    if (!f) return false;
    for (const auto& u : users) {
        f << sanitizeTsvField(u.username) << '\t'
          << sanitizeTsvField(u.passwordHash) << '\t'
          << sanitizeTsvField(u.email) << '\t'
          << (u.isAdmin ? "1" : "0") << '\t'
          << sanitizeTsvField(u.tag) << '\t'
          << sanitizeTsvField(u.warningMsg) << '\t'
          << (u.commentBanned ? "1" : "0") << '\t'
          << u.muteUntilUnix << '\t'
          << u.createdAt << '\n';
    }
    return true;
}

inline std::vector<SeriesComment> loadSeriesComments() {
    std::vector<SeriesComment> out;
    std::ifstream f(COMMENTS_FILE);
    std::string line;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty()) continue;
        std::vector<std::string> cols;
        size_t start = 0;
        while (true) {
            size_t tab = line.find('\t', start);
            if (tab == std::string::npos) { cols.push_back(line.substr(start)); break; }
            cols.push_back(line.substr(start, tab - start));
            start = tab + 1;
        }
        if (cols.size() < 4) continue;
        SeriesComment c;
        c.id        = std::atoll(cols[0].c_str());
        c.seriesKey = cols[1];
        c.author    = cols[2];
        c.text      = cols[3];
        if (cols.size() > 4)  c.tag              = cols[4];
        if (cols.size() > 5)  c.wholeSpoiler     = (cols[5] == "1");
        if (cols.size() > 6)  c.spoilerReports   = std::atoi(cols[6].c_str());
        if (cols.size() > 7)  c.abuseReports     = std::atoi(cols[7].c_str());
        if (cols.size() > 8)  c.reportReason     = cols[8];
        if (cols.size() > 9)  c.flaggedProfanity = (cols[9] == "1");
        if (cols.size() > 10) c.flaggedWord      = cols[10];
        if (cols.size() > 11) c.pendingReview    = (cols[11] == "1");
        if (cols.size() > 12) c.createdAt        = std::atoll(cols[12].c_str());
        out.push_back(std::move(c));
    }
    return out;
}

inline bool saveSeriesComments(const std::vector<SeriesComment>& comments) {
    ensureDirectories();
    std::ofstream f(COMMENTS_FILE, std::ios::trunc);
    if (!f) return false;
    for (const auto& c : comments) {
        f << c.id << '\t'
          << sanitizeTsvField(c.seriesKey) << '\t'
          << sanitizeTsvField(c.author) << '\t'
          << sanitizeTsvField(c.text) << '\t'
          << sanitizeTsvField(c.tag) << '\t'
          << (c.wholeSpoiler ? "1" : "0") << '\t'
          << c.spoilerReports << '\t'
          << c.abuseReports << '\t'
          << sanitizeTsvField(c.reportReason) << '\t'
          << (c.flaggedProfanity ? "1" : "0") << '\t'
          << sanitizeTsvField(c.flaggedWord) << '\t'
          << (c.pendingReview ? "1" : "0") << '\t'
          << c.createdAt << '\n';
    }
    return true;
}

} // namespace hajin
