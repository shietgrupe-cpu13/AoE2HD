"""Guard the public workflow's private-build provenance contract."""
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = (ROOT / ".github/workflows/aoe2-game-build.yml").read_text(encoding="utf-8")


class PrivateBuildProvenanceTests(unittest.TestCase):
    def test_manual_build_can_pin_private_repository_ref(self):
        self.assertRegex(WORKFLOW, r"workflow_dispatch:\s+inputs:\s+private_ref:")
        self.assertIn("default: main", WORKFLOW)
        self.assertIn("github.event.inputs.private_ref || 'main'", WORKFLOW)

    def test_resolved_private_commit_is_captured_without_console_echo(self):
        match = re.search(
            r"- name: Capture exact private integration revision\n(?P<body>.*?)(?=\n      - name:)",
            WORKFLOW,
            re.DOTALL,
        )
        self.assertIsNotNone(match)
        body = match.group("body")
        self.assertIn("git -C .private rev-parse --verify HEAD", body)
        self.assertIn("^[0-9a-f]{40}$", body)
        self.assertIn("$env:GITHUB_ENV", body)
        self.assertNotIn("Write-Host $privateSha", body)

    def test_private_apk_report_contains_exact_integration_commit(self):
        self.assertIn("aoe2hd-device-bootstrap-v2", WORKFLOW)
        self.assertIn("private_integration_sha = $env:AOE2_PRIVATE_INTEGRATION_SHA", WORKFLOW)

    def test_effect_value_layout_template_is_fetched_for_adapter_preflight(self):
        self.assertIn("ci/templates/aoe2hd_effect_value_layout.h", WORKFLOW)

    def test_archive_waits_for_private_fxos_to_render_on_headless_gles(self):
        archive = re.search(
            r"^  archive:\n(?P<body>.*?)(?=^  [a-z0-9_-]+:\n|\Z)",
            WORKFLOW,
            re.MULTILINE | re.DOTALL,
        )
        gate = re.search(
            r"^  fxo-pixel-gate:\n(?P<body>.*?)(?=^  [a-z0-9_-]+:\n|\Z)",
            WORKFLOW,
            re.MULTILINE | re.DOTALL,
        )
        self.assertIsNotNone(archive)
        self.assertIsNotNone(gate)
        archive_body = archive.group("body")
        gate_body = gate.group("body")
        self.assertIn("needs: [preflight, fxo-pixel-gate]", archive_body)
        self.assertIn("ci/run_effect_gles_fixture.sh", gate_body)
        self.assertIn("gamefiles/resources/_common/shaders/*.fxo", gate_body)
        self.assertIn("gh release create", gate_body)
        self.assertIn("--repo shietgrupe-cpu13/AoE2HDFiles", gate_body)
        self.assertNotIn("actions/upload-artifact", gate_body)


if __name__ == "__main__":
    unittest.main()
