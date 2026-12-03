#pragma once

#include <string>
#include <vector>

// Captures whatever the default playback device is playing (WASAPI loopback).
// This is the system mix: music, videos, games. It never touches the
// microphone. Windows only.
namespace esheep {

class LoopbackCapture {
public:
    LoopbackCapture();
    ~LoopbackCapture();

    LoopbackCapture(const LoopbackCapture &) = delete;
    LoopbackCapture &operator=(const LoopbackCapture &) = delete;

    // Opens the current default playback device. On failure returns false and
    // lastError() says why.
    bool open();
    void close();
    bool isOpen() const;

    int sampleRate() const;
    const std::string &lastError() const { return error_; }

    // Appends whatever has arrived, mixed down to mono (-1..1). It is normal
    // for nothing to arrive while nothing is playing. Returns false if the
    // device went away; call close() and open() again to recover.
    bool read(std::vector<float> &mono);

private:
    struct Impl;
    Impl *p_;
    std::string error_;
};

} // namespace esheep
