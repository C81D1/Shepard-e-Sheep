// Unit tests for BeatAnalyzer using synthetic audio.
//
//   g++ -std=c++20 -O2 -I src/audio tests/audio/test_analyzer.cpp src/audio/BeatAnalyzer.cpp
#include "BeatAnalyzer.h"

#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using esheep::BeatAnalyzer;
using esheep::BeatEvent;

namespace {

constexpr int kRate = 44100;
constexpr double kPi = 3.14159265358979323846;
int g_failures = 0;

void check(bool ok, const std::string &what)
{
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) {
        ++g_failures;
    }
}

// A kick on every beat and quieter hats on the off-beats.
std::vector<float> clickTrack(double bpm, double seconds, float amp, bool hats = true)
{
    const size_t total = size_t(seconds * kRate);
    std::vector<float> out(total, 0.0f);
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> noise(-1.0f, 1.0f);
    const double period = 60.0 / bpm;

    for (double t0 = 0.0; t0 < seconds; t0 += period) {
        const size_t start = size_t(t0 * kRate);
        for (size_t i = 0; i < size_t(0.15 * kRate) && start + i < total; ++i) {
            const double t = double(i) / kRate;
            const double kick = std::sin(2.0 * kPi * (55.0 + 80.0 * std::exp(-t * 40.0)) * t) * std::exp(-t * 22.0);
            const double snap = noise(rng) * std::exp(-t * 300.0) * 0.5;
            out[start + i] += amp * float(kick + snap);
        }
        if (hats) {
            const size_t h = size_t((t0 + period / 2.0) * kRate);
            for (size_t i = 0; i < size_t(0.03 * kRate) && h + i < total; ++i) {
                const double t = double(i) / kRate;
                out[h + i] += amp * 0.25f * noise(rng) * float(std::exp(-t * 120.0));
            }
        }
    }
    return out;
}

std::vector<float> tone(double hz, double seconds, float amp)
{
    std::vector<float> out(size_t(seconds * kRate));
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = amp * float(std::sin(2.0 * kPi * hz * double(i) / kRate));
    }
    return out;
}

std::vector<float> whiteNoise(double seconds, float amp)
{
    std::mt19937 rng(11);
    std::uniform_real_distribution<float> d(-1.0f, 1.0f);
    std::vector<float> out(size_t(seconds * kRate));
    for (float &s : out) {
        s = amp * d(rng);
    }
    return out;
}

struct Run {
    std::vector<BeatEvent> beats;
    esheep::Features f;
};

Run analyze(const std::vector<float> &audio, size_t chunk = 4096)
{
    BeatAnalyzer a(kRate);
    Run run;
    for (size_t i = 0; i < audio.size(); i += chunk) {
        const size_t n = std::min(chunk, audio.size() - i);
        a.feed(audio.data() + i, n);
        for (const BeatEvent &b : a.takeBeats()) {
            run.beats.push_back(b);
        }
    }
    run.f = a.features();
    return run;
}

} // namespace

int main()
{
    // Tempo estimation across a range of tempos.
    for (double bpm : {90.0, 100.0, 120.0, 128.0, 150.0}) {
        const Run r = analyze(clickTrack(bpm, 14.0, 0.6f));
        char msg[160];
        std::snprintf(msg, sizeof msg, "tempo %.0f BPM estimated as %.1f", bpm, double(r.f.bpm));
        check(std::fabs(double(r.f.bpm) - bpm) <= bpm * 0.03, msg);
    }

    // Beat timing and count at 120 BPM (a beat every 0.5 s).
    {
        const Run r = analyze(clickTrack(120.0, 20.0, 0.6f));
        int near = 0;
        for (const BeatEvent &b : r.beats) {
            const double phase = std::fmod(b.time, 0.5);
            if (std::min(phase, 0.5 - phase) < 0.06) {
                ++near;
            }
        }
        const double share = r.beats.empty() ? 0.0 : double(near) / double(r.beats.size());
        char msg[160];
        std::snprintf(msg, sizeof msg, "beats land on the pulse (%d of %zu within 60 ms)", near, r.beats.size());
        check(share >= 0.9, msg);
        std::snprintf(msg, sizeof msg, "beat count is about right (%zu for 40 expected)", r.beats.size());
        check(r.beats.size() >= 34 && r.beats.size() <= 46, msg);
    }

    // Feeding in tiny chunks gives the same answer as big ones.
    {
        const std::vector<float> audio = clickTrack(110.0, 12.0, 0.6f);
        const Run big = analyze(audio, 4096);
        const Run small = analyze(audio, 37);
        check(big.beats.size() == small.beats.size() && std::fabs(big.f.bpm - small.f.bpm) < 0.01f,
              "result does not depend on chunk size");
    }

    // Silence.
    {
        BeatAnalyzer a(kRate);
        a.feedSilence(size_t(3 * kRate));
        const esheep::Features f = a.features();
        check(!f.active && f.bpm == 0.0f && a.takeBeats().empty(), "silence is inactive with no beats");
    }

    // Loudness.
    {
        const Run loud = analyze(whiteNoise(4.0, 0.3f));
        const Run quiet = analyze(whiteNoise(4.0, 0.004f));
        char msg[160];
        std::snprintf(msg, sizeof msg, "loud (%.2f) reads higher than quiet (%.2f)", double(loud.f.energy), double(quiet.f.energy));
        check(loud.f.energy > 0.6f && quiet.f.energy < 0.3f && loud.f.energy > quiet.f.energy, msg);
        check(quiet.f.active, "quiet but audible sound counts as active");
        const Run inaudible = analyze(whiteNoise(4.0, 0.0002f));
        check(!inaudible.f.active, "sound below the noise floor does not count as active");
    }

    // Spectral shape.
    {
        const Run low = analyze(tone(80.0, 4.0, 0.3f));
        const Run high = analyze(tone(6000.0, 4.0, 0.3f));
        char msg[200];
        std::snprintf(msg, sizeof msg, "bass: 80 Hz tone %.2f vs 6 kHz tone %.2f", double(low.f.bass), double(high.f.bass));
        check(low.f.bass > 0.8f && high.f.bass < 0.1f, msg);
        std::snprintf(msg, sizeof msg, "brightness: 80 Hz tone %.2f vs 6 kHz tone %.2f", double(low.f.bright), double(high.f.bright));
        check(low.f.bright < 0.1f && high.f.bright > 0.7f, msg);
    }

    // A steady tone has no hits to dance to.
    {
        const Run r = analyze(tone(440.0, 10.0, 0.3f));
        char msg[160];
        std::snprintf(msg, sizeof msg, "steady tone produces no beats (%zu)", r.beats.size());
        check(r.beats.empty(), msg);
    }

    // Steady noise (rain, a fan) must not look like music with a pulse. A few
    // stray beats are tolerated, but no tempo may be found, and the sheep
    // will not start dancing without one.
    {
        const Run r = analyze(whiteNoise(12.0, 0.2f));
        char msg[200];
        std::snprintf(msg, sizeof msg, "steady noise has no tempo (bpm %.1f, pulse %.2f) and few beats (%zu in 12 s)",
                      double(r.f.bpm), double(r.f.pulse), r.beats.size());
        check(r.f.bpm == 0.0f && r.beats.size() <= 8, msg);
    }

    std::printf("\n%s (%d failed)\n", g_failures == 0 ? "ALL PASSED" : "FAILURES", g_failures);
    return g_failures == 0 ? 0 : 1;
}
