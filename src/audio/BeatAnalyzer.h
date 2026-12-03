#pragma once

#include <cstddef>
#include <deque>
#include <vector>

// Audio analysis for the dancing sheep. Plain C++ with no Qt or Windows
// dependency, so it can be unit tested on its own.
//
// Feed it mono samples in the range -1..1. It finds strong drum-like hits
// ("beats"), estimates the tempo, and keeps a few slow-moving descriptors of
// the sound that the QML side uses to pick a dance style.
namespace esheep {

struct Features {
    bool active = false;    // something audible is playing
    float bpm = 0.0f;       // 0 when no steady pulse has been found
    float pulse = 0.0f;     // 0..1 how clearly steady that pulse is
    float energy = 0.0f;    // 0..1 loudness (-50 dBFS to -10 dBFS)
    float bass = 0.0f;      // 0..1 share of the sound below 150 Hz
    float bright = 0.0f;    // 0..1 spectral centroid (400 Hz to 4 kHz)
    float onsetRate = 0.0f; // detected note/hit starts per second
};

struct BeatEvent {
    double time = 0.0;      // seconds of audio since the analyzer started
    float strength = 0.0f;  // 0..1, relative to recent loud hits
};

class BeatAnalyzer {
public:
    explicit BeatAnalyzer(int sampleRate);

    // Mono samples, -1..1.
    void feed(const float *mono, size_t count);

    // Advance the clock with silence. Windows loopback delivers no packets at
    // all while nothing is playing, so the caller fills the gap.
    void feedSilence(size_t count);

    // Beats found since the last call.
    std::vector<BeatEvent> takeBeats();

    Features features() const;

    double time() const { return double(framesDone_) * hop_ / sr_; }
    int sampleRate() const { return sr_; }

private:
    void processFrame(const float *x);
    void fft();
    void detectOnset();
    void estimateTempo();

    int sr_;
    int frame_;
    int hop_;
    double fps_;

    std::vector<double> window_;
    std::vector<double> re_;
    std::vector<double> im_;
    std::vector<double> cosT_;
    std::vector<double> sinT_;
    std::vector<int> rev_;
    std::vector<float> prevLog_;

    std::vector<float> pending_;
    size_t head_ = 0;

    // Onset strength per frame, newest last.
    std::deque<float> flux_;
    size_t firstIndex_ = 0;   // frame number of flux_[0]
    size_t framesDone_ = 0;
    float peakRef_ = 0.0f;
    double bandRef_[3] = {0.0, 0.0, 0.0};   // recent peak flux per band: low, mid, high

    std::deque<double> onsets_;
    std::vector<BeatEvent> beats_;
    double lastBeat_ = -10.0;

    std::vector<float> tempoHistory_;
    std::vector<float> pulseHistory_;
    float pulse_ = 0.0f;
    float bpm_ = 0.0f;
    int framesSinceTempo_ = 0;

    double rmsFast_ = 0.0;
    double rmsSlow_ = 0.0;
    double bassEma_ = 0.0;
    double centroidEma_ = 0.0;
    int hold_ = 0;
};

} // namespace esheep
