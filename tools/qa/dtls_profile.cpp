// Exercise the real Win32 DTLS transport using in-memory datagrams only.
#include "bo1_dtls.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <thread>
#include <utility>
#include <vector>

using NexoLan::Dtls;
using Byte = unsigned char;
using Packet = std::vector<Byte>;
using Pipe = std::deque<Packet>;

static void require(bool ok, const char *name)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", name);
        std::exit(1);
    }
}

static bool transmit(void *ctx, const Byte *data, size_t length)
{
    static_cast<Pipe *>(ctx)->emplace_back(data, data + length);
    return true;
}

struct Session {
    Dtls host, guest;
    Pipe toGuest, toHost;
    std::array<Byte, Dtls::maxPayload> plain{};
    bool verifyRequest = false;

    int step(Dtls &peer, Pipe &in)
    {
        if (in.empty()) return peer.step(nullptr, 0, plain.data(), plain.size());
        const Packet p = std::move(in.front());
        in.pop_front();
        if (!peer.ready()) {
            require(p.size() <= Dtls::handshakeMtu, "handshake MTU");
            if (!Dtls::isExchange(p.data(), p.size())) {
                require(Dtls::isRecord(p.data(), p.size()), "DTLS flight envelope");
                if (p[0] == 22 && p.size() > 13 && p[13] == 2 && p.size() >= 59 && p[27] == 0xcf && p[28] == 0x21) verifyRequest = true;
            }
        } else if (!Dtls::isProtected(p.data(), p.size())) {
            require(Dtls::isRecord(p.data(), p.size()) && p.size() <= Dtls::handshakeMtu,
                    "retry after peer finished");
        }
        return peer.step(p.data(), p.size(), plain.data(), plain.size());
    }

    void connect(bool loseFinalFlight = false)
    {
        const Byte secret[32]{1}, endpoint[6]{2}, binding[Dtls::bindingSize]{3};
        require(guest.init(false, secret, endpoint, transmit, &toHost, binding) &&
                host.init(true, secret, endpoint, transmit, &toGuest, binding), "startup");
        bool dropped = false;
        for (int i = 0; i < 1600; ++i) {
            require(step(guest, toGuest) == 0, "client handshake");
            if (loseFinalFlight && !dropped && !host.ready() && !toHost.empty() && toHost.front()[0] == 0x3e) {
                toHost.clear();
                dropped = true;
            }
            if (dropped && toHost.empty() && toGuest.empty()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(4));
            }
            require(step(host, toHost) == 0, "server handshake");
            if (host.ready() && guest.ready() && toHost.empty() && toGuest.empty()) break;
        }
        if (loseFinalFlight) require(dropped && host.ready(), "client Finished recovery");
        require(host.ready() && guest.ready() && verifyRequest, "HelloRetryRequest");
        for (auto *peer : { &host, &guest }) {
            Dtls::Negotiated n;
            require(peer->negotiated(n) && n.cid && (peer != &host || n.cookieVerified),
                    "CID and verified server cookie");
            require(!std::strcmp(n.protocol, "DTLSv1.3") && n.suiteId == 0x1303 &&
                    n.expansion == int(Dtls::maxExpansion) &&
                    n.maxIn == int(Dtls::maxPayload) && n.maxOut == int(Dtls::maxPayload),
                    "RFC 9147 X25519 PSK and CID");
        }
    }
};

int main()
{
    Session a, b;
    a.connect();
    b.connect(true);

    for (unsigned length : {1u, 15u, 16u, 17u, 48u, 128u, 512u, 1127u, unsigned(Dtls::maxPayload - 1), unsigned(Dtls::maxPayload)}) {
        Packet data(length, Byte(length));
        require(a.guest.write(data.data(), length) && a.toHost.size() == 1, "write");
        const auto &p = a.toHost.front();
        require(p.size() == Dtls::wireSize(length) && Dtls::isRecord(p.data(), p.size()) &&
                a.host.hasCid(p.data(), p.size()) && !b.host.hasCid(p.data(), p.size()), "CID routing");
        require(a.step(a.host, a.toHost) == int(length) &&
                !std::memcmp(a.plain.data(), data.data(), length), "payload round trip");
    }
    Pipe secondary;
    Byte probe = 7;
    require(a.host.writeProbe(&probe, 1, transmit, &secondary) &&
            a.step(a.guest, secondary) == 1 && a.plain[0] == probe, "alternate transport");
    std::puts("PASS DTLS 1.3 X25519-PSK ChaCha20-Poly1305, HRR cookie, CID, retry, 1-16354 bytes");
}
