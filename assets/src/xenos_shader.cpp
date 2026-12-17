// SPDX-License-Identifier: GPL-3.0-only
// See xenos_shader.hpp for provenance and recovered/partial status.
#include "skate3/assets/xenos_shader.hpp"
#include <bit>
#include <cstring>
#include <stdexcept>

namespace skate3::assets {
namespace {

[[noreturn]] void fail(const std::string& m) { throw std::runtime_error("Xenos shader: " + m); }

class BigEndian {
public:
    explicit BigEndian(std::span<const std::uint8_t> b) : b_(b) {}
    std::uint32_t u32(std::size_t at) const {
        need(at, 4);
        return std::uint32_t{b_[at]} << 24 | std::uint32_t{b_[at + 1]} << 16 | std::uint32_t{b_[at + 2]} << 8 | b_[at + 3];
    }
    std::uint16_t u16(std::size_t at) const {
        need(at, 2);
        return static_cast<std::uint16_t>(b_[at] << 8 | b_[at + 1]);
    }
    std::string cstring(std::size_t at) const {
        need(at, 1);
        std::size_t end = at;
        while (end < b_.size() && b_[end] != 0) ++end;
        if (end == b_.size()) fail("unterminated string");
        return {reinterpret_cast<const char*>(b_.data() + at), end - at};
    }
    void need(std::size_t at, std::size_t n) const {
        if (at > b_.size() || n > b_.size() - at) fail("read past end at " + std::to_string(at));
    }
    std::size_t size() const { return b_.size(); }

private:
    std::span<const std::uint8_t> b_;
};

constexpr std::uint32_t magic_pixel = 0x102A1100u, magic_vertex = 0x102A1101u;

void parse_constant_table(const BigEndian& r, std::size_t block, XenosShader& s) {
    const std::uint32_t length = r.u32(block);
    const std::size_t ctab = block + 4; // D3DX offsets are relative to here
    r.need(ctab, length);
    if (r.u32(ctab) != 0x1C) fail("unexpected CTAB header size");
    s.ctab_creator = r.cstring(ctab + r.u32(ctab + 4));
    s.ctab_version = r.u32(ctab + 8);
    const std::uint32_t count = r.u32(ctab + 12), info = r.u32(ctab + 16);
    s.ctab_target = r.cstring(ctab + r.u32(ctab + 24));
    if (count > 4096) fail("implausible constant count");
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t e = ctab + info + std::size_t{i} * 20;
        XenosConstant c;
        c.name = r.cstring(ctab + r.u32(e));
        const auto set = r.u16(e + 4);
        if (set > 3) fail("invalid register set for " + c.name);
        c.set = static_cast<XenosRegisterSet>(set);
        c.index = r.u16(e + 6);
        c.count = r.u16(e + 8);
        if (const std::uint32_t type = r.u32(e + 12); type) {
            const std::size_t ti = ctab + type;
            c.type_class = r.u16(ti);
            c.type = r.u16(ti + 2);
            c.rows = r.u16(ti + 4);
            c.columns = r.u16(ti + 6);
            c.elements = r.u16(ti + 8);
        }
        s.constants.push_back(std::move(c));
    }
}

void walk_microcode(XenosShader& s) {
    const auto& w = s.microcode;
    if (w.size() % 3 != 0) fail("microcode is not a whole number of 96-bit instructions");
    const std::size_t slots = w.size() / 3;
    // Control flow: pairs of 48-bit instructions per 3 dwords, until the first
    // exec's target address (instructions start after the CF block).
    std::size_t cf_end = slots;
    for (std::size_t triple = 0; triple < cf_end; ++triple) {
        const std::uint32_t d0 = w[triple * 3], d1 = w[triple * 3 + 1], d2 = w[triple * 3 + 2];
        const std::uint32_t pair[2][2] = {{d0, d1 & 0xFFFFu}, {(d1 >> 16) | (d2 << 16), d2 >> 16}};
        for (const auto& cf : pair) {
            const std::uint32_t opcode = (cf[1] >> 12) & 0xFu;
            if (opcode < 1 || opcode > 6) continue; // nop, loops, calls, jumps, alloc: no instruction range
            XenosExec e;
            e.opcode = opcode;
            e.address = cf[0] & 0xFFFu;
            e.count = (cf[0] >> 12) & 0x7u;
            e.sequence = (cf[0] >> 16) & 0xFFFu;
            e.ends = opcode == 2 || opcode == 4 || opcode == 6;
            if (e.address + e.count > slots) fail("exec range outside microcode");
            if (e.count) cf_end = std::min<std::size_t>(cf_end, e.address);
            s.execs.push_back(e);
        }
    }
    for (const XenosExec& e : s.execs)
        for (std::uint32_t i = 0; i < e.count; ++i) {
            if (((e.sequence >> (2 * i)) & 1u) == 0) continue; // ALU
            const std::uint32_t slot = e.address + i;
            XenosFetch f;
            f.slot = slot;
            f.words = {w[slot * 3], w[slot * 3 + 1], w[slot * 3 + 2]};
            f.opcode = f.words[0] & 0x1Fu;
            f.dst_register = (f.words[0] >> 12) & 0x3Fu;
            const std::uint32_t const_index = (f.words[0] >> 20) & 0x1Fu;
            if (f.opcode == 0) {
                f.kind = XenosFetchKind::vertex;
                f.fetch_constant = const_index * 3 + ((f.words[0] >> 25) & 0x3u);
            } else if (f.opcode == 1) { // texture fetch
                f.kind = XenosFetchKind::texture;
                f.fetch_constant = const_index;
            } else {
                f.kind = XenosFetchKind::other; // get/set texture LOD, gradients, weights
                f.fetch_constant = const_index;
            }
            s.fetches.push_back(f);
        }
}

} // namespace

const XenosConstant* XenosShader::constant(std::string_view n) const {
    for (const auto& c : constants)
        if (c.name == n) return &c;
    return nullptr;
}

bool XenosShader::has_placeholder_vertex_fetches() const {
    for (const auto& f : fetches)
        if (f.kind == XenosFetchKind::vertex && f.fetch_constant == 95 && f.words[2] == 0) return true;
    return false;
}

XenosShader parse_xenos_shader(std::span<const std::uint8_t> bytes) {
    const BigEndian r(bytes);
    XenosShader s;
    const std::uint32_t magic = r.u32(0);
    if (magic == magic_pixel) s.stage = XenosShaderStage::pixel;
    else if (magic == magic_vertex) s.stage = XenosShaderStage::vertex;
    else fail("bad magic");
    s.virtual_size = r.u32(4);
    s.physical_size = r.u32(8);
    if (std::uint64_t{s.virtual_size} + s.physical_size != bytes.size()) fail("virtual + physical size != object size");
    // +12: 0x24 where the debug path block follows the header (Skate 2 / 3); 0 in Skate 1's final objects (render.big
    // data\render\shaders\final\<stem>.psh.o / .vsh.o), whose constant table starts at 0x24 and which carry no path: their
    // name is the caller's (the archive entry's).
    const std::uint32_t path_block = r.u32(12);
    if (path_block != 0x24 && path_block != 0) fail("unexpected header size word");
    const std::uint32_t ctab_block = r.u32(16), definitions = r.u32(20), descriptor = r.u32(24);

    // +0x24 is a zero word; the debug path is {u32 length, chars} at +0x28
    // (checked on real objects; SHADER_RECOVERY.md originally said +0x24).
    if (path_block) {
    const std::uint32_t path_length = r.u32(0x28);
    r.need(0x2C, path_length);
    s.debug_path = r.cstring(0x2C);
    if (s.debug_path.size() > path_length) fail("debug path overruns its length");
        const auto slash = s.debug_path.find_last_of("\\/");
        std::string stem = s.debug_path.substr(slash == std::string::npos ? 0 : slash + 1);
        if (const auto dot = stem.rfind('.'); dot != std::string::npos) stem.resize(dot);
        s.name = stem;
    }

    if (ctab_block) parse_constant_table(r, ctab_block, s);

    if (descriptor >= s.virtual_size) fail("descriptor outside virtual part");
    for (std::size_t at = descriptor; at + 4 <= s.virtual_size; at += 4) s.descriptor_words.push_back(r.u32(at));
    if (s.descriptor_words.size() < 3) fail("descriptor too short");
    const std::uint32_t ucode_offset = s.descriptor_words[0], ucode_bytes = s.descriptor_words[1];
    if (std::uint64_t{ucode_offset} + ucode_bytes != s.physical_size || ucode_bytes % 12 != 0)
        fail("microcode offset/size do not match the physical part");

    const std::size_t physical = s.virtual_size;
    if (definitions) {
        const std::uint32_t end = descriptor > definitions ? descriptor : s.virtual_size;
        for (std::size_t at = definitions; at + 4 <= end; at += 4) s.definition_words.push_back(r.u32(at));
        // Literal float4 blocks: words of the form (register << 16) | dword_count, consumed in
        // order from the start of the physical part (PARTIAL interpretation, see header).
        std::size_t literal_at = physical;
        for (std::uint32_t word : s.definition_words) {
            const std::uint32_t reg = word >> 16, dwords = word & 0xFFFFu;
            if (reg == 0 || dwords == 0 || dwords % 4 != 0 || literal_at + std::size_t{dwords} * 4 > physical + ucode_offset)
                continue;
            XenosLiteral lit;
            lit.first_register = reg;
            for (std::uint32_t i = 0; i < dwords; ++i) lit.values.push_back(std::bit_cast<float>(r.u32(literal_at + i * 4)));
            literal_at += std::size_t{dwords} * 4;
            s.literals.push_back(std::move(lit));
        }
    }

    s.microcode.resize(ucode_bytes / 4);
    for (std::size_t i = 0; i < s.microcode.size(); ++i) s.microcode[i] = r.u32(physical + ucode_offset + i * 4);
    walk_microcode(s);
    return s;
}

} // namespace skate3::assets
