#include "m3u.hpp"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <string>
#include <unordered_set>
#include <vector>

static void testZeroAllocSearch() {
    std::string q = hajin::normalizeSearch("Ação");
    assert(q == "acao");

    assert(hajin::scoreSearchMatchNoAlloc("Ação", q) == 100);
    assert(hajin::scoreSearchMatchNoAlloc("Ação Total 2026", q) == 60);
    assert(hajin::scoreSearchMatchNoAlloc("Filme de Ação", q) == 38);
    assert(hajin::scoreSearchMatchNoAlloc("Reação Química", q) == 20);
    assert(hajin::scoreSearchMatchNoAlloc("Comédia Romântica", q) == 0);

    // Very long title (> 256 bytes) fallback path
    std::string longTitle(320, 'x');
    longTitle += " São Paulo";
    assert(hajin::scoreSearchMatchNoAlloc(longTitle, "sao paulo") == 38);

    // Special category bitmask
    assert((hajin::computeSpecialCatFlags("Animes Dublados") & hajin::CAT_FLAG_ANIME) != 0);
    assert((hajin::computeSpecialCatFlags("Doramas Coreanos") & hajin::CAT_FLAG_DORAMA) != 0);
    assert((hajin::computeSpecialCatFlags("Novelas Brasileiras") & hajin::CAT_FLAG_NOVELA) != 0);
    assert((hajin::computeSpecialCatFlags("Kids & Família") & hajin::CAT_FLAG_KIDS) != 0);
    assert(hajin::computeSpecialCatFlags("Esportes") == 0);

    std::cout << "[PASS] testZeroAllocSearch\n";
}

static void testM3UParser() {
    const std::string sampleM3U =
        "#EXTM3U\n"
        "#EXTINF:-1 tvg-id=\"sportynet\" group-title=\"Esportes\",SportyNet HD\n"
        "#EXTVLCOPT:http-user-agent=CustomUA/1.0\n"
        "#EXTVLCOPT:http-referrer=https://example.com/\n"
        "https://stream.example.com/live/sporty.m3u8\n"
        "#EXTINF:-1 group-title=\"Animes\",One Piece S01E05\n"
        "https://cdn.example.com/vod/op05.mp4|User-Agent=PipeUA&Referer=https://ref.test/\n"
        "#EXTINF:-1 group-title=\"Filmes\",Matrix Reloaded (2003)\n"
        "https://cdn.example.com/movies/matrix.mp4\n";

    std::unordered_set<std::string> favs = {"https://cdn.example.com/movies/matrix.mp4"};
    auto chs = hajin::parseM3UContent(sampleM3U, favs);
    assert(chs.size() == 3);

    assert(chs[0].category == hajin::MediaCategory::Live);
    assert(chs[0].userAgent == "CustomUA/1.0");
    assert(chs[0].referer == "https://example.com/");

    assert(chs[1].category == hajin::MediaCategory::Series);
    assert(chs[1].season == 1 && chs[1].episode == 5);
    assert(chs[1].userAgent == "PipeUA");
    assert(chs[1].referer == "https://ref.test/");
    assert((chs[1].specialCatFlags & hajin::CAT_FLAG_ANIME) != 0);

    assert(chs[2].category == hajin::MediaCategory::Movies);
    assert(chs[2].isFavorite);

    std::cout << "[PASS] testM3UParser\n";
}

static void testEpgAndEventsStress() {
    int64_t nowTs = static_cast<int64_t>(std::time(nullptr));

    // Build 350 channels and 21,000 EPG entries (60 per channel)
    std::vector<hajin::Channel> channels;
    channels.reserve(350);
    std::string json = "{\"v\":1,\"gerado\":" + std::to_string(nowTs) + ",\"g\":{";

    for (int c = 0; c < 350; ++c) {
        hajin::Channel ch;
        ch.title = (c == 0) ? "SportyNet" : ((c == 1) ? "SportyNet +1" : ("ESPN " + std::to_string(c)));
        ch.group = "Esportes";
        ch.category = hajin::MediaCategory::Live;
        ch.url = "https://stream.example.com/ch" + std::to_string(c) + ".m3u8";
        channels.push_back(std::move(ch));

        std::string slug = hajin::slugifyChannelName(channels.back().title);
        if (c > 0) json += ",";
        json += "\"" + slug + "\":[";
        for (int p = 0; p < 60; ++p) {
            int64_t st = nowTs - 3600 + static_cast<int64_t>(p) * 1800;
            int64_t en = st + 1800;
            if (p > 0) json += ",";
            std::string title;
            if (c <= 1 && p == 2) {
                title = "Cruz Azul x Toluca - Campeonato Mexicano";
            } else if (c == 2 && p == 2) {
                title = "Portland Trail Blazers x Memphis Grizzlies - NBA";
            } else if (p == 5) {
                title = "Time A" + std::to_string(c) + " x Time B" + std::to_string(c) + " - Liga " + std::to_string(c);
            } else {
                title = "Programa \\u00c9pico " + std::to_string(p);
            }
            json += "[" + std::to_string(st) + "," + std::to_string(en) + ",\"" + title +
                    "\",\"Sinopse longa que deve ser ignorada para economizar memoria no Nintendo Switch!\"]";
        }
        json += "]";
    }
    json += "}}";

    std::unordered_map<std::string, std::vector<hajin::EpgProgram>> epgBySlug;
    auto t0 = std::chrono::steady_clock::now();
    hajin::parseSaimoEpgJson(json, epgBySlug);
    auto t1 = std::chrono::steady_clock::now();
    auto parseMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    assert(epgBySlug.size() == 350);
    const auto* spEpg = hajin::findChannelEpg("SportyNet", epgBySlug);
    assert(spEpg != nullptr && !spEpg->empty());
    // Verify unused descriptions were NOT stored (RAM optimization)
    assert((*spEpg)[0].desc.empty());

    // Benchmark 100,000 binary-search EPG lookups
    auto b0 = std::chrono::steady_clock::now();
    int hits = 0;
    for (int i = 0; i < 100000; ++i) {
        const auto* cur = hajin::findCurrentEpgProgramBinary(*spEpg, nowTs + 60);
        if (cur && cur->title.find("Cruz Azul") != std::string::npos) ++hits;
    }
    auto b1 = std::chrono::steady_clock::now();
    auto epgLookupMs = std::chrono::duration_cast<std::chrono::milliseconds>(b1 - b0).count();
    assert(hits == 100000);
    assert(epgLookupMs < 200);

    // Verify sports event extraction + mirror deduplication (+1 channel deduplicated!)
    auto events = hajin::extractSportEvents(channels, epgBySlug);
    int cruzCount = 0;
    bool foundNba = false;
    for (const auto& ev : events) {
        if (ev.teamA == "Cruz Azul" && ev.teamB == "Toluca") ++cruzCount;
        if (ev.teamA == "Portland Trail Blazers" && ev.teamB == "Memphis Grizzlies") foundNba = true;
    }
    assert(cruzCount == 1);
    assert(foundNba);

    // Fuzz malformed/truncated JSON (must never hang or read out of bounds!)
    std::unordered_map<std::string, std::vector<hajin::EpgProgram>> badEpg;
    hajin::parseSaimoEpgJson("{\"g\":{\"a\":[[123,456,\"unterminated", badEpg);
    hajin::parseSaimoEpgJson("{\"g\":{{{]]][[[", badEpg);
    hajin::parseSaimoEpgJson("", badEpg);

    std::cout << "[PASS] testEpgAndEventsStress (parse 21k EPG: " << parseMs
              << " ms, 100k binary lookups: " << epgLookupMs << " ms, events: " << events.size() << ")\n";
}

static void testFiftyThousandTitleSearchStress() {
    std::vector<hajin::Channel> movies;
    movies.reserve(35000);
    for (int i = 0; i < 35000; ++i) {
        hajin::Channel ch;
        if (i == 12345) ch.title = "Matrix Reloaded";
        else if (i == 22222) ch.title = "Ação Explosiva em São Paulo";
        else ch.title = "Filme Catalogo Numero " + std::to_string(i);
        ch.group = (i % 5 == 0) ? "Animes" : "Filmes";
        ch.specialCatFlags = hajin::computeSpecialCatFlags(ch.group);
        ch.category = hajin::MediaCategory::Movies;
        ch.url = "https://vod.example.com/m/" + std::to_string(i) + ".mp4";
        movies.push_back(std::move(ch));
    }

    std::vector<hajin::SaimoSeriesRef> series;
    series.reserve(15000);
    for (int i = 0; i < 15000; ++i) {
        hajin::SaimoSeriesRef ref;
        if (i == 7777) ref.name = "Sweetpea";
        else if (i == 8888) ref.name = "One Piece";
        else ref.name = "Serie Original " + std::to_string(i);
        ref.group = (i % 4 == 0) ? "Doramas" : "Séries";
        series.push_back(std::move(ref));
    }

    auto runQuery = [&](const std::string& rawQ) -> int {
        std::string nq = hajin::normalizeSearch(rawQ);
        int found = 0;
        for (const auto& m : movies) {
            if (hajin::scoreSearchMatchNoAlloc(m.title, nq) > 0) ++found;
        }
        for (const auto& s : series) {
            if (hajin::scoreSearchMatchNoAlloc(s.name, nq) > 0) ++found;
        }
        return found;
    };

    auto t0 = std::chrono::steady_clock::now();
    int r1 = runQuery("Matrix");
    int r2 = runQuery("Ação Explosiva");
    int r3 = runQuery("Sweetpea");
    int r4 = runQuery("One Piece");
    int r5 = runQuery("zzzz-inexistente");
    auto t1 = std::chrono::steady_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();

    assert(r1 == 1);
    assert(r2 == 1);
    assert(r3 == 1);
    assert(r4 == 1);
    assert(r5 == 0);
    assert(ms < 500); // 5 full 50k scans = 250,000 items under ASan+UBSan!

    std::cout << "[PASS] testFiftyThousandTitleSearchStress (5 x 50k title scans under ASan: " << ms << " ms)\n";
}

static void testCancelFlagImmediateAbort() {
    std::atomic<bool> cancel{true};
    std::string out, err;
    bool ok = hajin::fetchUrlToString("https://canais-saimo.pages.dev/canais.txt",
                                      hajin::DEFAULT_USER_AGENT, "", out, err, &cancel);
    assert(!ok);
    assert(err == "Cancelado.");
    std::cout << "[PASS] testCancelFlagImmediateAbort\n";
}

static void testFeedbackPersistenceAndJson() {
    const std::string tmpPath = "/tmp/hajintv_feedback_test.tsv";
    std::vector<hajin::FeedbackEntry> list;

    // Clamping + TSV sanitization (tabs/newlines stripped cleanly)
    hajin::addFeedbackEntry(list, 99, "tip", "Player", "Muito bom!\tDica:\nAdicionar legendas \"SRT\"", false, tmpPath);
    hajin::addFeedbackEntry(list, 0, "bug", "Ao Vivo", "Canal travou no canal 10", false, tmpPath);
    hajin::addFeedbackEntry(list, 5, "good", "Geral", "Excelente app para Switch!", false, tmpPath);

    assert(list.size() == 3);
    assert(list[0].rating == 5);
    assert(list[1].rating == 1); // clamped from 0 -> 1
    assert(list[2].rating == 5); // clamped from 99 -> 5

    // Reload from disk and verify roundtrip integrity
    auto reloaded = hajin::loadFeedbackEntries(tmpPath);
    assert(reloaded.size() == 3);
    assert(reloaded[0].kind == "good" && reloaded[0].rating == 5);
    assert(reloaded[1].kind == "bug" && reloaded[1].area == "Ao Vivo");
    assert(reloaded[2].kind == "tip" && reloaded[2].message.find('\t') == std::string::npos);

    // Verify JSON escaping for webhook payloads
    std::string payload = hajin::formatFeedbackWebhookJson(reloaded[2]);
    assert(payload.find("\\\"SRT\\\"") != std::string::npos);
    assert(payload.find("\"rating\":5") != std::string::npos);

    std::remove(tmpPath.c_str());
    std::cout << "[PASS] testFeedbackPersistenceAndJson\n";
}

static void testDesignConfigDefaults() {
    hajin::AppConfig def;
    assert(def.lightTheme == true);
    assert(def.themePreset == 0);
    assert(def.cornerStyle == 1);
    assert(def.effectsMode == 3);
    assert(def.focusStyle == 0);
    assert(def.displayProfile == 0);
    assert(def.splashStyle == 0);
    assert(def.accentR == 127 && def.accentG == 168 && def.accentB == 248);
    assert(def.language == "pt-BR");
    assert(def.showFps == true);
    assert(def.showMem == false);
    assert(def.showMenuHintCard == true);
    assert(def.liveAnimeEnabled == true);
    assert(def.catalogSortMode == 0);
    std::cout << "[PASS] testDesignConfigDefaults\n";
}

static void testAutoUpdateManifestAndNroVerify() {
    assert(hajin::compareSemVer("3.4.0", "3.3.0") > 0);
    assert(hajin::compareSemVer("3.10.0", "3.9.0") > 0);
    assert(hajin::compareSemVer("v3.4.0", "3.4.0") == 0);
    assert(hajin::compareSemVer("2.9.9", "3.0.0") < 0);

    // Parse the real repository updates.json manifest
    std::string raw, err;
    assert(hajin::readLocalFileToString("updates.json", raw, err));
    hajin::UpdateManifest mf;
    assert(hajin::parseUpdateManifestJson(raw, mf));
    assert(mf.latestVersion == hajin::APP_CURRENT_VERSION);
    assert(mf.required == true);
    assert(mf.downloadUrl.find("HajinTV.nro") != std::string::npos);
    assert(mf.releases.size() >= 7);
    assert(!mf.releases[0].novidades.empty());
    assert(!mf.releases[0].correcoes.empty());
    assert(!mf.releases[0].diagnostico.empty());

    // Verify NRO0 magic validation & atomic install swap
    std::string tmpNro = "/tmp/hajin_test_update.nro.tmp";
    std::string dstNro = "/tmp/hajin_test_target.nro";
    std::remove(tmpNro.c_str());
    std::remove(dstNro.c_str());

    // Reject invalid/corrupt file
    {
        std::ofstream bad(tmpNro, std::ios::binary);
        std::string junk(70000, 'X');
        bad.write(junk.data(), static_cast<std::streamsize>(junk.size()));
    }
    assert(!hajin::verifyNroBinaryFile(tmpNro, err));

    // Accept valid NRO0 header at offset 0x10 and install atomically
    {
        std::ofstream good(tmpNro, std::ios::binary);
        std::vector<unsigned char> buf(70000, 0);
        buf[16] = 'N'; buf[17] = 'R'; buf[18] = 'O'; buf[19] = '0';
        good.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    }
    assert(hajin::verifyNroBinaryFile(tmpNro, err));
    assert(hajin::installDownloadedNro(tmpNro, dstNro, err));
    assert(hajin::verifyNroBinaryFile(dstNro, err));
    std::remove(tmpNro.c_str());
    std::remove(dstNro.c_str());

    std::cout << "[PASS] testAutoUpdateManifestAndNroVerify\n";
}

static void testLiveSaimoEndpointsSmoke() {
    std::string raw, err;
    if (hajin::fetchUrlToString("https://canais-saimo.pages.dev/canais.txt",
                                hajin::DEFAULT_USER_AGENT, "", raw, err)) {
        std::unordered_set<std::string> favs;
        auto chs = hajin::parseSaimoChannelsTxt(raw, favs);
        assert(!chs.empty());
        std::cout << "[PASS] Live canais.txt parsed: " << chs.size() << " channels\n";

        std::string epgRaw;
        if (hajin::fetchUrlToString("https://canais-saimo.pages.dev/epg.json",
                                    hajin::DEFAULT_USER_AGENT, "", epgRaw, err)) {
            std::unordered_map<std::string, std::vector<hajin::EpgProgram>> epg;
            hajin::parseSaimoEpgJson(epgRaw, epg);
            auto evs = hajin::extractSportEvents(chs, epg);
            assert(!epg.empty());
            std::cout << "[PASS] Live epg.json parsed: " << epg.size()
                      << " channels in EPG, " << evs.size() << " sport events extracted\n";
        }
    } else {
        std::cout << "[SKIP] Live Saimo smoke test unavailable (" << err << ")\n";
    }
}

static void testCommunityAndModeration() {
    auto segs = hajin::parseSpoilerSegments("Adorei a série, mas ||o vilão era o irmão|| no final!");
    assert(segs.size() == 3);
    assert(!segs[0].isSpoiler && segs[1].isSpoiler && !segs[2].isSpoiler);
    assert(segs[1].text == "o vilão era o irmão");
    assert(hajin::commentHasPartialSpoiler("Teste ||segredo|| fim"));
    assert(!hajin::commentHasPartialSpoiler("Sem spoiler nenhum"));

    std::string bad;
    assert(hajin::detectProfanity("Isso foi uma porra de final!", bad));
    assert(bad == "porra");
    assert(hajin::detectProfanity("Que episodio f0d4 demais", bad));
    assert(!hajin::detectProfanity("Amei demais essa temporada, nota 10!", bad));

    hajin::UserAccount u;
    u.username = "Player1";
    u.passwordHash = hajin::hashAccountPassword("1234");
    assert(!u.passwordHash.empty() && u.passwordHash != "1234");
    int daysLeft = 0;
    assert(!hajin::isUserBlockedFromComments(u, 1000000, daysLeft));
    u.muteUntilUnix = 1000000 + 3 * 86400;
    assert(hajin::isUserBlockedFromComments(u, 1000000, daysLeft));
    assert(daysLeft == 3);
    u.muteUntilUnix = 0;
    u.commentBanned = true;
    assert(hajin::isUserBlockedFromComments(u, 1000000, daysLeft));
    std::cout << "[PASS] testCommunityAndModeration\n";
}

int main() {
    curl_global_init(CURL_GLOBAL_DEFAULT);

    testZeroAllocSearch();
    testM3UParser();
    testEpgAndEventsStress();
    testFiftyThousandTitleSearchStress();
    testCancelFlagImmediateAbort();
    testFeedbackPersistenceAndJson();
    testDesignConfigDefaults();
    testAutoUpdateManifestAndNroVerify();
    testCommunityAndModeration();
    testLiveSaimoEndpointsSmoke();

    curl_global_cleanup();
    std::cout << "\nALL HAJINTV STRESS & SANITIZER TESTS PASSED!\n";
    return 0;
}
