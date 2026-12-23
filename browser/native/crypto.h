#ifndef BROWSER_CRYPTO_H
#define BROWSER_CRYPTO_H
#include <stddef.h>
#include <stdint.h>

/* Every function that returns bytes gives memory for browser_crypto_free, or NULL when it fails. */
void browser_crypto_free(uint8_t *data, size_t size);

uint8_t *browser_vault_random(size_t length, size_t *size);
uint8_t *browser_vault_authenticate(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, size_t *size);
uint8_t *browser_vault_derive(const uint8_t *key, size_t key_size, const uint8_t *salt, size_t salt_size, const uint8_t *info, size_t info_size, size_t *size);
uint8_t *browser_vault_cipher(const uint8_t *key, size_t key_size, const uint8_t *nonce, size_t nonce_size, const uint8_t *header, size_t header_size, const uint8_t *input, size_t input_size, int32_t decrypt, size_t *size);
uint8_t *browser_vault_key(int32_t exchange, size_t *size);
uint8_t *browser_vault_public(const uint8_t *key, size_t key_size, int32_t exchange, size_t *size);
uint8_t *browser_vault_exchange(const uint8_t *key, size_t key_size, const uint8_t *peer, size_t peer_size, size_t *size);
uint8_t *browser_vault_sign(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, size_t *size);
int32_t browser_vault_verify(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, const uint8_t *signature, size_t signature_size);

uint8_t *browser_passkey_generate(size_t *size);
uint8_t *browser_passkey_public_point(const uint8_t *key, size_t key_size, size_t *size);
uint8_t *browser_passkey_public_der(const uint8_t *key, size_t key_size, size_t *size);
uint8_t *browser_passkey_sign(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, size_t *size);
uint8_t *browser_passkey_digest(const uint8_t *data, size_t data_size, size_t *size);
int32_t browser_passkey_verify(const uint8_t *point, size_t point_size, const uint8_t *data, size_t data_size, const uint8_t *signature, size_t signature_size);

uint8_t *browser_cable_hkdf(const uint8_t *key, size_t key_size, const uint8_t *salt, size_t salt_size, const uint8_t *info, size_t info_size, size_t length, size_t *size);
uint8_t *browser_cable_hmac(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, size_t *size);
uint8_t *browser_cable_block(const uint8_t *key, size_t key_size, const uint8_t *block, size_t block_size, int32_t decrypt, size_t *size);
uint8_t *browser_cable_aead(const uint8_t *key, size_t key_size, const uint8_t *nonce, size_t nonce_size, const uint8_t *aad, size_t aad_size, const uint8_t *input, size_t input_size, int32_t decrypt, size_t *size);
uint8_t *browser_cable_ecdh(const uint8_t *key, size_t key_size, const uint8_t *point, size_t point_size, size_t *size);

int32_t browser_extension_verify(const uint8_t *key, size_t key_size, const uint8_t *data, size_t data_size, const uint8_t *signature, size_t signature_size, int32_t ecdsa);
#endif
