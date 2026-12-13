"""Synthetic validation for the private generated-source cache layout."""
import importlib.util
import tempfile
import zipfile
from pathlib import Path


MODULE_PATH = Path(__file__).parents[1] / ".github" / "scripts" / "private_lift_cache.py"
SPEC = importlib.util.spec_from_file_location("private_lift_cache", MODULE_PATH)
CACHE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CACHE)

REQUIRED = (
    "src/aokhd_0000.c",
    "reports/blockers.json",
    "reports/steam_api-blockers.json",
    "reports/steam_api-lift-report.json",
    "modules/steam_api/src/emitted_entries.json",
    "modules/steam_api/src/steam_api_0000.c",
)


def archive(path: Path, members: tuple[str, ...]) -> None:
    with zipfile.ZipFile(path, "w") as output:
        for name in members:
            output.writestr(name, "fixture")


def main() -> None:
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "cache.zip"
        archive(path, REQUIRED)
        assert CACHE.valid_cache(path, None)

        archive(path, REQUIRED[:-1])
        assert not CACHE.valid_cache(path, None)

        archive(path, REQUIRED + ("modules/steam_api/src/steam_api_0001.c",))
        assert not CACHE.valid_cache(path, "sha256:" + "0" * 64)
    print("Private source-cache fixtures passed (3 cases)")


if __name__ == "__main__":
    main()
