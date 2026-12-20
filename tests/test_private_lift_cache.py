"""Synthetic validation for the private generated-source cache layout."""
import importlib.util
import json
import os
import subprocess
import tempfile
import zipfile
from pathlib import Path
from unittest import mock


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


def test_valid_cache_layout() -> None:
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "cache.zip"
        archive(path, REQUIRED)
        assert CACHE.valid_cache(path, None)

        archive(path, REQUIRED[:-1])
        assert not CACHE.valid_cache(path, None)

        archive(path, REQUIRED + ("modules/steam_api/src/steam_api_0001.c",))
        assert not CACHE.valid_cache(path, "sha256:" + "0" * 64)


def test_reads_draft_release_via_gh_and_avoids_duplicate_upload() -> None:
    tag = "aokhd-lift-deadbeef"
    payload = {"tagName": tag, "assets": [{"name": CACHE.ASSET}]}
    found = subprocess.CompletedProcess(["gh"], 0, stdout=json.dumps(payload), stderr="")
    not_found = subprocess.CompletedProcess(["gh"], 1, stdout="", stderr="release not found\n")
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        cache_zip = root / CACHE.ASSET
        archive(cache_zip, REQUIRED)
        status = root / "status.txt"
        with mock.patch.dict(os.environ, {"GH_TOKEN": "test-token"}), \
             mock.patch.object(CACHE.shutil, "which", return_value="gh"):
            with mock.patch.object(CACHE.subprocess, "run", return_value=found) as run_mock:
                assert CACHE.upload(tag, cache_zip, status) == 0
                assert status.read_text(encoding="ascii").strip() == "EXISTS"
                assert run_mock.call_count == 1
                assert run_mock.call_args[0][0][:4] == ["gh", "release", "view", tag]
            with mock.patch.object(CACHE.subprocess, "run", return_value=not_found):
                assert CACHE.download(tag, root / "dl", status) == 0
                assert status.read_text(encoding="ascii").strip() == "MISS"


def main() -> None:
    test_valid_cache_layout()
    test_reads_draft_release_via_gh_and_avoids_duplicate_upload()
    print("Private source-cache fixtures passed (5 cases)")


if __name__ == "__main__":
    main()
