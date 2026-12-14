import itertools
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import textwrap
import unittest


WORKFLOW = Path(__file__).resolve().parents[1] / ".github/workflows/build_options.yml"
DISPLAYS = ("none", "ssd1306", "sh1106", "st7789_154", "st7789_169")
MCUS = ("nice_nano_v2", "seeeduino_xiao_ble")


def build_matrix(connection, layout, display, mcu):
    workflow = WORKFLOW.read_text()
    script = workflow.split("python3 - <<'PY'\n", 1)[1].split("\n          PY", 1)[0]
    with tempfile.NamedTemporaryFile() as output:
        env = dict(os.environ, CONNECTION=connection, LAYOUT=layout, DISPLAY=display,
                   MCU=mcu, GITHUB_OUTPUT=output.name)
        subprocess.run([sys.executable, "-c", textwrap.dedent(script)], env=env, check=True)
        return json.loads(Path(output.name).read_text().split("=", 1)[1])["include"]


class BuildOptionsTest(unittest.TestCase):
    def test_standalone_ignores_dongle_choices_and_builds_both_oled_halves(self):
        for layout, display, mcu in itertools.product(("3x5", "3x6"), DISPLAYS, MCUS):
            with self.subTest(layout=layout, display=display, mcu=mcu):
                entries = build_matrix("standalone", layout, display, mcu)
                self.assertEqual(
                    {item["shield"] for item in entries},
                    {"corne_standalone_left", "corne_standalone_right", "settings_reset"},
                )
                self.assertTrue(all(item["board"] == "nice_nano_v2" for item in entries))

    def test_dongle_choices_and_reset_firmware(self):
        for layout, display, mcu in itertools.product(("3x5", "3x6"), DISPLAYS, MCUS):
            with self.subTest(layout=layout, display=display, mcu=mcu):
                entries = build_matrix("dongle", layout, display, mcu)
                self.assertEqual(len(entries), 4 if mcu == "nice_nano_v2" else 5)
                self.assertEqual(len(entries), len({item["artifact"] for item in entries}))
                shields = {item["shield"] for item in entries}
                self.assertTrue({"corne_left_peripheral", "corne_right_peripheral"} <= shields)
                dongle = next(item for item in entries if item.get("snippet"))
                self.assertEqual(dongle["board"], mcu)
                self.assertEqual(dongle["snippet"], "studio-rpc-usb-uart")
                if display.startswith("st7789_"):
                    self.assertIn("dongle_screen_" + display.split("_")[1], dongle["shield"])
                elif display in ("ssd1306", "sh1106"):
                    self.assertIn("dongle_display", dongle["shield"])
                else:
                    self.assertNotIn(" ", dongle["shield"])


if __name__ == "__main__":
    unittest.main()
