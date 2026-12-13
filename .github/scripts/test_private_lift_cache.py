"""Offline contract tests for the private generated-source cache client."""
import importlib.util
import json
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import patch


SCRIPT = Path(__file__).with_name("private_lift_cache.py")
SPEC = importlib.util.spec_from_file_location("private_lift_cache", SCRIPT)
CACHE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = CACHE
SPEC.loader.exec_module(CACHE)


class DraftReleaseLookupTests(unittest.TestCase):
    TAG = "aokhd-lift-" + "0" * 64

    @patch.dict(os.environ, {"GH_TOKEN": "synthetic-test-token"})
    @patch("private_lift_cache.shutil.which", return_value="gh")
    @patch("private_lift_cache.subprocess.run")
    def test_finds_draft_release_and_asset_through_gh(self, run, _which):
        expected = {
            "tagName": self.TAG,
            "isDraft": True,
            "assets": [{"name": CACHE.ASSET, "digest": "sha256:" + "a" * 64}],
        }
        run.return_value.returncode = 0
        run.return_value.stdout = json.dumps(expected)
        run.return_value.stderr = ""

        self.assertEqual(CACHE.api_release(self.TAG), expected)
        self.assertEqual(
            run.call_args.args[0],
            ["gh", "release", "view", self.TAG, "--repo", CACHE.REPO,
             "--json", "tagName,isDraft,assets"],
        )

    @patch.dict(os.environ, {"GH_TOKEN": "synthetic-test-token"})
    @patch("private_lift_cache.shutil.which", return_value="gh")
    @patch("private_lift_cache.subprocess.run")
    def test_missing_release_is_cache_miss(self, run, _which):
        run.return_value.returncode = 1
        run.return_value.stdout = ""
        run.return_value.stderr = "release not found"
        self.assertIsNone(CACHE.api_release(self.TAG))

    @patch.dict(os.environ, {"GH_TOKEN": "synthetic-test-token"})
    @patch("private_lift_cache.shutil.which", return_value="gh")
    @patch("private_lift_cache.subprocess.run")
    def test_auth_or_transport_error_is_not_reported_as_miss(self, run, _which):
        run.return_value.returncode = 1
        run.return_value.stdout = ""
        run.return_value.stderr = "HTTP 403: resource not accessible"
        with self.assertRaises(RuntimeError):
            CACHE.api_release(self.TAG)

    @patch.dict(os.environ, {}, clear=True)
    def test_requires_private_repository_token(self):
        with self.assertRaises(RuntimeError):
            CACHE.api_release(self.TAG)


if __name__ == "__main__":
    unittest.main()
