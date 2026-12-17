#pragma once
// ==== hardware IDs ==== (the Skate 2 Rust port's 0.3.8, crates/skate2-net/src/hardware.rs) The IDs a game signs in with,
// which the server's hardware bans hold; a 0.3.8 server takes no sign-in without them. Each is read from the machine, passed
// over when it is a placeholder firmware or a virtual machine gives many machines alike, and sent only as its digest:
// HMAC-SHA-256 under the Rust game's own key over the kind and the value, so the same machine gives the same IDs in Skate 2
// and here, and the server never learns a serial number. Windows: the installation's MachineGuid and, from the SMBIOS table
// Windows keeps in the registry (no administrator rights), the system UUID, the system serial and the baseboard serial.

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::online::hardware {

inline constexpr std::size_t MAX_IDS = 16;      // the most IDs one sign-in carries
inline constexpr std::size_t DIGEST_BYTES = 32; // an ID's digest

// What an ID was read from (the Rust port's `kind`).
namespace kind {
inline constexpr std::uint8_t MACHINE_ID = 1;    // Windows' MachineGuid
inline constexpr std::uint8_t SYSTEM_UUID = 2;   // SMBIOS type 1's UUID
inline constexpr std::uint8_t SYSTEM_SERIAL = 3; // SMBIOS type 1's serial number
inline constexpr std::uint8_t BOARD_SERIAL = 4;  // SMBIOS type 2's serial number
inline constexpr std::uint8_t DISK = 5;          // a fixed disk (the Rust port reads these on Linux only)
} // namespace kind

struct HardwareId {
    std::uint8_t kind = 0;
    std::array<std::uint8_t, DIGEST_BYTES> digest{};
    bool operator==(const HardwareId&) const = default;
};

// The ID of `value` read from `kind`: HMAC-SHA-256 of the kind and the value with NULs dropped, white space runs made one
// space and trimmed, letters in uppercase.
HardwareId id_of(std::uint8_t kind, std::string_view value);

// Whether a serial number tells one machine from another (not a firmware placeholder; 4+ letters / digits, 3+ different).
bool real_serial(std::string_view value);
// Whether a system UUID does: 4+ different bytes, not every byte below 16.
bool real_uuid(const std::array<std::uint8_t, 16>& bytes);
// Whether a machine id is one: 16+ hexadecimal digits, not all one digit.
bool real_machine_id(std::string_view value);
// A system UUID's text as SMBIOS holds it (lowercase): from SMBIOS 2.6 the first three fields are little-endian.
std::string uuid_text(const std::array<std::uint8_t, 16>& bytes, std::pair<int, int> version);
// The IDs an SMBIOS table holds, placeholders passed over: type 1's serial then UUID, the first type 2's serial.
std::vector<HardwareId> smbios_ids(std::span<const std::uint8_t> table, std::pair<int, int> version);

// This machine's IDs, read once: at most MAX_IDS, no digest twice.
const std::vector<HardwareId>& local();

} // namespace skate3::online::hardware
