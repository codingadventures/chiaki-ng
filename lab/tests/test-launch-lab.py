"""Linux smoke test for launch-lab. Uses a disposable HOME and no real AppImage."""
from pathlib import Path
import subprocess
import tempfile
import unittest


LAUNCHER = Path(__file__).resolve().parents[1] / "launch-lab"


class LauncherTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        home = Path(temp.name)
        root = home / ".local/share/chiaki-go2-lab"
        kit = root / "kit"
        steam = root / "steam"
        self.profile = root / "config/Chiaki/Chiaki.conf"
        self.result = home / "result"
        self.word = steam / "next-test"
        self.log = steam / "launch.log"
        self.lsfg = home / ".local/share/vulkan/implicit_layer.d/VkLayer_LSFGVK_frame_generation.json"
        self.lsfg.parent.mkdir(parents=True)
        for directory in (kit, steam, self.profile.parent):
            directory.mkdir(parents=True)
        self.profile.write_text("[settings]\nresolution_local_ps5=720p\n")
        for name, body in {
            "pgrep": 'exit "${BUSY:-1}"',
            "timeout": 'touch "$HOME/sampled"; exit 1',
            "chiaki-go2-arrival.AppImage": """
                echo 'LAB button' >&2
                printf '%s\\n' "$@" > "$HOME/result"
                env > "$HOME/environment"
            """,
        }.items():
            stub = kit / name
            stub.write_text("#!/bin/bash\n" + body + "\n")
            stub.chmod(0o700)
        self.env = {
            "HOME": str(home), "PATH": f"{kit}:/usr/bin:/bin",
            "SDL_GAMECONTROLLER_IGNORE_DEVICES": "other,0x054C/0x0CE6,another",
            "CHIAKI_LAB": "timing", "CHIAKI_LAB_FPS": "30",
            "CHIAKI_FORCE_STREAM_RES": "1920x1200", "CHIAKI_LAB_CAPTURE": "yes",
            "CHIAKI_LAB_SOCKET_TIMING": "1", "CHIAKI_LAB_LARGE_RCVBUF": "1",
            "CHIAKI_LAB_NO_BT": "1", "CHIAKI_LAB_PACE_BEFORE_PICK": "1",
            "CHIAKI_LAB_FORCE_FSRCNNX16": "1", "CHIAKI_LAB_PRESENT_MODE": "usual",
        }

    def launch(self, expected=0):
        proc = subprocess.run(["/bin/bash", LAUNCHER], env=self.env, timeout=10)
        self.assertEqual(proc.returncode, expected)

    def test_everyday(self):
        original = self.profile.read_bytes()
        self.launch()
        self.assertEqual(self.result.read_text().splitlines(), ["--appimage-extract-and-run"])
        self.assertEqual(self.profile.read_bytes(), original)
        home = Path(self.env["HOME"])
        env = dict(line.split("=", 1) for line in (home / "environment").read_text().splitlines())
        self.assertEqual({k: v for k, v in env.items() if k.startswith("CHIAKI_")},
                         {"CHIAKI_LAB_PRESENT_MODE": "arrival", "CHIAKI_LAB_GO2": "1"})
        self.assertEqual(env["SDL_GAMECONTROLLER_IGNORE_DEVICES"], "other,another")
        self.assertEqual(env["SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD"], "1")
        self.assertNotIn("DISABLE_LSFGVK", env)
        self.assertNotIn("VK_ADD_IMPLICIT_LAYER_PATH", env)
        self.assertNotIn("ENABLE_GAMESCOPE_WSI", env)
        self.assertNotIn("LAB button", self.log.read_text())
        self.assertFalse((home / "sampled").exists())

    def test_gamescope_wsi_with_lsfg(self):
        self.lsfg.touch()
        self.env["GAMESCOPE_WAYLAND_DISPLAY"] = "gamescope-0"
        for switches, expected in [({}, "1"), ({"ENABLE_GAMESCOPE_WSI": "0"}, "0"),
                                   ({"DISABLE_GAMESCOPE_WSI": "1"}, None)]:
            with self.subTest(switches=switches):
                self.env.pop("ENABLE_GAMESCOPE_WSI", None)
                self.env.pop("DISABLE_GAMESCOPE_WSI", None)
                self.env.update(switches)
                self.launch()
                lines = (Path(self.env["HOME"]) / "environment").read_text().splitlines()
                env = dict(line.split("=", 1) for line in lines)
                self.assertEqual(env.get("ENABLE_GAMESCOPE_WSI"), expected)
                self.assertEqual(env["VK_ADD_IMPLICIT_LAYER_PATH"], str(self.lsfg))

    def test_only_add_lsfg_manifest(self):
        self.lsfg.touch()
        self.lsfg.with_name("other.json").touch()
        self.env["LSFGVK_CONFIG"] = "/decky/conf.toml"
        for existing in ("", "/existing/layers"):
            with self.subTest(existing=existing):
                if existing:
                    self.env["VK_ADD_IMPLICIT_LAYER_PATH"] = existing
                self.launch()
                lines = (Path(self.env["HOME"]) / "environment").read_text().splitlines()
                expected = (existing + ":" if existing else "") + str(self.lsfg)
                self.assertIn("VK_ADD_IMPLICIT_LAYER_PATH=" + expected, lines)
                self.assertIn("LSFGVK_CONFIG=/decky/conf.toml", lines)

    def test_respects_external_frame_generation_setting(self):
        self.lsfg.touch()
        self.env["DISABLE_LSFGVK"] = "1"
        self.launch()
        env = (Path(self.env["HOME"]) / "environment").read_text().splitlines()
        self.assertIn("DISABLE_LSFGVK=1", env)
        self.assertFalse(any(s.startswith("VK_ADD_IMPLICIT_LAYER_PATH=") for s in env))

    def test_pending_test_is_never_consumed(self):
        for marker in ("usual", "neural16", "unknown"):
            with self.subTest(marker=marker):
                self.word.write_text(marker)
                self.launch(1)
                self.assertEqual(self.word.read_text(), marker)
                self.assertFalse(self.result.exists())

    def test_guardrails(self):
        self.env["BUSY"] = "0"
        self.launch(1)
        del self.env["BUSY"]
        self.profile.unlink()
        self.launch(1)
        self.assertFalse(self.result.exists())


if __name__ == "__main__":
    unittest.main()
