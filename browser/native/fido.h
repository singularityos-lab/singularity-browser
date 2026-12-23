#ifndef BROWSER_FIDO_H
#define BROWSER_FIDO_H
#include <stddef.h>
#include <stdint.h>

/* The first security key plugged in, for browser_fido_text_free, or NULL. */
char *browser_fido_find(void);
void browser_fido_text_free(char *text);

/* 1 when the key asks for a PIN, 0 when it does not, a negative code when it cannot be opened. */
int32_t browser_fido_needs_pin(const char *path);

/* A request holds its own copy of what it is given and may run on another thread. */
uint64_t browser_fido_request(const char *path, const char *rp_id, const uint8_t *hash, size_t hash_size, const uint8_t *ids, size_t ids_size, int32_t verify, const char *pin);
void browser_fido_account(uint64_t request, const char *rp_name, const uint8_t *user, size_t user_size, const char *user_name, const char *display_name, int32_t resident);
int32_t browser_fido_run(uint64_t request);
/* 0 the credential, 1 the authenticator data, 2 the signature, 3 the user handle. */
const uint8_t *browser_fido_answer(uint64_t request, int32_t part, size_t *size);
void browser_fido_release(uint64_t request);
void browser_fido_cancel(void);
#endif
