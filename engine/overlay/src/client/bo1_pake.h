#pragma once

#include <stddef.h>
#include <psa/crypto.h>

namespace NexoLan {

// One exchange per peer. The caller initializes PSA before starting workers
// and retains each output datagram for retransmission. Either side may send
// first, but both directions must finish before moving to the next round.
class Pake {
    static constexpr psa_algorithm_t algorithm = PSA_ALG_JPAKE(PSA_ALG_SHA_256);
    static constexpr psa_pake_primitive_t primitive =
        PSA_PAKE_PRIMITIVE(PSA_PAKE_PRIMITIVE_TYPE_ECC, PSA_ECC_FAMILY_SECP_R1, 256);
    static constexpr psa_pake_step_t steps[] = {
        PSA_PAKE_STEP_KEY_SHARE, PSA_PAKE_STEP_ZK_PUBLIC, PSA_PAKE_STEP_ZK_PROOF
    };
    static constexpr size_t tripleSize = 3 +
        PSA_PAKE_OUTPUT_SIZE(algorithm, primitive, PSA_PAKE_STEP_KEY_SHARE) +
        PSA_PAKE_OUTPUT_SIZE(algorithm, primitive, PSA_PAKE_STEP_ZK_PUBLIC) +
        PSA_PAKE_OUTPUT_SIZE(algorithm, primitive, PSA_PAKE_STEP_ZK_PROOF);
    static_assert(tripleSize == 165, "Unexpected J-PAKE P-256 encoding");

    struct ScopedKey {
        mbedtls_svc_key_id_t id = MBEDTLS_SVC_KEY_ID_INIT;
        ScopedKey() = default;
        ScopedKey(const ScopedKey &) = delete;
        ScopedKey &operator=(const ScopedKey &) = delete;
        ~ScopedKey() { if (!mbedtls_svc_key_id_is_null(id)) psa_destroy_key(id); }
    };

    struct Derivation {
        psa_key_derivation_operation_t op = psa_key_derivation_operation_init();
        Derivation() = default;
        Derivation(const Derivation &) = delete;
        Derivation &operator=(const Derivation &) = delete;
        ~Derivation() { psa_key_derivation_abort(&op); }
    };

    psa_pake_operation_t operation = psa_pake_operation_init();
    int current = 0;
    bool sent = false, received = false;

    void reset()
    {
        psa_pake_abort(&operation);
        current = 0;
        sent = received = false;
    }

    void complete(bool &direction)
    {
        direction = true;
        if (sent && received) {
            ++current;
            sent = received = false;
        }
    }

    // PSA permits omitted leading zeroes on ZK_PROOF. The other two
    // components must be complete uncompressed P-256 public points.
    static bool valid(psa_pake_step_t step, const unsigned char *data, size_t size)
    {
        const size_t limit = PSA_PAKE_INPUT_SIZE(algorithm, primitive, step);
        if (step == PSA_PAKE_STEP_ZK_PROOF)
            return size > 0 && size <= limit;
        return size == limit && data[0] == 0x04;
    }

public:
    Pake() = default;
    ~Pake() { reset(); }
    Pake(const Pake &) = delete;
    Pake &operator=(const Pake &) = delete;

    static constexpr size_t maxSize(int round)
    {
        return round == 1 ? 2 * tripleSize : round == 2 ? tripleSize : 0;
    }

    // key remains owned by the caller, which can erase it after this call.
    bool init(bool server, const unsigned char key[32])
    {
        reset();
        if (!key)
            return false;
        static constexpr unsigned char host[] = "server", guest[] = "client";
        psa_pake_cipher_suite_t suite = psa_pake_cipher_suite_init();
        psa_pake_cs_set_algorithm(&suite, algorithm);
        psa_pake_cs_set_primitive(&suite, primitive);
        ScopedKey password;
        psa_key_attributes_t attrs = psa_key_attributes_init();
        psa_set_key_type(&attrs, PSA_KEY_TYPE_PASSWORD);
        psa_set_key_usage_flags(&attrs, PSA_KEY_USAGE_DERIVE);
        psa_set_key_algorithm(&attrs, algorithm);
        if (psa_import_key(&attrs, key, 32, &password.id) != PSA_SUCCESS ||
            psa_pake_setup(&operation, password.id, &suite) != PSA_SUCCESS ||
            psa_pake_set_user(&operation, server ? host : guest, 6) != PSA_SUCCESS ||
            psa_pake_set_peer(&operation, server ? guest : host, 6) != PSA_SUCCESS) {
            reset();
            return false;
        }
        current = 1;
        return true;
    }

    // Each component has a single length octet followed by its PSA encoding.
    bool output(int round, unsigned char *dst, size_t capacity, size_t &written)
    {
        written = 0;
        if (!dst || !maxSize(round) || round != current || sent || capacity < maxSize(round))
            return false;
        size_t offset = 0;
        for (int i = 0; i < (round == 1 ? 6 : 3); ++i) {
            const auto step = steps[i % 3];
            const size_t limit = PSA_PAKE_OUTPUT_SIZE(algorithm, primitive, step);
            size_t n = 0;
            if (psa_pake_output(&operation, step, dst + offset + 1, limit, &n) != PSA_SUCCESS ||
                !valid(step, dst + offset + 1, n)) {
                reset();
                return false;
            }
            dst[offset] = static_cast<unsigned char>(n);
            offset += n + 1;
        }
        written = offset;
        complete(sent);
        return true;
    }

    bool input(int round, const unsigned char *src, size_t size)
    {
        if (!src || !size || size > maxSize(round) || round != current || received)
            return false;
        // Reject truncated or trailing fields before advancing PSA.
        const int count = round == 1 ? 6 : 3;
        size_t offset = 0;
        for (int i = 0; i < count; ++i) {
            if (offset >= size)
                return false;
            const size_t n = src[offset++];
            if (n > size - offset || !valid(steps[i % 3], src + offset, n))
                return false;
            offset += n;
        }
        if (offset != size)
            return false;
        offset = 0;
        for (int i = 0; i < count; ++i) {
            const size_t n = src[offset++];
            if (psa_pake_input(&operation, steps[i % 3], src + offset, n) != PSA_SUCCESS) {
                reset();
                return false;
            }
            offset += n;
        }
        complete(received);
        return true;
    }

    // Pass an empty ID. Only success transfers the volatile PSK to the caller.
    // Keep it through DTLS teardown, then call psa_destroy_key(). Wait for
    // DTLS Finished before treating the session key as confirmed.
    bool finish(mbedtls_svc_key_id_t &id, const unsigned char *binding, size_t length)
    {
        if (current != 3 || !binding || !length || !mbedtls_svc_key_id_is_null(id))
            return false;
        static constexpr unsigned char info[] = "Nexo BO1 LAN v2 DTLS 1.2 AES-128-GCM";
        constexpr psa_algorithm_t hkdf = PSA_ALG_HKDF(PSA_ALG_SHA_256);
        ScopedKey shared, psk;
        Derivation kdf;
        psa_key_attributes_t attrs = psa_key_attributes_init();
        psa_set_key_type(&attrs, PSA_KEY_TYPE_DERIVE);
        psa_set_key_usage_flags(&attrs, PSA_KEY_USAGE_DERIVE);
        psa_set_key_algorithm(&attrs, hkdf);
        const psa_status_t rc = psa_pake_get_shared_key(&operation, &attrs, &shared.id);
        reset();
        if (rc != PSA_SUCCESS ||
            psa_key_derivation_setup(&kdf.op, hkdf) != PSA_SUCCESS ||
            psa_key_derivation_input_bytes(&kdf.op, PSA_KEY_DERIVATION_INPUT_SALT,
                                           binding, length) != PSA_SUCCESS ||
            psa_key_derivation_input_key(&kdf.op, PSA_KEY_DERIVATION_INPUT_SECRET,
                                         shared.id) != PSA_SUCCESS ||
            psa_key_derivation_input_bytes(&kdf.op, PSA_KEY_DERIVATION_INPUT_INFO,
                                           info, sizeof(info) - 1) != PSA_SUCCESS)
            return false;
        psa_set_key_bits(&attrs, 256);
        psa_set_key_algorithm(&attrs, PSA_ALG_TLS12_PSK_TO_MS(PSA_ALG_SHA_256));
        if (psa_key_derivation_output_key(&attrs, &kdf.op, &psk.id) != PSA_SUCCESS ||
            mbedtls_svc_key_id_is_null(psk.id))
            return false;
        id = psk.id;
        psk.id = MBEDTLS_SVC_KEY_ID_INIT;
        return true;
    }
};

} // namespace NexoLan
