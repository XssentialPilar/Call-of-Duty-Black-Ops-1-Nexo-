#pragma once

#include <stddef.h>
#include <memory>

namespace NexoLan {

// One connection per remote endpoint. Calls, including Send, stay on the
// transport thread. Send must consume the datagram before returning true.
class Dtls {
public:
    using Send = bool (*)(void *, const unsigned char *, size_t);

    // Called on the main thread before scheduling any transport workers.
    static bool initialize();
    static bool deriveBridge(const unsigned char *key,const char *domain,int n,unsigned char *out);
    static constexpr size_t bindingSize = 84; // accepted, stable offer fields
    // RFC 9147 unified header, CID, 16-bit sequence and length, AEAD tag,
    // and one encrypted inner content type. No application record padding.
    static constexpr size_t cidSize = 8, headerSize = 5 + cidSize;
    static constexpr size_t tagSize = 16, maxExpansion = headerSize + tagSize + 1;
    static constexpr size_t maxDatagram = 16384, maxPayload = maxDatagram - maxExpansion;
    static constexpr unsigned handshakeMtu = 1180;
    static constexpr unsigned char recordType = 0x3f; // epoch 3
    static constexpr size_t wireSize(size_t n) {
        return n <= maxPayload ? n + maxExpansion : 0;
    }
    static bool isExchange(const unsigned char *data, size_t length);
    static bool isRecord(const unsigned char *data, size_t length);
    static bool isProtected(const unsigned char *data, size_t length);
    // Demultiplexing hint only. A positive match never authorizes a new
    // address. Only a fresh authenticated record may change the return path.
    bool hasCid(const unsigned char *data, size_t length) const;
    Dtls();
    ~Dtls();
    Dtls(const Dtls &) = delete;
    Dtls &operator=(const Dtls &) = delete;

    // The server binds its HelloRetryRequest cookie to the client's IP and port.
    bool init(bool server, const unsigned char key[32], const unsigned char identity[6],
              Send send, void *user, const unsigned char binding[bindingSize]);
    bool ready() const;
    bool failed() const;

    // Runtime values for opt-in QA. No session material leaves the TLS object.
    struct Negotiated {
        const char *library = nullptr;
        const char *crypto = nullptr;
        const char *protocol = nullptr;
        const char *suite = nullptr;
        int suiteId = 0, expansion = 0, maxIn = 0, maxOut = 0;
        bool cid = false, cookieVerified = false;
    };
    bool negotiated(Negotiated &info) const;

    // One UDP datagram or (nullptr, 0) for timers. Use a maxPayload-byte receive
    // buffer for input. Returns the payload size, 0 if idle, or < 0 on failure.
    int step(const unsigned char *packet, size_t length, unsigned char *plain, size_t capacity);
    bool write(const unsigned char *plain, size_t length);
    // Small cosmetic updates may be dropped. They must neither flush a
    // queued game record nor occupy the retry buffer if the link is busy.
    bool writeOptional(const unsigned char *plain, size_t length);
    // A path check may be dropped. Never redirect a pending game record to
    // a test path, or leave a test packet in the application's retry buffer.
    bool writeProbe(const unsigned char *plain, size_t length, Send deliver, void *context);

private:
    struct State;
    std::unique_ptr<State> state;
    bool broken = false;
};

} // namespace NexoLan
