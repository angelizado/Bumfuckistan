from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path

from .cosmetics import COSMETICS_TYPE, sync_cosmetics
from .replay_fx import REPLAY_FX_TYPE, sync_replay_fx
from .tas import TAS_TYPE, sync_tas
from .weather import WEATHER_TYPE, sync_weather
from .christmas import CHRISTMAS_TYPE, sync_christmas
from .challenges import CHALLENGES_TYPE, sync_challenges
from .tricks import TRICKS_TYPE, sync_tricks
from .plugins import PLUGIN_TYPE, sync_plugins
from .mod_manager import ModManager
from .paths import AppPaths
from .profile_manager import ProfileManager


@dataclass(frozen=True)
class RuntimePreparation:
    profile: str
    # ==== custom cosmetics ==== (backend/cosmetics.py) the enabled cosmetics mods now in the Community Edition game's cosmetics
    # folder, those copied this launch, and enabled ones whose folder there is the player's own (not replaced). A recomp build has
    # no Edit Skater items: its enabled cosmetics mods are listed in cosmetics_not_applied.
    cosmetic_mods: tuple[str, ...] = ()
    cosmetics_copied: tuple[str, ...] = ()
    cosmetics_blocked: tuple[str, ...] = ()
    cosmetics_not_applied: tuple[str, ...] = ()
    # ==== replay studio ==== (backend/replay_fx.py) the enabled FX packs now in the game's replay_fx folder, those copied this launch,
    # and enabled ones whose folder there is the player's own.
    replay_fx_mods: tuple[str, ...] = ()
    replay_fx_copied: tuple[str, ...] = ()
    replay_fx_blocked: tuple[str, ...] = ()
    # ==== TAS ==== (backend/tas.py) the enabled TAS mods (their keys) now in the game's tas folder, those copied this launch, and enabled
    # ones whose folder there is the player's own.
    tas_mods: tuple[str, ...] = ()
    tas_copied: tuple[str, ...] = ()
    tas_blocked: tuple[str, ...] = ()
    # ==== weather ==== (backend/weather.py) the enabled Weather packs now in the game's weather folder, those copied this launch, and
    # enabled ones whose folder there is the player's own.
    weather_mods: tuple[str, ...] = ()
    weather_copied: tuple[str, ...] = ()
    weather_blocked: tuple[str, ...] = ()
    # ==== christmas ==== (backend/christmas.py) the enabled Christmas packs now in the game's christmas folder, those copied this launch,
    # and enabled ones whose folder there is the player's own.
    christmas_mods: tuple[str, ...] = ()
    christmas_copied: tuple[str, ...] = ()
    christmas_blocked: tuple[str, ...] = ()
    # ==== custom challenges ==== (backend/challenges.py) the enabled challenge packs now in the game's challenges folder, those copied
    # this launch, and enabled ones whose folder there is the player's own.
    challenges_mods: tuple[str, ...] = ()
    challenges_copied: tuple[str, ...] = ()
    challenges_blocked: tuple[str, ...] = ()
    # ==== trick packs ==== (backend/tricks.py) the enabled trick packs now in the game's tricks folder, those copied this launch, and
    # enabled ones whose folder there is the player's own.
    tricks_mods: tuple[str, ...] = ()
    tricks_copied: tuple[str, ...] = ()
    tricks_blocked: tuple[str, ...] = ()
    # ==== plugins ==== (backend/plugins.py) the enabled plugin mods now in the game's plugins folder, those copied this launch, enabled
    # ones whose folder there is the player's own, and enabled ones left out because their code failed the signature check.
    plugin_mods: tuple[str, ...] = ()
    plugins_copied: tuple[str, ...] = ()
    plugins_blocked: tuple[str, ...] = ()
    plugins_refused: tuple[str, ...] = ()


class RuntimeManager:
    def __init__(self, paths: AppPaths, profiles: ProfileManager, mods: ModManager):
        self.paths, self.profiles, self.mods = paths, profiles, mods

    def prepare(self, executable: Path, profile_id: str, kind: str = "recomp") -> RuntimePreparation:
        profile = self.profiles.get(profile_id)
        installed = self.mods.list()
        if kind != "community":
            # The recomp exe is only started: every mod type the launcher copies is the Community Edition game's. (The .cea memory
            # patches and their runtime, SCEPatchRuntime.dll + an XInput1_4.dll proxy, were removed 2026-12-09.)
            cosmetics = tuple(m for m in profile.enabled_mods if m in installed and installed[m].type == COSMETICS_TYPE)
            return RuntimePreparation(profile.id, cosmetics_not_applied=cosmetics)
        game_dir = executable.resolve().parent
        # A Community Edition build carries its own mods (config.ini [mods]); the launcher copies the enabled packs beside it.
        # its Edit Skater items: the enabled cosmetics mods copied into the cosmetics folder beside the exe
        cosmetics = [(m, installed[m].version) for m in profile.enabled_mods if m in installed and installed[m].type == COSMETICS_TYPE]
        synced = sync_cosmetics(game_dir, self.paths.mods, cosmetics)
        # its Replay Editor FX packs: the enabled replay_fx mods copied into the replay_fx folder beside the exe
        packs = [(m, installed[m].version) for m in profile.enabled_mods if m in installed and installed[m].type == REPLAY_FX_TYPE]
        fx = sync_replay_fx(game_dir, self.paths.mods, packs)
        # its TAS tools: the enabled tas mods' keys copied into the tas folder beside the exe (the game opens its TAS core with one)
        keys = [(m, installed[m].version) for m in profile.enabled_mods if m in installed and installed[m].type == TAS_TYPE]
        tas = sync_tas(game_dir, self.paths.mods, keys)
        # its weather: the enabled weather mods (the drops' / bolt's shaders, the recordings) copied into the weather folder
        weather_packs = [(m, installed[m].version) for m in profile.enabled_mods if m in installed and installed[m].type == WEATHER_TYPE]
        weather = sync_weather(game_dir, self.paths.mods, weather_packs)
        # its decorations: the enabled christmas mods (the trees' and bulbs' models, where they stand) copied into the christmas folder
        christmas_packs = [(m, installed[m].version) for m in profile.enabled_mods if m in installed and installed[m].type == CHRISTMAS_TYPE]
        christmas = sync_christmas(game_dir, self.paths.mods, christmas_packs)
        # its challenge packs: the enabled challenges mods (Smokey's Challenges ...) copied into the challenges folder
        challenge_packs = [(m, installed[m].version) for m in profile.enabled_mods if m in installed and installed[m].type == CHALLENGES_TYPE]
        challenges = sync_challenges(game_dir, self.paths.mods, challenge_packs)
        # its trick packs: the enabled tricks mods (Impossibles ...) copied into the tricks folder
        trick_packs = [(m, installed[m].version) for m in profile.enabled_mods if m in installed and installed[m].type == TRICKS_TYPE]
        tricks = sync_tricks(game_dir, self.paths.mods, trick_packs)
        # its plugin mods: the enabled plugin packs (signed code) copied into the plugins folder beside the exe
        plugin_packs = [(m, installed[m].version) for m in profile.enabled_mods if m in installed and installed[m].type == PLUGIN_TYPE]
        plugins, refused = sync_plugins(game_dir, self.paths.mods, plugin_packs)
        return RuntimePreparation(profile.id, cosmetic_mods=synced.staged, cosmetics_copied=synced.copied, cosmetics_blocked=synced.blocked,
                                  replay_fx_mods=fx.staged, replay_fx_copied=fx.copied, replay_fx_blocked=fx.blocked,
                                  tas_mods=tas.staged, tas_copied=tas.copied, tas_blocked=tas.blocked,
                                  weather_mods=weather.staged, weather_copied=weather.copied, weather_blocked=weather.blocked,
                                  christmas_mods=christmas.staged, christmas_copied=christmas.copied, christmas_blocked=christmas.blocked,
                                  challenges_mods=challenges.staged, challenges_copied=challenges.copied, challenges_blocked=challenges.blocked,
                                  tricks_mods=tricks.staged, tricks_copied=tricks.copied, tricks_blocked=tricks.blocked,
                                  plugin_mods=plugins.staged, plugins_copied=plugins.copied, plugins_blocked=plugins.blocked,
                                  plugins_refused=refused)
