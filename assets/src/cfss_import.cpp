// SPDX-License-Identifier: GPL-3.0-only
// ==== CFSS Importer ==== (cfss_import.hpp) an RPCS3 skater package's textures as a custom cosmetics pack, its skater as a Swap Skater
// setup wearing them.
#include "skate3/assets/cfss_import.hpp"

#include "skate3/assets/custom_cosmetics.hpp"
#include "skate3/assets/profile_save.hpp"
#include "skate3/assets/ps3_buttons.hpp"
#include "skate3/assets/save_hooks.hpp"
#include "skate3/assets/skater_setups.hpp"
#include "skate3/io/long_path.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>

namespace skate3::assets {
namespace {

namespace fs = std::filesystem;

std::string hex16(std::uint64_t v) {
    char out[17];
    std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(v));
    return out;
}
std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string json_text(std::string_view s) {
    std::string out = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (static_cast<unsigned char>(c) < 0x20) { char u[8]; std::snprintf(u, sizeof u, "\\u%04x", c); out += u; }
        else out += c;
    }
    return out + '"';
}
std::vector<std::uint8_t> read_bytes(const fs::path& p) {
    skate3::io::ifstream in(p, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + p.filename().string());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
// "0x0000136003e38818" (a texture file's stem) -> the id
std::optional<std::uint64_t> stem_id(std::string stem) {
    stem = lower(stem);
    if (stem.starts_with("0x")) stem.erase(0, 2);
    if (stem.empty() || stem.size() > 16 || stem.find_first_not_of("0123456789abcdef") != std::string::npos) return std::nullopt;
    return std::stoull(stem, nullptr, 16);
}

} // namespace

std::string CfssImport::summary() const {
    std::string s = std::to_string(items.size()) + " item(s) from " + std::to_string(textures) + " texture(s) in pack " + pack_id;
    if (!setup_id.empty()) s += "; Swap Skater '" + setup_name + "' (" + setup_id + ") wearing " + std::to_string(worn) + " of them";
    for (const auto& k : skipped) s += "; " + k;
    return s;
}

CfssImport import_cfss(const CasDb& db, const fs::path& folder, std::string name, const fs::path& pack_out, const fs::path& setups_dir) {
    CfssImport result;
    if (name.empty()) name = "CFSS Skater";
    // the save and the textures, wherever in the package they are (the RPCS3 layout above, or loose)
    std::optional<fs::path> save_dir, picture;
    std::vector<std::pair<std::uint64_t, fs::path>> textures;
    std::error_code ec;
    std::vector<fs::path> folders{folder};
    while (!folders.empty()) {
        const auto dir = folders.back();
        folders.pop_back();
        for (skate3::io::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->is_directory(ec) && !it->is_symlink(ec)) { folders.push_back(it->path()); continue; }
            if (!it->is_regular_file(ec)) continue;
            const auto file = lower(it->path().filename().string()), ext = lower(it->path().extension().string());
            if (file == "skater.p" && !save_dir) save_dir = it->path().parent_path();
            else if (file == "skater.png") picture = it->path();
            else if (ext == ".psg" || ext == ".rps3") {
                if (const auto id = stem_id(it->path().stem().string())) textures.emplace_back(*id, it->path());
                else result.skipped.push_back(it->path().filename().string() + " is not named by a texture id");
            }
        }
    }
    if (!save_dir) throw std::runtime_error("the package holds no save (ALIAS_SKATER\\SKATER.P)");
    ProfileSave save;
    save.open(*save_dir);
    if (!save.from_file()) throw std::runtime_error("its save does not read" + (save.problem().empty() ? std::string() : ": " + save.problem()));
    const auto skaters = save.skaters();
    if (!skaters || !skaters->records[0] || !skaters->records[0]->unparsed.empty())
        throw std::runtime_error("its save holds no player 1 skater");
    CacRecordData record = *skaters->records[0];
    std::sort(textures.begin(), textures.end());
    textures.erase(std::unique(textures.begin(), textures.end(), [](const auto& a, const auto& b) { return a.first == b.first; }), textures.end());
    result.textures = textures.size();

    std::string id;
    for (const char c : lower(name)) id += std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '.' ? c : '_';
    result.pack_id = "cfss_" + id.substr(0, 58);
    skate3::io::remove_all(pack_out, ec);
    skate3::io::create_directories(pack_out / "mod");

    // the variants that use a texture as their diffuse map, LOD 0, in the game's model order
    const auto users = [&](std::uint64_t texture) {
        std::vector<std::pair<std::uint64_t, std::uint64_t>> out; // {model, variant}
        for (const auto m : db.model_order) {
            const auto& model = db.models.at(m);
            for (const auto& lod : model.lods) {
                if (lod.index != 0) continue;
                for (const auto& inst : lod.instances)
                    for (const auto& [v, n] : inst) {
                        const auto mat = db.materials.find(v);
                        if (mat == db.materials.end()) continue;
                        for (const auto& [channel, t] : mat->second.textures)
                            if (channel == "diffuse" && t == texture && std::find(out.begin(), out.end(), std::pair{m, v}) == out.end()) out.emplace_back(m, v);
                    }
            }
        }
        return out;
    };
    // the variant the game draws for a worn one: a shop variant (not IsUsedInGame) draws as its AlternateMaterialName partner
    // (save_cac_recipe.cpp rendered_material), and the PS3 game's texture swap hit that one (a black deck shows black_dirty1's texture)
    const auto rendered = [&](std::uint64_t model, std::uint64_t variant) {
        const auto mat = db.materials.find(variant);
        const auto mod = db.models.find(model);
        if (mat == db.materials.end() || mod == db.models.end()) return variant;
        const auto in_game = mat->second.attribute("IsUsedInGame"), alt = mat->second.attribute("AlternateMaterialName");
        if (in_game == "1" || in_game == "yes" || in_game == "true" || in_game == "True" || alt.empty()) return variant;
        for (const auto& lod : mod->second.lods)
            if (lod.index == 0)
                for (const auto& inst : lod.instances)
                    for (const auto& [v, n] : inst) if (n == alt) return v;
        return variant;
    };
    std::string entries;
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::uint64_t> swap; // {model, worn variant} -> the pack item's material
    for (const auto& [texture, file] : textures) {
        const auto where = file.filename().string();
        std::vector<SkateTexture> decoded;
        try { decoded = decode_rps3_textures(read_bytes(file), where); }
        catch (const std::exception& e) { result.skipped.push_back(where + ": " + e.what()); continue; }
        if (decoded.empty()) { result.skipped.push_back(where + " holds no texture"); continue; }
        const auto& image = *std::max_element(decoded.begin(), decoded.end(), [](const auto& a, const auto& b) { return a.width * a.height < b.width * b.height; });
        auto used = users(texture);
        if (used.empty()) { result.skipped.push_back(where + " is no Create-A-Skater item's colour texture (normal maps are not imported)"); continue; }
        // a head is never a pack item (custom_cosmetics.cpp apply_packs), so a painted face stays the game's
        std::erase_if(used, [&](const auto& u) { return db.models.at(u.first).slot == "Rostral"; });
        if (used.empty()) { result.skipped.push_back(where + " is a face: custom faces cannot be imported yet"); continue; }
        // the items the skater wears with it ({model, drawn variant}, and the worn variants that draw as it), else the first the game lists
        std::vector<std::pair<std::uint64_t, std::uint64_t>> items;
        std::vector<CacPartId> worn;
        for (const auto& part : record.installed) {
            const std::pair drawn{part.model, rendered(part.model, part.material)};
            if (std::find(used.begin(), used.end(), drawn) == used.end()) continue;
            worn.push_back(part);
            if (std::find(items.begin(), items.end(), drawn) == items.end()) items.push_back(drawn);
        }
        if (items.empty()) items.push_back(used.front());
        const auto image_file = "0x" + hex16(texture) + ".png";
        if (!write_png_file(pack_out / "mod" / image_file, image)) throw std::runtime_error("cannot write " + image_file);
        for (const auto& [model, variant] : items) {
            const auto key = "0x" + hex16(texture) + "_0x" + hex16(model);
            const auto& model_name = db.models.at(model).name;
            const auto item_name = name + " " + model_name;
            const auto material = custom_cosmetic_material_id(result.pack_id, key, model);
            for (const auto& part : worn) if (part.model == model) swap[{part.model, part.material}] = material;
            if (!entries.empty()) entries += ",\n";
            entries += "    {\"id\": " + json_text(key) + ", \"name\": " + json_text(item_name) + ", \"image_file\": " + json_text(image_file) +
                       ", \"model\": \"0x" + hex16(model) + "\", \"material\": \"0x" + hex16(variant) + "\"}";
            result.items.push_back(item_name + " (0x" + hex16(model) + ":0x" + hex16(variant) + ")");
        }
    }
    if (result.items.empty()) throw std::runtime_error("none of its textures is on a Create-A-Skater item" +
                                                       (result.skipped.empty() ? std::string() : ": " + result.skipped.front()));
    {
        skate3::io::ofstream info(pack_out / "info.json", std::ios::trunc);
        info << "{\n  \"id\": " << json_text(result.pack_id) << ", \"name\": " << json_text(name) << ", \"version\": \"1.0.0\",\n"
             << "  \"author\": \"CFSS Importer\", \"type\": \"cosmetics_texture\",\n  \"cosmetic_data\": [\n" << entries << "\n  ]\n}\n";
        if (!info) throw std::runtime_error("cannot write info.json");
    }
    if (picture) skate3::io::copy_file(*picture, pack_out / "thumb.png", fs::copy_options::overwrite_existing, ec);
    { // self-check: the game's own pack reader takes the pack and gives each item the material the setup will wear
        std::vector<std::string> log;
        const std::vector<CustomCosmeticPack> packs{parse_custom_cosmetic_pack(
            [&] { const auto b = read_bytes(pack_out / "info.json"); return std::string(b.begin(), b.end()); }(), pack_out)};
        CasDb check = db;
        apply_custom_cosmetics(check, packs, &log);
        for (const auto& [part, material] : swap)
            if (!check.materials.contains(material))
                throw std::runtime_error("the game does not take the pack's item on 0x" + hex16(part.first) + (log.empty() ? std::string() : ": " + log.back()));
    }

    // player 1 wearing the pack's items (the tints and graphics on those parts follow them)
    SkaterSetupData setup;
    setup.name = name.substr(0, SkaterSetups::kMaxName);
    const auto swapped = [&](CacPartId& part) {
        if (const auto s = swap.find({part.model, part.material}); s != swap.end()) part.material = s->second;
    };
    for (auto& part : record.installed) result.worn += swap.contains({part.model, part.material}) ? 1 : 0;
    for (auto& part : record.installed) swapped(part);
    for (auto& c : record.custom.colours) swapped(c.part);
    for (auto& s : record.custom.stamps) swapped(s.part);
    setup.record = std::move(record);
    try { if (auto photo = save_hooks::read_team_slot(save, 1); photo && photo->width && photo->height) setup.portrait = std::move(*photo); }
    catch (const std::exception&) {}
    const SkaterSetups setups(setups_dir);
    const auto existing = setups.list();
    const auto same = std::find_if(existing.begin(), existing.end(), [&](const auto& s) { return s.name == setup.name; });
    result.setup_name = setup.name;
    if (same != existing.end()) result.setup_id = setups.write(same->id, setup) ? same->id : std::string();
    else result.setup_id = setups.add(setup);
    if (result.setup_id.empty()) throw std::runtime_error("the Swap Skater setup could not be written to " + setups_dir.string());
    return result;
}

} // namespace skate3::assets
