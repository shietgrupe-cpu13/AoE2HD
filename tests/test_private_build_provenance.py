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

    def test_present_fixture_source_is_checked_out_and_gates_apk_publication(self):
        self.assertIn("path: public-tests", WORKFLOW)
        self.assertIn("ref: ${{ github.sha }}", WORKFLOW)
        self.assertIn("tests/present_compositor_gles_fixture.c", WORKFLOW)
        self.assertIn("public-tests/tests/present_compositor_gles_fixture.c", WORKFLOW)
        self.assertRegex(WORKFLOW, r"needs:\s+\[preflight, private-integration-gate\]")


if __name__ == "__main__":
    unittest.main()
