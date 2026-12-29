#include "bo1_network_version.h"
#include "bo1_dtls.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mbedtls/threading.h>
#include "bo1_pake.h"
#include <atomic>
extern "C" {
#include <tf-psa-crypto/version.h>
}
#include <mbedtls/platform_util.h>
#include <mbedtls/ssl.h>
#include <mbedtls/ssl_cookie.h>
#include <mbedtls/version.h>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <new>
#include <utility>

namespace NexoLan {
namespace {
constexpr size_t kMaxPayload = 16384;
constexpr size_t kMaxDatagram = kMaxPayload + 13 + 8 + 16; // DTLS header, explicit IV, GCM tag
constexpr uint16_t kHandshakeMtu = 1472;
constexpr int kSuites[] = {MBEDTLS_TLS_PSK_WITH_AES_256_GCM_SHA384, 0};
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
                psa_crypto_init() == PSA_SUCCESS;
    }
    ~Runtime()
    {
        // Do not dismantle PSA while a cancelled worker still owns a channel.
        if (activeStates.load()) return;
        if (ready) mbedtls_psa_crypto_free();
        mbedtls_threading_free_alt();
    }
};
struct Active {
    Active() { ++activeStates; }
    ~Active() { --activeStates; }
};
static_assert(MBEDTLS_SSL_IN_CONTENT_LEN >= kMaxPayload && MBEDTLS_SSL_OUT_CONTENT_LEN >= kMaxPayload,
              "Nexo requires full-size DTLS records");

bool waiting(int result)
{
    return result == MBEDTLS_ERR_SSL_WANT_READ || result == MBEDTLS_ERR_SSL_WANT_WRITE;
}
} // namespace

bool Dtls::initialize()
{
    static Runtime runtime;
    return runtime.ready;
}

bool Dtls::isExchange(const unsigned char *data, size_t length)
{
    return data && length >= 8 && std::memcmp(data, kExchange, 8) == 0;
}

struct Dtls::State {
    using Clock = std::chrono::steady_clock;
    Active active;
    Pake pake;
    mbedtls_svc_key_id_t psk = MBEDTLS_SVC_KEY_ID_INIT;
    unsigned char binding[bindingSize]{};
    unsigned char flight[kHeader + Pake::maxSize(1)]{};
    size_t flightLength = 0;
    unsigned expected = 0;
    Clock::time_point retry{};
    unsigned delay = 300;
    bool configured = false;
    mbedtls_ssl_cookie_ctx cookie;
    mbedtls_ssl_config config;
    mbedtls_ssl_context ssl;
    Send send = nullptr;
    void *user = nullptr;
    bool server = false;
    bool established = false;
    unsigned char endpoint[6];
    Clock::time_point started;
    uint32_t intermediate = 0;
    uint32_t finalMs = 0;
    const unsigned char *input = nullptr;
    size_t inputSize = 0;
    unsigned char pending[kMaxDatagram];
    size_t pendingSize = 0;
    Clock::time_point pendingSince{};

    State()
    {
        mbedtls_ssl_cookie_init(&cookie);
        mbedtls_ssl_config_init(&config);
        mbedtls_ssl_init(&ssl);
    }

    ~State()
    {
        mbedtls_ssl_free(&ssl);
        mbedtls_ssl_config_free(&config);
        mbedtls_ssl_cookie_free(&cookie);
        if (!mbedtls_svc_key_id_is_null(psk)) psa_destroy_key(psk);
        mbedtls_platform_zeroize(pending, sizeof pending);
        mbedtls_platform_zeroize(binding, sizeof binding);
        mbedtls_platform_zeroize(flight, sizeof flight);
        mbedtls_platform_zeroize(endpoint, sizeof endpoint);
    }

    static void setTimer(void *ctx, uint32_t intermediateMs, uint32_t timeoutMs)
    {
        State &s = *static_cast<State *>(ctx);
        s.started = Clock::now();
        s.intermediate = intermediateMs;
        s.finalMs = timeoutMs;
    }

    static int getTimer(void *ctx)
    {
        const State &s = *static_cast<State *>(ctx);
        if (!s.finalMs)
            return -1;
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - s.started).count();
        return ms >= s.finalMs ? 2 : ms >= s.intermediate ? 1 : 0;
    }

    static int receive(void *ctx, unsigned char *dst, size_t capacity)
    {
        State &s = *static_cast<State *>(ctx);
        const size_t n = s.inputSize;
        s.inputSize = 0;
        if (!n || n > capacity)
            return MBEDTLS_ERR_SSL_WANT_READ;
        std::memcpy(dst, s.input, n);
        return static_cast<int>(n);
    }

    static int transmit(void *ctx, const unsigned char *data, size_t n)
    {
        State &s = *static_cast<State *>(ctx);
        if (!n || n > kMaxDatagram)
            return MBEDTLS_ERR_SSL_BAD_INPUT_DATA;
        if (s.pendingSize)
            return MBEDTLS_ERR_SSL_WANT_WRITE;
        if (!s.send(s.user, data, n)) {
            if (!s.established)
                return MBEDTLS_ERR_SSL_WANT_WRITE;
            // Keep one encrypted record during transient UDP backpressure.
            // No need to keep a pointer to the caller's plaintext for retries.
            std::memcpy(s.pending, data, n);
            s.pendingSize = n;
            s.pendingSince = Clock::now();
        }
        return static_cast<int>(n);
    }

    bool flush()
    {
        if (!pendingSize)
            return true;
        // A stalled game datagram also blocks writeProbe(). Bound its
        // lifetime from the first failed send, even across repeated retries.
        // Leave handshake flights and alerts on their existing retry path.
        if (pending[0] == MBEDTLS_SSL_MSG_APPLICATION_DATA &&
            Clock::now() - pendingSince > std::chrono::milliseconds(500))
            mbedtls_platform_zeroize(pending, pendingSize);
        else if (!send(user, pending, pendingSize))
            return false;
        pendingSize = 0;
        return true;
    }

    bool attach()
    {
        finalMs = 0;
        mbedtls_ssl_set_bio(&ssl, this, transmit, receive, nullptr);
        mbedtls_ssl_set_timer_cb(&ssl, this, setTimer, getTimer);
        mbedtls_ssl_set_mtu(&ssl, kHandshakeMtu);
        return !server || mbedtls_ssl_set_client_transport_id(&ssl, endpoint, sizeof(endpoint)) == 0;
    }

    bool configure()
    {
        if (!pake.finish(psk, binding, sizeof binding) ||
            mbedtls_ssl_config_defaults(&config, server ? MBEDTLS_SSL_IS_SERVER : MBEDTLS_SSL_IS_CLIENT,
                                        MBEDTLS_SSL_TRANSPORT_DATAGRAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0)
            return false;
        mbedtls_ssl_conf_min_tls_version(&config, MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_max_tls_version(&config, MBEDTLS_SSL_VERSION_TLS1_2);
        mbedtls_ssl_conf_ciphersuites(&config, kSuites);
        mbedtls_ssl_conf_dtls_anti_replay(&config, MBEDTLS_SSL_ANTI_REPLAY_ENABLED);
        mbedtls_ssl_conf_handshake_timeout(&config, 300, 4800);
        mbedtls_ssl_conf_renegotiation(&config, MBEDTLS_SSL_RENEGOTIATION_DISABLED);
        mbedtls_ssl_conf_session_tickets(&config, MBEDTLS_SSL_SESSION_TICKETS_DISABLED);
        if (mbedtls_ssl_conf_psk_opaque(&config, psk, kPskIdentity, sizeof(kPskIdentity) - 1) != 0)
            return false;
        if (server) {
            if (mbedtls_ssl_cookie_setup(&cookie) != 0)
                return false;
            mbedtls_ssl_conf_dtls_cookies(&config, mbedtls_ssl_cookie_write, mbedtls_ssl_cookie_check, &cookie);
        }
        return mbedtls_ssl_setup(&ssl, &config) == 0 && attach();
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

    bool matchesProfile() const
    {
        // Mbed TLS uses the same numeric version for TLS and DTLS 1.2.
        // The transport-specific name distinguishes the datagram profile.
        const char *protocol = mbedtls_ssl_get_version(&ssl);
        return mbedtls_ssl_get_version_number(&ssl) == MBEDTLS_SSL_VERSION_TLS1_2 &&
               protocol && std::strcmp(protocol, "DTLSv1.2") == 0 &&
               mbedtls_ssl_get_ciphersuite_id_from_ssl(&ssl) == MBEDTLS_TLS_PSK_WITH_AES_256_GCM_SHA384 &&
               mbedtls_ssl_get_record_expansion(&ssl) == static_cast<int>(kMaxDatagram - kMaxPayload) &&
               mbedtls_ssl_get_max_in_record_payload(&ssl) == static_cast<int>(kMaxPayload) &&
               mbedtls_ssl_get_max_out_record_payload(&ssl) == static_cast<int>(kMaxPayload);
    }

    int advance(unsigned char *plain, size_t capacity)
    {
        if (!established) {
            const int result = mbedtls_ssl_handshake(&ssl);
            if (server && result == MBEDTLS_ERR_SSL_HELLO_VERIFY_REQUIRED)
                return mbedtls_ssl_session_reset(&ssl) == 0 && attach() ? 0 : -1;
            if (waiting(result))
                return 0;
            if (result != 0)
                return -1;
            // Retain the engine's large exceptional control datagrams. Normal
            // gameplay stays below the path MTU without padding to this size.
            mbedtls_ssl_set_mtu(&ssl, 0);
            // Check after removing the handshake MTU, before exposing the peer
            // or consuming any application record bundled in the last flight.
            if (!matchesProfile())
                return -1;
            established = true;
        }
        if (!plain || !capacity || (!inputSize && !mbedtls_ssl_check_pending(&ssl)))
            return 0;
        const int n = mbedtls_ssl_read(&ssl, plain, capacity);
        if (waiting(n))
            return 0;
        if (n <= 0)
            return -1;
        if (mbedtls_ssl_get_bytes_avail(&ssl)) {
            mbedtls_platform_zeroize(plain, static_cast<size_t>(n));
            return -1; // Never present a partial datagram to the game.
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

bool Dtls::negotiated(Negotiated &info) const
{
    if (!ready())
        return false;
    const auto *ssl = &state->ssl;
    info.library = mbedtls_version_get_string();
    info.crypto = tf_psa_crypto_version_get_string();
    info.protocol = mbedtls_ssl_get_version(ssl);
    info.suite = mbedtls_ssl_get_ciphersuite(ssl);
    info.suiteId = mbedtls_ssl_get_ciphersuite_id_from_ssl(ssl);
    info.expansion = mbedtls_ssl_get_record_expansion(ssl);
    info.maxIn = mbedtls_ssl_get_max_in_record_payload(ssl);
    info.maxOut = mbedtls_ssl_get_max_out_record_payload(ssl);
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
    if (mbedtls_ssl_write(&state->ssl, plain, length) == static_cast<int>(length))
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
    if (state->pending[0] == MBEDTLS_SSL_MSG_APPLICATION_DATA) {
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
