import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import ds_set_text
import ds_text
import message_file
import talk_assets
from test_ds_set_text import chars, control, font, windows

CAT, RAY = 60, 131
SYMBOLS = {"iCutin::CAT": CAT, "iCutin::RAY": RAY}
FACE_ROWS = {CAT: ("cat.user", 0, 6), RAY: ("ray.user", 1, 7)}
SOUND = '<TRCK mes_se_play no="SE_SYS_022" />'
DS_SOUND = control(ds_set_text.SOUND_CODE, 22)
MUSIC_BACK = [talk_assets.message_sounds.CUE_MUSIC_VOLUME, 0, 256, 90]


def remaster_steps(pages, entries=None):
    section = {"entries": {"m": [("f", str(index)) for index in range(len(pages))]}, "language_files": {}, "face_rows": FACE_ROWS, "portrait_symbols": SYMBOLS}
    with mock.patch.object(talk_assets, "read_all_pages", return_value={"m": pages}), mock.patch.object(talk_assets, "faces_of", return_value={"m": list(entries or [None] * len(pages))}):
        parsed = talk_assets.parse_all_pages(None, section, None)[0]["m"]
    return [(layout["face"], layout["fade_ticks"], layout["sound"], step["hidden_cues"], step["ending"]) for steps, layouts in parsed for step, layout in zip(steps, layouts)]


def ds_rows(items):
    faces = ds_set_text.Faces({CAT: (1, 0, 6), RAY: (2, 1, 7)})
    return ds_set_text.talk_message_rows(font(), ds_set_text.TalkGlyphs({1: 0, 2: 127, 3: 255}), windows(), "a", {"items": items, "pages": ds_text.pages_of_items(items)}, faces)


def ds_steps(items):
    rows = [row.split() for row in ds_rows(items) if row.startswith("page ")]
    return [(row[1], int(row[7]), int(row[11]), int(row[13]), int(row[5])) for row in rows]


class TalkPortraitTests(unittest.TestCase):
    hidden = talk_assets.BOX_IS_HIDDEN_THROUGHOUT
    paused = talk_assets.ENDING_PAUSE_THEN_NEXT

    def test_a_portrait_before_a_pause_shows_alone_in_both_sets(self):
        text = '<TRCK meswin disp="off"/><TRCK cutin_fadein id="iCutin::CAT" frame="1" /><TRCK mes_pause /><TRCK meswin disp="on"/>word'
        self.assertEqual(remaster_steps([text]), [("cat.user", 1, 0, self.hidden, self.paused), ("cat.user", 0, 0, 0, 0)])
        items = [control(ds_set_text.WINDOW_OFF_CODE), control(talk_assets.POSE_CODE, CAT, 1), control(ds_set_text.PAUSE_CODE), control(ds_set_text.WINDOW_ON_CODE)] + chars(1)
        self.assertEqual([step[1:] for step in ds_steps(items)], [(1, 0, self.hidden, self.paused), (0, 6, 0, 0)])

    def test_a_portrait_after_a_pause_replaces_the_one_on_screen(self):
        text = '<TRCK meswin disp="off" /><TRCK mes_pause /><TRCK cutin id="iCutin::RAY" /><TRCK mes_pause /><TRCK meswin disp="on"/>word'
        steps = remaster_steps(["word", text, "word"], [{"code": talk_assets.FACE_CODE, "value": CAT, "frames": 0}, None, None])
        self.assertEqual([step[0] for step in steps], ["cat.user", "cat.user", "ray.user", "ray.user", "ray.user"])

    def test_a_tagged_page_ignores_the_portrait_its_ds_message_ends_on(self):
        text = '<TRCK mes_pause /><TRCK cutin id="iCutin::RAY" />word'
        steps = remaster_steps(["word", text], [{"code": talk_assets.FACE_CODE, "value": CAT, "frames": 0}, {"code": talk_assets.FACE_CODE, "value": RAY, "frames": 0}])
        self.assertEqual([step[0] for step in steps], ["cat.user", "cat.user", "ray.user"])

    def test_two_portraits_on_one_page_follow_each_other(self):
        text = '<TRCK cutin_fadein id="iCutin::CAT" frame="30" /><TRCK mes_wait_set time="120" /><TRCK cutin id="iCutin::RAY" />word'
        self.assertEqual([(step[0], step[1], step[4]) for step in remaster_steps([text])], [("cat.user", 30, talk_assets.ENDING_BY_ITSELF), ("ray.user", 0, 0)])
        items = [control(talk_assets.POSE_CODE, CAT, 30), control(ds_set_text.WAIT_CODE, 120), control(talk_assets.FACE_CODE, RAY)] + chars(1)
        self.assertEqual([(step[1], step[4]) for step in ds_steps(items)], [(30, talk_assets.ENDING_BY_ITSELF), (0, 0)])

    def test_a_change_of_face_fades_for_fifteen_ticks_with_its_sound(self):
        entry = {"code": talk_assets.POSE_CODE, "value": RAY, "frames": talk_assets.FADE_WITH_A_SOUND}
        self.assertEqual([step[:3] for step in remaster_steps(["word", "word"], [entry, None])], [("ray.user", 15, 7), ("ray.user", 0, 7)])
        self.assertEqual(ds_steps([control(talk_assets.POSE_CODE, RAY, 0xffff)] + chars(1))[0][1:3], (15, 7))

    def test_a_sound_named_next_takes_the_portrait_sound_s_place(self):
        for code, frames in ((talk_assets.POSE_CODE, talk_assets.FADE_WITH_A_SOUND), (talk_assets.FACE_CODE, 0)):
            entry = {"code": code, "value": CAT, "frames": frames}
            self.assertEqual([step[2] for step in remaster_steps([SOUND + "word", "<TRCK mesflash />" + SOUND + "word"], [entry, entry])], [0, 6])
        self.assertEqual([step[2] for step in ds_steps([control(talk_assets.FACE_CODE, CAT), DS_SOUND] + chars(1))], [0])
        self.assertEqual([step[2] for step in ds_steps([control(talk_assets.FACE_CODE, CAT), control(ds_set_text.FLASH_CODE), DS_SOUND] + chars(1))], [6])

    def test_a_portrait_the_tables_do_not_name_stops_the_page(self):
        with self.assertRaises(message_file.UnreadTagError):
            remaster_steps(['<TRCK cutin id="iCutin::NOBODY" />word'])

    def test_a_page_that_only_orders_music_keeps_the_order_and_ends_by_itself(self):
        sections = talk_assets.parse_page('<TRCK mes_bgm_change_vol vol="256" time="90" /><TRCK auto_end/>')
        self.assertEqual([(step["lines"], step["ending"], step["cues"]) for step in sections], [([], talk_assets.ENDING_BY_ITSELF, [[0, 0] + MUSIC_BACK])])
        items = [control(0x28, 256, 90), control(ds_set_text.AUTO_END_CODE)]
        self.assertEqual([row for row in ds_rows(items) if row.startswith("cue ")], ["cue 0 0 6 0 256 90"])
        self.assertEqual([step[4] for step in ds_steps(items)], [talk_assets.ENDING_BY_ITSELF])


if __name__ == "__main__":
    unittest.main()
