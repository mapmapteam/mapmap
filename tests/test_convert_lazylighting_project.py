"""Test the Lazy Lighting to MapMap project converter with Python's standard library."""

import json
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import unittest

TESTS = Path(__file__).resolve().parent
SCRIPT = TESTS.parent / "scripts" / "convert-lazylighting-project.py"
MODULE = runpy.run_path(str(SCRIPT))
CONVERT = MODULE["convert"]
OUTPUT_PATH = MODULE["output_path"]


def quad(identifier, x=0.0, y=0.0, size=0.5, visible=True, sphere=False, radius=0):
    """Make one warp view, its four corners going clockwise from the top left."""
    return {
        "warpID": identifier,
        "kind": "quad",
        "isSelected": False,
        "isSphere": sphere,
        "isVisible": visible,
        "cornerRadius": radius,
        "points": [{"x": x, "y": y}, {"x": x + size, "y": y},
                   {"x": x + size, "y": y + size}, {"x": x, "y": y + size}],
    }


def slot(kind, name, warp_ids, opacity=1, **extra):
    """Make one slot, its crop and its stacks as Lazy Lighting writes them."""
    entry = {
        "input": {"kind": kind, "name": name},
        "selectedWarpIDs": list(warp_ids),
        "opacity": opacity,
        "fxStack": [],
        "maskWarpIDs": [],
        "cropRect": {"x": 0, "y": 0, "w": 1, "h": 1},
        "borderGlowEnabled": False,
        "fillViewEnabled": False,
        "isBankActive": False,
        "maskInverse": False,
    }
    entry.update(extra)
    return entry


def document(views, slots, name="Synthetic", canvas=None):
    """Make a .mapping.json document the way Lazy Lighting saves one."""
    mapping = {"warpViews": views}
    if canvas is not None:
        mapping["canvasRect"] = canvas
    return {"name": name, "lastMode": "mapping", "mapping": mapping,
            "play": {"activeSlotIndex": 0, "slots": slots}}


class ConvertLazyLightingProjectTest(unittest.TestCase):
    def test_writes_one_layer_per_shape_and_one_source_per_visual(self):
        views = [quad("A"), quad("B", x=0.5), quad("C", y=0.5)]
        slots = [slot("video", "xmas-trees", ["A", "B"]), slot("video", "xmas-trees", ["C"])]
        project, notes = CONVERT(document(views, slots))

        self.assertEqual(project["version"], "1.0.0-beta.2")
        self.assertEqual(project["output_resolution"], {"width": 1920, "height": 1080})
        self.assertEqual(len(project["sources"]), 1)
        self.assertEqual(project["sources"][0]["type"], "mapmap:video")
        self.assertEqual(project["sources"][0]["uri"], "xmas-trees.mp4")
        self.assertEqual([layer["source_id"] for layer in project["layers"]], [1, 1, 1])
        self.assertEqual([layer["depth"] for layer in project["layers"]], [0, 1, 2])
        self.assertEqual(len({layer["id"] for layer in project["layers"]}), 3)
        self.assertEqual([layer["type"] for layer in project["layers"]],
                         ["mapmap:texture-layer"] * 3)
        self.assertEqual([layer["destination"]["type"] for layer in project["layers"]],
                         ["mapmap:quad"] * 3)
        self.assertIn("on-demand asset", " ".join(notes))

    def test_gives_each_distinct_visual_its_own_source(self):
        views = [quad("A"), quad("B", size=0.4)]
        slots = [slot("video", "first", ["A"]), slot("image", "second", ["B"]),
                 slot("camera", "", ["A"])]
        project, _ = CONVERT(document(views, slots))

        self.assertEqual([source["type"] for source in project["sources"]],
                         ["mapmap:video", "mapmap:image", "mapmap:camera"])
        self.assertEqual([source["id"] for source in project["sources"]], [1, 2, 3])
        self.assertEqual([layer["source_id"] for layer in project["layers"]], [1, 2, 3])
        self.assertNotIn("uri", project["sources"][2])

    def test_keeps_the_corner_order_of_a_lazy_lighting_quad(self):
        view = {"warpID": "A", "kind": "quad", "isVisible": True, "isSphere": False,
                "cornerRadius": 0,
                "points": [{"x": 0.25, "y": 0.3}, {"x": 0.75, "y": 0.35},
                           {"x": 0.6, "y": 0.9}, {"x": 0.2, "y": 0.85}]}
        project, _ = CONVERT(document([view], [slot("video", "clip", ["A"])]))

        self.assertEqual(project["layers"][0]["destination"]["vertices"],
                         [[480.0, 324.0], [1440.0, 378.0], [1152.0, 972.0], [384.0, 918.0]])

    def test_carries_the_visibility_and_the_opacity_of_a_slot(self):
        views = [quad("A"), quad("B", visible=False)]
        slots = [slot("video", "clip", ["A", "B"], opacity=0.5)]
        project, _ = CONVERT(document(views, slots))

        self.assertEqual([layer["visible"] for layer in project["layers"]], [True, False])
        self.assertEqual([layer["opacity"] for layer in project["layers"]], [0.5, 0.5])

    def test_writes_a_colour_for_a_shader_and_reports_what_it_cannot_carry(self):
        views = [quad("A", sphere=True, radius=0.25)]
        slots = [slot("shader", "discoTexture", ["A"], fxStack=[{"name": "bloom"}],
                      maskWarpIDs=["B"], cropRect={"x": 0.1, "y": 0, "w": 0.7, "h": 1},
                      borderGlowEnabled=True, fillViewEnabled=True, isBankActive=True,
                      maskInverse=True)]
        project, notes = CONVERT(document(views, slots, canvas={"x": 0.25, "y": 0.25,
                                                                "w": 0.5, "h": 0.5}))
        report = " | ".join(notes)

        self.assertEqual(project["sources"][0]["type"], "mapmap:color-generator")
        self.assertNotIn("uri", project["sources"][0])
        for expected in ("canvas rectangle", "effect stack", "bloom", "masked shape",
                         "crop rectangle", "border glow", "fill view", "visual bank",
                         "mask inversion", "sphere warp", "rounded corners", "shader",
                         "lastMode"):
            self.assertIn(expected, report)

    def test_reports_a_slot_without_a_selected_shape_instead_of_dropping_it(self):
        project, notes = CONVERT(document([quad("A")], [slot("video", "clip", [])]))

        self.assertEqual(project["layers"], [])
        self.assertEqual(project["sources"], [])
        self.assertIn("no selected shape", " ".join(notes))

    def test_rejects_damaged_documents(self):
        good_view = quad("A")
        good_slot = slot("video", "clip", ["A"])
        for broken in [
                [],
                {"mapping": [], "play": {"slots": []}},
                {"mapping": {"warpViews": {}}, "play": {"slots": []}},
                {"mapping": {"warpViews": [dict(good_view, points=good_view["points"][:3])]},
                 "play": {"slots": []}},
                {"mapping": {"warpViews": [dict(good_view, points=[{"x": "0.5", "y": 0},
                                                                    {"x": 1, "y": 0},
                                                                    {"x": 1, "y": 1},
                                                                    {"x": 0, "y": 1}])]},
                 "play": {"slots": []}},
                {"mapping": {"warpViews": [dict(good_view, points=[{"x": 1.5, "y": 0},
                                                                    {"x": 1, "y": 0},
                                                                    {"x": 1, "y": 1},
                                                                    {"x": 0, "y": 1}])]},
                 "play": {"slots": []}},
                {"mapping": {"warpViews": [good_view, dict(good_view)]}, "play": {"slots": []}},
                {"mapping": {"warpViews": [good_view]}, "play": {"slots": [None]}},
                {"mapping": {"warpViews": [good_view]},
                 "play": {"slots": [dict(good_slot, input={"kind": "hologram", "name": "x"})]}},
                {"mapping": {"warpViews": [good_view]},
                 "play": {"slots": [dict(good_slot, opacity=2)]}}]:
            with self.subTest(document=broken):
                with self.assertRaises(ValueError):
                    CONVERT(broken)

    def test_rejects_a_resolution_that_is_not_two_positive_integers(self):
        for width, height in [(0, 1080), (1920, -1), (1920.5, 1080), (True, 1080)]:
            with self.subTest(width=width, height=height):
                with self.assertRaises(ValueError):
                    CONVERT(document([quad("A")], [slot("video", "clip", ["A"])]),
                            width, height)

    def test_names_the_project_after_the_document_without_the_mapping_suffix(self):
        self.assertEqual(OUTPUT_PATH(Path("/shows/preset-design-box.mapping.json")).name,
                         "preset-design-box-mapmap.mmp")
        self.assertEqual(OUTPUT_PATH(Path("/shows/show.json")).name, "show-mapmap.mmp")

    def test_reports_the_pro_tier_of_a_manifest(self):
        manifest = {"box": {"id": "box", "name": {"en": "Box"}, "isPro": True}}
        project, notes = CONVERT(document([quad("A")], [slot("video", "clip", ["A"])],
                                          name="Box"), manifest=manifest)

        self.assertEqual(len(project["layers"]), 1)
        self.assertIn("Pro-gated", " ".join(notes))

    def test_cli_writes_a_sibling_and_preserves_the_original(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "preset-synthetic.mapping.json"
            original = json.dumps(document([quad("A")], [slot("video", "clip", ["A"])])).encode()
            path.write_bytes(original)
            command = [sys.executable, str(SCRIPT), str(path)]
            subprocess.run(command, check=True, capture_output=True)
            output = path.with_name("preset-synthetic-mapmap.mmp")
            project = json.loads(output.read_text(encoding="utf-8"))
            self.assertEqual(len(project["layers"]), 1)
            self.assertEqual(path.read_bytes(), original)
            self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)

    def test_cli_refuses_a_damaged_document_and_writes_nothing(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "preset-broken.mapping.json"
            path.write_text(json.dumps({"name": "Broken"}))
            result = subprocess.run([sys.executable, str(SCRIPT), str(path)], capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(path.with_name("preset-broken-mapmap.mmp").exists())


if __name__ == "__main__":
    unittest.main()
