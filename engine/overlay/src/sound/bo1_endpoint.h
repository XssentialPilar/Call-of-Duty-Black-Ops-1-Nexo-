#pragma once
#include <cstdint>

namespace NexoEndpoint {
struct Format {
    unsigned channels{},rate{},mask{},tag{},bits{},validBits{},encoding{};
    bool operator==(const Format&) const =default;
    bool available() const noexcept {return channels && rate;}
};
struct Retry {
    std::uint32_t next{};
    unsigned failures{};
    bool due(std::uint32_t now) const noexcept {
        return !failures || std::int32_t(now-next)>=0;
    }
    void fail(std::uint32_t now) noexcept {
        if(failures<5)++failures;
        next=now+(250u<<(failures-1)); // 250 ms up to 4 s, including tick wrap.
    }
    void reset() noexcept {failures=0;}
};
inline unsigned offset(std::uint64_t played,unsigned count,bool loop,unsigned block) noexcept {
    if(!count || !block)return 0;
    if(loop)played%=count;
    if(played>=count)return count;
    return unsigned(played)/block*block;
}
} // namespace NexoEndpoint
