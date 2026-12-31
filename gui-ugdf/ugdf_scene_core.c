/*
 * nextpnr -- Next Generation Place and Route
 *
 * Strict ISO C11 implementation of the Qt-free UGDF scene reader/validator.
 * Compiles identically for native x64/arm64 and wasm32 (zero libc/Qt/Python deps).
 */

#include "ugdf_scene_abi.h"

static int safe_mul_add_size(size_t base, size_t count, size_t elem_size, size_t *out)
{
    if (elem_size != 0 && count > (SIZE_MAX - base) / elem_size) {
        return 0;
    }
    *out = base + count * elem_size;
    return 1;
}

static size_t ugdf_total_bytes(const np_ugdf_header_t *hdr, int *ok)
{
    size_t off = sizeof(np_ugdf_header_t);
    if (!safe_mul_add_size(off, hdr->num_rects, sizeof(np_ugdf_rect_t), &off)) {
        *ok = 0;
        return 0;
    }
    if (!safe_mul_add_size(off, hdr->num_lines, sizeof(np_ugdf_line_t), &off)) {
        *ok = 0;
        return 0;
    }
    if (!safe_mul_add_size(off, hdr->num_items, sizeof(np_ugdf_item_t), &off)) {
        *ok = 0;
        return 0;
    }
    if (!safe_mul_add_size(off, hdr->string_bytes, 1u, &off)) {
        *ok = 0;
        return 0;
    }
    *ok = 1;
    return off;
}

np_ugdf_status_t np_ugdf_validate_buffer(const uint8_t *buf, size_t len)
{
    if (!buf) {
        return NP_UGDF_ERR_NULL;
    }
    if (len < sizeof(np_ugdf_header_t)) {
        return NP_UGDF_ERR_BAD_BUF;
    }
    const np_ugdf_header_t *hdr = (const np_ugdf_header_t *)(const void *)buf;
    if (hdr->magic != NP_UGDF_MAGIC || hdr->version != NP_UGDF_VERSION) {
        return NP_UGDF_ERR_BAD_BUF;
    }
    int ok = 0;
    size_t expected = ugdf_total_bytes(hdr, &ok);
    if (!ok || len < expected) {
        return NP_UGDF_ERR_BAD_BUF;
    }
    return NP_UGDF_OK;
}

np_ugdf_status_t np_ugdf_hit_test(const uint8_t *buf,
                                  size_t len,
                                  float x,
                                  float y,
                                  np_ugdf_hit_t *out_hit)
{
    if (!out_hit) {
        return NP_UGDF_ERR_NULL;
    }
    out_hit->generation = 0;
    out_hit->item_index = UINT32_MAX;
    out_hit->found = 0;
    out_hit->alive = 0;
    out_hit->kind = 0;
    out_hit->pad = 0;

    np_ugdf_status_t st = np_ugdf_validate_buffer(buf, len);
    if (st != NP_UGDF_OK) {
        return st;
    }

    const np_ugdf_header_t *hdr = (const np_ugdf_header_t *)(const void *)buf;
    const np_ugdf_rect_t *rects =
        (const np_ugdf_rect_t *)(const void *)(buf + sizeof(np_ugdf_header_t));
    const size_t items_off =
        sizeof(np_ugdf_header_t) +
        (size_t)hdr->num_rects * sizeof(np_ugdf_rect_t) +
        (size_t)hdr->num_lines * sizeof(np_ugdf_line_t);
    const np_ugdf_item_t *items =
        (const np_ugdf_item_t *)(const void *)(buf + items_off);

    out_hit->generation = hdr->generation;

    /* Reverse scan so top-most drawn primitive wins. */
    for (uint32_t i = hdr->num_rects; i > 0; --i) {
        const np_ugdf_rect_t *r = &rects[i - 1u];
        if (x >= r->x && x <= r->x + r->w && y >= r->y && y <= r->y + r->h) {
            out_hit->found = 1;
            out_hit->item_index = r->item_index;
            out_hit->kind = r->kind;
            if (r->item_index < hdr->num_items) {
                out_hit->alive = items[r->item_index].alive;
            }
            return NP_UGDF_OK;
        }
    }
    return NP_UGDF_OK;
}

np_ugdf_status_t np_ugdf_get_item_name(const uint8_t *buf,
                                       size_t len,
                                       uint32_t item_index,
                                       uint32_t expected_gen,
                                       const char **out_ptr,
                                       uint32_t *out_len,
                                       uint8_t *out_alive)
{
    if (!out_ptr || !out_len || !out_alive) {
        return NP_UGDF_ERR_NULL;
    }
    *out_ptr = NULL;
    *out_len = 0;
    *out_alive = 0;

    np_ugdf_status_t st = np_ugdf_validate_buffer(buf, len);
    if (st != NP_UGDF_OK) {
        return st;
    }

    const np_ugdf_header_t *hdr = (const np_ugdf_header_t *)(const void *)buf;
    if (expected_gen != 0 && hdr->generation != expected_gen) {
        return NP_UGDF_ERR_STALE_GEN;
    }
    if (item_index >= hdr->num_items) {
        return NP_UGDF_ERR_NOT_FOUND;
    }

    const size_t items_off =
        sizeof(np_ugdf_header_t) +
        (size_t)hdr->num_rects * sizeof(np_ugdf_rect_t) +
        (size_t)hdr->num_lines * sizeof(np_ugdf_line_t);
    const size_t str_off = items_off + (size_t)hdr->num_items * sizeof(np_ugdf_item_t);

    const np_ugdf_item_t *it =
        (const np_ugdf_item_t *)(const void *)(buf + items_off) + item_index;

    if ((size_t)it->name_off > hdr->string_bytes ||
        (size_t)it->name_len > hdr->string_bytes - (size_t)it->name_off) {
        return NP_UGDF_ERR_BAD_BUF;
    }

    *out_ptr = (const char *)(buf + str_off + it->name_off);
    *out_len = it->name_len;
    *out_alive = it->alive;
    return NP_UGDF_OK;
}
