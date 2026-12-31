/*
 * Standalone C++20 smoke test for ugdf_scene_exporter.h -> ugdf_scene_core.c.
 */

#include "ugdf_scene_exporter.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <unordered_map>

namespace {
struct MockBelId {
    int id = -1;
    bool operator==(const MockBelId &) const = default;
    bool operator!=(const MockBelId &) const = default;
};
struct MockLoc { int x, y; };
struct MockCell {
    std::string name;
    std::string type;
    MockBelId bel;
};
struct MockPortRef {
    MockCell *cell = nullptr;
};
struct MockNet {
    std::string name;
    MockPortRef driver;
    std::vector<MockPortRef> users;
};
struct MockContext {
    std::unordered_map<std::string, std::unique_ptr<MockCell>> cells;
    std::unordered_map<std::string, std::unique_ptr<MockNet>> nets;
    int getGridDimX() const { return 54; }
    int getGridDimY() const { return 30; }
    MockLoc getBelLocation(MockBelId b) const { return { b.id % 54, b.id / 54 }; }
    const char *nameOf(const MockCell *c) const { return c->name.c_str(); }
    const char *nameOf(const MockNet *n) const { return n->name.c_str(); }
    const char *nameOf(const std::string &s) const { return s.c_str(); }
};
} // namespace

int main()
{
    MockContext ctx;
    auto c1 = std::make_unique<MockCell>(MockCell{ "hdmi_clkp", "OBUF", { 5 } });
    auto c2 = std::make_unique<MockCell>(MockCell{ "clkbuf", "BUFG", { 65 } });
    auto *p1 = c1.get();
    auto *p2 = c2.get();
    ctx.cells["hdmi_clkp"] = std::move(c1);
    ctx.cells["clkbuf"] = std::move(c2);

    auto net = std::make_unique<MockNet>();
    net->name = "clk_net";
    net->driver = { p1 };
    net->users.push_back({ p2 });
    ctx.nets["clk_net"] = std::move(net);

    auto buf = nextpnr_ugdf::export_context_to_ugdf(&ctx, 7u, true, { "clkser_D0_VCC_V" });

    if (np_ugdf_validate_buffer(buf.data(), buf.size()) != NP_UGDF_OK) {
        std::fprintf(stderr, "FAIL: validate_buffer\n");
        return 1;
    }

    const auto *hdr = reinterpret_cast<const np_ugdf_header_t *>(buf.data());
    if (hdr->generation != 7u || hdr->flags != 1u || hdr->num_rects != 2u || hdr->num_lines != 1u || hdr->num_items != 4u) {
        std::fprintf(stderr, "FAIL: header mismatch gen=%u rects=%u lines=%u items=%u\n",
                     hdr->generation, hdr->num_rects, hdr->num_lines, hdr->num_items);
        return 1;
    }

    np_ugdf_hit_t hit{};
    if (np_ugdf_hit_test(buf.data(), buf.size(), 5.5f, 0.5f, &hit) != NP_UGDF_OK || !hit.found || !hit.alive) {
        std::fprintf(stderr, "FAIL: live cell hit test\n");
        return 1;
    }

    // Verify stale item (index 2: clkser_D0_VCC_V) is safely readable with alive == 0
    const char *sname = nullptr;
    uint32_t slen = 0;
    uint8_t alive = 1;
    if (np_ugdf_get_item_name(buf.data(), buf.size(), 2u, 7u, &sname, &slen, &alive) != NP_UGDF_OK ||
        alive != 0 || slen != 15u || std::memcmp(sname, "clkser_D0_VCC_V", 15u) != 0) {
        std::fprintf(stderr, "FAIL: stale item check\n");
        return 1;
    }

    std::printf("PASS: ugdf_scene_exporter C++20 -> C11 round-trip (%zu bytes, 2 rects, 1 line, 4 items incl. stale)\n", buf.size());
    return 0;
}
