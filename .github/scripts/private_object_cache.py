"""Store validated ARM64 object candidates only in the private repository."""
from __future__ import annotations

import hashlib
import json
import os
import shutil
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path, PurePosixPath, PureWindowsPath


REPO = "shietgrupe-cpu13/AoE2HDFiles"
TAG = "aokhd-object-candidates"
PREFIX = "aoe2-object-candidates-"
SCHEMA = 2


def request_json(url: str, method: str = "GET") -> object:
    token = os.environ.get("GH_TOKEN")
    if not token:
        raise RuntimeError("private cache credential unavailable")
    request = urllib.request.Request(
        url,
        method=method,
        headers={
            "Accept": "application/vnd.github+json",
            "Authorization": f"Bearer {token}",
            "User-Agent": "AoE2HD-private-object-cache",
            "X-GitHub-Api-Version": "2022-11-28",
        },
    )
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            if method == "DELETE":
                return {}
            return json.load(response)
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return None
        raise RuntimeError(f"private cache API returned {error.code}") from None
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError):
        raise RuntimeError("private cache API request failed") from None


def release() -> dict | None:
    url = f"https://api.github.com/repos/{REPO}/releases/tags/{urllib.parse.quote(TAG, safe='')}"
    value = request_json(url)
    return value if isinstance(value, dict) else None


def _safe_object_name(name: str) -> bool:
    path = PurePosixPath(name)
    return (path.name == name and "/" not in name and "\\" not in name and
            name.endswith(".o") and name not in {".", ".."})


def _valid_manifest(value: object) -> dict[str, dict] | None:
    """Accept only per-TU v2 entries with complete relative dep hashes."""
    if (not isinstance(value, dict) or set(value) != {"schema", "objects"} or
            value.get("schema") != SCHEMA or not isinstance(value.get("objects"), dict)):
        return None
    objects = value["objects"]
    if not objects or any(not _safe_object_name(name) for name in objects):
        return None
    for record in objects.values():
        if not isinstance(record, dict) or set(record) != {"input", "digest", "deps"}:
            return None
        input_hash = record.get("input")
        digest = record.get("digest")
        deps = record.get("deps")
        if (not isinstance(input_hash, str) or len(input_hash) != 64 or
                any(char not in "0123456789abcdef" for char in input_hash) or
                not isinstance(digest, str) or len(digest) != 64 or
                any(char not in "0123456789abcdef" for char in digest) or
                not isinstance(deps, dict) or not deps):
            return None
        for name, dep_hash in deps.items():
            path = PurePosixPath(name) if isinstance(name, str) else None
            windows_path = PureWindowsPath(name) if isinstance(name, str) else None
            if (path is None or not name or path.as_posix() != name or "\\" in name or path.is_absolute() or
                    windows_path.is_absolute() or windows_path.drive or
                    any(part in {"", ".", ".."} for part in path.parts) or
                    not isinstance(dep_hash, str) or len(dep_hash) != 64 or
                    any(char not in "0123456789abcdef" for char in dep_hash)):
                return None
    return objects


def _stream_sha256(stream) -> tuple[str, bytes]:
    digest = hashlib.sha256()
    prefix = stream.read(64)
    digest.update(prefix)
    for chunk in iter(lambda: stream.read(1024 * 1024), b""):
        digest.update(chunk)
    return digest.hexdigest(), prefix


def valid_archive(path: Path, digest: str | None = None) -> bool:
    if not path.is_file():
        return False
    if digest and digest.startswith("sha256:"):
        hasher_obj = hashlib.sha256()
        with path.open("rb") as source:
            for chunk in iter(lambda: source.read(1024 * 1024), b""):
                hasher_obj.update(chunk)
        hasher = hasher_obj.hexdigest()
        if hasher != digest.split(":", 1)[1].lower():
            return False
    try:
        with zipfile.ZipFile(path) as archive:
            if archive.testzip() is not None:
                return False
            names = archive.namelist()
            if len(names) != len(set(names)) or "validated.json" not in names:
                return False
            objects = [name for name in names if name.endswith(".o")]
            if not objects or any(not _safe_object_name(name) for name in objects):
                return False
            if set(names) != {"validated.json", *objects}:
                return False
            manifest = json.loads(archive.read("validated.json"))
            objects_map = _valid_manifest(manifest)
            if objects_map is None or set(objects_map) != set(objects):
                return False
            for name in objects:
                record = objects_map.get(name)
                with archive.open(name) as source:
                    object_digest, prefix = _stream_sha256(source)
                if (not isinstance(record, dict) or not record.get("input") or
                        record.get("digest", "").lower() != object_digest or
                        len(prefix) < 64 or prefix[:6] != b"\x7fELF\x02\x01" or
                        prefix[16:18] != b"\x01\x00" or prefix[18:20] != b"\xb7\x00"):
                    return False
            return True
    except (OSError, zipfile.BadZipFile, json.JSONDecodeError, KeyError, TypeError):
        return False


def latest_asset(release_info: dict) -> dict | None:
    assets = [a for a in release_info.get("assets", [])
              if a.get("name", "").startswith(PREFIX)]
    return max(assets, key=lambda a: a.get("created_at", ""), default=None)


def download(destination: Path, status: Path) -> int:
    try:
        info = release()
        asset = latest_asset(info) if info else None
        if asset is None:
            status.write_text("MISS\n", encoding="ascii")
            return 0
        gh = shutil.which("gh")
        if not gh:
            raise RuntimeError("gh unavailable")
        destination.mkdir(parents=True, exist_ok=True)
        result = subprocess.run(
            [gh, "release", "download", TAG, "--repo", REPO,
             "--pattern", asset["name"], "--dir", str(destination)],
            capture_output=True, text=True, check=False,
        )
        candidate = destination / asset["name"]
        if result.returncode or not valid_archive(candidate, asset.get("digest")):
            candidate.unlink(missing_ok=True)
            status.write_text("MISS\n", encoding="ascii")
            return 0
        with zipfile.ZipFile(candidate) as archive:
            for name in archive.namelist():
                if name == "validated.json" or name.endswith(".o"):
                    target = destination / name
                    with archive.open(name) as source, target.open("wb") as output:
                        shutil.copyfileobj(source, output, 1024 * 1024)
        candidate.unlink()
        status.write_text("HIT\n", encoding="ascii")
        return 0
    except Exception:
        status.write_text("MISS\n", encoding="ascii")
        return 0


def make_archive(objects_dir: Path, archive_path: Path) -> int:
    manifest_path = objects_dir / "validated.json"
    if not manifest_path.is_file():
        return 2
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    objects = _valid_manifest(manifest)
    if objects is None:
        return 2
    candidates = [objects_dir / name for name in sorted(objects)]
    if any(not candidate.is_file() for candidate in candidates):
        return 2
    archive_path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=1) as output:
        output.write(manifest_path, "validated.json")
        for candidate in candidates:
            output.write(candidate, candidate.name)
    return 0 if valid_archive(archive_path) else 2


def upload(objects: Path, archive_path: Path, status: Path, run_id: str) -> int:
    try:
        if make_archive(objects, archive_path):
            status.write_text("SKIP\n", encoding="ascii")
            return 0
        info = release()
        gh = shutil.which("gh")
        if not gh:
            raise RuntimeError("gh unavailable")
        if info is None:
            create = subprocess.run(
                [gh, "release", "create", TAG, "--repo", REPO, "--target", "main",
                 "--draft", "--prerelease", "--title", "Private ARM64 object candidates",
                 "--notes", "Validated object candidates only; every object is rechecked against its compiler, flags, source and exact depfile hashes before reuse."],
                capture_output=True, text=True, check=False,
            )
            if create.returncode:
                raise RuntimeError("private object release creation failed")
        asset_name = f"{PREFIX}{run_id}.zip"
        result = subprocess.run(
            [gh, "release", "upload", TAG, f"{archive_path}#{asset_name}",
             "--repo", REPO, "--clobber"],
            capture_output=True, text=True, check=False,
        )
        if result.returncode:
            raise RuntimeError("private object cache upload failed")
        info = release()
        assets = sorted(
            [a for a in (info or {}).get("assets", []) if a.get("name", "").startswith(PREFIX)],
            key=lambda a: a.get("created_at", ""), reverse=True,
        )
        for old in assets[2:]:
            request_json(f"https://api.github.com/repos/{REPO}/releases/assets/{old['id']}", "DELETE")
        status.write_text("SAVED\n", encoding="ascii")
        return 0
    except Exception:
        status.write_text("FAILED\n", encoding="ascii")
        return 0


def main() -> int:
    if len(sys.argv) < 4 or sys.argv[1] not in {"download", "upload"}:
        return 2
    if sys.argv[1] == "download" and len(sys.argv) == 4:
        return download(Path(sys.argv[2]), Path(sys.argv[3]))
    if sys.argv[1] == "upload" and len(sys.argv) == 6:
        return upload(Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4]), sys.argv[5])
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
