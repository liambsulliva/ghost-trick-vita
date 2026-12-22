import os
import shutil
import tempfile
import unittest
import zlib

import bake_record
import chapter_assets
import convert_assets
import packed_file
import read_ahead
import script_pack
import smoke_test
import synthetic_files

OLD_FRAME = "frame ds_sprite_9 4 -256 -112 416 240 0 0 0.418511 0.03963\n"
NEW_FRAME = "frame ds_sprite_9 4 -256 -112 416 240 0 0 0.4994 0.124546\n"


def unpacked(path):
    with open(path, "rb") as source:
        data = source.read()
    return zlib.decompress(data[packed_file.PACKED_FILE_HEADER_SIZE:], packed_file.RAW_DEFLATE_WINDOW_BITS).decode("ascii")


class ConvertedBundlesFollowTheirAnimations(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp()
        os.makedirs(os.path.join(self.folder, "scripts"))
        self.bundle_path = os.path.join(self.folder, "scripts", "scene" + read_ahead.BUNDLE_EXTENSION)
        with open(self.bundle_path, "wb") as output:
            output.write(packed_file.packed(("animation t_crane\nloops 0\n" + OLD_FRAME).encode("ascii")))

    def tearDown(self):
        shutil.rmtree(self.folder)

    def convert(self, frame):
        record = bake_record.BakeRecord(self.folder)
        files = {"animations/t_crane.anim": ("animation t_crane\nloops 0\n" + frame).encode("ascii"),
                 "scripts/scene.motions": b"motion 10 t_crane 1\n", "scripts/chain.txt": b"scene\n"}
        convert_assets.write_outputs(self.folder, record, [], files, b"art ds\n", [])

    def test_a_conversion_rewrites_a_bundle_the_read_ahead_step_left_behind(self):
        self.convert(NEW_FRAME)
        self.assertEqual(unpacked(self.bundle_path), "animation t_crane\nloops 0\n" + NEW_FRAME)

    def test_every_script_with_motions_gets_a_bundle_matching_its_animations(self):
        self.convert(NEW_FRAME)
        scripts = os.path.join(self.folder, "scripts")
        animations = os.path.join(self.folder, "animations")
        for name in os.listdir(scripts):
            if name.endswith(read_ahead.MOTIONS_EXTENSION):
                script = name[:-len(read_ahead.MOTIONS_EXTENSION)]
                self.assertEqual(unpacked(os.path.join(scripts, script + read_ahead.BUNDLE_EXTENSION)), read_ahead.bundle_text(scripts, animations, script))

    def test_the_script_pack_carries_the_fresh_bundle(self):
        self.convert(NEW_FRAME)
        with open(os.path.join(self.folder, "scripts", "scripts.pack"), "rb") as source:
            pack = source.read()
        with open(self.bundle_path, "rb") as source:
            self.assertIn(source.read(), pack)

    def convert_a_scene_with_both_lights(self, baked_lights):
        script = synthetic_files.script_making_units(chapter_assets.FREE_UNIT_OP, chapter_assets.PASSING_LIGHTS)
        files = {"animations/%s.anim" % name: ("animation %s\nloops 0\n%s" % (name, NEW_FRAME)).encode("ascii") for name in ["t_crane"] + baked_lights}
        files.update({"scripts/scene.motions": b"motion 10 t_crane 1\n", "scripts/scene.lmg": script, "scripts/chain.txt": b"scene\n"})
        convert_assets.write_outputs(self.folder, bake_record.BakeRecord(self.folder), [], files, b"art ds\n", [])

    def test_a_conversion_packs_every_light_its_scene_makes(self):
        lights = [name for name, _, _ in chapter_assets.PASSING_LIGHTS.values()]
        self.convert_a_scene_with_both_lights(lights)
        bundle = unpacked(self.bundle_path)
        for name in lights:
            self.assertIn("animation %s\n" % name, bundle)
        with open(os.path.join(self.folder, "scripts", "scripts.pack"), "rb") as pack, open(self.bundle_path, "rb") as source:
            self.assertIn(source.read(), pack.read())

    def problems(self):
        return smoke_test.check_animation_bundles("remastered", self.folder).problems

    def write_the_bundle(self, text):
        with open(self.bundle_path, "wb") as output:
            output.write(packed_file.packed(text.encode("ascii")))
        script_pack.write_pack(os.path.join(self.folder, "scripts"))

    def test_a_set_whose_bundle_leaves_out_a_light_is_found_and_names_it(self):
        self.convert_a_scene_with_both_lights(["neon_a", "neon_b"])
        self.assertEqual(self.problems(), [])
        whole = unpacked(self.bundle_path)
        self.write_the_bundle(whole.replace("animation neon_b\nloops 0\n" + NEW_FRAME, ""))
        self.assertEqual(self.problems(), ["scene's bundle leaves out neon_b; convert the set again"])
        self.write_the_bundle(whole.replace("animation t_crane\n", ""))
        self.assertEqual(self.problems(), ["scene's bundle leaves out t_crane; convert the set again"])
        self.write_the_bundle(whole.replace(NEW_FRAME, OLD_FRAME, 1))
        self.assertEqual(self.problems(), ["scene's bundle differs from the set's animations; convert the set again"])

    def test_a_scene_with_lights_and_no_bundle_is_found(self):
        self.convert_a_scene_with_both_lights(["neon_a", "neon_b"])
        scripts = os.path.join(self.folder, "scripts")
        os.remove(self.bundle_path)
        os.remove(os.path.join(scripts, "scene.motions"))
        script_pack.write_pack(scripts)
        self.assertEqual(self.problems(), ["scene has no bundle for neon_a, neon_b; convert the set again"])

    def test_a_pack_older_than_its_files_or_missing_is_found(self):
        self.convert_a_scene_with_both_lights(["neon_a", "neon_b"])
        pack = os.path.join(self.folder, "scripts", "scripts.pack")
        with open(pack, "ab") as output:
            output.write(b"old")
        self.assertRegex(self.problems()[0], "^scripts/scripts.pack differs")
        os.remove(pack)
        self.assertEqual(self.problems(), ["no scripts/scripts.pack"])

    def test_an_animation_the_set_never_baked_stops_the_bundles_and_is_named(self):
        with self.assertRaisesRegex(read_ahead.ReadAheadError, "scene shows .*neon_b"):
            self.convert_a_scene_with_both_lights(["neon_a"])
        os.remove(os.path.join(self.folder, "animations", "t_crane.anim"))
        with self.assertRaisesRegex(read_ahead.ReadAheadError, "t_crane, neon_b"):
            read_ahead.write_every_bundle(os.path.join(self.folder, "scripts"), os.path.join(self.folder, "animations"))


if __name__ == "__main__":
    unittest.main()
