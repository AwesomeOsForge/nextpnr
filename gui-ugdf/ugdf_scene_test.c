/*
 * Strict ISO C11 unit tests for nextpnr Qt-free UGDF scene ABI.
 * Covers stale cell/net lookup safety (regression for nextpnr#2070).
 */

#include "ugdf_scene_abi.h"

#include <stdio.h>
#include <string.h>

static int assert_eq_int(const char *label, int got, int want)
{
    if (got != want) {
        fprintf(stderr, "FAIL %s: got=%d want=%d\n", label, got, want);
        return 1;
    }
    return 0;
}

int main(void)
{
    int fails = 0;

    const char strings[] = "hdmi_clkp" "clkser_D0_VCC_V";
    const uint32_t s_hdmi_off = 0u;
    const uint32_t s_hdmi_len = 9u;
    const uint32_t s_stale_off = 9u;
    const uint32_t s_stale_len = 15u;

    uint8_t buf[sizeof(np_ugdf_header_t) +
                2u * sizeof(np_ugdf_rect_t) +
                1u * sizeof(np_ugdf_line_t) +
                2u * sizeof(np_ugdf_item_t) +
                sizeof(strings) - 1u];
    memset(buf, 0, sizeof(buf));

    np_ugdf_header_t hdr = {
        .magic = NP_UGDF_MAGIC,
        .version = NP_UGDF_VERSION,
        .generation = 42u,
        .flags = 1u, /* pack_failed */
        .grid_w = 54.0f,
        .grid_h = 30.0f,
        .num_rects = 2u,
        .num_lines = 1u,
        .num_items = 2u,
        .string_bytes = (uint32_t)(sizeof(strings) - 1u),
    };
    memcpy(buf, &hdr, sizeof(hdr));

    np_ugdf_rect_t rects[2] = {
        { 1.0f, 2.0f, 4.0f, 4.0f, 0x38BDF8FFu, 0u, NP_UGDF_ELEM_CELL, {0, 0, 0} },
        { 10.0f, 2.0f, 4.0f, 4.0f, 0xEF444488u, 1u, NP_UGDF_ELEM_CELL, {0, 0, 0} },
    };
    size_t off = sizeof(hdr);
    memcpy(buf + off, rects, sizeof(rects));
    off += sizeof(rects);

    np_ugdf_line_t line = { 5.0f, 4.0f, 10.0f, 4.0f, 0x22C55EFFu, 0u, NP_UGDF_ELEM_NET, {0, 0, 0} };
    memcpy(buf + off, &line, sizeof(line));
    off += sizeof(line);

    np_ugdf_item_t items[2] = {
        { s_hdmi_off, s_hdmi_len, 0u, 0u, UINT32_MAX, NP_UGDF_ELEM_CELL, 1u, {0, 0} },
        { s_stale_off, s_stale_len, 0u, 0u, UINT32_MAX, NP_UGDF_ELEM_CELL, 0u, {0, 0} }, /* stale! */
    };
    memcpy(buf + off, items, sizeof(items));
    off += sizeof(items);
    memcpy(buf + off, strings, sizeof(strings) - 1u);

    /* 1. Valid buffer */
    fails += assert_eq_int("validate_ok", np_ugdf_validate_buffer(buf, sizeof(buf)), NP_UGDF_OK);
    /* 2. Truncated buffer rejected */
    fails += assert_eq_int("validate_trunc", np_ugdf_validate_buffer(buf, sizeof(buf) - 1u), NP_UGDF_ERR_BAD_BUF);
    /* 3. NULL rejected */
    fails += assert_eq_int("validate_null", np_ugdf_validate_buffer(NULL, 0), NP_UGDF_ERR_NULL);

    /* 4. Live cell hit test */
    np_ugdf_hit_t hit;
    fails += assert_eq_int("hit_live_st", np_ugdf_hit_test(buf, sizeof(buf), 2.5f, 3.5f, &hit), NP_UGDF_OK);
    fails += assert_eq_int("hit_live_found", hit.found, 1);
    fails += assert_eq_int("hit_live_idx", (int)hit.item_index, 0);
    fails += assert_eq_int("hit_live_alive", hit.alive, 1);

    /* 5. Stale cell hover (nextpnr#2070) — safe, never crashes, alive == 0 */
    fails += assert_eq_int("hit_stale_st", np_ugdf_hit_test(buf, sizeof(buf), 11.0f, 3.0f, &hit), NP_UGDF_OK);
    fails += assert_eq_int("hit_stale_found", hit.found, 1);
    fails += assert_eq_int("hit_stale_idx", (int)hit.item_index, 1);
    fails += assert_eq_int("hit_stale_alive", hit.alive, 0);

    /* 6. Miss */
    fails += assert_eq_int("hit_miss_st", np_ugdf_hit_test(buf, sizeof(buf), 99.0f, 99.0f, &hit), NP_UGDF_OK);
    fails += assert_eq_int("hit_miss_found", hit.found, 0);

    /* 7. Stale generation check */
    const char *name = NULL;
    uint32_t name_len = 0;
    uint8_t alive = 0;
    fails += assert_eq_int("gen_mismatch", np_ugdf_get_item_name(buf, sizeof(buf), 0u, 41u, &name, &name_len, &alive), NP_UGDF_ERR_STALE_GEN);
    fails += assert_eq_int("oob_idx", np_ugdf_get_item_name(buf, sizeof(buf), 99u, 42u, &name, &name_len, &alive), NP_UGDF_ERR_NOT_FOUND);

    /* 8. Valid stale item name read (alive == 0) */
    fails += assert_eq_int("stale_name_ok", np_ugdf_get_item_name(buf, sizeof(buf), 1u, 42u, &name, &name_len, &alive), NP_UGDF_OK);
    fails += assert_eq_int("stale_name_alive", alive, 0);
    fails += assert_eq_int("stale_name_cmp", memcmp(name, "clkser_D0_VCC_V", 15u), 0);

    if (fails == 0) {
        printf("PASS: nextpnr gui-ugdf C11 ABI suite (8/8 checks, buf=%zu bytes)\n", sizeof(buf));
        return 0;
    }
    return 1;
}
