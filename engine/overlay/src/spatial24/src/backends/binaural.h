#pragma once

#include "../layouts/layouts.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace spatial24 {

namespace hrtf_detail {
// No search in the working directory or PATH. All library activity (including
// interpolation and resampling) ends before the first audio callback.
struct Sofa {
    struct Easy;
    using Open = Easy* (__cdecl*)(const char*, long, float, int*, int*);
    using Filter = void (__cdecl*)(Easy*, float,float,float, float*,float*,float*,float*);
    using Close = void (__cdecl*)(Easy*);
    HMODULE module{};
    Easy* handle{};
    Filter filter{};
    Close close{};
    int length{};
    std::vector<char> data;

    Sofa() = default;
    Sofa(const Sofa&) = delete;
    Sofa& operator=(const Sofa&) = delete;
    ~Sofa() {
        if (handle) close(handle);
        if (module) FreeLibrary(module);
    }

    bool load(const wchar_t* file, unsigned rate) {
        if (!file || !*file) return false;
        // Loading from bytes permits Unicode paths on Windows.
        struct File {
            HANDLE h;
            ~File() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
        } source{CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
        LARGE_INTEGER size{};
        if (source.h == INVALID_HANDLE_VALUE || GetFileType(source.h) != FILE_TYPE_DISK ||
            !GetFileSizeEx(source.h, &size) || size.QuadPart < 8 || size.QuadPart > 128*1024*1024)
            return false;
        data.resize(size_t(size.QuadPart));
        DWORD n = 0;
        if (!ReadFile(source.h, data.data(), DWORD(data.size()), &n, nullptr) ||
            n != data.size() || std::memcmp(data.data(), "\x89HDF\r\n\x1a\n", 8)) return false;

        std::wstring exe(32768, L'\0');
        const DWORD chars = GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size()));
        if (!chars || chars >= exe.size()) return false;
        exe.resize(chars);
        const auto slash = exe.find_last_of(L"\\/");
        if (slash == std::wstring::npos) return false;
        exe.resize(slash+1);
        for (auto name : {L"libmysofa.dll"}) {
            module = LoadLibraryExW((exe+name).c_str(), nullptr,
                                    LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (module) break;
        }
        if (!module) return false;
        const Open open = std::bit_cast<Open>(GetProcAddress(module, "mysofa_open_data"));
        filter = std::bit_cast<Filter>(GetProcAddress(module, "mysofa_getfilter_float"));
        close = std::bit_cast<Close>(GetProcAddress(module, "mysofa_close"));
        if (!open || !filter || !close) return false;
        int error = 0;
        handle = open(data.data(), long(data.size()), float(rate), &length, &error);
        return handle && !error && length > 0 && length <= 8192;
    }
};

struct Complex {
    float l, r;
    Complex operator*(Complex b) const noexcept { return {l*b.l-r*b.r, l*b.r+r*b.l}; }
    Complex operator+(Complex b) const noexcept { return {l+b.l, r+b.r}; }
    Complex operator-(Complex b) const noexcept { return {l-b.l, r-b.r}; }
};

struct Transform {
    static constexpr unsigned hop = 128, n = hop*2;
    using Block = std::array<Complex, n>;
    std::array<unsigned, n> reversed{};
    std::array<Complex, n/2> twiddles{};

    void prepare() noexcept {
        for (unsigned i = 0; i < n; ++i) {
            unsigned rev = 0;
            for (unsigned place = 1; place < n; place *= 2) rev = rev*2 + ((i & place) != 0);
            reversed[i] = rev;
        }
        for (unsigned k = 0; k < n/2; ++k) {
            const double rad = -6.2831853071795864769 * k / n;
            twiddles[k] = {float(std::cos(rad)), float(std::sin(rad))};
        }
    }

    template<bool inverse>
    void run(Block& x) const noexcept {
        for (unsigned k = 0; k < n; ++k) if (k < reversed[k]) std::swap(x[k], x[reversed[k]]);
        for (unsigned half = 1; half < n; half *= 2) {
            const unsigned step = n / (2*half);
            for (unsigned base = 0; base < n; base += 2*half) {
                for (unsigned i = 0; i < half; ++i) {
                    Complex w = twiddles[i*step];
                    if constexpr (inverse) w.r = -w.r;
                    const Complex a = x[base+i], b = x[base+i+half]*w;
                    x[base+i] = a+b;
                    x[base+i+half] = a-b;
                }
            }
        }
        // Pre-scale the coefficients once, leaving both runtime transforms unscaled.
    }
};
} // namespace hrtf_detail

// Interleaved speaker bed -> headphone stereo. Takes one hop of latency,
// independent of callback size. Feed zeroes to drain the tail when offline.
// Re-prepare only on the control thread with processing quiesced.
struct Binaural {
    using FFT = hrtf_detail::Transform;
    using Sample = hrtf_detail::Complex;
    static constexpr unsigned latencyFrames = FFT::hop;
    static constexpr unsigned maxChannels = 64, maxTaps = 8192;

    bool prepare(const Layout& layout, unsigned sampleRate, const wchar_t* sofaPath) try {
        channels_ = 0;
        if (!layout.count || layout.count > maxChannels || layout.order ||
            layout.count > sizeof(layout.speakers)/sizeof(layout.speakers[0]) ||
            sampleRate < 8000 || sampleRate > 192000) return false;
        hrtf_detail::Sofa sofa;
        if (!sofa.load(sofaPath, sampleRate)) return false;
        const unsigned taps = unsigned(sofa.length);
        std::vector<float> ir(layout.count*2*taps);
        std::array<float, maxChannels*2> delays{};
        float minimum = 0, maximum = 0;
        for (unsigned c = 0; c < layout.count; ++c) {
            const auto& s = layout.speakers[c];
            if (!std::isfinite(s.az) || !std::isfinite(s.el) || std::abs(s.el) > 90) return false;
            // SOFA XYZ looks forward, left, up. Game azimuth grows to the right.
            constexpr float rad = .01745329251994329577f;
            const float az = s.lfe ? 0.f : s.az*rad, el = s.lfe ? 0.f : s.el*rad;
            float* left = ir.data()+2*c*taps;
            sofa.filter(sofa.handle, std::cos(az)*std::cos(el), -std::sin(az)*std::cos(el),
                        std::sin(el), left, left+taps, &delays[2*c], &delays[2*c+1]);
            for (unsigned ear = 0; ear < 2; ++ear) {
                // mysofa_getfilter_float returns seconds, unlike its integer variant.
                float& d = delays[2*c+ear];
                d *= sampleRate;
                if (!std::isfinite(d) || std::abs(d) > maxTaps) return false;
                if (d < minimum) minimum = d;
                if (d > maximum) maximum = d;
            }
        }
        const unsigned total = taps + unsigned(std::ceil(maximum-minimum));
        if (total > maxTaps) return false;
        std::vector<float> delayed(layout.count*2*total);
        for (unsigned j = 0; j < layout.count*2; ++j) {
            // Preserve interaural delay and shift any noncausal dataset as a unit.
            const float delay = delays[j] - minimum;
            const unsigned whole = unsigned(delay);
            const float frac = delay - whole;
            float* dest = delayed.data()+j*total+whole;
            for (unsigned k = 0; k < taps; ++k) {
                const float x = ir[j*taps+k];
                dest[k] += x*(1-frac);
                if (frac > 0) dest[k+1] += x*frac;
            }
        }
        return prepareImpulses(layout.count, total, delayed.data());
    } catch (...) {
        channels_ = 0;
        return false;
    }

    // Channel-major pairs of contiguous FIRs [0L taps][0R taps][1L taps]...
    // Also permits testing the convolution independently of any SOFA asset.
    bool prepareImpulses(unsigned channels, unsigned taps, const float* impulses) try {
        channels_ = 0;
        if (!channels || channels > maxChannels || !taps || taps > maxTaps || !impulses)
            return false;
        fft_.prepare();
        parts_ = (taps + FFT::hop - 1) / FFT::hop;
        filters_.assign(channels*parts_, {});
        future_.assign(parts_, {});
        input_.assign(channels*FFT::hop, 0.f);
        for (unsigned c = 0; c < channels; ++c) {
            const float* left = impulses+2*c*taps;
            const float* right = left+taps;
            bool active = false;
            for (unsigned p = 0; p < parts_; ++p) {
                auto& h = filters_[c*parts_+p];
                for (unsigned i = 0; i < FFT::hop; ++i) {
                    const unsigned k = p*FFT::hop + i;
                    if (k >= taps) break;
                    if (!std::isfinite(left[k]) || !std::isfinite(right[k]) ||
                        std::abs(left[k]) > 64 || std::abs(right[k]) > 64) return false;
                    active |= left[k] != 0 || right[k] != 0;
                    // The two real filters form one complex impulse. With mono
                    // input the inverse's real and imaginary parts are L and R.
                    h[i] = {left[k]/FFT::n, right[k]/FFT::n};
                }
                fft_.run<false>(h);
            }
            if (!active) return false;
        }
        pending_ = {};
        overlap_ = {};
        cursor_ = slot_ = 0;
        channels_ = channels;
        return true;
    } catch (...) {
        channels_ = 0;
        return false;
    }

    void process(const float* in, float* stereo, unsigned frames) noexcept {
        if (!stereo) return;
        if (!channels_ || !in) {
            std::memset(stereo, 0, size_t(frames)*2*sizeof(float));
            return;
        }
        while (frames) {
            const unsigned space = FFT::hop - cursor_;
            const unsigned count = frames < space ? frames : space;
            for (unsigned i = 0; i < count; ++i) {
                for (unsigned c = 0; c < channels_; ++c) {
                    const float x = *in++;
                    input_[c*FFT::hop+cursor_] = std::isfinite(x) ? x : 0.f;
                }
                *stereo++ = pending_[cursor_].l;
                *stereo++ = pending_[cursor_].r;
                ++cursor_;
            }
            if (cursor_ == FFT::hop) {
                render();
                cursor_ = 0;
            }
            frames -= count;
        }
    }

private:
    unsigned channels_ = 0, parts_ = 0, cursor_ = 0, slot_ = 0;
    FFT fft_;
    std::vector<FFT::Block> filters_, future_;
    std::vector<float> input_;
    std::array<Sample, FFT::hop> pending_{}, overlap_{};

    void render() noexcept {
        // Scatter contributions to future blocks. This needs one forward FFT
        // per non-silent speaker and one shared inverse per output hop.
        FFT::Block block;
        for (unsigned c = 0; c < channels_; ++c) {
            bool active = false;
            for (unsigned i = 0; i < FFT::hop; ++i) {
                const float x = input_[c*FFT::hop+i];
                block[i] = {x, 0.f};
                active |= x != 0.f;
            }
            if (!active) continue;
            std::memset(block.data()+FFT::hop, 0, FFT::hop*sizeof(Sample));
            fft_.run<false>(block);
            unsigned slot = slot_;
            for (unsigned p = 0; p < parts_; ++p) {
                auto& dst = future_[slot];
                const auto& filter = filters_[c*parts_+p];
                for (unsigned i = 0; i < FFT::n; ++i) dst[i] = dst[i]+block[i]*filter[i];
                if (++slot == parts_) slot = 0;
            }
        }
        auto& y = future_[slot_];
        fft_.run<true>(y);
        for (unsigned i = 0; i < FFT::hop; ++i) {
            pending_[i] = overlap_[i]+y[i];
            overlap_[i] = y[i+FFT::hop];
        }
        y = {};
        if (++slot_ == parts_) slot_ = 0;
    }
};

} // namespace spatial24
