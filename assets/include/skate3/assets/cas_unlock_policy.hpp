// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== PORT POLICY (not retail behaviour) ==== Create-A-Skater items that TU3 only unlocks after a promotion code was redeemed
// online. The codes are no longer sold and EA's entitlement service is gone, so the port treats exactly these unlocks as granted
// (user request 2026-11-03: "they should always be loaded and not require a code"). Evidence (TU3 + data, side-session notes
// cas-dlc.md "Code-gated items"):
// - The gate is the parts' SponsorUnlock (cas_db ud cas.SponsorUnlock) = a cac_unlock_sponsors collection, granted as category
//   CLOTHING_SPONSOR (6) with the FNV-1 hash of its name (UnlockablesBackEndCore::Unlock 0x82503C30).
// - The Attrib class code_unlocks (db.big skatercollections, class D95F096A2D3048E9) lists what each code grants; the four entries
//   below are its only CAS ones (its other entries grant challenges, a skate.park set and a character, not Edit Skater items).
// - Granted only by the online flows (Sk8::Flow::StateOnlineSignIn subclasses, entitlement names hashed by the static
//   initializers 0x82F72180..0x82F72440): StateDrPepperPromoFlow 0x827017C8 (pack 5 -> code_unlocks drpepper_5),
//   StateDemoInviteUnlockFlow 0x82701D10 (code_unlocks demo_invite), the Extras shoe codes 0x827012E8 (ID_EXTRA_EMERICA_SHOE_CODE
//   -> emerica_shoe) and 0x82701578 (ID_EXTRA_ETNIES_SHOE_CODE -> etnies_shoe).
// - Retail hides the first two (cac_hidden_unlocks "Hidden When Locked", FrontEndState_CaC filter init 0x825F35A8); the shoes are in
//   no hidden list (INFERRED: listed behind the Locked filter). The Time is Money pack's unlckall_attrib.unlock / additional.unlock
//   grant the two shoe unlocks too, never the first two.
// Not covered (no code gates them): cac_dlc_first_gear_pack_inventory / cac_throwback_pack_inventory (Special Filter 0x825F33A0;
// the throwback one is a free cheat code, 0x82656198 case 0, and no part uses it).
#include <array>
#include <string_view>

namespace skate3::assets::cac {

struct CodeGatedUnlock {
    std::string_view unlock;      // the cac_unlock_sponsors name the parts carry as SponsorUnlock
    std::string_view code_unlock; // the code_unlocks collection granting it
    std::string_view entitlement; // the entitlement / code the flow checks
    std::string_view flow;        // the TU3 code that grants it
    std::string_view items;       // the Edit Skater items (English names, ID_CAC_PART_<MODEL>_<MATERIAL>)
};
inline constexpr std::array<CodeGatedUnlock, 4> kCodeGatedCasUnlocks{{
    {"cac_promo_drpepper1", "drpepper_5", "DRPEPPER_PACK5", "StateDrPepperPromoFlow 0x827017C8 (pack index 4)",
     "Dr Pepper Cans hat (male, female); Dr Pepper Classic / Dr Pepper Modern tees (male medium hem + low hem, female + female medium)"},
    {"cac_promo_ps3_invite", "demo_invite", "DEMO_INVITE (Skate3PS3Demo)", "StateDemoInviteUnlockFlow 0x82701D10",
     "Window Shades and Robot / Robot Shades glasses (male, female); EA fitted caps (6 male, 6 female wear styles); Kensington knee "
     "socks (male, female); Planet Earth deck"},
    {"cac_shoe_emerica_promo", "emerica_shoe", "EMERICA_SHOE_UNLOCK", "Extras Emerica shoe code 0x827012E8",
     "Reynolds Cruiser shoe (emerica_reynolds_cruisers)"},
    {"cac_shoe_etnies_promo", "etnies_shoe", "ETNIES_SHOE_UNLOCK", "Extras etnies shoe code 0x82701578",
     "Skate 3 Etnies shoe (etnies_skate_3_custom)"},
}};

// PORT POLICY: true for an unlock name in kCodeGatedCasUnlocks (treated as granted wherever Edit Skater checks an unlock).
constexpr bool port_code_gated_unlock(std::string_view unlock) {
    for (const auto& u : kCodeGatedCasUnlocks)
        if (u.unlock == unlock) return true;
    return false;
}

// ==== UNLOCK EVERYTHING (user request) ==== When true, every unlock check in the game returns granted.
// Covers CAS items, hidden unlocks, Free Play characters, park pieces, promo challenges — everything.
// Runtime override only: the save file is never written, so legit unlocks are untouched.
// Set false to restore normal unlock behaviour.
inline bool g_unlock_everything = true;

} // namespace skate3::assets::cac
