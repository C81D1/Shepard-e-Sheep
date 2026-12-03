// eSheepAudio: listens to what the computer is playing and prints one JSON
// object per line on stdout for the sheep to dance to.
//
//   {"t":"hello","sr":48000,"mode":"loopback"}
//   {"t":"beat","ts":12.345,"s":0.83}
//   {"t":"feat","ts":12.5,"active":1,"bpm":122.3,"energy":0.62,"bass":0.41,"bright":0.37,"onset":3.2}
//   {"t":"error","msg":"..."}
//
// Options:
//   --wav FILE              analyse a WAV file instead of the live system audio
//   --realtime              with --wav, play it back at normal speed
//   --seconds N             stop after N seconds
//   --feature-ms N          interval between "feat" lines (default 250)
//   --exit-on-stdin-close   exit when the parent closes our stdin
//
// Only audio levels and rhythm are measured. Nothing is recorded or stored.
#include "BeatAnalyzer.h"
#include "LoopbackCapture.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

std::atomic<bool> g_running{true};

#ifdef _WIN32
BOOL WINAPI onConsoleEvent(DWORD)
{
    g_running = false;
    return TRUE;
}
#endif

struct Options {
    std::string wav;
    bool realtime = false;
    double seconds = 0.0;
    int featureMs = 250;
    bool exitOnStdinClose = false;
};

void emitBeat(const esheep::BeatEvent &b)
{
    std::printf("{\"t\":\"beat\",\"ts\":%.3f,\"s\":%.2f}\n", b.time, double(b.strength));
    std::fflush(stdout);
}

void emitFeatures(double ts, const esheep::Features &f)
{
    std::printf("{\"t\":\"feat\",\"ts\":%.3f,\"active\":%d,\"bpm\":%.1f,\"energy\":%.3f,"
                "\"bass\":%.3f,\"bright\":%.3f,\"onset\":%.2f,\"pulse\":%.2f}\n",
                ts, f.active ? 1 : 0, double(f.bpm), double(f.energy), double(f.bass),
                double(f.bright), double(f.onsetRate), double(f.pulse));
    std::fflush(stdout);
}

void emitError(const std::string &msg)
{
    std::printf("{\"t\":\"error\",\"msg\":\"%s\"}\n", msg.c_str());
    std::fflush(stdout);
}

// ---- WAV reading (PCM 16/24/32-bit and 32-bit float) ----------------------
bool readWav(const std::string &path, std::vector<float> &mono, int &rate, std::string &err)
{
    std::FILE *fp = std::fopen(path.c_str(), "rb");
    if (!fp) {
        err = "cannot open " + path;
        return false;
    }
    std::vector<unsigned char> bytes;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, fp)) > 0) {
        bytes.insert(bytes.end(), buf, buf + n);
    }
    std::fclose(fp);

    auto u16 = [&](size_t o) { return uint16_t(bytes[o] | (bytes[o + 1] << 8)); };
    auto u32 = [&](size_t o) {
        return uint32_t(bytes[o]) | (uint32_t(bytes[o + 1]) << 8) | (uint32_t(bytes[o + 2]) << 16)
               | (uint32_t(bytes[o + 3]) << 24);
    };

    if (bytes.size() < 44 || std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(&bytes[8], "WAVE", 4) != 0) {
        err = "not a WAV file";
        return false;
    }

    uint16_t tag = 0, channels = 0, bits = 0;
    size_t dataOff = 0, dataLen = 0;
    size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const uint32_t len = u32(pos + 4);
        if (std::memcmp(&bytes[pos], "fmt ", 4) == 0 && pos + 8 + 16 <= bytes.size()) {
            tag = u16(pos + 8);
            channels = u16(pos + 10);
            rate = int(u32(pos + 12));
            bits = u16(pos + 22);
            if (tag == 0xFFFE && len >= 26) {
                tag = u16(pos + 8 + 24);
            }
        } else if (std::memcmp(&bytes[pos], "data", 4) == 0) {
            dataOff = pos + 8;
            dataLen = std::min<size_t>(len, bytes.size() - dataOff);
            break;
        }
        pos += 8 + size_t(len) + (len & 1);
    }
    if (!dataOff || !channels || !rate) {
        err = "incomplete WAV header";
        return false;
    }
    const bool isFloat = tag == 3;
    if (!(tag == 1 || tag == 3) || !(bits == 16 || bits == 24 || bits == 32)) {
        err = "unsupported WAV format";
        return false;
    }

    const size_t bytesPer = bits / 8;
    const size_t frames = dataLen / (bytesPer * channels);
    mono.assign(frames, 0.0f);
    for (size_t i = 0; i < frames; ++i) {
        double sum = 0.0;
        for (int c = 0; c < channels; ++c) {
            const size_t o = dataOff + (i * channels + size_t(c)) * bytesPer;
            if (isFloat) {
                float f;
                std::memcpy(&f, &bytes[o], 4);
                sum += f;
            } else if (bits == 16) {
                sum += double(int16_t(u16(o))) / 32768.0;
            } else if (bits == 24) {
                int v = int(bytes[o]) | (int(bytes[o + 1]) << 8) | (int(bytes[o + 2]) << 16);
                if (v & 0x800000) {
                    v |= ~0xFFFFFF;
                }
                sum += double(v) / 8388608.0;
            } else {
                sum += double(int32_t(u32(o))) / 2147483648.0;
            }
        }
        mono[i] = float(sum / channels);
    }
    return true;
}

using Clock = std::chrono::steady_clock;

double since(Clock::time_point start)
{
    return std::chrono::duration<double>(Clock::now() - start).count();
}

int runWav(const Options &opt)
{
    std::vector<float> audio;
    int rate = 0;
    std::string err;
    if (!readWav(opt.wav, audio, rate, err)) {
        emitError(err);
        return 2;
    }
    std::printf("{\"t\":\"hello\",\"sr\":%d,\"mode\":\"wav\"}\n", rate);
    std::fflush(stdout);

    esheep::BeatAnalyzer analyzer(rate);
    const size_t chunk = size_t(rate / 100);   // 10 ms
    double nextFeature = opt.featureMs / 1000.0;
    const auto start = Clock::now();

    for (size_t i = 0; i < audio.size() && g_running; i += chunk) {
        analyzer.feed(audio.data() + i, std::min(chunk, audio.size() - i));
        for (const auto &b : analyzer.takeBeats()) {
            emitBeat(b);
        }
        const double t = double(i + chunk) / rate;
        if (t >= nextFeature) {
            emitFeatures(t, analyzer.features());
            nextFeature += opt.featureMs / 1000.0;
        }
        if (opt.seconds > 0.0 && t >= opt.seconds) {
            break;
        }
        if (opt.realtime) {
            const double ahead = t - since(start);
            if (ahead > 0.0) {
                std::this_thread::sleep_for(std::chrono::duration<double>(ahead));
            }
        }
    }
    return 0;
}

int runLive(const Options &opt)
{
    esheep::LoopbackCapture capture;
    std::vector<float> samples;
    std::unique_ptr<esheep::BeatAnalyzer> analyzer;
    double audioSeconds = 0.0;
    const auto start = Clock::now();
    double nextFeature = opt.featureMs / 1000.0;
    double nextRetry = 0.0;
    bool reportedError = false;

    while (g_running) {
        const double wall = since(start);
        if (opt.seconds > 0.0 && wall >= opt.seconds) {
            break;
        }

        if (!capture.isOpen()) {
            if (wall < nextRetry) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            if (capture.open()) {
                std::printf("{\"t\":\"hello\",\"sr\":%d,\"mode\":\"loopback\"}\n", capture.sampleRate());
                std::fflush(stdout);
                analyzer = std::make_unique<esheep::BeatAnalyzer>(capture.sampleRate());
                audioSeconds = wall;
                reportedError = false;
            } else {
                if (!reportedError) {
                    emitError(capture.lastError());
                    reportedError = true;
                }
                nextRetry = wall + 2.0;
                continue;
            }
        }

        samples.clear();
        if (!capture.read(samples)) {
            emitError("audio device changed, reconnecting");
            capture.close();
            nextRetry = wall + 1.0;
            continue;
        }

        const int rate = capture.sampleRate();
        if (!samples.empty()) {
            analyzer->feed(samples.data(), samples.size());
            audioSeconds += double(samples.size()) / rate;
        }

        // Loopback sends nothing while nothing plays, so keep the analyzer's
        // clock moving by filling the gap with silence.
        const double gap = wall - audioSeconds;
        if (gap > 0.3) {
            analyzer->feedSilence(size_t(gap * rate));
            audioSeconds += gap;
        }

        for (const auto &b : analyzer->takeBeats()) {
            emitBeat(b);
        }
        if (wall >= nextFeature) {
            emitFeatures(wall, analyzer->features());
            nextFeature = wall + opt.featureMs / 1000.0;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    capture.close();
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    Options opt;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--wav" && i + 1 < argc) {
            opt.wav = argv[++i];
        } else if (a == "--realtime") {
            opt.realtime = true;
        } else if (a == "--seconds" && i + 1 < argc) {
            opt.seconds = std::atof(argv[++i]);
        } else if (a == "--feature-ms" && i + 1 < argc) {
            opt.featureMs = std::max(50, std::atoi(argv[++i]));
        } else if (a == "--exit-on-stdin-close") {
            opt.exitOnStdinClose = true;
        } else {
            std::fprintf(stderr, "unknown option: %s\n", a.c_str());
            return 64;
        }
    }

#ifdef _WIN32
    SetConsoleCtrlHandler(onConsoleEvent, TRUE);
#endif

    std::thread watcher;
    if (opt.exitOnStdinClose) {
        watcher = std::thread([] {
            char c;
            while (std::fread(&c, 1, 1, stdin) == 1) {
            }
            g_running = false;
        });
        watcher.detach();
    }

    const int code = opt.wav.empty() ? runLive(opt) : runWav(opt);
    std::fflush(stdout);
    // The stdin watcher may still be blocked in a read; leave without joining.
    std::_Exit(code);
}
