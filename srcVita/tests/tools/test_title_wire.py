import os
import re
import unittest
from unittest import mock

import texture_encoder
import title_wire

TITLE_SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "src", "app", "title_menu.c")


class FakeRecord:
    def __init__(self):
        self.stored = {}

    def key_for(self, *parts):
        return repr(parts)

    def read_if_current(self, path, key):
        return self.stored.get((path, key))

    def store(self, path, key, data):
        self.stored[(path, key)] = data


def two_halves(width, height):
    return b"".join(bytes((40, 60, 80, 255)) if x < width // 2 else bytes((200, 190, 90, 255)) for _ in range(height) for x in range(width))


class WireframeTests(unittest.TestCase):
    def test_an_edge_becomes_a_bright_red_line_between_dim_red_faces(self):
        for scale in (1, 2.8125):
            pixels = title_wire.wireframe(64, 40, two_halves(64, 40), scale)
            row = [pixels[(24 * 64 + x) * 4:(24 * 64 + x) * 4 + 4] for x in range(64)]
            line = max(pixel[0] for pixel in row[29:35])
            self.assertGreater(line, 220)
            self.assertLess(max(row[20][0], row[44][0]), line - 40)
            self.assertTrue(all(pixel[1] == pixel[2] == 0 and pixel[3] == 255 for pixel in row))

    def test_the_glow_behind_the_body_fades_towards_the_corners(self):
        pixels = title_wire.wireframe(64, 40, bytes((120, 120, 120, 255)) * (64 * 40))
        self.assertGreater(pixels[(24 * 64 + 32) * 4], 2 * pixels[0])


class BakeTests(unittest.TestCase):
    def test_the_ds_lines_are_cut_from_the_rooms_own_part(self):
        seen = []
        left, top, width, height = title_wire.DS_CROP
        plate = bytearray(1024 * 384 * 4)
        plate[(top * 1024 + left) * 4] = 7
        with mock.patch.object(title_wire, "wireframe", lambda w, h, rgba, scale: seen.append((w, h, rgba[0], len(rgba), scale)) or bytes(w * h * 4)), \
                mock.patch.object(title_wire.ds_rooms, "read_plate_entries", lambda _: {title_wire.DS_PLATE_ID: b"plate"}), \
                mock.patch.object(title_wire.ds_rooms, "decode_plate", lambda _: (1024, 384, bytes(plate))):
            paths, sizes = title_wire.bake_ds(b"pack", FakeRecord())
        self.assertEqual(seen, [(width, height, 7, width * height * 4, 1)])
        self.assertEqual((paths, sizes), (["textures/title_room_lines.gtex"], {"title_room_lines": (width, height)}))

    def test_a_set_without_the_room_bakes_no_lines(self):
        with mock.patch.object(title_wire.ds_rooms, "read_plate_entries", lambda _: {}):
            self.assertEqual(title_wire.bake_ds(b"pack", FakeRecord()), ([], {}))
        self.assertEqual(title_wire.bake_hd(None, [{"name": "bg_a", "source": "a"}], "tool", "work", FakeRecord()), [])

    def test_the_remastered_crop_is_scaled_to_the_source_picture(self):
        crops = []

        def run(_tool, _tex, rgba_path, width, height, crop):
            crops.append(crop)
            with open(rgba_path, "wb") as output:
                output.write(bytes(width * height * 4))

        import tempfile
        with tempfile.TemporaryDirectory() as work, mock.patch.object(texture_encoder, "read_tex_size", lambda _: (5760, 2160)), \
                mock.patch.object(title_wire.frame_layout, "target_size", lambda width, height: (width // 2, height // 2)), \
                mock.patch.object(texture_encoder, "run_texture_tool", run), mock.patch.object(texture_encoder, "encode_rgba", lambda *_: bytes(724 * 412 // 2)):
            results = title_wire.bake_hd(mock.Mock(read=lambda _: b"tex"), [{"name": "st01-01", "source": "a"}], "tool", work, FakeRecord())
        self.assertEqual(crops, [(1706, 1168, 1448, 824)])
        self.assertEqual((results[0]["name"], results[0]["width"], results[0]["height"]), ("title_room_lines", 724, 412))


class TitlePlacementTests(unittest.TestCase):
    def test_the_title_places_the_lines_by_the_crops_the_converter_uses(self):
        with open(TITLE_SOURCE) as source:
            text = source.read()
        for room, crop in (("hd_room", title_wire.HD_CROP), ("ds_room", title_wire.DS_CROP)):
            row = re.search(r"title_room_art %s = \{(.*)\};" % room, text).group(1).split("{")[0]
            numbers = [float(value) for value in re.findall(r"(\d+\.\d+)f", row)]
            self.assertEqual(numbers[-2:], [float(crop[0]), float(crop[1])])


if __name__ == "__main__":
    unittest.main()
