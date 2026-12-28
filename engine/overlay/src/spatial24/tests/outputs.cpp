#include "../src/backends/binaural.h"
#include "../src/backends/recorder.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace spatial24;
#define CHECK(cond) do { if (!(cond)) { std::fprintf(stderr, "%s at %d\n", #cond, __LINE__); std::exit(1); } } while (false)

namespace {
constexpr unsigned sizes[] = {1, 17, 127, 256, 511, 5, 129, 512, 64, 43};
template<typename T>
T get(const unsigned char* source) {
    T value{};
    std::memcpy(&value, source, sizeof value);
    return value;
}

void checkRecording(unsigned channels) {
    constexpr unsigned rate = 48000, length = 65536*2 + 237;
    wchar_t temp[MAX_PATH+1]{};
    const DWORD n = GetTempPathW(MAX_PATH, temp);
    CHECK(n && n < MAX_PATH);
    const auto path = std::wstring(temp) + L"nexo-rf64-" + std::to_wstring(GetCurrentProcessId())
                    + L"-" + std::to_wstring(channels) + L".wav";
    Recorder rec;
    float samples[512*128]{};
    CHECK(!rec.push(samples, 1));
    CHECK(!rec.start(path.c_str(), 129, rate));
    CHECK(rec.start(path.c_str(), channels, rate));
    CHECK(!rec.push(nullptr, 1) && !rec.push(samples, 513));
    CHECK(!rec.start(path.c_str(), channels, rate));
    const auto value = [](unsigned i) { return (int(i%65521)-32760)/32768.f; };
    unsigned step = 0;
    for (unsigned frame = 0; frame < length;) {
        unsigned count = sizes[step++ % std::size(sizes)];
        if (count > length-frame) count = length-frame;
        for (unsigned j = 0; j < count*channels; ++j) samples[j] = value(frame*channels+j);
        while (!rec.push(samples, count)) {
            CHECK(rec.good());
            Sleep(1);
        }
        frame += count;
    }
    rec.stop();
    CHECK(rec.good() && rec.framesWritten() == length);
    CHECK(!rec.push(samples, 1));
    CHECK(!rec.start(path.c_str(), channels, rate)); // refuse overwrite
    FILE* f = nullptr;
    CHECK(!_wfopen_s(&f, path.c_str(), L"rb") && f);
    unsigned char h[116]{};
    CHECK(std::fread(h, 1, sizeof h, f) == sizeof h);
    CHECK(!std::memcmp(h, "RF64\xff\xff\xff\xffWAVEds64", 16));
    CHECK(get<unsigned>(h+16) == 28);
    CHECK(get<std::uint64_t>(h+20) == 108 + length*channels*4);
    CHECK(get<std::uint64_t>(h+28) == length*channels*4);
    CHECK(get<std::uint64_t>(h+36) == length);
    CHECK(!std::memcmp(h+48, "fmt ", 4));
    CHECK(get<unsigned short>(h+56) == 0xfffe && get<unsigned short>(h+58) == channels);
    CHECK(get<unsigned>(h+60) == rate && get<unsigned>(h+64) == rate*channels*4);
    CHECK(get<unsigned short>(h+68) == channels*4 && get<unsigned short>(h+70) == 32);
    CHECK(get<unsigned>(h+80) == 3 && get<unsigned>(h+104) == length);
    CHECK(!std::memcmp(h+108, "data\xff\xff\xff\xff", 8));
    for (unsigned i = 0; i < length*channels;) {
        unsigned count = length*channels-i;
        if (count > std::size(samples)) count = unsigned(std::size(samples));
        CHECK(std::fread(samples, sizeof(float), count, f) == count);
        for (unsigned j = 0; j < count; ++j) CHECK(samples[j] == value(i+j));
        i += count;
    }
    CHECK(std::fgetc(f) == EOF && !std::ferror(f));
    std::fclose(f);
    CHECK(DeleteFileW(path.c_str()));
    std::printf("RF64 %u channels, %u frames exact, two ring wraps\n", channels, length);
}

void checkConvolution(unsigned channels) {
    constexpr unsigned length = 1411, taps = 511, tail = taps+Binaural::latencyFrames;
    std::vector<float> ir(channels*2*taps), input((length+tail)*channels);
    std::vector<float> rendered((length+tail)*2);
    std::vector<double> expected(rendered.size());
    for (unsigned c = 0; c < channels; ++c) {
        for (unsigned ear = 0; ear < 2; ++ear) {
            auto* h = ir.data() + (c*2+ear)*taps;
            for (unsigned j = 0; j < taps; ++j)
                h[j] = float(std::cos((c+1)*(ear+1)*(j+1)*.017) * .002);
            h[ear ? 129 : 0] = .37f;
            h[taps-1] = -.1f;
            for (unsigned i = 0; i < length; ++i) {
                const float x = i == 0 ? .25f : float(.0123*std::sin(.17*(i+c*27)));
                input[i*channels+c] = x;
                for (unsigned k = 0; k < taps; ++k)
                    expected[2*(i+k+Binaural::latencyFrames)+ear] += double(x)*h[k];
            }
        }
    }
    Binaural b;
    CHECK(!b.prepareImpulses(65, taps, ir.data()));
    CHECK(!b.prepareImpulses(channels, 0, ir.data()));
    CHECK(b.prepareImpulses(channels, taps, ir.data()));
    unsigned step = 0;
    for (unsigned i = 0; i < length+tail;) {
        unsigned count = sizes[step++ % std::size(sizes)];
        if (count > length+tail-i) count = length+tail-i;
        b.process(input.data()+i*channels, rendered.data()+i*2, count);
        i += count;
    }
    double maximum = 0;
    for (unsigned i = 0; i < rendered.size(); ++i) {
        CHECK(std::isfinite(rendered[i]));
        const double error = std::abs(expected[i]-rendered[i]);
        if (error > maximum) maximum = error;
    }
    CHECK(maximum < 2.e-5);
    const auto start = std::chrono::steady_clock::now();
    for (unsigned n = 0; n < 375; ++n) b.process(input.data(), rendered.data(), 128);
    const auto ms = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    std::printf("HRTF synthetic %u channels, max error %.8g, 1s processed in %.1f ms\n", channels, maximum, ms);
    ir.front() = std::numeric_limits<float>::quiet_NaN();
    CHECK(!b.prepareImpulses(channels, taps, ir.data()));
    b.process(input.data(), rendered.data(), 512);
    for (unsigned i = 0; i < 1024; ++i) CHECK(rendered[i] == 0.f);
}

void checkSofa(const wchar_t* path) {
    Layout l{};
    l.count = 2;
    l.speakers[0].az = -90;
    l.speakers[1].az = 90;
    Binaural b;
    CHECK(!b.prepare(l, 48000, nullptr));
    if (!path) {
        std::puts("SOFA integration skipped (optional path argument)");
        return;
    }
    for (unsigned side = 0; side < 2; ++side) {
        CHECK(b.prepare(l, 48000, path));
        float in[1024]{}, out[1024]{};
        in[side] = 1;
        double energy[2]{};
        for (int block = 0; block < 17; ++block) {
            b.process(in, out, 512);
            in[side] = 0;
            for (unsigned i = 0; i < 1024; ++i) energy[i%2] += out[i]*out[i];
        }
        CHECK(energy[side] > energy[1-side] && energy[1-side] > 0);
    }
    std::puts("SOFA impulse lateralization passed");
}
} // namespace

int main(int argc, char** argv) {
    checkRecording(2);
    checkRecording(24);
    checkRecording(128);
    const auto large = rf64::header(128, 48000, 0x100000001ULL);
    CHECK(get<std::uint64_t>(large.data()+28) == 0x100000001ULL*512);
    CHECK(get<unsigned>(large.data()+104) == UINT32_MAX);
    checkConvolution(1);
    checkConvolution(24);
    checkConvolution(64);
    std::wstring path;
    if (argc > 1) {
        const int n = MultiByteToWideChar(CP_ACP, 0, argv[1], -1, nullptr, 0);
        CHECK(n > 0);
        path.resize(n);
        CHECK(MultiByteToWideChar(CP_ACP, 0, argv[1], -1, path.data(), n));
    }
    checkSofa(path.empty() ? nullptr : path.c_str());
}
