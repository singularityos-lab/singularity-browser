#define _GNU_SOURCE
#include "crypto.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <gnutls/gnutls.h>
#include <gnutls/crypto.h>
#include <gnutls/abstract.h>
#include <gnutls/x509.h>

#define VAULT_LIMIT (32u * 1024 * 1024)

void
browser_crypto_free(uint8_t *data, size_t size)
{
    if (!data)
        return;
    gnutls_memset(data, 0, size);
    free(data);
}

static uint8_t *
give(uint8_t *data, size_t length, size_t *size)
{
    *size = length;
    return data;
}

static uint8_t *
drop(uint8_t *data, size_t length)
{
    browser_crypto_free(data, length);
    return NULL;
}

static uint8_t *
take_datum(gnutls_datum_t *datum, size_t *size)
{
    uint8_t *copy = malloc(datum->size ? datum->size : 1);
    size_t length = datum->size;
    if (copy)
        memcpy(copy, datum->data, length);
    gnutls_memset(datum->data, 0, length);
    gnutls_free(datum->data);
    return copy ? give(copy, length, size) : NULL;
}

static gnutls_datum_t
datum_of(const uint8_t *data, size_t size)
{
    gnutls_datum_t datum = { (unsigned char *) (data ? data : (const uint8_t *) ""), (unsigned int) size };
    return datum;
}

uint8_t *
browser_vault_random(size_t length, size_t *size)
{
    if (length == 0 || length > 4096)
        return NULL;
    uint8_t *data = malloc(length);
    if (!data)
        return NULL;
    if (gnutls_rnd(GNUTLS_RND_KEY, data, length) < 0)
        return drop(data, length);
    return give(data, length, size);
}

uint8_t *
browser_vault_authenticate(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, size_t *size)
{
    if (key_size < 16 || key_size > 4096 || data_size > VAULT_LIMIT)
        return NULL;
    gnutls_datum_t input = datum_of(data, data_size);
    uint8_t *output = malloc(32);
    if (!output)
        return NULL;
    if (gnutls_hmac_fast(GNUTLS_MAC_SHA256, key, key_size, input.data, data_size, output) < 0)
        return drop(output, 32);
    return give(output, 32, size);
}

uint8_t *
browser_vault_derive(const uint8_t *key, size_t key_size, const uint8_t *salt, size_t salt_size, const uint8_t *info, size_t info_size, size_t *size)
{
    if (key_size != 32 || salt_size > 4096 || info_size > 4096)
        return NULL;
    gnutls_datum_t input = datum_of(key, key_size), s = datum_of(salt, salt_size), context = datum_of(info, info_size);
    uint8_t extracted[32];
    uint8_t *output = malloc(32);
    if (!output)
        return NULL;
    int rc = gnutls_hkdf_extract(GNUTLS_MAC_SHA256, &input, &s, extracted);
    if (rc == 0) {
        gnutls_datum_t prk = { extracted, 32 };
        rc = gnutls_hkdf_expand(GNUTLS_MAC_SHA256, &prk, &context, output, 32);
    }
    gnutls_memset(extracted, 0, sizeof extracted);
    return rc < 0 ? drop(output, 32) : give(output, 32, size);
}

static uint8_t *
aead(const uint8_t *key, const uint8_t *nonce, const uint8_t *header, size_t header_size, const uint8_t *input, size_t input_size, int32_t decrypt, size_t *size)
{
    gnutls_datum_t k = datum_of(key, 32), a = datum_of(header, header_size), in = datum_of(input, input_size);
    gnutls_aead_cipher_hd_t handle;
    if (gnutls_aead_cipher_init(&handle, GNUTLS_CIPHER_AES_256_GCM, &k) < 0)
        return NULL;
    size_t allocated = input_size + 16, length = allocated;
    uint8_t *output = malloc(allocated);
    int rc = GNUTLS_E_MEMORY_ERROR;
    if (output && decrypt)
        rc = gnutls_aead_cipher_decrypt(handle, nonce, 12, a.data, header_size, 16, in.data, input_size, output, &length);
    else if (output)
        rc = gnutls_aead_cipher_encrypt(handle, nonce, 12, a.data, header_size, 16, in.data, input_size, output, &length);
    gnutls_aead_cipher_deinit(handle);
    return rc < 0 ? drop(output, allocated) : give(output, length, size);
}

uint8_t *
browser_vault_cipher(const uint8_t *key, size_t key_size, const uint8_t *nonce, size_t nonce_size, const uint8_t *header, size_t header_size, const uint8_t *input, size_t input_size, int32_t decrypt, size_t *size)
{
    if (key_size != 32 || nonce_size != 12 || header_size > 4096 || input_size > VAULT_LIMIT || (decrypt && input_size < 16))
        return NULL;
    return aead(key, nonce, header, header_size, input, input_size, decrypt, size);
}

static uint8_t *
generate(gnutls_pk_algorithm_t algorithm, gnutls_ecc_curve_t curve, size_t *size)
{
    gnutls_x509_privkey_t key;
    if (gnutls_x509_privkey_init(&key) < 0)
        return NULL;
    int rc = gnutls_x509_privkey_generate(key, algorithm, GNUTLS_CURVE_TO_BITS(curve), 0);
    gnutls_datum_t exported = { NULL, 0 };
    if (rc == 0)
        rc = gnutls_x509_privkey_export2_pkcs8(key, GNUTLS_X509_FMT_DER, NULL, GNUTLS_PKCS_PLAIN, &exported);
    gnutls_x509_privkey_deinit(key);
    return rc < 0 ? NULL : take_datum(&exported, size);
}

uint8_t *
browser_vault_key(int32_t exchange, size_t *size)
{
    if (exchange)
        return generate(GNUTLS_PK_ECDH_X25519, GNUTLS_ECC_CURVE_X25519, size);
    return generate(GNUTLS_PK_EDDSA_ED25519, GNUTLS_ECC_CURVE_ED25519, size);
}

static gnutls_privkey_t
import_private(const uint8_t *data, size_t size, gnutls_pk_algorithm_t algorithm)
{
    if (size == 0 || size > 4096)
        return NULL;
    gnutls_privkey_t key;
    if (gnutls_privkey_init(&key) < 0)
        return NULL;
    gnutls_datum_t raw = datum_of(data, size);
    if (gnutls_privkey_import_x509_raw(key, &raw, GNUTLS_X509_FMT_DER, NULL, 0) < 0 ||
        gnutls_privkey_get_pk_algorithm(key, NULL) != (int) algorithm) {
        gnutls_privkey_deinit(key);
        return NULL;
    }
    return key;
}

static gnutls_pubkey_t
public_of(const uint8_t *data, size_t size, gnutls_pk_algorithm_t algorithm)
{
    gnutls_privkey_t key = import_private(data, size, algorithm);
    if (!key)
        return NULL;
    gnutls_pubkey_t public_key = NULL;
    int rc = gnutls_pubkey_init(&public_key);
    if (rc == 0) {
        rc = gnutls_pubkey_import_privkey(public_key, key, 0, 0);
        if (rc < 0)
            gnutls_pubkey_deinit(public_key);
    }
    gnutls_privkey_deinit(key);
    return rc < 0 ? NULL : public_key;
}

static uint8_t *
public_der(const uint8_t *data, size_t key_size, gnutls_pk_algorithm_t algorithm, size_t *size)
{
    gnutls_pubkey_t public_key = public_of(data, key_size, algorithm);
    if (!public_key)
        return NULL;
    gnutls_datum_t exported = { NULL, 0 };
    int rc = gnutls_pubkey_export2(public_key, GNUTLS_X509_FMT_DER, &exported);
    gnutls_pubkey_deinit(public_key);
    return rc < 0 ? NULL : take_datum(&exported, size);
}

uint8_t *
browser_vault_public(const uint8_t *key, size_t key_size, int32_t exchange, size_t *size)
{
    return public_der(key, key_size, exchange ? GNUTLS_PK_ECDH_X25519 : GNUTLS_PK_EDDSA_ED25519, size);
}

static void
wipe(gnutls_datum_t *secret)
{
    if (!secret->data)
        return;
    gnutls_memset(secret->data, 0, secret->size);
    gnutls_free(secret->data);
}

uint8_t *
browser_vault_exchange(const uint8_t *data, size_t key_size, const uint8_t *peer, size_t peer_size, size_t *size)
{
    if (peer_size == 0 || peer_size > 4096)
        return NULL;
    gnutls_privkey_t key = import_private(data, key_size, GNUTLS_PK_ECDH_X25519);
    if (!key)
        return NULL;
    gnutls_pubkey_t public_key;
    int rc = gnutls_pubkey_init(&public_key);
    gnutls_datum_t secret = { NULL, 0 };
    if (rc == 0) {
        gnutls_datum_t raw = datum_of(peer, peer_size);
        rc = gnutls_pubkey_import(public_key, &raw, GNUTLS_X509_FMT_DER);
        if (rc == 0 && gnutls_pubkey_get_pk_algorithm(public_key, NULL) == GNUTLS_PK_ECDH_X25519)
            rc = gnutls_privkey_derive_secret(key, public_key, NULL, &secret, 0);
        else
            rc = GNUTLS_E_INVALID_REQUEST;
        gnutls_pubkey_deinit(public_key);
    }
    gnutls_privkey_deinit(key);
    uint8_t zero[32] = { 0 };
    if (rc < 0 || secret.size != 32 || gnutls_memcmp(secret.data, zero, 32) == 0) {
        wipe(&secret);
        return NULL;
    }
    return take_datum(&secret, size);
}

static uint8_t *
sign(const uint8_t *data, size_t key_size, gnutls_pk_algorithm_t algorithm, gnutls_sign_algorithm_t method, const uint8_t *input, size_t input_size, size_t *size)
{
    gnutls_privkey_t key = import_private(data, key_size, algorithm);
    if (!key)
        return NULL;
    gnutls_datum_t raw = datum_of(input, input_size), signature = { NULL, 0 };
    int rc = gnutls_privkey_sign_data2(key, method, 0, &raw, &signature);
    gnutls_privkey_deinit(key);
    return rc < 0 ? NULL : take_datum(&signature, size);
}

uint8_t *
browser_vault_sign(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, size_t *size)
{
    if (data_size > VAULT_LIMIT)
        return NULL;
    return sign(key, key_size, GNUTLS_PK_EDDSA_ED25519, GNUTLS_SIGN_EDDSA_ED25519, data, data_size, size);
}

int32_t
browser_vault_verify(const uint8_t *data, size_t key_size, const uint8_t *input, size_t input_size, const uint8_t *signature, size_t signature_size)
{
    if (key_size == 0 || key_size > 4096 || input_size > VAULT_LIMIT || signature_size != 64)
        return 0;
    gnutls_pubkey_t key;
    if (gnutls_pubkey_init(&key) < 0)
        return 0;
    gnutls_datum_t encoded = datum_of(data, key_size), raw = datum_of(input, input_size), proof = datum_of(signature, 64);
    int rc = gnutls_pubkey_import(key, &encoded, GNUTLS_X509_FMT_DER);
    if (rc == 0 && gnutls_pubkey_get_pk_algorithm(key, NULL) == GNUTLS_PK_EDDSA_ED25519)
        rc = gnutls_pubkey_verify_data2(key, GNUTLS_SIGN_EDDSA_ED25519, 0, &raw, &proof);
    else
        rc = GNUTLS_E_INVALID_REQUEST;
    gnutls_pubkey_deinit(key);
    return rc == 0;
}

uint8_t *
browser_passkey_generate(size_t *size)
{
    return generate(GNUTLS_PK_ECDSA, GNUTLS_ECC_CURVE_SECP256R1, size);
}

static void
pad(uint8_t *out, const gnutls_datum_t *value)
{
    memset(out, 0, 32);
    unsigned int size = value->size;
    const uint8_t *data = value->data;
    while (size > 32 && *data == 0) {
        data++;
        size--;
    }
    if (size <= 32)
        memcpy(out + 32 - size, data, size);
}

uint8_t *
browser_passkey_public_point(const uint8_t *key, size_t key_size, size_t *size)
{
    gnutls_pubkey_t public_key = public_of(key, key_size, GNUTLS_PK_ECDSA);
    if (!public_key)
        return NULL;
    gnutls_ecc_curve_t curve;
    gnutls_datum_t x = { NULL, 0 }, y = { NULL, 0 };
    int rc = gnutls_pubkey_export_ecc_raw2(public_key, &curve, &x, &y, 0);
    gnutls_pubkey_deinit(public_key);
    uint8_t *point = NULL;
    if (rc >= 0 && curve == GNUTLS_ECC_CURVE_SECP256R1)
        point = malloc(64);
    if (point) {
        pad(point, &x);
        pad(point + 32, &y);
        *size = 64;
    }
    gnutls_free(x.data);
    gnutls_free(y.data);
    return point;
}

uint8_t *
browser_passkey_public_der(const uint8_t *key, size_t key_size, size_t *size)
{
    return public_der(key, key_size, GNUTLS_PK_ECDSA, size);
}

uint8_t *
browser_passkey_sign(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, size_t *size)
{
    if (data_size > 1024 * 1024)
        return NULL;
    return sign(key, key_size, GNUTLS_PK_ECDSA, GNUTLS_SIGN_ECDSA_SHA256, data, data_size, size);
}

uint8_t *
browser_passkey_digest(const uint8_t *data, size_t data_size, size_t *size)
{
    gnutls_datum_t input = datum_of(data, data_size);
    uint8_t *out = malloc(32);
    if (!out)
        return NULL;
    if (gnutls_hash_fast(GNUTLS_DIG_SHA256, input.data, data_size, out) < 0)
        return drop(out, 32);
    return give(out, 32, size);
}

int32_t
browser_passkey_verify(const uint8_t *point, size_t point_size, const uint8_t *data, size_t data_size, const uint8_t *signature, size_t signature_size)
{
    if (point_size != 64)
        return 0;
    gnutls_datum_t x = datum_of(point, 32), y = datum_of(point + 32, 32);
    gnutls_pubkey_t public_key;
    if (gnutls_pubkey_init(&public_key) < 0)
        return 0;
    int32_t ok = 0;
    if (gnutls_pubkey_import_ecc_raw(public_key, GNUTLS_ECC_CURVE_SECP256R1, &x, &y) == 0) {
        gnutls_datum_t raw = datum_of(data, data_size), proof = datum_of(signature, signature_size);
        ok = gnutls_pubkey_verify_data2(public_key, GNUTLS_SIGN_ECDSA_SHA256, 0, &raw, &proof) >= 0;
    }
    gnutls_pubkey_deinit(public_key);
    return ok;
}

uint8_t *
browser_cable_hkdf(const uint8_t *data, size_t key_size, const uint8_t *salt, size_t salt_size, const uint8_t *info, size_t info_size, size_t length, size_t *size)
{
    if (length == 0 || length > 255 * 32)
        return NULL;
    uint8_t zero[32] = { 0 }, prk[32];
    gnutls_datum_t key = datum_of(data, key_size), i = datum_of(info, info_size);
    gnutls_datum_t s = salt_size == 0 ? datum_of(zero, sizeof zero) : datum_of(salt, salt_size);
    if (gnutls_hkdf_extract(GNUTLS_MAC_SHA256, &key, &s, prk) < 0)
        return NULL;
    gnutls_datum_t p = { prk, sizeof prk };
    uint8_t *out = malloc(length);
    int rc = out ? gnutls_hkdf_expand(GNUTLS_MAC_SHA256, &p, &i, out, length) : GNUTLS_E_MEMORY_ERROR;
    gnutls_memset(prk, 0, sizeof prk);
    return rc < 0 ? drop(out, length) : give(out, length, size);
}

uint8_t *
browser_cable_hmac(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, size_t *size)
{
    gnutls_datum_t k = datum_of(key, key_size), d = datum_of(data, data_size);
    uint8_t *out = malloc(32);
    if (!out)
        return NULL;
    if (gnutls_hmac_fast(GNUTLS_MAC_SHA256, k.data, k.size, d.data, d.size, out) < 0)
        return drop(out, 32);
    return give(out, 32, size);
}

uint8_t *
browser_cable_block(const uint8_t *key, size_t key_size, const uint8_t *block, size_t block_size, int32_t decrypt, size_t *size)
{
    if (key_size != 32 || block_size != 16)
        return NULL;
    uint8_t iv_bytes[16] = { 0 };
    gnutls_datum_t k = datum_of(key, key_size), iv = { iv_bytes, sizeof iv_bytes };
    gnutls_cipher_hd_t handle;
    if (gnutls_cipher_init(&handle, GNUTLS_CIPHER_AES_256_CBC, &k, &iv) < 0)
        return NULL;
    uint8_t *out = malloc(16);
    int rc = GNUTLS_E_MEMORY_ERROR;
    if (out)
        rc = decrypt ? gnutls_cipher_decrypt2(handle, block, 16, out, 16) : gnutls_cipher_encrypt2(handle, block, 16, out, 16);
    gnutls_cipher_deinit(handle);
    return rc < 0 ? drop(out, 16) : give(out, 16, size);
}

uint8_t *
browser_cable_aead(const uint8_t *key, size_t key_size, const uint8_t *nonce, size_t nonce_size, const uint8_t *aad, size_t aad_size, const uint8_t *input, size_t input_size, int32_t decrypt, size_t *size)
{
    if (key_size != 32 || nonce_size != 12 || (decrypt && input_size < 16))
        return NULL;
    return aead(key, nonce, aad, aad_size, input, input_size, decrypt, size);
}

uint8_t *
browser_cable_ecdh(const uint8_t *data, size_t key_size, const uint8_t *point, size_t point_size, size_t *size)
{
    if (key_size == 0 || point_size != 64)
        return NULL;
    gnutls_datum_t raw = datum_of(data, key_size), x = datum_of(point, 32), y = datum_of(point + 32, 32);
    gnutls_privkey_t key;
    if (gnutls_privkey_init(&key) < 0)
        return NULL;
    gnutls_pubkey_t peer;
    if (gnutls_privkey_import_x509_raw(key, &raw, GNUTLS_X509_FMT_DER, NULL, 0) < 0 || gnutls_pubkey_init(&peer) < 0) {
        gnutls_privkey_deinit(key);
        return NULL;
    }
    gnutls_datum_t secret = { NULL, 0 };
    int rc = gnutls_pubkey_import_ecc_raw(peer, GNUTLS_ECC_CURVE_SECP256R1, &x, &y);
    if (rc == 0)
        rc = gnutls_privkey_derive_secret(key, peer, NULL, &secret, 0);
    gnutls_pubkey_deinit(peer);
    gnutls_privkey_deinit(key);
    uint8_t *out = NULL;
    if (rc >= 0 && secret.size > 0 && secret.size <= 32)
        out = calloc(1, 32);
    if (out) {
        memcpy(out + 32 - secret.size, secret.data, secret.size);
        *size = 32;
    }
    wipe(&secret);
    return out;
}

int32_t
browser_extension_verify(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, const uint8_t *signature, size_t signature_size, int32_t ecdsa)
{
    if (key_size == 0 || signature_size == 0 || key_size > UINT_MAX || data_size > UINT_MAX || signature_size > UINT_MAX)
        return 0;
    gnutls_pubkey_t public_key;
    if (gnutls_pubkey_init(&public_key) < 0)
        return 0;
    gnutls_datum_t der = datum_of(key, key_size), message = datum_of(data, data_size), proof = datum_of(signature, signature_size);
    int32_t ok = 0;
    if (gnutls_pubkey_import(public_key, &der, GNUTLS_X509_FMT_DER) >= 0)
        ok = gnutls_pubkey_verify_data2(public_key, ecdsa ? GNUTLS_SIGN_ECDSA_SHA256 : GNUTLS_SIGN_RSA_SHA256, 0, &message, &proof) >= 0;
    gnutls_pubkey_deinit(public_key);
    return ok;
}
