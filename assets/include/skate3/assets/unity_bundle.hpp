// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// HOST (Community Edition, research/SKATERXL_MAPS.md): Unity asset bundles as Skater XL's maps ship them: a "UnityFS" container
// (LZ4 / LZ4HC / LZMA blocks) holding SerializedFiles of a Unity 2019.3 player build (format 21). Every file Skater XL's map
// makers build keeps its type trees, so an object is read field by field through its own type tree (Value), not through layouts
// written down here. The bundle is read in place, block by block as objects are asked for: nothing is converted or cached.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::assets::unity {

// The block codecs a bundle uses. Both throw std::runtime_error ("unity: ...") on damaged data.
std::vector<std::uint8_t> lz4_block(std::span<const std::uint8_t> src, std::size_t size);
// Unity's LZMA block: the 5 property bytes (lc / lp / pb, dictionary size), then the raw stream (no size field, no end marker needed).
std::vector<std::uint8_t> lzma_block(std::span<const std::uint8_t> src, std::size_t size);

// One node of a type tree.
struct TypeNode {
    std::string type, name;
    std::int32_t byte_size{};
    std::uint8_t type_flags{};  // 1 = an Array node (children: size, data)
    std::uint32_t meta_flags{}; // 0x4000 = aligned to 4 bytes after it
    std::vector<TypeNode> children;
};

// One field of an object, read through the type tree.
struct Value {
    enum class Kind : std::uint8_t { none, integer, real, string, bytes, list, record };
    Kind kind = Kind::none;
    std::int64_t integer{};
    double real{};
    std::string text;                                   // string
    std::vector<std::uint8_t> bytes;                    // a primitive array or TypelessData: the raw little-endian elements
    std::string element;                                // bytes: the element type ("UInt8", "float", ...)
    std::uint32_t element_size{};                       // bytes: one element's size
    std::vector<Value> items;                           // list
    std::vector<std::pair<std::string, Value>> fields;  // record

    bool present() const { return kind != Kind::none; }
    const Value& operator[](std::string_view field) const; // a record's field; an empty Value when absent
    const Value& at(std::size_t index) const;               // a list's item; an empty Value when out of range
    std::size_t size() const;                               // list items, or a primitive array's elements
    std::int64_t as_int(std::int64_t fallback = 0) const;
    double as_float(double fallback = 0.0) const;
    const std::string& as_string() const;                   // empty unless a string
    // A PPtr record {m_FileID, m_PathID}.
    std::int32_t file_id() const { return static_cast<std::int32_t>((*this)["m_FileID"].as_int()); }
    std::int64_t path_id() const { return (*this)["m_PathID"].as_int(); }
};

class Bundle {
public:
    struct Node {
        std::uint64_t offset{}, size{};
        std::uint32_t flags{}; // 4 = a SerializedFile
        std::string path;
    };
    // Throws std::runtime_error ("unity: ...") when the file is not a UnityFS bundle or is damaged.
    explicit Bundle(const std::filesystem::path& file);
    ~Bundle();
    Bundle(const Bundle&) = delete;
    Bundle& operator=(const Bundle&) = delete;

    const std::vector<Node>& nodes() const { return nodes_; }
    const std::string& unity_revision() const { return revision_; } // "2019.3.15f1"
    std::uint64_t unpacked_size() const { return unpacked_; }
    // `out.size()` bytes of the unpacked stream from `offset`, decoding the blocks it covers.
    void read(std::uint64_t offset, std::span<std::uint8_t> out) const;
    std::vector<std::uint8_t> read(std::uint64_t offset, std::size_t size) const;
    std::uint64_t decoded_bytes() const; // how much was unpacked so far (blocks decoded again after leaving the cache count again)

private:
    struct Block { std::uint64_t unpacked_offset{}, file_offset{}; std::uint32_t unpacked{}, packed{}; std::uint16_t flags{}; };
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::vector<Node> nodes_;
    std::vector<Block> blocks_;
    std::string revision_;
    std::uint64_t unpacked_{};
};

struct ObjectInfo {
    std::int64_t path_id{};
    std::uint64_t offset{}; // from the file's data start
    std::uint32_t size{};
    std::int32_t type_index{};
    std::int32_t class_id{};
};

class SerializedFile {
public:
    // Throws std::runtime_error ("unity: ...") for a version this reader does not know or a file without type trees.
    SerializedFile(const Bundle&, const Bundle::Node&);

    const std::string& name() const { return name_; }
    std::uint32_t version() const { return version_; }
    const std::string& unity_version() const { return unity_version_; }
    const std::vector<ObjectInfo>& objects() const { return objects_; }
    const std::vector<std::string>& externals() const { return externals_; } // PPtr m_FileID n names externals()[n - 1]
    const ObjectInfo* find(std::int64_t path_id) const;
    std::vector<std::uint8_t> raw(const ObjectInfo&) const;
    // The m_Name an object starts with (textures, materials, meshes...), read from its first bytes only; empty when it has none.
    std::string object_name(const ObjectInfo&) const;
    // The whole object through its type tree. Throws std::runtime_error when the bytes do not fit the tree.
    Value read(const ObjectInfo&) const;
    const TypeNode* type_tree(const ObjectInfo&) const;

private:
    struct Type { std::int32_t class_id{}; std::int16_t script_index{}; TypeNode root; bool has_tree{}; };
    const Bundle& bundle_;
    std::uint64_t base_{}, data_offset_{};
    std::string name_, unity_version_;
    std::uint32_t version_{};
    std::vector<Type> types_;
    std::vector<ObjectInfo> objects_;
    std::vector<std::string> externals_;
    std::vector<std::size_t> sorted_; // objects_ indices sorted by path id
};

// Whether `file` starts with the UnityFS signature (a cheap check: 8 bytes are read).
bool is_unityfs(const std::filesystem::path& file);

// A "Crunched" texture's data (Texture2D formats 28 / 29: a .crn file) back to plain DXT blocks, every stored mip, rows as
// stored. Unity's crunch transcoder (third_party/crunch, zlib licence). nullopt for data it cannot read.
struct CrunchTexture {
    enum class Format : std::uint8_t { bc1, bc3, bc4, bc5 };
    struct Level { std::uint32_t width{}, height{}; std::vector<std::uint8_t> blocks; };
    Format format{};
    std::vector<Level> levels;
};
std::optional<CrunchTexture> crunch_unpack(std::span<const std::uint8_t> crn);

} // namespace skate3::assets::unity
