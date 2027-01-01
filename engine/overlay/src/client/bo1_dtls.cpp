#include "bo1_network_version.h"
#include "bo1_dtls.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#define mp_rand nexo_wolf_mp_rand
#include <wolfssl/options.h>
#include <wolfssl/ssl.h>
#include <wolfssl/version.h>
#undef mp_rand
#include <mbedtls/threading.h>
#include "bo1_pake.h"
#include <atomic>
extern "C" {
#include <tf-psa-crypto/version.h>
}
#include <mbedtls/platform_util.h>
#include <mbedtls/version.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <new>
#include <utility>

namespace NexoLan {
namespace {
constexpr size_t kMaxPayload = Dtls::maxPayload;
constexpr size_t kMaxDatagram = Dtls::maxDatagram;
#if !defined(WOLFSSL_DTLS13) || !defined(WOLFSSL_NO_TLS12) || !defined(WOLFSSL_SEND_HRR_COOKIE) || \
    !defined(WOLFSSL_DTLS_CID) || !defined(HAVE_CURVE25519) || defined(NO_PSK) || \
    defined(WOLFSSL_EARLY_DATA) || defined(HAVE_SESSION_TICKET)
#error Incorrect DTLS 1.3 provider settings
#endif
static_assert(LIBWOLFSSL_VERSION_HEX == 0x05009006);
constexpr char kSuite[] = "TLS13-CHACHA20-POLY1305-SHA256";
constexpr int kSuiteId = 0x1303;
constexpr auto &kPskIdentity = NexoVersion::psk;
constexpr auto &kExchange = NexoVersion::exchange;
constexpr size_t kHeader = 9 + 16; // protocol, flight, client nonce
constexpr size_t kNonce = 20;
static_assert(MBEDTLS_VERSION_NUMBER == 0x04010200 && TF_PSA_CRYPTO_VERSION_NUMBER == 0x01010200,
              "Update the supported Nexo DTLS profile and tests when changing either library");
#if !defined(MBEDTLS_THREADING_C) || !defined(MBEDTLS_THREADING_ALT)
#error Nexo requires the Win32 TF-PSA-Crypto threading backend
#endif

std::atomic<unsigned> activeStates{0};
struct Runtime {
    bool ready = false;
    Runtime()
    {
        mbedtls_threading_set_alt(
            [](SRWLOCK *m) { InitializeSRWLock(m); return 0; },
            [](SRWLOCK *) {},
            [](SRWLOCK *m) { AcquireSRWLockExclusive(m); return 0; },
            [](SRWLOCK *m) { ReleaseSRWLockExclusive(m); return 0; },
            [](CONDITION_VARIABLE *c) { InitializeConditionVariable(c); return 0; },
            [](CONDITION_VARIABLE *) {},
            [](CONDITION_VARIABLE *c) { WakeConditionVariable(c); return 0; },
            [](CONDITION_VARIABLE *c) { WakeAllConditionVariable(c); return 0; },
            [](CONDITION_VARIABLE *c, SRWLOCK *m) {
                return SleepConditionVariableSRW(c,m,INFINITE,0) ? 0 : MBEDTLS_ERR_THREADING_USAGE_ERROR;
            });
        ready = mbedtls_version_get_number() == MBEDTLS_VERSION_NUMBER &&
                tf_psa_crypto_version_get_number() == TF_PSA_CRYPTO_VERSION_NUMBER &&
                psa_crypto_init() == PSA_SUCCESS &&
                wolfSSL_lib_version_hex() == LIBWOLFSSL_VERSION_HEX &&
                wolfSSL_Init() == WOLFSSL_SUCCESS;
    }
    ~Runtime()
    {
        // Do not dismantle PSA while a cancelled worker still owns a channel.
        if (activeStates.load()) return;
        if (ready) { wolfSSL_Cleanup(); mbedtls_psa_crypto_free(); }
        mbedtls_threading_free_alt();
    }
};
struct Active {
    Active() { ++activeStates; }
    ~Active() { --activeStates; }
};
bool waiting(WOLFSSL *ssl, int result)
{
    const int error = wolfSSL_get_error(ssl, result);
    return error == WOLFSSL_ERROR_WANT_READ || error == WOLFSSL_ERROR_WANT_WRITE;
}
} // namespace

bool Dtls::deriveBridge(const unsigned char *key,const char *domain,int n,unsigned char *out){
    if(!key || !domain || !out || n<=0 || n>=64 || !Dtls::initialize())return false;
    // RFC 5869, distinct labels for the greeting, directions, tag and
    // authenticated path control. The input is random, never a password.
    psa_key_derivation_operation_t op=PSA_KEY_DERIVATION_OPERATION_INIT;
    const bool ok=psa_key_derivation_setup(&op,PSA_ALG_HKDF(PSA_ALG_SHA_256))==PSA_SUCCESS &&
        psa_key_derivation_input_bytes(&op,PSA_KEY_DERIVATION_INPUT_SALT,
            NexoVersion::admission,sizeof NexoVersion::admission-1)==PSA_SUCCESS &&
        psa_key_derivation_input_bytes(&op,PSA_KEY_DERIVATION_INPUT_SECRET,key,32)==PSA_SUCCESS &&
        psa_key_derivation_input_bytes(&op,PSA_KEY_DERIVATION_INPUT_INFO,
            reinterpret_cast<const unsigned char*>(domain),size_t(n))==PSA_SUCCESS &&
        psa_key_derivation_output_bytes(&op,out,32)==PSA_SUCCESS;
    psa_key_derivation_abort(&op);
    if(!ok)SecureZeroMemory(out,32);
    return ok;
}

bool Dtls::initialize()
{
    static Runtime runtime;
    return runtime.ready;
}

bool Dtls::isExchange(const unsigned char *data, size_t length)
{
    return data && length >= 8 && std::memcmp(data, kExchange, 8) == 0;
}

bool Dtls::isProtected(const unsigned char *data, size_t length)
{
    return data && length >= wireSize(1) && length <= maxDatagram &&
           (data[0] & 0xfc) == 0x3c &&
           size_t(data[headerSize - 2]) * 256 + data[headerSize - 1] == length - headerSize;
}

bool Dtls::isRecord(const unsigned char *data, size_t length)
{
    if (!data || !length || length > maxDatagram) return false;
    if (isProtected(data, length)) return true;
    if (length > handshakeMtu) return false;
    // RFC 9147 section 4. The initial plaintext flight uses the legacy
    // record version. A flight can contain multiple encrypted records.
    while (length) {
        size_t header = 13;
        if ((data[0] & 0xec) == 0x2c)
            header = (data[0] & 0x10) ? headerSize : 5;
        else if (length < 13 || (data[0] != 21 && data[0] != 22 && data[0] != 26) ||
                 data[1] != 0xfe || (data[2] != 0xff && data[2] != 0xfd) || data[3] || data[4])
            return false;
        if (length < header) return false;
        const size_t n = header + size_t(data[header - 2]) * 256 + data[header - 1];
        if (n <= header || n > length) return false;
        data += n;
        length -= n;
    }
    return true;
}

struct Dtls::State {
    using Clock = std::chrono::steady_clock;
    Active active;
    Pake pake;
    unsigned char psk[32]{};
    unsigned char binding[bindingSize]{};
    unsigned char flight[kHeader + Pake::maxSize(1)]{};
    size_t flightLength = 0;
    unsigned expected = 0;
    Clock::time_point retry{};
    unsigned delay = 300;
    bool configured = false;
    WOLFSSL_CTX *config = nullptr;
    WOLFSSL *ssl = nullptr;
    bool pskUsed = false;
    Clock::time_point timeout{};
    Send send = nullptr;
    void *user = nullptr;
    bool server = false;
    bool established = false;
    bool cookieVerified = false;
    unsigned char cid[cidSize]{};
    unsigned char endpoint[6];
    const unsigned char *input = nullptr;
    size_t inputSize = 0;
    unsigned char pending[kMaxDatagram];
    size_t pendingSize = 0;
    Clock::time_point pendingSince{};

    ~State()
    {
        if (ssl) wolfSSL_free(ssl);
        if (config) wolfSSL_CTX_free(config);
        SecureZeroMemory(psk, sizeof psk);
        SecureZeroMemory(pending, sizeof pending);
        SecureZeroMemory(binding, sizeof binding);
        SecureZeroMemory(flight, sizeof flight);
        SecureZeroMemory(endpoint, sizeof endpoint);
        SecureZeroMemory(cid, sizeof cid);
    }

    static unsigned provide(WOLFSSL *ssl, unsigned char *key, unsigned capacity, const char **suite)
    {
        auto *s = static_cast<State *>(wolfSSL_GetIOReadCtx(ssl));
        if (!s || s->established || !key || !suite || capacity < sizeof s->psk) return 0;
        std::memcpy(key, s->psk, sizeof s->psk);
        *suite = kSuite;
        s->pskUsed = true;
        return sizeof s->psk;
    }

    static unsigned clientPsk(WOLFSSL *ssl, const char *, char *name, unsigned size,
                              unsigned char *key, unsigned capacity, const char **suite)
    {
        if (!name || size < sizeof kPskIdentity) return 0;
        std::memcpy(name, kPskIdentity, sizeof kPskIdentity);
        return provide(ssl, key, capacity, suite);
    }

    static unsigned serverPsk(WOLFSSL *ssl, const char *name, unsigned char *key,
                              unsigned capacity, const char **suite)
    {
        if (!name || std::strcmp(name, reinterpret_cast<const char *>(kPskIdentity))) return 0;
        return provide(ssl, key, capacity, suite);
    }

    static int receive(WOLFSSL *, char *dst, int capacity, void *ctx)
    {
        auto &s = *static_cast<State *>(ctx);
        const size_t n = s.inputSize;
        s.inputSize = 0;
        if (!n || capacity <= 0 || n > size_t(capacity)) return WOLFSSL_CBIO_ERR_WANT_READ;
        std::memcpy(dst, s.input, n);
        return int(n);
    }

    static int transmit(WOLFSSL *, char *bytes, int size, void *ctx)
    {
        auto &s = *static_cast<State *>(ctx);
        auto *data = reinterpret_cast<const unsigned char *>(bytes);
        if (size <= 0 || size_t(size) > (s.established ? kMaxDatagram : handshakeMtu))
            return WOLFSSL_CBIO_ERR_GENERAL;
        if (s.pendingSize) return WOLFSSL_CBIO_ERR_WANT_WRITE;
        // RFC 8446 section 4.1.3. Require the actual HRR on the wire in
        // addition to successful cookie verification by the DTLS provider.
        static constexpr unsigned char hrr[] = {
            0xcf,0x21,0xad,0x74,0xe5,0x9a,0x61,0x11,0xbe,0x1d,0x8c,0x02,0x1e,0x65,0xb8,0x91,
            0xc2,0xa2,0x11,0x16,0x7a,0xbb,0x8c,0x5e,0x07,0x9e,0x09,0xe2,0xc8,0xa8,0x33,0x9c};
        if (s.server && !s.established && size >= 59 && data[0] == 22 && data[13] == 2 &&
            std::memcmp(data + 27, hrr, sizeof hrr) == 0) s.cookieVerified = true;
        if (!s.send(s.user, data, size_t(size))) {
            if (!s.established) return WOLFSSL_CBIO_ERR_WANT_WRITE;
            std::memcpy(s.pending, data, size_t(size));
            s.pendingSize = size_t(size);
            s.pendingSince = Clock::now();
        }
        return size;
    }

    bool flush()
    {
        if (!pendingSize)
            return true;
        // A stalled game datagram also blocks writeProbe(). Bound its
        // lifetime from the first failed send, even across repeated retries.
        // Leave handshake flights and alerts on their existing retry path.
        if (isProtected(pending, pendingSize) &&
            Clock::now() - pendingSince > std::chrono::milliseconds(500))
            mbedtls_platform_zeroize(pending, pendingSize);
        else if (!send(user, pending, pendingSize))
            return false;
        pendingSize = 0;
        return true;
    }

    bool configure()
    {
        if (!pake.finish(psk, binding, sizeof binding) ||
            psa_generate_random(cid, sizeof cid) != PSA_SUCCESS) return false;
        config = wolfSSL_CTX_new(server ? wolfDTLSv1_3_server_method() : wolfDTLSv1_3_client_method());
        if (!config) return false;
        wolfSSL_CTX_SetIORecv(config, receive);
        wolfSSL_CTX_SetIOSend(config, transmit);
        if (server) wolfSSL_CTX_set_psk_server_tls13_callback(config, serverPsk);
        else wolfSSL_CTX_set_psk_client_tls13_callback(config, clientPsk);
        if (wolfSSL_CTX_set_cipher_list(config, kSuite) != WOLFSSL_SUCCESS ||
            wolfSSL_CTX_only_dhe_psk(config) != 0 || wolfSSL_CTX_require_psk(config) != 0)
            return false;
        ssl = wolfSSL_new(config);
        if (!ssl) return false;
        wolfSSL_SetIOReadCtx(ssl, this);
        wolfSSL_SetIOWriteCtx(ssl, this);
        wolfSSL_dtls_set_using_nonblock(ssl, 1);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        std::memcpy(&addr.sin_addr, endpoint, 4);
        std::memcpy(&addr.sin_port, endpoint + 4, 2);
        int group = WOLFSSL_ECC_X25519;
        if (wolfSSL_dtls_set_peer(ssl, &addr, sizeof addr) != WOLFSSL_SUCCESS ||
            wolfSSL_dtls_set_mtu(ssl, handshakeMtu) != WOLFSSL_SUCCESS ||
            wolfSSL_set_groups(ssl, &group, 1) != WOLFSSL_SUCCESS ||
            wolfSSL_dtls_cid_use(ssl) != WOLFSSL_SUCCESS ||
            wolfSSL_dtls_cid_set(ssl, cid, sizeof cid) != WOLFSSL_SUCCESS)
            return false;
        if (server) {
            // wolfSSL binds the HRR cookie to the peer address and ClientHello.
            return wolfSSL_send_hrr_cookie(ssl, nullptr, 0) == WOLFSSL_SUCCESS;
        }
        return wolfSSL_UseKeyShare(ssl, WOLFSSL_ECC_X25519) == WOLFSSL_SUCCESS;
    }

    // Two J-PAKE rounds. Cache public PSA outputs for loss recovery.
    bool buildFlight(unsigned index)
    {
        std::memcpy(flight, kExchange, 8);
        flight[8] = static_cast<unsigned char>(index);
        std::memcpy(flight + 9, binding + kNonce, 16);
        size_t n = 0;
        if (!pake.output((index + 1) / 2, flight + kHeader, sizeof flight - kHeader, n))
            return false;
        flightLength = kHeader + n;
        delay = 300;
        return true;
    }

    void resend()
    {
        send(user, flight, flightLength);
        retry = Clock::now() + std::chrono::milliseconds(delay);
        if (delay < 2400) delay *= 2;
    }

    int exchange(const unsigned char *packet, size_t n)
    {
        if (!server && !flightLength) {
            if (!buildFlight(1)) return -1;
            resend();
            return 0;
        }
        if (!packet || n <= kHeader || !isExchange(packet, n) ||
            std::memcmp(packet + 9, binding + kNonce, 16) != 0) {
            if (!server && !configured && Clock::now() >= retry) resend();
            return 0;
        }
        const unsigned index = packet[8];
        if (server && flightLength && index + 2 == expected && !established) {
            resend();
            return 0;
        }
        if (configured || index != expected) return 0;
        if (!pake.input((index + 1) / 2, packet + kHeader, n - kHeader)) return -1;
        expected += 2;
        if (index < 4 && !buildFlight(index + 1)) return -1;
        if (index >= 3) {
            if (!configure()) return -1;
            configured = true;
            if (!server) return advance(nullptr, 0);
        }
        resend();
        return 0;
    }

    bool matchesProfile()
    {
        unsigned peerLength = 0;
        const auto *curve = wolfSSL_get_curve_name(ssl);
        return pskUsed && (!server || cookieVerified) &&
               wolfSSL_GetVersion(ssl) == WOLFSSL_DTLSV1_3 &&
               wolfSSL_get_current_cipher_suite(ssl) == kSuiteId &&
               curve && std::strcmp(curve, "X25519") == 0 &&
               wolfSSL_dtls_cid_is_enabled(ssl) == 1 &&
               wolfSSL_dtls_cid_get_tx_size(ssl, &peerLength) == WOLFSSL_SUCCESS &&
               peerLength == cidSize;
    }

    void armTimer()
    {
        const int seconds = wolfSSL_dtls_get_current_timeout(ssl);
        const int tick = wolfSSL_dtls13_use_quick_timeout(ssl) ? 250 : 1000;
        timeout = Clock::now() + std::chrono::milliseconds(tick * (seconds > 0 ? seconds : 1));
    }

    int advance(unsigned char *plain, size_t capacity)
    {
        const bool received = inputSize != 0;
        if (timeout != Clock::time_point{} && Clock::now() >= timeout &&
            (!established || wolfSSL_dtls13_has_pending_msg(ssl))) {
            const int result = wolfSSL_dtls_got_timeout(ssl);
            if (result != WOLFSSL_SUCCESS && !waiting(ssl, result)) return -1;
            armTimer();
        }
        if (!established) {
            const int result = server ? wolfSSL_accept(ssl) : wolfSSL_connect(ssl);
            if (received || timeout == Clock::time_point{}) armTimer();
            if (result != WOLFSSL_SUCCESS) return waiting(ssl, result) ? 0 : -1;
            SecureZeroMemory(psk, sizeof psk);
            if (!matchesProfile() || wolfSSL_dtls_set_mtu(ssl, maxDatagram) != WOLFSSL_SUCCESS)
                return -1;
            established = true;
        }
        if (!plain || !capacity || !inputSize) return 0;
        const int n = wolfSSL_read(ssl, plain, int((std::min)(capacity, kMaxPayload)));
        if (n <= 0) return waiting(ssl, n) ? 0 : -1;
        if (wolfSSL_pending(ssl) > 0) {
            SecureZeroMemory(plain, size_t(n));
            return -1; // Never deliver a partial datagram to the game.
        }
        return n;
    }
};

Dtls::Dtls() = default;
Dtls::~Dtls() = default;

bool Dtls::init(bool server, const unsigned char key[32], const unsigned char identity[6],
                Send send, void *user, const unsigned char binding[bindingSize])
{
    state.reset();
    broken = true;
    if (!key || !identity || !send || !binding || !initialize())
        return false;
    std::unique_ptr<State> next(new (std::nothrow) State);
    if (!next)
        return false;
    next->server = server;
    next->send = send;
    next->user = user;
    std::memcpy(next->endpoint, identity, sizeof(next->endpoint));
    next->expected = server ? 1 : 2;
    std::memcpy(next->binding, binding, bindingSize);
    if (!next->pake.init(server, key))
        return false;
    state = std::move(next);
    broken = false;
    return true;
}

bool Dtls::ready() const { return state && state->established; }
bool Dtls::failed() const { return broken; }

bool Dtls::hasCid(const unsigned char *data, size_t length) const
{
    return ready() && isProtected(data, length) && !std::memcmp(data + 1, state->cid, cidSize);
}

bool Dtls::negotiated(Negotiated &info) const
{
    if (!ready())
        return false;
    auto *ssl = state->ssl;
    info.library = wolfSSL_lib_version();
    info.crypto = tf_psa_crypto_version_get_string();
    info.protocol = wolfSSL_get_version(ssl);
    info.suite = wolfSSL_get_cipher(ssl);
    info.suiteId = wolfSSL_get_current_cipher_suite(ssl);
    info.expansion = int(maxExpansion);
    info.maxIn = info.maxOut = int(maxPayload);
    info.cid = true; // matchesProfile requires a negotiated nonempty peer CID.
    info.cookieVerified = state->cookieVerified;
    return info.protocol && info.suite;
}

int Dtls::step(const unsigned char *packet, size_t length, unsigned char *plain, size_t capacity)
{
    if (!state)
        return -1;
    State &s = *state;
    if (!s.configured || isExchange(packet,length)) {
        if (s.established) return 0;
        const int result = s.exchange(packet, length);
        if (result < 0) { state.reset(); broken = true; }
        return result;
    }
    s.flush();
    s.input = packet;
    s.inputSize = packet && length <= kMaxDatagram ? length : 0;
    const int result = s.advance(plain, capacity);
    s.input = nullptr;
    s.inputSize = 0;
    if (result < 0) {
        state.reset();
        broken = true;
    }
    return result;
}

bool Dtls::write(const unsigned char *plain, size_t length)
{
    if (!ready() || !plain || !length || length > kMaxPayload || !state->flush())
        return false;
    if (wolfSSL_write(state->ssl, plain, int(length)) == static_cast<int>(length))
        return true;
    state.reset();
    broken = true;
    return false;
}

bool Dtls::writeOptional(const unsigned char *plain, size_t length)
{
    // The session owner holds its lock throughout this call. Since we
    // started empty, only our own application record can have queued.
    if (!ready() || state->pendingSize || length > 512 || !write(plain, length))
        return false;
    if (!state->pendingSize)
        return true;
    if (isProtected(state->pending, state->pendingSize)) {
        mbedtls_platform_zeroize(state->pending, state->pendingSize);
        state->pendingSize = 0;
    }
    return false;
}

bool Dtls::writeProbe(const unsigned char *plain, size_t length, Send deliver, void *context)
{
    if (!ready() || !deliver || state->pendingSize || !plain || !length || length > 128)
        return false;
    // Called with the session owner's lock. The handler consumes each
    // encrypted control record immediately, even on a failed test route.
    const Send saved = state->send;
    void *const user = state->user;
    state->send = deliver;
    state->user = context;
    const bool ok = write(plain, length);
    if (state) {
        state->send = saved;
        state->user = user;
    }
    return ok;
}

} // namespace NexoLan
