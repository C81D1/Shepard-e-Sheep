#include "LoopbackCapture.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>

#include <cstdio>

namespace esheep {

namespace {

template <typename T>
void release(T *&p)
{
    if (p) {
        p->Release();
        p = nullptr;
    }
}

} // namespace

struct LoopbackCapture::Impl {
    IMMDeviceEnumerator *enumerator = nullptr;
    IMMDevice *device = nullptr;
    IAudioClient *client = nullptr;
    IAudioCaptureClient *capture = nullptr;
    WAVEFORMATEX *format = nullptr;
    bool comReady = false;
    bool started = false;
    int channels = 0;
    int rate = 0;
    int bits = 0;
    bool isFloat = false;
};

LoopbackCapture::LoopbackCapture()
    : p_(new Impl)
{
}

LoopbackCapture::~LoopbackCapture()
{
    close();
    delete p_;
}

bool LoopbackCapture::isOpen() const
{
    return p_->capture != nullptr;
}

int LoopbackCapture::sampleRate() const
{
    return p_->rate;
}

bool LoopbackCapture::open()
{
    close();

    const HRESULT initHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    p_->comReady = SUCCEEDED(initHr);

    auto fail = [this](const char *step, HRESULT hr) {
        char buf[160];
        std::snprintf(buf, sizeof buf, "%s failed (0x%08lx)", step, static_cast<unsigned long>(hr));
        error_ = buf;
        close();
        return false;
    };

    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator),
                                  reinterpret_cast<void **>(&p_->enumerator));
    if (FAILED(hr)) {
        return fail("creating the device enumerator", hr);
    }

    hr = p_->enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &p_->device);
    if (FAILED(hr)) {
        return fail("finding the default playback device", hr);
    }

    hr = p_->device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                              reinterpret_cast<void **>(&p_->client));
    if (FAILED(hr)) {
        return fail("opening the playback device", hr);
    }

    hr = p_->client->GetMixFormat(&p_->format);
    if (FAILED(hr)) {
        return fail("reading the mix format", hr);
    }

    p_->channels = p_->format->nChannels;
    p_->rate = static_cast<int>(p_->format->nSamplesPerSec);
    p_->bits = p_->format->wBitsPerSample;
    p_->isFloat = false;
    if (p_->format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
        p_->isFloat = true;
    } else if (p_->format->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto *ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(p_->format);
        p_->isFloat = ext->SubFormat.Data1 == WAVE_FORMAT_IEEE_FLOAT;
    }
    if (!p_->isFloat && p_->bits != 16 && p_->bits != 32) {
        error_ = "unsupported sample format";
        close();
        return false;
    }

    // 200 ms buffer, shared mode, loopback of the render stream.
    hr = p_->client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
                                2000000, 0, p_->format, nullptr);
    if (FAILED(hr)) {
        return fail("starting loopback capture", hr);
    }

    hr = p_->client->GetService(__uuidof(IAudioCaptureClient),
                                reinterpret_cast<void **>(&p_->capture));
    if (FAILED(hr)) {
        return fail("getting the capture service", hr);
    }

    hr = p_->client->Start();
    if (FAILED(hr)) {
        return fail("starting the stream", hr);
    }
    p_->started = true;

    error_.clear();
    return true;
}

void LoopbackCapture::close()
{
    if (p_->client && p_->started) {
        p_->client->Stop();
    }
    p_->started = false;
    release(p_->capture);
    release(p_->client);
    release(p_->device);
    release(p_->enumerator);
    if (p_->format) {
        CoTaskMemFree(p_->format);
        p_->format = nullptr;
    }
    if (p_->comReady) {
        CoUninitialize();
        p_->comReady = false;
    }
}

bool LoopbackCapture::read(std::vector<float> &mono)
{
    if (!p_->capture) {
        return false;
    }

    UINT32 packet = 0;
    HRESULT hr = p_->capture->GetNextPacketSize(&packet);
    if (FAILED(hr)) {
        return false;
    }

    while (packet != 0) {
        BYTE *data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        hr = p_->capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr);
        if (FAILED(hr)) {
            return false;
        }

        const size_t base = mono.size();
        mono.resize(base + frames, 0.0f);

        if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && data) {
            const int ch = p_->channels;
            if (p_->isFloat) {
                const float *s = reinterpret_cast<const float *>(data);
                for (UINT32 i = 0; i < frames; ++i) {
                    float sum = 0.0f;
                    for (int c = 0; c < ch; ++c) {
                        sum += s[i * ch + c];
                    }
                    mono[base + i] = sum / float(ch);
                }
            } else if (p_->bits == 16) {
                const short *s = reinterpret_cast<const short *>(data);
                for (UINT32 i = 0; i < frames; ++i) {
                    float sum = 0.0f;
                    for (int c = 0; c < ch; ++c) {
                        sum += float(s[i * ch + c]) / 32768.0f;
                    }
                    mono[base + i] = sum / float(ch);
                }
            } else {
                const int *s = reinterpret_cast<const int *>(data);
                for (UINT32 i = 0; i < frames; ++i) {
                    float sum = 0.0f;
                    for (int c = 0; c < ch; ++c) {
                        sum += float(double(s[i * ch + c]) / 2147483648.0);
                    }
                    mono[base + i] = sum / float(ch);
                }
            }
        }

        hr = p_->capture->ReleaseBuffer(frames);
        if (FAILED(hr)) {
            return false;
        }
        hr = p_->capture->GetNextPacketSize(&packet);
        if (FAILED(hr)) {
            return false;
        }
    }
    return true;
}

} // namespace esheep
