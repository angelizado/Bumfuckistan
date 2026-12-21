#pragma once
// ==== demo owner ==== (HOST, user 2026-12-21: "make demo files include id that is sent off to servers normally get so we can catch
// people who are cheating in party play") Who recorded a demo: the online name the game was set to and this machine's hardware IDs
// (hardware.hpp: the digests a sign-in sends, the same a server's hardware ban holds). A demo is shared with anyone, and a server
// trusts those IDs, so they are never written readable: the demo's "owner <hex>" line is a sealed box to the moderators' key. The
// game holds only its public half; tools/demo_id (the private reader, never shipped) holds the secret half, beside it in demo-id.key.
// The box: an ephemeral X25519 key (32 bytes), then the payload sealed with ChaCha20-Poly1305 under HKDF-SHA256 of the shared secret
// (salt: the ephemeral and the recipient's public keys; info "skate3 demo owner 1"), then its tag (16 bytes). A box is made fresh for
// each run, so two runs' lines differ. Payload: version 1, the name's length and bytes (at most 64), the IDs' count, each ID's kind and
// digest.

#include "skate3/online/crypto.hpp"
#include "skate3/online/hardware.hpp"

#include <optional>
#include <string>
#include <vector>

namespace skate3::online {

struct DemoOwner {
    std::string name;                         // the online name the game was set to ("" none)
    std::vector<hardware::HardwareId> hardware; // this machine's IDs (hardware::local())
    bool operator==(const DemoOwner&) const = default;
};

// The moderators' public key (demo-id.key's public half; tools/demo_id --new-key printed it).
extern const Key32 demo_owner_public_key;

// `owner` sealed to `recipient`; empty when the system gives no random bytes.
Bytes seal_demo_owner(const DemoOwner& owner, const Key32& recipient = demo_owner_public_key);
// The box opened with the recipient's secret key; nullopt when it is not one of its boxes (another key, changed, cut short).
std::optional<DemoOwner> open_demo_owner(ByteSpan box, const Key32& secret);

} // namespace skate3::online
