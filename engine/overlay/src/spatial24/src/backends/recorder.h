#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <thread>

namespace spatial24 {

// RF64 with a ds64 table, WAVEFORMATEXTENSIBLE IEEE float and a fact chunk.
// Little endian Win32. Do not depend on the engine's struct packing mode.
namespace rf64 {
using Header = std::array<unsigned char, 116>;
inline Header header(unsigned channels, unsigned rate, std::uint64_t frames) noexcept {
    static_assert(sizeof(float) == 4);
    Header h{};
    const auto put = [&](unsigned pos, auto value) { std::memcpy(h.data()+pos, &value, sizeof value); };
    const unsigned stride = channels * 4;
    const std::uint64_t bytes = frames * stride;
    std::memcpy(h.data(), "RF64\xff\xff\xff\xffWAVEds64", 16);
    put(16, 28u);
    put(20, bytes + std::uint64_t(h.size() - 8));
    put(28, bytes);
    put(36, frames);
    // tableLength = 0, because there are no additional oversized chunks.
    std::memcpy(h.data()+48, "fmt ", 4);
    put(52, 40u);
    put(56, std::uint16_t(0xfffe));
    put(58, std::uint16_t(channels));
    put(60, rate);
    put(64, rate * stride);
    put(68, std::uint16_t(stride));
    put(70, std::uint16_t(32));
    put(72, std::uint16_t(22));
    put(74, std::uint16_t(32));
    // A count alone cannot describe a custom 3D bus. Preserve the supplied
    // order without falsely claiming Windows' predefined surround positions.
    put(76, channels == 1 ? 4u : channels == 2 ? 3u : 0u);
    constexpr unsigned char ieeeFloat[16] = {
        3,0,0,0, 0,0, 0x10,0, 0x80,0, 0,0xaa,0,0x38,0x9b,0x71
    };
    std::memcpy(h.data()+80, ieeeFloat, sizeof ieeeFloat);
    std::memcpy(h.data()+96, "fact", 4);
    put(100, 4u);
    put(104, frames > UINT32_MAX ? UINT32_MAX : std::uint32_t(frames));
    std::memcpy(h.data()+108, "data\xff\xff\xff\xff", 8);
    return h;
}
} // namespace rf64

// Exactly one audio producer. Run start/stop/destruction on a control thread,
// outside DllMain. stop closes admission, drains accepted frames and joins.
// A false return from push accepts zero frames. Live clients can report an
// overrun and continue playing. Offline clients can retry while good() is true.
struct Recorder {
    Recorder() = default;
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;
    ~Recorder() { stop(); }

    bool start(const wchar_t* path, unsigned channels, unsigned sampleRate) {
        if (worker_.joinable()) return false;
        ok_.store(false);
        if (!path || !*path || channels == 0 || channels > 128 ||
            sampleRate < 8000 || sampleRate > 192000) return false;
        ring_.reset(new (std::nothrow) float[capacity * channels]());
        if (!ring_) return false;
        // No overwrite, even if a timestamp or user-provided name collides.
        file_ = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (file_ == INVALID_HANDLE_VALUE) {
            ring_.reset();
            return false;
        }
        channels_ = channels;
        rate_ = sampleRate;
        written_ = 0;
        head_.store(0);
        tail_.store(0);
        const auto initial = rf64::header(channels, sampleRate, 0);
        if (writeAll(initial.data(), DWORD(initial.size()))) {
            ok_.store(true);
            gate_.store(0);
            try {
                worker_ = std::thread(&Recorder::drain, this);
                return true;
            } catch (...) {
                gate_.store(closed);
                ok_.store(false);
            }
        }
        CloseHandle(file_);
        file_ = INVALID_HANDLE_VALUE;
        ring_.reset();
        return false;
    }

    bool push(const float* input, unsigned frames) noexcept {
        unsigned expected = 0;
        if (!input || !frames || frames > 512 ||
            !gate_.compare_exchange_strong(expected, producing, std::memory_order_acquire))
            return false;
        const auto head = head_.load(std::memory_order_relaxed);
        const auto used = head - tail_.load(std::memory_order_acquire);
        const bool accept = good() && used <= capacity - frames;
        if (accept) {
            const auto pos = head & (capacity - 1);
            const auto first = frames < capacity - pos ? frames : capacity - pos;
            std::memcpy(ring_.get()+pos*channels_, input, first*channels_*sizeof(float));
            if (frames != first)
                std::memcpy(ring_.get(), input+first*channels_, (frames-first)*channels_*sizeof(float));
            head_.store(head + frames, std::memory_order_release);
        }
        gate_.fetch_and(~producing, std::memory_order_release);
        return accept;
    }

    void stop() {
        if (!worker_.joinable()) return;
        gate_.fetch_or(closed, std::memory_order_acq_rel);
        worker_.join();
        // On I/O failure drain() may have exited during the last push.
        while (gate_.load(std::memory_order_acquire) & producing) Sleep(1);
        ring_.reset();
    }
    bool good() const noexcept { return ok_.load(std::memory_order_acquire); }
    // Only read after stop() has joined the writer.
    std::uint64_t framesWritten() const noexcept { return written_; }

private:
    static constexpr unsigned capacity = 65536, closed = 1, producing = 2;
    static_assert(std::atomic<unsigned>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    // Unsigned subtraction stays valid across counter wrap at 2^32 frames.
    std::atomic<unsigned> head_{0}, tail_{0}, gate_{closed};
    std::atomic<bool> ok_{false};
    std::unique_ptr<float[]> ring_;
    std::thread worker_;
    HANDLE file_ = INVALID_HANDLE_VALUE;
    unsigned channels_ = 0, rate_ = 0;
    std::uint64_t written_ = 0;

    bool writeAll(const void* source, DWORD size) noexcept {
        auto p = static_cast<const unsigned char*>(source);
        while (size) {
            DWORD n = 0;
            if (!WriteFile(file_, p, size, &n, nullptr) || !n) return false;
            size -= n;
            p += n;
        }
        return true;
    }

    void drain() noexcept {
        auto tail = tail_.load(std::memory_order_relaxed);
        for (;;) {
            // Read the admission gate before the cursor so the final publish
            // cannot be missed when stop overlaps an in-flight audio block.
            const bool done = gate_.load(std::memory_order_acquire) == closed;
            const auto available = head_.load(std::memory_order_acquire) - tail;
            if (!available) {
                if (done) break;
                Sleep(2);
                continue;
            }
            const unsigned pos = tail & (capacity - 1);
            const unsigned count = available < capacity - pos ? available : capacity - pos;
            if (!writeAll(ring_.get()+pos*channels_, DWORD(count*channels_*sizeof(float)))) {
                ok_.store(false);
                break;
            }
            written_ += count;
            tail += count;
            tail_.store(tail, std::memory_order_release);
        }
        const auto finalHeader = rf64::header(channels_, rate_, written_);
        if (!good()) {
            // Discard an incomplete disk write, keeping the valid audio prefix.
            LARGE_INTEGER end{};
            end.QuadPart = LONGLONG(finalHeader.size() + written_*channels_*sizeof(float));
            if (SetFilePointerEx(file_, end, nullptr, FILE_BEGIN)) SetEndOfFile(file_);
        }
        if (!SetFilePointerEx(file_, LARGE_INTEGER{}, nullptr, FILE_BEGIN) ||
            !writeAll(finalHeader.data(), DWORD(finalHeader.size())) ||
            !FlushFileBuffers(file_)) ok_.store(false);
        if (!CloseHandle(file_)) ok_.store(false);
        file_ = INVALID_HANDLE_VALUE;
    }
};

} // namespace spatial24
