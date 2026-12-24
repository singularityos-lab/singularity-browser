#define _GNU_SOURCE
#include "fido.h"
#include <fido.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t size;
} fido_bytes;

typedef struct {
    char *path, *rp_id, *rp_name, *user_name, *display_name, *pin;
    fido_bytes hash, ids, user, answers[4];
    int32_t verify, resident, creates;
} fido_request;

static pthread_mutex_t busy_lock = PTHREAD_MUTEX_INITIALIZER;
static fido_dev_t *busy_device = NULL;

static fido_bytes
copy_bytes(const uint8_t *data, size_t size)
{
    fido_bytes copy = { NULL, 0 };
    if (!data || size == 0)
        return copy;
    copy.data = malloc(size);
    if (copy.data) {
        memcpy(copy.data, data, size);
        copy.size = size;
    }
    return copy;
}

static char *
copy_text(const char *text)
{
    return text ? strdup(text) : NULL;
}

char *
browser_fido_find(void)
{
    fido_init(0);
    fido_dev_info_t *list = fido_dev_info_new(16);
    size_t found = 0;
    char *path = NULL;
    if (list && fido_dev_info_manifest(list, 16, &found) == FIDO_OK && found > 0)
        path = copy_text(fido_dev_info_path(fido_dev_info_ptr(list, 0)));
    fido_dev_info_free(&list, 16);
    return path;
}

void
browser_fido_text_free(char *text)
{
    free(text);
}

static fido_dev_t *
open_device(const char *path, int *rc)
{
    fido_init(0);
    fido_dev_t *device = fido_dev_new();
    if (!device) {
        *rc = FIDO_ERR_INTERNAL;
        return NULL;
    }
    *rc = fido_dev_open(device, path);
    if (*rc != FIDO_OK) {
        fido_dev_free(&device);
        return NULL;
    }
    return device;
}

static void
mark_busy(fido_dev_t *device)
{
    pthread_mutex_lock(&busy_lock);
    busy_device = device;
    pthread_mutex_unlock(&busy_lock);
}

static void
close_device(fido_dev_t *device)
{
    pthread_mutex_lock(&busy_lock);
    if (busy_device == device)
        busy_device = NULL;
    pthread_mutex_unlock(&busy_lock);
    fido_dev_close(device);
    fido_dev_free(&device);
}

void
browser_fido_cancel(void)
{
    pthread_mutex_lock(&busy_lock);
    if (busy_device)
        fido_dev_cancel(busy_device);
    pthread_mutex_unlock(&busy_lock);
}

int32_t
browser_fido_needs_pin(const char *path)
{
    int rc;
    fido_dev_t *device = open_device(path, &rc);
    if (!device)
        return -rc;
    int32_t result = fido_dev_has_pin(device) && !fido_dev_has_uv(device) ? 1 : 0;
    close_device(device);
    return result;
}

static fido_request *
request_of(uint64_t request)
{
    return (fido_request *) (uintptr_t) request;
}

uint64_t
browser_fido_request(const char *path, const char *rp_id, const uint8_t *hash, size_t hash_size, const uint8_t *ids, size_t ids_size, int32_t verify, const char *pin)
{
    fido_request *made = calloc(1, sizeof *made);
    if (!made)
        return 0;
    made->path = copy_text(path);
    made->rp_id = copy_text(rp_id);
    made->hash = copy_bytes(hash, hash_size);
    made->ids = copy_bytes(ids, ids_size);
    made->verify = verify;
    made->pin = copy_text(pin);
    return (uint64_t) (uintptr_t) made;
}

void
browser_fido_account(uint64_t request, const char *rp_name, const uint8_t *user, size_t user_size, const char *user_name, const char *display_name, int32_t resident)
{
    fido_request *made = request_of(request);
    made->creates = 1;
    made->rp_name = copy_text(rp_name);
    made->user = copy_bytes(user, user_size);
    made->user_name = copy_text(user_name);
    made->display_name = copy_text(display_name);
    made->resident = resident;
}

static void
each_id(const fido_bytes *packed, fido_cred_t *cred, fido_assert_t *assertion)
{
    size_t at = 0;
    while (at + 2 <= packed->size) {
        size_t length = ((size_t) packed->data[at] << 8) | packed->data[at + 1];
        at += 2;
        if (at + length > packed->size)
            break;
        if (cred)
            fido_cred_exclude(cred, packed->data + at, length);
        if (assertion)
            fido_assert_allow_cred(assertion, packed->data + at, length);
        at += length;
    }
}

static int
make_credential(fido_request *r, fido_dev_t *device)
{
    fido_cred_t *cred = fido_cred_new();
    int rc = cred ? fido_cred_set_type(cred, COSE_ES256) : FIDO_ERR_INTERNAL;
    if (rc == FIDO_OK) rc = fido_cred_set_clientdata_hash(cred, r->hash.data, r->hash.size);
    if (rc == FIDO_OK) rc = fido_cred_set_rp(cred, r->rp_id, r->rp_name);
    if (rc == FIDO_OK) rc = fido_cred_set_user(cred, r->user.data, r->user.size, r->user_name, r->display_name, NULL);
    if (rc == FIDO_OK) rc = fido_cred_set_rk(cred, r->resident ? FIDO_OPT_TRUE : FIDO_OPT_OMIT);
    if (rc == FIDO_OK && r->verify && !r->pin && fido_dev_has_uv(device)) rc = fido_cred_set_uv(cred, FIDO_OPT_TRUE);
    if (rc == FIDO_OK) {
        each_id(&r->ids, cred, NULL);
        mark_busy(device);
        rc = fido_dev_make_cred(device, cred, r->pin);
    }
    if (rc == FIDO_OK) {
        r->answers[0] = copy_bytes(fido_cred_id_ptr(cred), fido_cred_id_len(cred));
        r->answers[1] = copy_bytes(fido_cred_authdata_raw_ptr(cred), fido_cred_authdata_raw_len(cred));
        if (!r->answers[0].data || !r->answers[1].data)
            rc = FIDO_ERR_INTERNAL;
    }
    fido_cred_free(&cred);
    return rc;
}

static int
get_assertion(fido_request *r, fido_dev_t *device)
{
    fido_assert_t *assertion = fido_assert_new();
    int rc = assertion ? fido_assert_set_clientdata_hash(assertion, r->hash.data, r->hash.size) : FIDO_ERR_INTERNAL;
    if (rc == FIDO_OK) rc = fido_assert_set_rp(assertion, r->rp_id);
    if (rc == FIDO_OK) rc = fido_assert_set_up(assertion, FIDO_OPT_TRUE);
    if (rc == FIDO_OK && r->verify && !r->pin && fido_dev_has_uv(device)) rc = fido_assert_set_uv(assertion, FIDO_OPT_TRUE);
    if (rc == FIDO_OK) {
        each_id(&r->ids, NULL, assertion);
        mark_busy(device);
        rc = fido_dev_get_assert(device, assertion, r->pin);
    }
    if (rc == FIDO_OK && fido_assert_count(assertion) == 0)
        rc = FIDO_ERR_NO_CREDENTIALS;
    if (rc == FIDO_OK) {
        r->answers[0] = copy_bytes(fido_assert_id_ptr(assertion, 0), fido_assert_id_len(assertion, 0));
        r->answers[1] = copy_bytes(fido_assert_authdata_raw_ptr(assertion, 0), fido_assert_authdata_raw_len(assertion, 0));
        r->answers[2] = copy_bytes(fido_assert_sig_ptr(assertion, 0), fido_assert_sig_len(assertion, 0));
        r->answers[3] = copy_bytes(fido_assert_user_id_ptr(assertion, 0), fido_assert_user_id_len(assertion, 0));
        if (!r->answers[0].data || !r->answers[1].data || !r->answers[2].data)
            rc = FIDO_ERR_INTERNAL;
    }
    fido_assert_free(&assertion);
    return rc;
}

int32_t
browser_fido_run(uint64_t request)
{
    fido_request *r = request_of(request);
    int rc;
    fido_dev_t *device = open_device(r->path, &rc);
    if (!device)
        return rc;
    rc = r->creates ? make_credential(r, device) : get_assertion(r, device);
    close_device(device);
    return rc;
}

const uint8_t *
browser_fido_answer(uint64_t request, int32_t part, size_t *size)
{
    fido_request *r = request_of(request);
    *size = r->answers[part & 3].size;
    return r->answers[part & 3].data;
}

static void
wipe_text(char *text)
{
    if (!text)
        return;
    volatile char *at = text;
    while (*at)
        *at++ = 0;
    free(text);
}

void
browser_fido_release(uint64_t request)
{
    fido_request *r = request_of(request);
    if (!r)
        return;
    free(r->path);
    free(r->rp_id);
    free(r->rp_name);
    free(r->user_name);
    free(r->display_name);
    wipe_text(r->pin);
    free(r->hash.data);
    free(r->ids.data);
    free(r->user.data);
    for (int i = 0; i < 4; i++)
        free(r->answers[i].data);
    free(r);
}
