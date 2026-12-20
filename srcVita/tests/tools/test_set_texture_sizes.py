import unittest

import convert_assets

BLOCK_SIDE = 4


class SetTextureSizeTests(unittest.TestCase):
    def test_every_picture_the_set_resizes_is_made_of_whole_blocks(self):
        set_description = convert_assets.load_set_description("game")
        rows = [row for section in ("plates", "screen_textures", "composed_textures") for row in set_description.get(section, []) if "width" in row]
        self.assertGreater(len(rows), 0)
        self.assertEqual([row["name"] for row in rows if row["width"] % BLOCK_SIDE or row["height"] % BLOCK_SIDE], [])


if __name__ == "__main__":
    unittest.main()
