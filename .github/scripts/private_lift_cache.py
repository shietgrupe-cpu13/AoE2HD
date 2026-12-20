"""Read/write exact-key lifted-source caches as private GitHub releases."""
from __future__ import annotations

import hashlib
import json
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path


REPO = "shietgrupe-cpu13/AoE2HDFiles"
ASSET = "aoe2-lift-cache.zip"


def save_status(path: Path, value: str) -> None:
    path.write_text(value + "\n", encoding="ascii")


def api_release(tag: str) -> dict | None:
    if not os.environ.get("GH_TOKEN"):
        raise RuntimeError
    gh = shutil.which("gh")
    if not gh:
        raise RuntimeError
    result = subprocess.run(
        [gh, "release", "view", tag, "--repo", REPO, "--json", "tagName,assets"],
        capture_output=True,
        check=False,
        text=True,
    )
    if result.returncode != 0:
        detail = f"{result.stderr}\n{result.stdout}".lower()
        if "release not found" in detail:
            return None
        raise RuntimeError
    try:
        value = json.loads(result.stdout)
    except json.JSONDecodeError:
        raise RuntimeError from None
    return value if isinstance(value, dict) else None


def valid_cache(path: Path, digest: str | None) -> bool:
    if not path.is_file():
        return False
    if digest and digest.startswith("sha256:"):
        hasher = hashlib.sha256()
        with path.open("rb") as stream:
            for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                hasher.update(chunk)
        if hasher.hexdigest() != digest.split(":", 1)[1].lower():
            return False
    try:
        with zipfile.ZipFile(path) as archive:
            if archive.testzip() is not None:
                return False
            names = set(archive.namelist())
            required = {
                "reports/blockers.json",
                "reports/steam_api-blockers.json",
                "reports/steam_api-lift-report.json",
                "modules/steam_api/src/emitted_entries.json",
            }
            return (
                required <= names
                and any(name.startswith("src/") for name in names)
                and any(name.startswith("modules/steam_api/src/") for name in names)
                and any(
                    name.startswith("modules/steam_api/src/steam_api_") and name.endswith(".c")
                    for name in names
                )
            )
    except (OSError, zipfile.BadZipFile):
        return False


def download(tag: str, destination: Path, status: Path) -> int:
    try:
        release = api_release(tag)
        if release is None:
            save_status(status, "MISS")
            return 0
        assets = {asset.get("name"): asset for asset in release.get("assets", [])}
        asset = assets.get(ASSET)
        if asset is None:
            save_status(status, "MISS")
            return 0
        gh = shutil.which("gh")
        if not gh:
            raise RuntimeError
        destination.mkdir(parents=True, exist_ok=True)
        result = subprocess.run(
            [gh, "release", "download", tag, "--repo", REPO, "--pattern", ASSET, "--dir", str(destination)],
            capture_output=True,
            check=False,
            text=True,
        )
        if result.returncode:
            raise RuntimeError
        if not valid_cache(destination / ASSET, asset.get("digest")):
            (destination / ASSET).unlink(missing_ok=True)
            save_status(status, "MISS")
            return 0
        save_status(status, "HIT")
        return 0
    except Exception:
        save_status(status, "ERROR")
        return 1


def upload(tag: str, archive: Path, status: Path) -> int:
    try:
        release = api_release(tag)
        gh = shutil.which("gh")
        if not gh or not archive.is_file():
            raise RuntimeError
        if release is not None and any(asset.get("name") == ASSET for asset in release.get("assets", [])):
            save_status(status, "EXISTS")
            return 0
        if release is None:
            command = [
                gh, "release", "create", tag, str(archive), "--repo", REPO,
                "--target", "main", "--draft", "--prerelease",
                "--title", "Private AoE2 translation cache",
                "--notes", "Exact input/toolchain keyed generated sources. Private cache only.",
            ]
        else:
            command = [gh, "release", "upload", tag, str(archive), "--repo", REPO]
        result = subprocess.run(command, capture_output=True, check=False, text=True)
        save_status(status, "SAVED" if result.returncode == 0 else "FAILED")
        return 0
    except Exception:
        save_status(status, "FAILED")
        return 0


def main() -> int:
    if len(sys.argv) != 5 or sys.argv[1] not in {"download", "upload"}:
        return 2
    operation, tag, path, status = sys.argv[1:]
    if not tag.startswith("aokhd-lift-"):
        return 2
    if operation == "download":
        return download(tag, Path(path), Path(status))
    return upload(tag, Path(path), Path(status))


if __name__ == "__main__":
    raise SystemExit(main())
