"""Synthetic safety and integrity fixtures for the private object cache."""
import hashlib
import importlib.util
import json
import tempfile
import zipfile
from pathlib import Path


MODULE_PATH = Path(__file__).parents[1] / ".github" / "scripts" / "private_object_cache.py"
SPEC = importlib.util.spec_from_file_location("private_object_cache", MODULE_PATH)
CACHE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CACHE)


def elf_object() -> bytes:
    data = bytearray(64)
    data[:6] = b"\x7fELF\x02\x01"
    data[16:18] = b"\x01\x00"
    data[18:20] = b"\xb7\x00"
    return bytes(data)


def test_validates_manifest_digest_and_arm64_objects() -> None:
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        payload = elf_object()
        (root / "unit.o").write_bytes(payload)
        (root / "validated.json").write_text(json.dumps({
            "unit.o": {"input": "compiler|flags|headers|source",
                       "digest": hashlib.sha256(payload).hexdigest()},
        }), encoding="utf-8")
        (root / "stale.o").write_bytes(b"stale candidate")
        archive = root / "objects.zip"
        assert CACHE.make_archive(root, archive) == 0
        assert CACHE.valid_archive(archive)
        assert not CACHE.valid_archive(archive, "sha256:" + "0" * 64)


def test_rejects_path_traversal_and_non_arm_objects() -> None:
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        archive = root / "bad.zip"
        with zipfile.ZipFile(archive, "w") as output:
            output.writestr("../escape.o", elf_object())
            output.writestr("validated.json", "{}")
        assert not CACHE.valid_archive(archive)
        with zipfile.ZipFile(archive, "w") as output:
            output.writestr("..\\escape.o", elf_object())
            output.writestr("validated.json", "{}")
        assert not CACHE.valid_archive(archive)
        with zipfile.ZipFile(archive, "w") as output:
            output.writestr("not-arm.o", b"not an object file" * 4)
            output.writestr("validated.json", json.dumps({
                "not-arm.o": {"input": "x", "digest": hashlib.sha256(b"not an object file" * 4).hexdigest()},
            }))
        assert not CACHE.valid_archive(archive)


def test_rejects_unmanifested_archive_members() -> None:
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        payload = elf_object()
        archive = root / "extra-member.zip"
        with zipfile.ZipFile(archive, "w") as output:
            output.writestr("unit.o", payload)
            output.writestr("validated.json", json.dumps({
                "unit.o": {"input": "compiler|flags|headers|source",
                           "digest": hashlib.sha256(payload).hexdigest()},
            }))
            output.writestr("unexpected.bin", b"must not be restored")
        assert not CACHE.valid_archive(archive)


if __name__ == "__main__":
    test_validates_manifest_digest_and_arm64_objects()
    test_rejects_path_traversal_and_non_arm_objects()
    test_rejects_unmanifested_archive_members()
    print("Private ARM64 object-cache fixtures passed (3 cases)")
