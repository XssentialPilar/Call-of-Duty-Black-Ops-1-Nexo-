// Link this test and bo1_dtls.cpp with the same DTLS libraries as the game.
// All I/O stays in process. These fixed test keys never reach a real socket.
#include "../../engine/overlay/src/client/bo1_dtls.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <thread>
#include <vector>

namespace {
using NexoLan::Dtls;
using Packet = std::vector<unsigned char>;
using Clock = std::chrono::steady_clock;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "dtls.cpp:%d failed: %s\n", __LINE__, #x); std::exit(1); } } while (false)

struct Pipe {
    std::deque<Packet> packets;
    bool blocked = false;

    static bool send(void *user, const unsigned char *bytes, size_t size)
    {
        auto &pipe = *static_cast<Pipe *>(user);
        if (pipe.blocked)
            return false;
        CHECK(size && size <= Dtls::maxDatagram);
        pipe.packets.emplace_back(bytes, bytes + size);
        return true;
    }

    Packet pop()
    {
        CHECK(!packets.empty());
        Packet next = std::move(packets.front());
        packets.pop_front();
        return next;
    }
};

struct Peers {
    Pipe toHost, toPlayer;
    Dtls host, player;
    unsigned char plain[16384] = {};

    explicit Peers(bool matching, bool mismatchContext = false)
    {
        unsigned char key[32] = {0x23, 0x42, 0x61};
        const unsigned char client[6] = {192, 0, 2, 1, 12, 34};
        const unsigned char server[6] = {192, 0, 2, 2, 56, 78};
        unsigned char binding[Dtls::bindingSize] = {1, 2, 3};
        CHECK(host.init(true, key, client, Pipe::send, &toPlayer, binding));
        if (mismatchContext) binding[10] ^= 1;
        if (!matching)
            key[31] = 9;
        CHECK(player.init(false, key, server, Pipe::send, &toHost, binding));
        CHECK(!player.write(key, sizeof(key)) && !host.write(key, sizeof(key)));
        CHECK(!host.ready() && !player.ready());
    }

    int deliver(Dtls &peer, const Packet &packet)
    {
        return peer.step(packet.data(), packet.size(), plain, sizeof(plain));
    }

    void handshake(bool dropFirst)
    {
        CHECK(player.step(nullptr, 0, nullptr, 0) == 0);
        if (dropFirst) {
            toHost.pop();
            const auto deadline = Clock::now() + std::chrono::seconds(3);
            while (toHost.packets.empty() && Clock::now() < deadline) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                CHECK(player.step(nullptr, 0, nullptr, 0) == 0);
            }
        }
        for (int i=1;i<=4;++i) {
            const Packet flight = (i%2 ? toHost : toPlayer).pop();
            CHECK(Dtls::isExchange(flight.data(),flight.size()) && flight[8]==i && flight.size()<=355);
            CHECK(deliver(i%2 ? host : player,flight)==0);
            CHECK(!host.ready() && !player.ready());
            if (i==3 && dropFirst) {
                const Packet reply=toPlayer.pop();
                CHECK(deliver(host,flight)==0 && !toPlayer.packets.empty() && reply==toPlayer.packets.front());
            }
        }
        if (dropFirst) {
            const Packet lostHello = toHost.pop();
            CHECK(lostHello.size()>=14 && lostHello[13]==1);
            const auto stop = Clock::now() + std::chrono::seconds(3);
            while (toHost.packets.empty() && Clock::now() < stop) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                CHECK(player.step(nullptr,0,nullptr,0)==0);
            }
        }
        const Packet first = toHost.pop();
        CHECK(first.size() <= Dtls::handshakeMtu && deliver(host, first) == 0);
        const Packet challenge = toPlayer.pop();
        CHECK(challenge.size() >= 14 && challenge[13] == 2 && challenge.size() >= 59 && challenge[27] == 0xcf); // DTLS HelloRetryRequest
        CHECK(!host.ready() && deliver(player, challenge) == 0 && !player.ready());
        const auto deadline = Clock::now() + std::chrono::seconds(12);
        while ((!host.ready() || !player.ready()) && !host.failed() && !player.failed()) {
            CHECK(Clock::now() < deadline);
            if (toPlayer.packets.empty() && toHost.packets.empty()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                CHECK(player.step(nullptr, 0, nullptr, 0) <= 0);
                CHECK(host.step(nullptr, 0, nullptr, 0) <= 0);
                continue;
            }
            if (!toHost.packets.empty()) {
                const Packet packet = toHost.pop();
                CHECK(packet.size() <= Dtls::handshakeMtu && deliver(host, packet) <= 0);
            }
            if (!toPlayer.packets.empty()) {
                const Packet packet = toPlayer.pop();
                CHECK(packet.size() <= Dtls::handshakeMtu && deliver(player, packet) <= 0);
            }
        }
        // DTLS 1.3 sends an encrypted ACK after the client Finished.
        while (player.ready() && !toPlayer.packets.empty())
            CHECK(deliver(player, toPlayer.pop()) == 0);
    }

    void messages()
    {
        CHECK(host.ready() && player.ready() && !host.failed() && !player.failed());
        Dtls::Negotiated info{};
        for(auto *tls : {&host,&player}) {
            CHECK(tls->negotiated(info) && !std::strcmp(info.library,"5.9.6") && !std::strcmp(info.crypto,"1.1.2"));
            CHECK(!std::strcmp(info.protocol,"DTLSv1.3") && info.suiteId==0x1303 && info.cid && info.expansion==Dtls::maxExpansion);
        }
        std::printf("DTLS: wolfSSL %s TF-PSA-Crypto %s J-PAKE %s %s\n", info.library,info.crypto,info.protocol,info.suite);
        for (size_t length : {1, 1400, 1435, 1436, int(Dtls::maxPayload)}) {
            const Packet source(length, 0x5a);
            CHECK(player.write(source.data(), source.size()));
            const Packet wire = toHost.pop();
            CHECK(wire.size() == Dtls::wireSize(length));
            if (length >= 32)
                CHECK(std::search(wire.begin(), wire.end(), source.begin(), source.end()) == wire.end());
            CHECK(deliver(host, wire) == static_cast<int>(length));
            CHECK(std::equal(source.begin(), source.end(), plain));
            CHECK(deliver(host, wire) == 0 && host.ready());
            CHECK(host.write(source.data(), length));
            CHECK(deliver(player, toPlayer.pop()) == static_cast<int>(length));
            CHECK(std::equal(source.begin(), source.end(), plain));
        }
        Packet source(Dtls::maxPayload+1, 0x33);
        CHECK(!player.write(source.data(), source.size()) && player.ready());
        CHECK(player.write(source.data(), 20) && player.write(source.data(), 30));
        const Packet late = toHost.pop();
        CHECK(deliver(host, toHost.pop()) == 30);
        CHECK(deliver(host, late) == 20 && deliver(host, late) == 0);
        toHost.blocked = true;
        CHECK(player.write(source.data(), 60));
        CHECK(!player.write(source.data(), 40) && player.ready());
        CHECK(player.step(nullptr, 0, nullptr, 0) == 0 && toHost.packets.empty());
        toHost.blocked = false;
        CHECK(player.step(nullptr, 0, nullptr, 0) == 0);
        CHECK(deliver(host, toHost.pop()) == 60 && toHost.packets.empty());
    }
};
} // namespace

int main()
{
    CHECK(Dtls::initialize());
    Peers valid(true);
    valid.handshake(true);
    valid.messages();
    std::puts("DTLS: cookie, retransmission, bidirectional payloads, replay, reordering, backpressure OK");
    Peers invalid(false);
    invalid.handshake(false);
    CHECK(!invalid.host.ready() && !invalid.player.ready());
    CHECK(invalid.host.failed() || invalid.player.failed());
    std::puts("DTLS: different PSKs rejected OK");
    Peers context(true,true);
    context.handshake(false);
    CHECK(!context.host.ready() && !context.player.ready());
    CHECK(context.host.failed() || context.player.failed());
    std::puts("DTLS: session binding mismatch rejected OK");
    for(int restart=0;restart<12;++restart) {
        Peers reopened(true);
        reopened.handshake(false);
        CHECK(reopened.host.ready() && reopened.player.ready());
    }
    std::puts("DTLS: 12 fresh connections after failures OK");
}
