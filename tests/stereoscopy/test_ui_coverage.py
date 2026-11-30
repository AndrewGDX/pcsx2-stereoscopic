"""Catch settings omitted while adapting the stereo UI to another frontend."""
from pathlib import Path
import re
import unittest
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
GROUPS = ["Stereo Output", "Depth", "UI Detection", "Additional UI Detection",
          "UI Second Layer Detection", "Improved Packed Renderer", "Presentation Fixes", "Rendering Fixes"]


class StereoUICoverage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = (ROOT / "pcsx2/ImGui/StereoscopyOverlay.cpp").read_text()
        inventory = source.split("s_settings[]", 1)[1].split("constexpr size_t SETTING_COUNT", 1)[0]
        cls.settings = re.findall(r'\{"(Stereo\w+)", "([^"]+)", "([^"]+)"', inventory)
        cls.keys = {key for key, _, _ in cls.settings}

    def test_inventory_has_all_eight_groups_and_no_debug_controls(self):
        self.assertEqual(len(self.keys), 40)
        self.assertEqual(list(dict.fromkeys(group for _, _, group in self.settings)), GROUPS)
        self.assertFalse(any("Debug" in key for key in self.keys))

    def test_qt_form_and_bindings_cover_the_inventory(self):
        form = ET.parse(ROOT / "pcsx2-qt/Settings/GraphicsStereoscopySettingsTab.ui")
        widgets = {w.attrib["name"]: w for w in form.iter("widget")}
        groups = [w.findtext("property[@name='title']/string") for w in widgets.values()
                  if w.attrib.get("class") == "QGroupBox"]
        self.assertEqual(groups, GROUPS)
        cpp = (ROOT / "pcsx2-qt/Settings/GraphicsSettingsWidget.cpp").read_text()
        bindings = dict(re.findall(r'\{"(Stereo\w+)", "(stereo\w+)"\}', cpp))
        self.assertEqual(set(bindings), {key for key in self.keys if not key.startswith("StereoPacked")})
        for widget in bindings.values():
            self.assertIn(widget, widgets)
        self.assertIn('starts_with("StereoPacked")', cpp)
        self.assertIn('"StereoConvergenceCycleValues"', cpp)

    def test_android_has_the_same_keys_and_section_order(self):
        model = (ROOT / "platforms/android/app/src/main/java/com/armsx2/config/StereoscopySettings.kt").read_text()
        keys = set(re.findall(r'"(Stereo\w+)"', model.split("val nativeKeys = listOf(", 1)[1].split(")", 1)[0]))
        self.assertEqual(keys, self.keys | {"StereoConvergenceCycleValues"})
        view = (ROOT / "platforms/android/app/src/main/java/com/armsx2/ui/settings/StereoscopySection.kt").read_text()
        groups = re.findall(r'Text\("([^"]+)", style = MaterialTheme.typography.titleMedium', view)
        self.assertEqual(groups, GROUPS)
        for key in ["stereoConvergenceCycleValues", "stereoConvergence", "stereoSeparation"]:
            self.assertIn(key, view)

    def test_ios_and_fullscreen_consume_the_core_inventory(self):
        for path in ["platforms/ios/Bridge/ARMSX2Bridge+Stereoscopy.mm", "pcsx2/ImGui/FullscreenUI_Settings.cpp"]:
            source = (ROOT / path).read_text()
            self.assertIn("StereoscopyOverlay::GetSettings()", source)
            self.assertIn("StereoConvergenceCycleValues", source)
        draft = (ROOT / "platforms/ios/Swift/Settings/PerGame/PerGameSettingsDraft.swift").read_text()
        self.assertIn("for key in stereoscopy.keys.sorted()", draft)
        self.assertLess(draft.index("self.stereoscopy ="), draft.index("let initialFingerprint"))


if __name__ == "__main__":
    unittest.main()
