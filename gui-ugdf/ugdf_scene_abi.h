/*
 * nextpnr -- Next Generation Place and Route
 *
 * Qt-free, Python-free UGDF Scene ABI (native + WASM32).
 * Structurally eliminates stale dict::at() crashes (nextpnr#2070) by
 * snapshotting ctx->cells / ctx->nets with a monotonic generation counter
 * and returning explicit status codes instead of throwing.
 */

#ifndef NEXTPNR_UGDF_SCENE_ABI_H
#define NEXTPNR_UGDF_SCENE_ABI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NP_UGDF_MAGIC   0x46444755u /* "UGDF" little-endian */
#define NP_UGDF_VERSION 1u

typedef enum np_ugdf_status {
    NP_UGDF_OK            = 0,
    NP_UGDF_ERR_NULL      = -1,
    NP_UGDF_ERR_NOT_FOUND = -2,
    NP_UGDF_ERR_STALE_GEN = -3,
    NP_UGDF_ERR_BAD_BUF   = -4
} np_ugdf_status_t;

typedef enum np_ugdf_elem_kind {
    NP_UGDF_ELEM_BEL  = 1,
    NP_UGDF_ELEM_CELL = 2,
    NP_UGDF_ELEM_NET  = 3,
    NP_UGDF_ELEM_WIRE = 4,
    NP_UGDF_ELEM_PIP  = 5
} np_ugdf_elem_kind_t;

typedef struct np_ugdf_header {
    uint32_t magic;       /* NP_UGDF_MAGIC */
    uint32_t version;     /* NP_UGDF_VERSION */
    uint32_t generation;  /* monotonic snapshot generation */
    uint32_t flags;       /* bit 0: pack_failed */
    float    grid_w;
    float    grid_h;
    uint32_t num_rects;
    uint32_t num_lines;
    uint32_t num_items;   /* searchable tree items (cells + nets) */
    uint32_t string_bytes;
} np_ugdf_header_t;

/* Packed 2D rect primitive for direct WebGPU / aos-wgpu / Canvas2D upload. */
typedef struct np_ugdf_rect {
    float    x, y, w, h;
    uint32_t rgba;
    uint32_t item_index;  /* index into items[] or UINT32_MAX */
    uint8_t  kind;        /* np_ugdf_elem_kind_t */
    uint8_t  pad[3];
} np_ugdf_rect_t;

/* Packed 2D line segment primitive (nets / wires / pips). */
typedef struct np_ugdf_line {
    float    x0, y0, x1, y1;
    uint32_t rgba;
    uint32_t item_index;  /* index into items[] or UINT32_MAX */
    uint8_t  kind;
    uint8_t  pad[3];
} np_ugdf_line_t;

/* Tree item metadata with alive flag (stale rows stay safe to hover/select). */
typedef struct np_ugdf_item {
    uint32_t name_off;    /* offset into string table */
    uint32_t name_len;
    uint32_t type_off;    /* cell type or net summary */
    uint32_t type_len;
    uint32_t parent_index;/* UINT32_MAX if root */
    uint8_t  kind;        /* np_ugdf_elem_kind_t */
    uint8_t  alive;       /* 1 if currently present in ctx, 0 if stale */
    uint8_t  pad[2];
} np_ugdf_item_t;

/*
 * Hit-test result: always returns NP_UGDF_OK with found=0 when nothing
 * (or only a stale element) is hit — never aborts or throws.
 */
typedef struct np_ugdf_hit {
    uint32_t generation;
    uint32_t item_index;
    uint8_t  found;
    uint8_t  alive;
    uint8_t  kind;
    uint8_t  pad;
} np_ugdf_hit_t;

/* Validate a serialized UGDF buffer header and bounds (safe for untrusted WASM input). */
np_ugdf_status_t np_ugdf_validate_buffer(const uint8_t *buf, size_t len);

/* Read-only hit test over rects[] in a validated UGDF scene buffer. */
np_ugdf_status_t np_ugdf_hit_test(const uint8_t *buf,
                                  size_t len,
                                  float x,
                                  float y,
                                  np_ugdf_hit_t *out_hit);

/* Safe lookup of an item's name string (returns NP_UGDF_ERR_NOT_FOUND if out of range or stale). */
np_ugdf_status_t np_ugdf_get_item_name(const uint8_t *buf,
                                       size_t len,
                                       uint32_t item_index,
                                       uint32_t expected_gen,
                                       const char **out_ptr,
                                       uint32_t *out_len,
                                       uint8_t *out_alive);

#ifdef __cplusplus
}
#endif

#endif /* NEXTPNR_UGDF_SCENE_ABI_H */
