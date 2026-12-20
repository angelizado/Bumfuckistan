from __future__ import annotations

import copy
from pathlib import Path
from typing import Any

from .paths import AppPaths
from .storage import atomic_write_json, data_lock, read_json

DEFAULT_SETTINGS: dict[str, Any] = {
    "schema_version": 1,
    "setup_complete": False,
    "first_launch_done": False,
    "game": {"executable": "", "launch_arguments": ""},
    "active_profile": "default",
    "ui": {"mod_view": "grid", "geometry": "", "maximized": False},
    # backend/updater.py: Settings > Launch > Automatic updates (test folders: off, tools/make_test_folder.py); api_url only for tests
    "updates": {"check_on_launch": True, "skipped_tag": "", "last_check": 0, "etag": "", "rate_limited_until": 0, "api_url": ""},
}


class SettingsService:
    def __init__(self, paths: AppPaths):
        self.path = paths.data / "settings.json"

    def load(self) -> dict[str, Any]:
        value = read_json(self.path, copy.deepcopy(DEFAULT_SETTINGS))
        merged = copy.deepcopy(DEFAULT_SETTINGS)
        for key, item in value.items():
            if isinstance(item, dict) and isinstance(merged.get(key), dict):
                merged[key].update(item)
            else:
                merged[key] = item
        return merged

    def save(self, settings: dict[str, Any]) -> None:
        with data_lock(self.path):
            atomic_write_json(self.path, settings)

    def get(self, dotted: str) -> Any:
        value: Any = self.load()
        for part in dotted.split("."):
            if not isinstance(value, dict) or part not in value:
                raise KeyError(dotted)
            value = value[part]
        return value

    def set(self, dotted: str, value: Any) -> None:
        with data_lock(self.path):
            settings = self.load()
            target = settings
            parts = dotted.split(".")
            for part in parts[:-1]:
                target = target.setdefault(part, {})
            target[parts[-1]] = value
            atomic_write_json(self.path, settings)

