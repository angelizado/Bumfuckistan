// ==== demo owner ==== (demo_owner.hpp) who recorded a demo, sealed to the moderators' key.
#include "skate3/online/demo_owner.hpp"

#include <algorithm>
#include <cstring>

namespace skate3::online {

// demo-id.key's public half (tools/demo_id --new-key). The secret half is never in the repo.
const Key32 demo_owner_public_key = *key_from_hex("22df89ab8ba179596c6d30659c9a98835c7ed1d880aa7c398b60d209ef0c6938");

namespace {

constexpr std::uint8_t payload_version = 1;
constexpr std::size_t max_name = 64;
constexpr std::string_view info = "skate3 demo owner 1";

Key32 box_key(const Key32& shared, const Key32& ephemeral_public, const Key32& recipient) {
    std::array<std::uint8_t, 64> salt{};
    std::copy(ephemeral_public.begin(), ephemeral_public.end(), salt.begin());
    std::copy(recipient.begin(), recipient.end(), salt.begin() + 32);
    Key32 key{};
    hkdf_sha256(salt, shared, ByteSpan(reinterpret_cast<const std::uint8_t*>(info.data()), info.size()), key);
    return key;
}

} // namespace

Bytes seal_demo_owner(const DemoOwner& owner, const Key32& recipient) {
    Bytes payload{payload_version};
    const auto name = std::string_view(owner.name).substr(0, max_name);
    payload.push_back(static_cast<std::uint8_t>(name.size()));
    payload.insert(payload.end(), name.begin(), name.end());
    const auto count = std::min(owner.hardware.size(), hardware::MAX_IDS);
    payload.push_back(static_cast<std::uint8_t>(count));
    for (std::size_t i = 0; i < count; ++i) {
        payload.push_back(owner.hardware[i].kind);
        payload.insert(payload.end(), owner.hardware[i].digest.begin(), owner.hardware[i].digest.end());
    }
    Key32 ephemeral{};
    if (!random_bytes(ephemeral)) return {};
    const Key32 ephemeral_public = x25519_base(ephemeral);
    const Key32 key = box_key(x25519(ephemeral, recipient), ephemeral_public, recipient);
    const auto tag = aead_seal(key, {}, ephemeral_public, payload); // (a fresh key per box: the zero nonce is used once)
    Bytes box(ephemeral_public.begin(), ephemeral_public.end());
    box.insert(box.end(), payload.begin(), payload.end());
    box.insert(box.end(), tag.begin(), tag.end());
    return box;
}

std::optional<DemoOwner> open_demo_owner(ByteSpan box, const Key32& secret) {
    if (box.size() < KEY_BYTES + 3 + TAG_BYTES) return std::nullopt;
    Key32 ephemeral_public{};
    std::copy_n(box.begin(), KEY_BYTES, ephemeral_public.begin());
    Bytes payload(box.begin() + KEY_BYTES, box.end() - TAG_BYTES);
    const Key32 recipient = x25519_base(secret);
    const Key32 key = box_key(x25519(secret, ephemeral_public), ephemeral_public, recipient);
    if (!aead_open(key, {}, ephemeral_public, payload, box.last(TAG_BYTES))) return std::nullopt;
    // the payload (sealed by a game, so well formed; still read with every length checked)
    std::size_t at = 0;
    const auto byte = [&]() -> std::optional<std::uint8_t> { if (at >= payload.size()) return std::nullopt; return payload[at++]; };
    if (byte() != payload_version) return std::nullopt;
    DemoOwner owner;
    const auto name_size = byte();
    if (!name_size || at + *name_size > payload.size()) return std::nullopt;
    owner.name.assign(reinterpret_cast<const char*>(payload.data() + at), *name_size);
    at += *name_size;
    const auto count = byte();
    if (!count || *count > hardware::MAX_IDS || at + *count * (1 + hardware::DIGEST_BYTES) != payload.size()) return std::nullopt;
    for (std::uint8_t i = 0; i < *count; ++i) {
        hardware::HardwareId id;
        id.kind = payload[at++];
        std::memcpy(id.digest.data(), payload.data() + at, hardware::DIGEST_BYTES);
        at += hardware::DIGEST_BYTES;
        owner.hardware.push_back(id);
    }
    return owner;
}

} // namespace skate3::online
