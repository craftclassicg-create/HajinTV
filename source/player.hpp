#pragma once

#include <SDL2/SDL.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/channel_layout.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/time.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace hajin {

enum class PlayerState {
    Idle,
    Opening,
    Playing,
    Paused,
    Ended,
    Error
};

enum class AspectMode {
    Fit = 0,     // Keep original aspect ratio (letterbox/pillarbox)
    Fill = 1,    // Stretch to full viewport
    Force16x9 = 2
};

struct StreamInfo {
    std::string title;
    std::string group;
    std::string url;
    std::string userAgent;
    std::string referer;
    std::string videoCodec;
    std::string audioCodec;
    std::string errorMessage;
    int width = 0;
    int height = 0;
    double durationSec = 0.0;
    double positionSec = 0.0;
    double recapStartSec = -1.0;
    double recapEndSec = -1.0;
    double introStartSec = -1.0;
    double introEndSec = -1.0;
    bool hasVideo = false;
    bool hasAudio = false;
    bool isLive = true;
    bool seekable = false;
};

class MediaPlayer {
public:
    MediaPlayer() = default;

    ~MediaPlayer() {
        shutdown();
    }

    MediaPlayer(const MediaPlayer&) = delete;
    MediaPlayer& operator=(const MediaPlayer&) = delete;

    // Must be called once on the main thread after SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO).
    bool init() {
        avformat_network_init();
        av_log_set_level(AV_LOG_QUIET);

        SDL_AudioSpec want{};
        want.freq = 48000;
        want.format = AUDIO_S16SYS;
        want.channels = 2;
        want.samples = 2048;
        want.callback = nullptr; // Using SDL_QueueAudio

        SDL_AudioSpec have{};
        audioDev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (audioDev_ != 0) {
            audioSampleRate_ = have.freq;
            audioChannels_ = have.channels;
            SDL_PauseAudioDevice(audioDev_, 0);
        }
        return true;
    }

    // Must be called on the main thread before SDL_Quit().
    void shutdown() {
        stop();
        destroyTexture();
        if (audioDev_ != 0) {
            SDL_CloseAudioDevice(audioDev_);
            audioDev_ = 0;
        }
        avformat_network_deinit();
    }

    void open(const std::string& url,
              const std::string& userAgent,
              const std::string& referer,
              const std::string& title,
              const std::string& group,
              bool isLiveHint,
              bool isSeriesHint = false,
              double startPositionSec = 0.0,
              const std::vector<std::string>& fallbackUrls = {}) {
        stop();

        {
            std::lock_guard<std::mutex> lock(infoMutex_);
            info_ = StreamInfo{};
            info_.title = title;
            info_.group = group;
            info_.url = url;
            info_.userAgent = userAgent;
            info_.referer = referer;
            info_.isLive = isLiveHint;
        }

        {
            std::lock_guard<std::mutex> lock(videoMutex_);
            frameWidth_ = 0;
            frameHeight_ = 0;
            frameDirty_ = false;
            hasFrame_ = false;
        }

        stopRequested_.store(false);
        paused_.store(false);
        seekRequested_.store(false);
        seekIsAbsolute_.store(false);
        seekDeltaSec_.store(0.0);
        state_.store(PlayerState::Opening);

        if (audioDev_ != 0) {
            std::lock_guard<std::mutex> lock(audioMutex_);
            SDL_ClearQueuedAudio(audioDev_);
            SDL_PauseAudioDevice(audioDev_, 0);
        }

        workerThread_ = std::thread(&MediaPlayer::workerLoop, this, url, fallbackUrls, userAgent, referer,
                                    isLiveHint, isSeriesHint, startPositionSec);
    }

    void stop() {
        stopRequested_.store(true);
        if (workerThread_.joinable()) {
            workerThread_.join();
        }
        if (audioDev_ != 0) {
            std::lock_guard<std::mutex> lock(audioMutex_);
            SDL_ClearQueuedAudio(audioDev_);
        }
        paused_.store(false);
        state_.store(PlayerState::Idle);
    }

    // Call on the main SDL thread after stop() when leaving playback to reclaim ~6+ MB RAM/VRAM!
    void releaseBuffers() {
        destroyTexture();
        std::lock_guard<std::mutex> lock(videoMutex_);
        std::vector<uint8_t>().swap(yPlane_);
        std::vector<uint8_t>().swap(uPlane_);
        std::vector<uint8_t>().swap(vPlane_);
        frameWidth_ = 0;
        frameHeight_ = 0;
        hasFrame_ = false;
        frameDirty_ = false;
    }

    void togglePause() {
        PlayerState st = state_.load();
        if (st != PlayerState::Playing && st != PlayerState::Paused) return;
        bool nowPaused = !paused_.load();
        paused_.store(nowPaused);
        state_.store(nowPaused ? PlayerState::Paused : PlayerState::Playing);
        if (audioDev_ != 0) {
            std::lock_guard<std::mutex> lock(audioMutex_);
            SDL_PauseAudioDevice(audioDev_, nowPaused ? 1 : 0);
        }
    }

    void seekRelative(double deltaSeconds) {
        PlayerState st = state_.load();
        if (st != PlayerState::Playing && st != PlayerState::Paused) return;
        {
            std::lock_guard<std::mutex> lock(infoMutex_);
            if (!info_.seekable) return;
        }
        seekIsAbsolute_.store(false);
        seekDeltaSec_.store(deltaSeconds);
        seekRequested_.store(true);
    }

    void seekTo(double targetSeconds) {
        PlayerState st = state_.load();
        if (st != PlayerState::Playing && st != PlayerState::Paused) return;
        {
            std::lock_guard<std::mutex> lock(infoMutex_);
            if (!info_.seekable) return;
        }
        seekIsAbsolute_.store(true);
        seekDeltaSec_.store(targetSeconds);
        seekRequested_.store(true);
    }

    void adjustVolume(int deltaPercent) {
        int v = volumePercent_.load() + deltaPercent;
        if (v < 0) v = 0;
        if (v > 100) v = 100;
        volumePercent_.store(v);
        if (v > 0) muted_.store(false);
    }

    void toggleMute() {
        muted_.store(!muted_.load());
    }

    int volumePercent() const { return volumePercent_.load(); }
    bool isMuted() const { return muted_.load(); }
    PlayerState state() const { return state_.load(); }

    StreamInfo getInfo() const {
        std::lock_guard<std::mutex> lock(infoMutex_);
        return info_;
    }

    // Must be called on the main SDL render thread.
    // Returns true if a video frame was rendered.
    bool render(SDL_Renderer* renderer, const SDL_Rect& viewport, AspectMode aspectMode) {
        int w = 0;
        int h = 0;
        bool needUpload = false;
        bool validFrame = false;

        {
            std::lock_guard<std::mutex> lock(videoMutex_);
            validFrame = hasFrame_ && frameWidth_ > 0 && frameHeight_ > 0;
            if (validFrame) {
                w = frameWidth_;
                h = frameHeight_;
                if (frameDirty_) {
                    needUpload = true;
                    // Ensure texture matches current frame dimensions
                    if (!texture_ || texWidth_ != w || texHeight_ != h) {
                        if (texture_) {
                            SDL_DestroyTexture(texture_);
                            texture_ = nullptr;
                        }
                        texture_ = SDL_CreateTexture(
                            renderer,
                            SDL_PIXELFORMAT_IYUV,
                            SDL_TEXTUREACCESS_STREAMING,
                            w,
                            h);
                        texWidth_ = w;
                        texHeight_ = h;
                    }
                    if (texture_) {
                        SDL_UpdateYUVTexture(
                            texture_,
                            nullptr,
                            yPlane_.data(), w,
                            uPlane_.data(), w / 2,
                            vPlane_.data(), w / 2);
                    }
                    frameDirty_ = false;
                }
            }
        }

        (void)needUpload;
        if (!validFrame || !texture_) return false;

        SDL_Rect dst = computeDestRect(viewport, w, h, aspectMode);
        SDL_RenderCopy(renderer, texture_, nullptr, &dst);
        return true;
    }

    void destroyTexture() {
        if (texture_) {
            SDL_DestroyTexture(texture_);
            texture_ = nullptr;
            texWidth_ = 0;
            texHeight_ = 0;
        }
    }

private:
    static int interruptCallback(void* opaque) {
        auto* self = static_cast<MediaPlayer*>(opaque);
        return (self && self->stopRequested_.load()) ? 1 : 0;
    }

    static bool isHttpStream(const std::string& url) {
        if (url.size() < 7) return false;
        auto matchPrefix = [&](const char* p) {
            size_t len = std::strlen(p);
            if (url.size() < len) return false;
            for (size_t i = 0; i < len; ++i) {
                char a = url[i];
                if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
                if (a != p[i]) return false;
            }
            return true;
        };
        return matchPrefix("http://") || matchPrefix("https://");
    }

    static SDL_Rect computeDestRect(const SDL_Rect& vp, int vidW, int vidH, AspectMode mode) {
        if (vidW <= 0 || vidH <= 0 || mode == AspectMode::Fill) {
            return vp;
        }
        double targetAspect = (mode == AspectMode::Force16x9)
                                  ? (16.0 / 9.0)
                                  : (static_cast<double>(vidW) / static_cast<double>(vidH));
        double vpAspect = static_cast<double>(vp.w) / static_cast<double>(vp.h);

        SDL_Rect dst = vp;
        if (targetAspect > vpAspect) {
            dst.w = vp.w;
            dst.h = static_cast<int>(std::round(vp.w / targetAspect));
            dst.x = vp.x;
            dst.y = vp.y + (vp.h - dst.h) / 2;
        } else {
            dst.h = vp.h;
            dst.w = static_cast<int>(std::round(vp.h * targetAspect));
            dst.x = vp.x + (vp.w - dst.w) / 2;
            dst.y = vp.y;
        }
        return dst;
    }

    void setError(const std::string& msg) {
        {
            std::lock_guard<std::mutex> lock(infoMutex_);
            info_.errorMessage = msg;
        }
        if (!stopRequested_.load()) {
            state_.store(PlayerState::Error);
        }
    }

    double currentAudioClock(double lastAudioPts) const {
        if (audioDev_ == 0 || audioSampleRate_ <= 0 || audioChannels_ <= 0) {
            return lastAudioPts;
        }
        Uint32 queuedBytes = SDL_GetQueuedAudioSize(audioDev_);
        double bytesPerSec = static_cast<double>(audioSampleRate_ * audioChannels_ * 2);
        double bufferedSec = static_cast<double>(queuedBytes) / bytesPerSec;
        return lastAudioPts - bufferedSec;
    }

    void storeYuvFrame(const AVFrame* yuvFrame, int w, int h) {
        if (!yuvFrame || !yuvFrame->data[0] || !yuvFrame->data[1] || !yuvFrame->data[2]) return;
        if (w < 2 || h < 2) return;

        std::lock_guard<std::mutex> lock(videoMutex_);
        size_t ySize = static_cast<size_t>(w) * static_cast<size_t>(h);
        int uvW = w / 2;
        int uvH = h / 2;
        size_t uvSize = static_cast<size_t>(uvW) * static_cast<size_t>(uvH);

        if (yPlane_.size() != ySize) yPlane_.resize(ySize);
        if (uPlane_.size() != uvSize) uPlane_.resize(uvSize);
        if (vPlane_.size() != uvSize) vPlane_.resize(uvSize);

        // Guard against unusual/negative linesize to prevent out-of-bounds reads
        ptrdiff_t yStride = static_cast<ptrdiff_t>(yuvFrame->linesize[0]);
        ptrdiff_t uStride = static_cast<ptrdiff_t>(yuvFrame->linesize[1]);
        ptrdiff_t vStride = static_cast<ptrdiff_t>(yuvFrame->linesize[2]);
        size_t yCopy = static_cast<size_t>(std::min<int>(w, std::abs(yuvFrame->linesize[0])));
        size_t uCopy = static_cast<size_t>(std::min<int>(uvW, std::abs(yuvFrame->linesize[1])));
        size_t vCopy = static_cast<size_t>(std::min<int>(uvW, std::abs(yuvFrame->linesize[2])));

        for (int row = 0; row < h; ++row) {
            std::memcpy(yPlane_.data() + static_cast<size_t>(row) * static_cast<size_t>(w),
                        yuvFrame->data[0] + static_cast<ptrdiff_t>(row) * yStride,
                        yCopy);
        }
        for (int row = 0; row < uvH; ++row) {
            std::memcpy(uPlane_.data() + static_cast<size_t>(row) * static_cast<size_t>(uvW),
                        yuvFrame->data[1] + static_cast<ptrdiff_t>(row) * uStride,
                        uCopy);
            std::memcpy(vPlane_.data() + static_cast<size_t>(row) * static_cast<size_t>(uvW),
                        yuvFrame->data[2] + static_cast<ptrdiff_t>(row) * vStride,
                        vCopy);
        }

        frameWidth_ = w;
        frameHeight_ = h;
        hasFrame_ = true;
        frameDirty_ = true;
    }

    static std::string toLowerCopy(const char* s) {
        std::string out;
        if (!s) return out;
        while (*s) {
            char c = *s++;
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            out.push_back(c);
        }
        return out;
    }

    static void detectSkipMarkers(AVFormatContext* fmtCtx,
                                  double durationSec,
                                  bool seekable,
                                  bool isSeriesHint,
                                  double& recapStart,
                                  double& recapEnd,
                                  double& introStart,
                                  double& introEnd) {
        recapStart = recapEnd = -1.0;
        introStart = introEnd = -1.0;
        if (!seekable || durationSec < 90.0) return;

        // 1. Prefer real embedded MKV/MP4 chapters when present
        if (fmtCtx && fmtCtx->nb_chapters > 0) {
            for (unsigned int i = 0; i < fmtCtx->nb_chapters; ++i) {
                AVChapter* ch = fmtCtx->chapters[i];
                if (!ch) continue;
                AVDictionaryEntry* titleTag = av_dict_get(ch->metadata, "title", nullptr, 0);
                if (!titleTag || !titleTag->value) continue;

                std::string t = toLowerCopy(titleTag->value);
                double st = static_cast<double>(ch->start) * av_q2d(ch->time_base);
                double en = static_cast<double>(ch->end) * av_q2d(ch->time_base);
                if (en <= st + 3.0) continue;

                bool isRecap = (t.find("recap") != std::string::npos ||
                                t.find("resumo") != std::string::npos ||
                                t.find("previously") != std::string::npos ||
                                t.find("anteriormente") != std::string::npos);
                bool isIntro = (t.find("intro") != std::string::npos ||
                                t.find("opening") != std::string::npos ||
                                t.find("abertura") != std::string::npos ||
                                t.find("vinheta") != std::string::npos ||
                                t == "op" || t.find("op ") == 0);

                if (isRecap && recapStart < 0.0 && st < 300.0) {
                    recapStart = st;
                    recapEnd = en;
                } else if (isIntro && introStart < 0.0 && st < 600.0) {
                    introStart = st;
                    introEnd = en;
                }
            }
        }

        // 2. Smart fallback windows for streaming VOD without embedded chapters
        if (isSeriesHint && durationSec >= 300.0) {
            if (recapStart < 0.0) {
                recapStart = 4.0;
                recapEnd = 48.0;
            }
            if (introStart < 0.0) {
                introStart = (recapEnd > 0.0) ? recapEnd : 48.0;
                introEnd = introStart + 85.0;
                if (introEnd > durationSec * 0.35) introEnd = durationSec * 0.35;
            }
        } else if (!isSeriesHint && durationSec >= 1200.0) {
            if (introStart < 0.0) {
                introStart = 8.0;
                introEnd = 120.0;
            }
        }
    }

    void workerLoop(std::string primaryUrl,
                    std::vector<std::string> fallbackUrls,
                    std::string userAgent,
                    std::string referer,
                    bool isLiveHint,
                    bool isSeriesHint,
                    double startPositionSec) {
        std::vector<std::string> candidateUrls;
        candidateUrls.push_back(primaryUrl);
        for (const auto& fb : fallbackUrls) {
            if (!fb.empty() && fb != primaryUrl) {
                candidateUrls.push_back(fb);
            }
        }

        AVFormatContext* fmtCtx = nullptr;
        int lastErr = 0;
        std::string activeUrl;

        for (const auto& candidate : candidateUrls) {
            if (stopRequested_.load()) return;

            AVFormatContext* tryCtx = avformat_alloc_context();
            if (!tryCtx) {
                setError("Falha ao alocar contexto FFmpeg.");
                return;
            }
            tryCtx->interrupt_callback.callback = &MediaPlayer::interruptCallback;
            tryCtx->interrupt_callback.opaque = this;

            AVDictionary* opts = nullptr;
            av_dict_set(&opts, "analyzeduration", "2000000", 0);
            av_dict_set(&opts, "probesize", "1572864", 0);
            if (isLiveHint) {
                av_dict_set(&opts, "fflags", "nobuffer", 0);
                av_dict_set(&opts, "max_delay", "500000", 0);
            }

            if (isHttpStream(candidate)) {
                if (!userAgent.empty()) {
                    av_dict_set(&opts, "user_agent", userAgent.c_str(), 0);
                }
                if (!referer.empty()) {
                    av_dict_set(&opts, "referer", referer.c_str(), 0);
                }
                av_dict_set(&opts, "reconnect", "1", 0);
                av_dict_set(&opts, "reconnect_streamed", "1", 0);
                av_dict_set(&opts, "reconnect_delay_max", "4", 0);
                av_dict_set(&opts, "rw_timeout", "8000000", 0);
                av_dict_set(&opts, "timeout", "8000000", 0);
            }

            int ret = avformat_open_input(&tryCtx, candidate.c_str(), nullptr, &opts);
            av_dict_free(&opts);

            if (ret >= 0) {
                if (stopRequested_.load()) {
                    avformat_close_input(&tryCtx);
                    return;
                }
                if (avformat_find_stream_info(tryCtx, nullptr) >= 0) {
                    fmtCtx = tryCtx;
                    activeUrl = candidate;
                    break;
                }
                avformat_close_input(&tryCtx);
                lastErr = AVERROR_INVALIDDATA;
            } else {
                avformat_free_context(tryCtx);
                lastErr = ret;
            }
        }

        if (!fmtCtx) {
            if (!stopRequested_.load()) {
                char errBuf[128] = {};
                av_strerror(lastErr, errBuf, sizeof(errBuf));
                setError(std::string("Nao foi possivel abrir o stream: ") + errBuf);
            }
            return;
        }

        {
            std::lock_guard<std::mutex> lock(infoMutex_);
            info_.url = activeUrl;
        }

        int videoIdx = av_find_best_stream(fmtCtx, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        int audioIdx = av_find_best_stream(fmtCtx, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);

        if (videoIdx < 0 && audioIdx < 0) {
            setError("Stream sem faixas de video ou audio suportadas.");
            avformat_close_input(&fmtCtx);
            return;
        }

        AVCodecContext* videoCtx = nullptr;
        AVCodecContext* audioCtx = nullptr;
        SwsContext* swsCtx = nullptr;
        SwrContext* swrCtx = nullptr;
        int swsSrcW = 0, swsSrcH = 0, swsDstW = 0, swsDstH = 0;
        AVPixelFormat swsSrcFmt = AV_PIX_FMT_NONE;

        std::string vCodecName;
        std::string aCodecName;

        // Open video decoder
        if (videoIdx >= 0) {
            AVStream* vs = fmtCtx->streams[videoIdx];
            const AVCodec* vCodec = avcodec_find_decoder(vs->codecpar->codec_id);
            if (vCodec) {
                videoCtx = avcodec_alloc_context3(vCodec);
                if (videoCtx && avcodec_parameters_to_context(videoCtx, vs->codecpar) >= 0) {
                    videoCtx->thread_count = 3;
                    videoCtx->flags2 |= AV_CODEC_FLAG2_FAST;
                    if (avcodec_open2(videoCtx, vCodec, nullptr) >= 0) {
                        vCodecName = vCodec->name ? vCodec->name : "";
                    } else {
                        avcodec_free_context(&videoCtx);
                        videoIdx = -1;
                    }
                } else {
                    avcodec_free_context(&videoCtx);
                    videoIdx = -1;
                }
            } else {
                videoIdx = -1;
            }
        }

        // Open audio decoder
        if (audioIdx >= 0 && audioDev_ != 0) {
            AVStream* as = fmtCtx->streams[audioIdx];
            const AVCodec* aCodec = avcodec_find_decoder(as->codecpar->codec_id);
            if (aCodec) {
                audioCtx = avcodec_alloc_context3(aCodec);
                if (audioCtx && avcodec_parameters_to_context(audioCtx, as->codecpar) >= 0) {
                    if (avcodec_open2(audioCtx, aCodec, nullptr) >= 0) {
                        aCodecName = aCodec->name ? aCodec->name : "";

#if LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 28, 100)
                        AVChannelLayout outLayout{};
                        av_channel_layout_default(&outLayout, 2);
                        AVChannelLayout inLayout{};
                        if (audioCtx->ch_layout.nb_channels > 0) {
                            av_channel_layout_copy(&inLayout, &audioCtx->ch_layout);
                        } else {
                            av_channel_layout_default(&inLayout, 2);
                        }
                        if (swr_alloc_set_opts2(
                                &swrCtx,
                                &outLayout,
                                AV_SAMPLE_FMT_S16,
                                audioSampleRate_,
                                &inLayout,
                                audioCtx->sample_fmt,
                                audioCtx->sample_rate > 0 ? audioCtx->sample_rate : 48000,
                                0,
                                nullptr) < 0 ||
                            !swrCtx || swr_init(swrCtx) < 0) {
                            swr_free(&swrCtx);
                            avcodec_free_context(&audioCtx);
                            audioIdx = -1;
                        }
                        av_channel_layout_uninit(&inLayout);
                        av_channel_layout_uninit(&outLayout);
#else
                        int64_t inChLayout = audioCtx->channel_layout
                                                 ? static_cast<int64_t>(audioCtx->channel_layout)
                                                 : av_get_default_channel_layout(
                                                       audioCtx->channels > 0 ? audioCtx->channels : 2);
                        swrCtx = swr_alloc_set_opts(
                            nullptr,
                            AV_CH_LAYOUT_STEREO,
                            AV_SAMPLE_FMT_S16,
                            audioSampleRate_,
                            inChLayout,
                            audioCtx->sample_fmt,
                            audioCtx->sample_rate > 0 ? audioCtx->sample_rate : 48000,
                            0,
                            nullptr);
                        if (!swrCtx || swr_init(swrCtx) < 0) {
                            swr_free(&swrCtx);
                            avcodec_free_context(&audioCtx);
                            audioIdx = -1;
                        }
#endif
                    } else {
                        avcodec_free_context(&audioCtx);
                        audioIdx = -1;
                    }
                } else {
                    avcodec_free_context(&audioCtx);
                    audioIdx = -1;
                }
            } else {
                audioIdx = -1;
            }
        }

        if (videoIdx < 0 && audioIdx < 0) {
            setError("Falha ao inicializar decodificadores de video/audio.");
            avformat_close_input(&fmtCtx);
            return;
        }

        double durationSec = (fmtCtx->duration != AV_NOPTS_VALUE && fmtCtx->duration > 0)
                                 ? static_cast<double>(fmtCtx->duration) / static_cast<double>(AV_TIME_BASE)
                                 : 0.0;
        bool seekable = (!isLiveHint) && (durationSec > 1.0) && (fmtCtx->pb && (fmtCtx->pb->seekable & AVIO_SEEKABLE_NORMAL));

        double recapStart = -1.0, recapEnd = -1.0;
        double introStart = -1.0, introEnd = -1.0;
        detectSkipMarkers(fmtCtx, durationSec, seekable, isSeriesHint,
                          recapStart, recapEnd, introStart, introEnd);

        {
            std::lock_guard<std::mutex> lock(infoMutex_);
            info_.hasVideo = (videoIdx >= 0);
            info_.hasAudio = (audioIdx >= 0);
            info_.videoCodec = vCodecName;
            info_.audioCodec = aCodecName;
            info_.width = videoCtx ? videoCtx->width : 0;
            info_.height = videoCtx ? videoCtx->height : 0;
            info_.durationSec = durationSec;
            info_.recapStartSec = recapStart;
            info_.recapEndSec = recapEnd;
            info_.introStartSec = introStart;
            info_.introEndSec = introEnd;
            info_.seekable = seekable;
            info_.isLive = isLiveHint || (durationSec <= 0.0);
        }

        state_.store(PlayerState::Playing);

        AVPacket* pkt = av_packet_alloc();
        AVFrame* frame = av_frame_alloc();
        AVFrame* yuvFrame = av_frame_alloc();
        if (!pkt || !frame || !yuvFrame) {
            av_frame_free(&yuvFrame);
            av_frame_free(&frame);
            av_packet_free(&pkt);
            sws_freeContext(swsCtx);
            swr_free(&swrCtx);
            avcodec_free_context(&videoCtx);
            avcodec_free_context(&audioCtx);
            avformat_close_input(&fmtCtx);
            setError("Memoria insuficiente ao alocar buffers de video.");
            return;
        }
        std::vector<uint8_t> yuvBuf;
        std::vector<int16_t> pcmBuf;

        AVRational videoTb = (videoIdx >= 0) ? fmtCtx->streams[videoIdx]->time_base : AVRational{1, 1000};
        AVRational audioTb = (audioIdx >= 0) ? fmtCtx->streams[audioIdx]->time_base : AVRational{1, 1000};

        double lastAudioPts = 0.0;
        bool hasAudioClock = false;
        double wallAnchorMediaPts = 0.0;
        int64_t wallAnchorUs = av_gettime_relative();
        bool hasWallAnchor = false;
        bool sentFirstFrame = false;
        double currentPosSec = 0.0;

        auto updatePositionInfo = [&](double pos) {
            if (pos < 0.0) pos = 0.0;
            currentPosSec = pos;
            std::lock_guard<std::mutex> lock(infoMutex_);
            info_.positionSec = pos;
        };

        // Auto-resume from saved watch history position for seekable VOD streams
        if (seekable && startPositionSec > 5.0 &&
            (durationSec <= 0.0 || startPositionSec < durationSec - 8.0)) {
            int64_t targetTs = static_cast<int64_t>(startPositionSec * static_cast<double>(AV_TIME_BASE));
            if (av_seek_frame(fmtCtx, -1, targetTs, AVSEEK_FLAG_BACKWARD) >= 0) {
                if (videoCtx) avcodec_flush_buffers(videoCtx);
                if (audioCtx) avcodec_flush_buffers(audioCtx);
                updatePositionInfo(startPositionSec);
            }
        }

        while (!stopRequested_.load()) {
            // Handle pause
            if (paused_.load()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
                wallAnchorUs = av_gettime_relative();
                wallAnchorMediaPts = currentPosSec;
                continue;
            }

            // Handle seek request on VOD streams (relative or absolute)
            if (seekRequested_.exchange(false) && seekable) {
                bool isAbs = seekIsAbsolute_.load();
                double val = seekDeltaSec_.load();
                double targetSec = isAbs ? val : (currentPosSec + val);
                if (targetSec < 0.0) targetSec = 0.0;
                if (durationSec > 0.0 && targetSec > durationSec - 1.0) {
                    targetSec = std::max(0.0, durationSec - 1.0);
                }
                int64_t targetTs = static_cast<int64_t>(targetSec * static_cast<double>(AV_TIME_BASE));
                int flags = (targetSec < currentPosSec) ? AVSEEK_FLAG_BACKWARD : 0;
                if (av_seek_frame(fmtCtx, -1, targetTs, flags) >= 0) {
                    if (videoCtx) avcodec_flush_buffers(videoCtx);
                    if (audioCtx) avcodec_flush_buffers(audioCtx);
                    if (audioDev_ != 0) {
                        std::lock_guard<std::mutex> lock(audioMutex_);
                        SDL_ClearQueuedAudio(audioDev_);
                    }
                    hasAudioClock = false;
                    hasWallAnchor = false;
                    updatePositionInfo(targetSec);
                }
            }

            // Throttle reading if audio queue already has too much buffered (prevents unbounded RAM growth!)
            if (audioDev_ != 0 && audioIdx >= 0) {
                double maxSec = (videoIdx < 0) ? 1.2 : 2.5;
                Uint32 maxBytes = static_cast<Uint32>(audioSampleRate_ * audioChannels_ * 2 * maxSec);
                if (SDL_GetQueuedAudioSize(audioDev_) > maxBytes) {
                    if (videoIdx < 0) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(15));
                        continue;
                    } else {
                        // Trim stale queued audio if an IPTV stream bursts way ahead of video
                        std::lock_guard<std::mutex> lock(audioMutex_);
                        SDL_ClearQueuedAudio(audioDev_);
                    }
                }
            }

            int readRet = av_read_frame(fmtCtx, pkt);
            if (readRet < 0) {
                if (stopRequested_.load()) break;
                if (readRet == AVERROR_EOF) {
                    // Wait briefly for queued audio to drain
                    while (!stopRequested_.load() && audioDev_ != 0 && SDL_GetQueuedAudioSize(audioDev_) > 0) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    }
                    if (!stopRequested_.load()) {
                        state_.store(PlayerState::Ended);
                    }
                    break;
                }
                if (readRet == AVERROR(EAGAIN)) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                    continue;
                }
                char errBuf[128] = {};
                av_strerror(readRet, errBuf, sizeof(errBuf));
                setError(std::string("Conexao interrompida: ") + errBuf);
                break;
            }

            // Decode Audio
            if (pkt->stream_index == audioIdx && audioCtx && swrCtx) {
                if (avcodec_send_packet(audioCtx, pkt) >= 0) {
                    while (!stopRequested_.load() && avcodec_receive_frame(audioCtx, frame) == 0) {
                        int64_t delay = swr_get_delay(swrCtx, audioCtx->sample_rate > 0 ? audioCtx->sample_rate : 48000);
                        int outSamples = static_cast<int>(av_rescale_rnd(
                            delay + frame->nb_samples,
                            audioSampleRate_,
                            audioCtx->sample_rate > 0 ? audioCtx->sample_rate : 48000,
                            AV_ROUND_UP));

                        if (outSamples > 0) {
                            size_t needed = static_cast<size_t>(outSamples) * static_cast<size_t>(audioChannels_);
                            if (pcmBuf.size() < needed) pcmBuf.resize(needed);

                            uint8_t* outPtr[1] = {reinterpret_cast<uint8_t*>(pcmBuf.data())};
                            int converted = swr_convert(
                                swrCtx,
                                outPtr,
                                outSamples,
                                const_cast<const uint8_t**>(frame->extended_data),
                                frame->nb_samples);

                            if (converted > 0) {
                                int totalSamples = converted * audioChannels_;
                                bool muted = muted_.load();
                                int vol = volumePercent_.load();
                                if (muted || vol == 0) {
                                    std::memset(pcmBuf.data(), 0, static_cast<size_t>(totalSamples) * sizeof(int16_t));
                                } else if (vol < 100) {
                                    for (int i = 0; i < totalSamples; ++i) {
                                        pcmBuf[i] = static_cast<int16_t>((static_cast<int32_t>(pcmBuf[i]) * vol) / 100);
                                    }
                                }

                                {
                                    std::lock_guard<std::mutex> lock(audioMutex_);
                                    if (!stopRequested_.load() && audioDev_ != 0) {
                                        SDL_QueueAudio(
                                            audioDev_,
                                            pcmBuf.data(),
                                            static_cast<Uint32>(totalSamples * sizeof(int16_t)));
                                    }
                                }

                                if (frame->best_effort_timestamp != AV_NOPTS_VALUE) {
                                    double pts = static_cast<double>(frame->best_effort_timestamp) * av_q2d(audioTb);
                                    lastAudioPts = pts + static_cast<double>(converted) / static_cast<double>(audioSampleRate_);
                                    hasAudioClock = true;
                                    if (videoIdx < 0) {
                                        updatePositionInfo(currentAudioClock(lastAudioPts));
                                    }
                                }
                            }
                        }
                        av_frame_unref(frame);
                    }
                }
            }
            // Decode Video
            else if (pkt->stream_index == videoIdx && videoCtx) {
                if (avcodec_send_packet(videoCtx, pkt) >= 0) {
                    while (!stopRequested_.load() && avcodec_receive_frame(videoCtx, frame) == 0) {
                        int srcW = frame->width;
                        int srcH = frame->height;
                        if (srcW <= 0 || srcH <= 0) {
                            av_frame_unref(frame);
                            continue;
                        }

                        // Compute video PTS & sync against audio clock (or monotonic wall clock)
                        double vPts = currentPosSec;
                        if (frame->best_effort_timestamp != AV_NOPTS_VALUE) {
                            vPts = static_cast<double>(frame->best_effort_timestamp) * av_q2d(videoTb);
                        }

                        double masterClock = vPts;
                        if (hasAudioClock && audioIdx >= 0) {
                            masterClock = currentAudioClock(lastAudioPts);
                        } else {
                            int64_t nowUs = av_gettime_relative();
                            if (!hasWallAnchor) {
                                wallAnchorUs = nowUs;
                                wallAnchorMediaPts = vPts;
                                hasWallAnchor = true;
                            }
                            masterClock = wallAnchorMediaPts + static_cast<double>(nowUs - wallAnchorUs) / 1000000.0;
                        }

                        double diff = vPts - masterClock;
                        if (std::fabs(diff) > 2.5) {
                            // Stream discontinuity (common on live IPTV channel splice) -> re-anchor
                            wallAnchorUs = av_gettime_relative();
                            wallAnchorMediaPts = vPts;
                            hasWallAnchor = true;
                            diff = 0.0;
                        }

                        // Drop late video frame if significantly behind audio to maintain A/V sync
                        if (diff < -0.18 && sentFirstFrame) {
                            av_frame_unref(frame);
                            continue;
                        }

                        // Pace early video frames
                        while (diff > 0.008 && !stopRequested_.load() && !paused_.load() && !seekRequested_.load()) {
                            int sleepMs = static_cast<int>(std::min(diff * 1000.0, 12.0));
                            if (sleepMs < 2) sleepMs = 2;
                            std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
                            if (hasAudioClock && audioIdx >= 0) {
                                masterClock = currentAudioClock(lastAudioPts);
                            } else {
                                int64_t nowUs = av_gettime_relative();
                                masterClock = wallAnchorMediaPts + static_cast<double>(nowUs - wallAnchorUs) / 1000000.0;
                            }
                            diff = vPts - masterClock;
                        }

                        if (stopRequested_.load()) {
                            av_frame_unref(frame);
                            break;
                        }

                        // Downscale > 1080p to 1280x720 max for Switch texture efficiency; keep <=1080p YUV420P native
                        bool nativeYuv420 = (frame->format == AV_PIX_FMT_YUV420P) &&
                                            (srcW <= 1920) && (srcH <= 1080) &&
                                            ((srcW & 1) == 0) && ((srcH & 1) == 0);

                        if (nativeYuv420) {
                            storeYuvFrame(frame, srcW, srcH);
                            sentFirstFrame = true;
                        } else {
                            int dstW = srcW;
                            int dstH = srcH;
                            if (dstW > 1280 || dstH > 720) {
                                double scale = std::min(1280.0 / static_cast<double>(dstW),
                                                        720.0 / static_cast<double>(dstH));
                                dstW = static_cast<int>(dstW * scale);
                                dstH = static_cast<int>(dstH * scale);
                            }
                            dstW &= ~1;
                            dstH &= ~1;
                            if (dstW < 2) dstW = 2;
                            if (dstH < 2) dstH = 2;

                            auto srcFmt = static_cast<AVPixelFormat>(frame->format);
                            if (!swsCtx || swsSrcW != srcW || swsSrcH != srcH ||
                                swsDstW != dstW || swsDstH != dstH || swsSrcFmt != srcFmt) {
                                sws_freeContext(swsCtx);
                                swsCtx = sws_getContext(
                                    srcW, srcH, srcFmt,
                                    dstW, dstH, AV_PIX_FMT_YUV420P,
                                    SWS_FAST_BILINEAR, nullptr, nullptr, nullptr);
                                swsSrcW = srcW;
                                swsSrcH = srcH;
                                swsDstW = dstW;
                                swsDstH = dstH;
                                swsSrcFmt = srcFmt;

                                int bufSize = av_image_get_buffer_size(AV_PIX_FMT_YUV420P, dstW, dstH, 1);
                                if (bufSize > 0) {
                                    yuvBuf.resize(static_cast<size_t>(bufSize));
                                    av_image_fill_arrays(
                                        yuvFrame->data,
                                        yuvFrame->linesize,
                                        yuvBuf.data(),
                                        AV_PIX_FMT_YUV420P,
                                        dstW,
                                        dstH,
                                        1);
                                }
                            }

                            if (swsCtx && !yuvBuf.empty()) {
                                sws_scale(
                                    swsCtx,
                                    frame->data,
                                    frame->linesize,
                                    0,
                                    srcH,
                                    yuvFrame->data,
                                    yuvFrame->linesize);
                                storeYuvFrame(yuvFrame, dstW, dstH);
                                sentFirstFrame = true;
                            }
                        }

                        updatePositionInfo(vPts);
                        av_frame_unref(frame);
                    }
                }
            }

            av_packet_unref(pkt);
        }

        // Cleanup FFmpeg resources
        av_frame_free(&yuvFrame);
        av_frame_free(&frame);
        av_packet_free(&pkt);
        sws_freeContext(swsCtx);
        swr_free(&swrCtx);
        avcodec_free_context(&videoCtx);
        avcodec_free_context(&audioCtx);
        avformat_close_input(&fmtCtx);
    }

    SDL_AudioDeviceID audioDev_ = 0;
    int audioSampleRate_ = 48000;
    int audioChannels_ = 2;

    SDL_Texture* texture_ = nullptr;
    int texWidth_ = 0;
    int texHeight_ = 0;

    std::mutex videoMutex_;
    std::vector<uint8_t> yPlane_;
    std::vector<uint8_t> uPlane_;
    std::vector<uint8_t> vPlane_;
    int frameWidth_ = 0;
    int frameHeight_ = 0;
    bool hasFrame_ = false;
    bool frameDirty_ = false;

    mutable std::mutex infoMutex_;
    StreamInfo info_;

    std::mutex audioMutex_;
    std::thread workerThread_;

    std::atomic<PlayerState> state_{PlayerState::Idle};
    std::atomic<bool> stopRequested_{false};
    std::atomic<bool> paused_{false};
    std::atomic<bool> seekRequested_{false};
    std::atomic<bool> seekIsAbsolute_{false};
    std::atomic<double> seekDeltaSec_{0.0};
    std::atomic<int> volumePercent_{100};
    std::atomic<bool> muted_{false};
};

} // namespace hajin
