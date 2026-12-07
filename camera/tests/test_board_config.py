#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check public-lens defaults and optional stock modes for all nine devices."""

from pathlib import Path
import subprocess
import unittest

CONFIG = Path(__file__).resolve().parents[1] / "BoardConfigCamera.mk"
PUBLIC = {
    "beyond0lte": "",
    "beyond1lte": "52",
    "beyond2lte": "52",
    "beyondx": "52",
    "d1": "52",
    "d1x": "52",
    "d2s": "52",
    "d2x": "52",
    "f62": "52,54",
}


def evaluate(device, *settings):
    makefile = f"""include {CONFIG.parents[2] / device / "camera/BoardConfigCamera.mk"}
include {CONFIG}
.PHONY: print
print:
\t@printf '%s\\n' 'public=$(SOONG_CONFIG_samsungCameraVars_extra_ids)' 'stock=$(SOONG_CONFIG_samsungCameraVars_stock_ids)'
"""
    return subprocess.run(
        ["make", "--no-print-directory", "-f", "-", f"TARGET_DEVICE={device}", *settings, "print"],
        input=makefile,
        text=True,
        capture_output=True,
        check=False,
    )


class CameraConfigurationTest(unittest.TestCase):
    def test_device_profile_is_loaded_before_common_and_inventory_is_packaged(self):
        import json
        for device in PUBLIC:
            with self.subTest(device=device):
                tree = CONFIG.parents[2] / device
                board = (tree / "BoardConfig.mk").read_text()
                self.assertLess(board.index(f"include device/samsung/{device}/camera/BoardConfigCamera.mk"),
                                board.index("include device/samsung/exynos9820-common/"))
                self.assertIn(f"device/samsung/{device}/camera/profile.json:$(TARGET_COPY_OUT_VENDOR)/etc/camera/samsung/profile.json",
                              (tree / "device.mk").read_text())
                profile = json.loads((tree / "camera/profile.json").read_text())
                self.assertEqual(profile["device"], device)
                self.assertEqual(",".join(map(str, profile["public_extra_ids"])), PUBLIC[device])
                self.assertEqual(profile["candidate_stock_mode_ids"],
                                 [20, 22, 23] if device == "f62" else [20, 21, 22, 23])

    def test_profile_cannot_be_used_for_the_wrong_device(self):
        result = evaluate("beyond2lte", "SAMSUNG_CAMERA_PROFILE_DEVICE=f62")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Missing or wrong device camera profile", result.stderr)

    def test_default_public_cameras_are_preserved_on_all_nine_devices(self):
        for device, expected in PUBLIC.items():
            with self.subTest(device=device):
                result = evaluate(device)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout.splitlines(), [f"public={expected}", "stock="])

    def test_stock_modes_are_opt_in_and_do_not_replace_public_cameras(self):
        for device, expected in PUBLIC.items():
            with self.subTest(device=device):
                modes = "20,22,23" if device == "f62" else "20,21,22,23"
                result = evaluate(
                    device, "TARGET_ENABLE_SAMSUNG_STOCK_CAMERA_MODES=true",
                    "TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS=" + modes.replace(",", " "),
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout.splitlines(), [f"public={expected}", f"stock={modes}"])

    def test_enabling_stock_modes_requires_an_explicit_tested_device_list(self):
        for device in PUBLIC:
            with self.subTest(device=device):
                result = evaluate(device, "TARGET_ENABLE_SAMSUNG_STOCK_CAMERA_MODES=true")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("explicit device-tested", result.stderr)

    def test_single_mode_can_be_tested_without_enabling_all_modes(self):
        result = evaluate(
            "beyond2lte", "TARGET_ENABLE_SAMSUNG_STOCK_CAMERA_MODES=true",
            "TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS=20 20",
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.splitlines(), ["public=52", "stock=20"])

    def test_stock_id_setting_alone_does_not_enable_modes(self):
        result = evaluate("beyond2lte", "TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS=20")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.splitlines(), ["public=52", "stock="])

    def test_invalid_or_wrong_device_modes_fail_at_build_configuration(self):
        for device, ids in [("f62", "21"), ("beyond2lte", "52"), ("beyond0lte", "-1")]:
            with self.subTest(device=device, ids=ids):
                result = evaluate(
                    device, "TARGET_ENABLE_SAMSUNG_STOCK_CAMERA_MODES=true",
                    f"TARGET_SAMSUNG_STOCK_CAMERA_MODE_IDS={ids}",
                )
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Unsupported stock camera mode ID", result.stderr)


if __name__ == "__main__":
    unittest.main()
