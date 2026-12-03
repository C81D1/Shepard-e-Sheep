#include "BeatAnalyzer.h"

#include <algorithm>
#include <cmath>

namespace esheep {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kMinFlux = 0.15f;       // ignore onsets smaller than this (combined units, max about 2)
constexpr double kSilenceRms = 0.0015;  // about -56 dBFS
constexpr double kMinBeatGap = 0.26;    // seconds, caps beats at ~230 per minute

// Beat thresholds. Overridable at build time for experiments.
#ifndef ESHEEP_SD_MULT
#define ESHEEP_SD_MULT 3.25
#endif
#ifndef ESHEEP_MIN_PULSE
#define ESHEEP_MIN_PULSE 0.28  // tempo is dropped below this confidence (noise ~0.15, music 0.6+)
#endif
#ifndef ESHEEP_MEAN_RATIO
#define ESHEEP_MEAN_RATIO 1.8
#endif
#ifndef ESHEEP_MIN_STRENGTH
#define ESHEEP_MIN_STRENGTH 0.30
#endif

inline float clamp01(double v)
{
    return v < 0.0 ? 0.0f : (v > 1.0 ? 1.0f : float(v));
}

} // namespace

BeatAnalyzer::BeatAnalyzer(int sampleRate)
    : sr_(sampleRate > 0 ? sampleRate : 44100)
{
    frame_ = sr_ >= 88200 ? 2048 : 1024;
    hop_ = frame_ / 2;
    fps_ = double(sr_) / hop_;

    window_.resize(frame_);
    for (int i = 0; i < frame_; ++i) {
        window_[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * i / (frame_ - 1));
    }

    re_.assign(frame_, 0.0);
    im_.assign(frame_, 0.0);
    cosT_.resize(frame_ / 2);
    sinT_.resize(frame_ / 2);
    for (int k = 0; k < frame_ / 2; ++k) {
        cosT_[k] = std::cos(2.0 * kPi * k / frame_);
        sinT_[k] = std::sin(2.0 * kPi * k / frame_);
    }

    rev_.resize(frame_);
    int bits = 0;
    while ((1 << bits) < frame_) {
        ++bits;
    }
    for (int i = 0; i < frame_; ++i) {
        int r = 0;
        for (int b = 0; b < bits; ++b) {
            if (i & (1 << b)) {
                r |= 1 << (bits - 1 - b);
            }
        }
        rev_[i] = r;
    }

    prevLog_.assign(frame_ / 2 + 1, 0.0f);
}

void BeatAnalyzer::feed(const float *mono, size_t count)
{
    pending_.insert(pending_.end(), mono, mono + count);
    while (pending_.size() - head_ >= size_t(frame_)) {
        processFrame(&pending_[head_]);
        head_ += size_t(hop_);
    }
    if (head_ > 65536) {
        pending_.erase(pending_.begin(), pending_.begin() + std::ptrdiff_t(head_));
        head_ = 0;
    }
}

void BeatAnalyzer::feedSilence(size_t count)
{
    static const std::vector<float> zeros(4096, 0.0f);
    while (count > 0) {
        const size_t n = std::min(count, zeros.size());
        feed(zeros.data(), n);
        count -= n;
    }
}

std::vector<BeatEvent> BeatAnalyzer::takeBeats()
{
    std::vector<BeatEvent> out;
    out.swap(beats_);
    return out;
}

void BeatAnalyzer::fft()
{
    const int n = frame_;
    for (int i = 0; i < n; ++i) {
        const int j = rev_[i];
        if (j > i) {
            std::swap(re_[i], re_[j]);
            std::swap(im_[i], im_[j]);
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        const int half = len >> 1;
        const int step = n / len;
        for (int i = 0; i < n; i += len) {
            for (int k = 0; k < half; ++k) {
                const double wr = cosT_[k * step];
                const double wi = -sinT_[k * step];
                const int a = i + k;
                const int b = a + half;
                const double xr = re_[b] * wr - im_[b] * wi;
                const double xi = re_[b] * wi + im_[b] * wr;
                re_[b] = re_[a] - xr;
                im_[b] = im_[a] - xi;
                re_[a] += xr;
                im_[a] += xi;
            }
        }
    }
}

void BeatAnalyzer::processFrame(const float *x)
{
    double sumSq = 0.0;
    for (int i = 0; i < frame_; ++i) {
        re_[i] = double(x[i]) * window_[i];
        im_[i] = 0.0;
        sumSq += double(x[i]) * double(x[i]);
    }
    const double rms = std::sqrt(sumSq / frame_);

    fft();

    const int bins = frame_ / 2 + 1;
    const double binHz = double(sr_) / frame_;
    const double norm = 2.0 / frame_;

    double total = 0.0;
    double low = 0.0;
    double magSum = 0.0;
    double centroidNum = 0.0;
    double bandFlux[3] = {0.0, 0.0, 0.0};
    for (int k = 1; k < bins; ++k) {
        const double mag = std::hypot(re_[k], im_[k]) * norm;
        const double hz = k * binHz;
        const double p = mag * mag;
        total += p;
        if (hz < 150.0) {
            low += p;
        }
        magSum += mag;
        centroidNum += mag * hz;

        const float lm = float(std::log1p(mag * 1000.0));
        if (hz >= 30.0 && hz < 9000.0) {
            const float d = lm - prevLog_[k];
            if (d > 0.0f) {
                bandFlux[hz < 250.0 ? 0 : (hz < 2500.0 ? 1 : 2)] += d;
            }
        }
        prevLog_[k] = lm;
    }

    // Each band is judged against its own recent peak, so a bass-only kick is
    // not drowned out by broadband hi-hats. Low and mid count for more than
    // high, which is where the pulse of most music lives.
    static const double floors[3] = {2.0, 8.0, 15.0};
    static const double weights[3] = {1.0, 0.6, 0.4};
    const bool audible = rms > kSilenceRms;
    double flux = 0.0;
    for (int b = 0; b < 3; ++b) {
        const double f = audible ? bandFlux[b] : 0.0;
        bandRef_[b] = std::max(bandRef_[b] * 0.9985, f);
        flux += weights[b] * f / std::max(bandRef_[b], floors[b]);
    }

    rmsFast_ += (rms - rmsFast_) * 0.05;
    rmsSlow_ += (rms - rmsSlow_) * 0.012;
    if (rmsFast_ > kSilenceRms) {
        hold_ = int(fps_);
    } else if (hold_ > 0) {
        --hold_;
    }

    if (rms > 0.002 && total > 0.0 && magSum > 0.0) {
        bassEma_ += (low / total - bassEma_) * 0.03;
        centroidEma_ += (centroidNum / magSum - centroidEma_) * 0.03;
    }

    flux_.push_back(float(flux));
    peakRef_ = std::max(peakRef_ * 0.9985f, float(flux));

    const size_t capacity = size_t(fps_ * 8.0);
    while (flux_.size() > capacity) {
        flux_.pop_front();
        ++firstIndex_;
    }
    ++framesDone_;

    detectOnset();

    if (++framesSinceTempo_ >= int(fps_ * 0.5)) {
        framesSinceTempo_ = 0;
        estimateTempo();
    }
}

void BeatAnalyzer::detectOnset()
{
    const size_t n = flux_.size();
    if (n < 4) {
        return;
    }

    // Look one frame back so we can tell a real peak from a rising edge.
    const size_t c = n - 2;
    const float v = flux_[c];
    if (!(v > flux_[c - 1] && v >= flux_[c + 1])) {
        return;
    }

    // Judge this peak against the last second using the median and the median
    // absolute deviation. Unlike a mean and standard deviation, these are not
    // inflated by the drum hits themselves, so dense music is still caught
    // while steady noise (no spikes) is not.
    const size_t w = std::min<size_t>(size_t(fps_), c);
    std::vector<float> win(flux_.begin() + std::ptrdiff_t(c - w), flux_.begin() + std::ptrdiff_t(c));
    const size_t mid = win.size() / 2;
    std::nth_element(win.begin(), win.begin() + std::ptrdiff_t(mid), win.end());
    const double median = win[mid];
    for (float &x : win) {
        x = std::fabs(x - float(median));
    }
    std::nth_element(win.begin(), win.begin() + std::ptrdiff_t(mid), win.end());
    const double mad = win[mid];

    // A small floor, relative to recent loud hits, keeps a perfectly clean
    // signal from having a threshold of zero.
    const double scale = std::max(1.4826 * mad, 0.08 * double(peakRef_));

    if (v < kMinFlux) {
        return;
    }
    const bool prominent = v >= median + ESHEEP_SD_MULT * scale && v >= ESHEEP_MEAN_RATIO * median;
    const double t = (double(firstIndex_ + c) * hop_ + frame_ / 2.0) / sr_;
    if (!prominent) {
        return;
    }
    onsets_.push_back(t);
    while (!onsets_.empty() && onsets_.front() < t - 5.0) {
        onsets_.pop_front();
    }

    const double strength = peakRef_ > 0.0f ? double(v) / double(peakRef_) : 0.0;
    if (prominent && strength >= ESHEEP_MIN_STRENGTH && t - lastBeat_ >= kMinBeatGap) {
        beats_.push_back({t, clamp01(strength)});
        lastBeat_ = t;
    }
}

void BeatAnalyzer::estimateTempo()
{
    const size_t n = flux_.size();
    if (n < size_t(fps_ * 3.0)) {
        return;
    }

    // Onset envelope: flux minus its local mean, never below zero.
    std::vector<double> prefix(n + 1, 0.0);
    for (size_t i = 0; i < n; ++i) {
        prefix[i + 1] = prefix[i] + flux_[i];
    }
    const long w = std::max(2L, long(fps_ * 0.35));
    std::vector<double> env(n);
    double r0 = 0.0;
    for (size_t i = 0; i < n; ++i) {
        const long lo = std::max(0L, long(i) - w);
        const long hi = std::min(long(n) - 1, long(i) + w);
        const double mean = (prefix[size_t(hi) + 1] - prefix[size_t(lo)]) / double(hi - lo + 1);
        env[i] = std::max(0.0, double(flux_[i]) - mean);
    }

    // Blur by a frame or two so a pulse that falls between whole frames still
    // lines up with its repeats.
    {
        static const double kernel[5] = {1.0, 2.0, 3.0, 2.0, 1.0};
        std::vector<double> blurred(n, 0.0);
        for (size_t i = 0; i < n; ++i) {
            double s = 0.0;
            for (int k = -2; k <= 2; ++k) {
                const long j = long(i) + k;
                if (j >= 0 && j < long(n)) {
                    s += kernel[k + 2] * env[size_t(j)];
                }
            }
            blurred[i] = s / 9.0;
        }
        env.swap(blurred);
    }

    // Take the average out. The envelope is never negative, so without this
    // every lag looks correlated and even steady noise appears to have a
    // pulse.
    {
        double mean = 0.0;
        for (size_t i = 0; i < n; ++i) {
            mean += env[i];
        }
        mean /= double(n);
        for (size_t i = 0; i < n; ++i) {
            env[i] -= mean;
        }
    }
    for (size_t i = 0; i < n; ++i) {
        r0 += env[i] * env[i];
    }
    r0 /= double(n);

    float estimate = 0.0f;
    float confidence = 0.0f;
    if (r0 > 1e-6) {
        const long minLag = std::max(3L, long(std::floor(fps_ * 60.0 / 200.0)));
        const long maxLag = long(std::ceil(fps_ * 60.0 / 60.0));
        const long limit = std::min(2 * maxLag + 2, long(n) - 8);

        std::vector<double> r(size_t(limit) + 1, 0.0);
        for (long lag = minLag - 1; lag <= limit; ++lag) {
            double s = 0.0;
            for (long i = lag; i < long(n); ++i) {
                s += env[size_t(i)] * env[size_t(i - lag)];
            }
            r[size_t(lag)] = s / double(long(n) - lag);
        }

        double bestScore = 0.0;
        long best = 0;
        for (long lag = minLag; lag <= maxLag && lag < limit; ++lag) {
            const double cur = r[size_t(lag)];
            if (!(cur > r[size_t(lag - 1)] && cur >= r[size_t(lag + 1)])) {
                continue;
            }
            const double bpm = 60.0 * fps_ / double(lag);
            // Gently prefer tempos people actually dance at.
            const double octave = std::log2(bpm / 115.0) / 0.75;
            const double prior = std::exp(-0.5 * octave * octave);
            double score = cur;
            if (2 * lag <= limit) {
                score += 0.5 * r[size_t(2 * lag)];
            }
            score *= prior;
            if (score > bestScore) {
                bestScore = score;
                best = lag;
            }
        }

        if (best > 0 && r[size_t(best)] / r0 > 0.05) {
            double lag = double(best);
            const double a = r[size_t(best - 1)];
            const double b = r[size_t(best)];
            const double c = r[size_t(best + 1)];
            const double denom = a - 2.0 * b + c;
            if (std::fabs(denom) > 1e-12) {
                lag += 0.5 * (a - c) / denom;
            }
            estimate = float(60.0 * fps_ / lag);
            confidence = float(r[size_t(best)] / r0);
        }
    }

    tempoHistory_.push_back(estimate);
    if (tempoHistory_.size() > 5) {
        tempoHistory_.erase(tempoHistory_.begin());
    }
    pulseHistory_.push_back(confidence);
    if (pulseHistory_.size() > 5) {
        pulseHistory_.erase(pulseHistory_.begin());
    }

    std::vector<float> sorted = tempoHistory_;
    std::sort(sorted.begin(), sorted.end());
    bpm_ = sorted[sorted.size() / 2];

    std::vector<float> sortedPulse = pulseHistory_;
    std::sort(sortedPulse.begin(), sortedPulse.end());
    pulse_ = sortedPulse[sortedPulse.size() / 2];
    if (pulse_ < ESHEEP_MIN_PULSE) {
        bpm_ = 0.0f;
    }
}

Features BeatAnalyzer::features() const
{
    Features f;
    f.active = hold_ > 0;
    f.bpm = f.active ? bpm_ : 0.0f;
    f.pulse = f.active ? pulse_ : 0.0f;

    const double db = 20.0 * std::log10(rmsSlow_ + 1e-9);
    f.energy = f.active ? clamp01((db + 50.0) / 40.0) : 0.0f;
    f.bass = f.active ? clamp01(bassEma_) : 0.0f;
    f.bright = f.active ? clamp01((centroidEma_ - 400.0) / 3600.0) : 0.0f;

    if (f.active && !onsets_.empty()) {
        const double now = time();
        const double span = std::min(5.0, std::max(1.0, now));
        f.onsetRate = float(double(onsets_.size()) / span);
    }
    return f;
}

} // namespace esheep
