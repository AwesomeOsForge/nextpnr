/*
 * nextpnr -- Next Generation Place and Route
 *
 * Header-only, Qt-free, Python-free C++ exporter from any nextpnr Context
 * (himbaechel/gowin, ice40, ecp5, nexus, generic) into the flat binary
 * nextpnr.ugdf.scene.v1 buffer defined by ugdf_scene_abi.h.
 *
 * Safety guarantee (nextpnr#2070):
 *  - Never calls ctx->cells.at(...) or ctx->nets.at(...).
 *  - Tracks a monotonic generation counter and marks removed/stale entries
 *    with alive=0 so hover/inspect can never abort or throw.
 */

#ifndef NEXTPNR_UGDF_SCENE_EXPORTER_H
#define NEXTPNR_UGDF_SCENE_EXPORTER_H

#include "ugdf_scene_abi.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace nextpnr_ugdf {

template <typename ContextT>
inline std::vector<uint8_t> export_context_to_ugdf(const ContextT *ctx,
                                                   uint32_t generation,
                                                   bool pack_failed = false,
                                                   const std::vector<std::string> &stale_cell_names = {})
{
    std::vector<np_ugdf_rect_t> rects;
    std::vector<np_ugdf_line_t> lines;
    std::vector<np_ugdf_item_t> items;
    std::string strtab;

    auto intern = [&](const std::string &s, uint32_t &off, uint32_t &len) {
        off = static_cast<uint32_t>(strtab.size());
        len = static_cast<uint32_t>(s.size());
        strtab.append(s);
    };

    const float grid_w = static_cast<float>(ctx->getGridDimX());
    const float grid_h = static_cast<float>(ctx->getGridDimY());

    // 1. Live cells
    for (const auto &entry : ctx->cells) {
        const auto *cell = entry.second.get();
        if (!cell) {
            continue;
        }
        np_ugdf_item_t it{};
        const char *cname = ctx->nameOf(cell);
        const char *ctype = ctx->nameOf(cell->type);
        intern(cname ? cname : "", it.name_off, it.name_len);
        intern(ctype ? ctype : "", it.type_off, it.type_len);
        it.parent_index = UINT32_MAX;
        it.kind = NP_UGDF_ELEM_CELL;
        it.alive = 1;
        const uint32_t item_idx = static_cast<uint32_t>(items.size());
        items.push_back(it);

        if (cell->bel != decltype(cell->bel)()) {
            const auto loc = ctx->getBelLocation(cell->bel);
            np_ugdf_rect_t r{};
            r.x = static_cast<float>(loc.x) + 0.1f;
            r.y = static_cast<float>(loc.y) + 0.1f;
            r.w = 0.8f;
            r.h = 0.8f;
            r.rgba = 0x38BDF8FFu; // sky-400 live placed cell
            r.item_index = item_idx;
            r.kind = NP_UGDF_ELEM_CELL;
            rects.push_back(r);
        }
    }

    // 2. Stale/removed cell names retained by a UI tree model (alive = 0, never crashes)
    for (const std::string &stale_name : stale_cell_names) {
        np_ugdf_item_t it{};
        intern(stale_name, it.name_off, it.name_len);
        it.parent_index = UINT32_MAX;
        it.kind = NP_UGDF_ELEM_CELL;
        it.alive = 0;
        items.push_back(it);
    }

    // 3. Live nets as driver -> user line segments (placed endpoints only)
    for (const auto &entry : ctx->nets) {
        const auto *net = entry.second.get();
        if (!net) {
            continue;
        }
        np_ugdf_item_t it{};
        const char *nname = ctx->nameOf(net);
        intern(nname ? nname : "", it.name_off, it.name_len);
        it.parent_index = UINT32_MAX;
        it.kind = NP_UGDF_ELEM_NET;
        it.alive = 1;
        const uint32_t net_idx = static_cast<uint32_t>(items.size());
        items.push_back(it);

        const auto *drv = net->driver.cell;
        if (!drv || drv->bel == decltype(drv->bel)()) {
            continue;
        }
        const auto dloc = ctx->getBelLocation(drv->bel);
        for (const auto &user : net->users) {
            if (!user.cell || user.cell->bel == decltype(user.cell->bel)()) {
                continue;
            }
            const auto uloc = ctx->getBelLocation(user.cell->bel);
            np_ugdf_line_t l{};
            l.x0 = static_cast<float>(dloc.x) + 0.5f;
            l.y0 = static_cast<float>(dloc.y) + 0.5f;
            l.x1 = static_cast<float>(uloc.x) + 0.5f;
            l.y1 = static_cast<float>(uloc.y) + 0.5f;
            l.rgba = 0x22C55ECCu; // green-500 routed/flyline net
            l.item_index = net_idx;
            l.kind = NP_UGDF_ELEM_NET;
            lines.push_back(l);
        }
    }

    // 4. Pack contiguous binary UGDF buffer
    np_ugdf_header_t hdr{};
    hdr.magic = NP_UGDF_MAGIC;
    hdr.version = NP_UGDF_VERSION;
    hdr.generation = generation;
    hdr.flags = pack_failed ? 1u : 0u;
    hdr.grid_w = grid_w;
    hdr.grid_h = grid_h;
    hdr.num_rects = static_cast<uint32_t>(rects.size());
    hdr.num_lines = static_cast<uint32_t>(lines.size());
    hdr.num_items = static_cast<uint32_t>(items.size());
    hdr.string_bytes = static_cast<uint32_t>(strtab.size());

    const size_t total =
        sizeof(hdr) +
        rects.size() * sizeof(np_ugdf_rect_t) +
        lines.size() * sizeof(np_ugdf_line_t) +
        items.size() * sizeof(np_ugdf_item_t) +
        strtab.size();

    std::vector<uint8_t> out(total);
    size_t off = 0;
    std::memcpy(out.data() + off, &hdr, sizeof(hdr));
    off += sizeof(hdr);
    if (!rects.empty()) {
        const size_t n = rects.size() * sizeof(np_ugdf_rect_t);
        std::memcpy(out.data() + off, rects.data(), n);
        off += n;
    }
    if (!lines.empty()) {
        const size_t n = lines.size() * sizeof(np_ugdf_line_t);
        std::memcpy(out.data() + off, lines.data(), n);
        off += n;
    }
    if (!items.empty()) {
        const size_t n = items.size() * sizeof(np_ugdf_item_t);
        std::memcpy(out.data() + off, items.data(), n);
        off += n;
    }
    if (!strtab.empty()) {
        std::memcpy(out.data() + off, strtab.data(), strtab.size());
    }
    return out;
}

} // namespace nextpnr_ugdf

#endif // NEXTPNR_UGDF_SCENE_EXPORTER_H
