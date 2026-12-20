import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "assets"))

import numpy

import effect_file


def sheet_with(offset, scale=1.0, flag=1, cell=(64, 32), shift=(0.0, 0.0)):
    return {"frame_cells": [0, 1], "offsets": [offset, (0.0, 0.0)], "cells_per_page": [2], "grid": (2, 1), "cell_size": cell, "shift": shift, "scale": scale, "flag": flag}


def box(left, top, right, bottom):
    return numpy.array((left, top)), numpy.array((right, bottom))


class EffectSheetTest(unittest.TestCase):
    def test_a_sheet_at_full_scale_holds_two_texels_per_ds_pixel(self):
        self.assertEqual(effect_file.placed_rects(sheet_with((260.0, 196.0)), 2, 2), [(2.0, 2.0, 32.0, 16.0), None])

    def test_a_sheet_at_half_scale_holds_four_texels_per_ds_pixel(self):
        self.assertEqual(effect_file.placed_rects(sheet_with((520.0, 392.0), scale=0.5), 2, 2), [(2.0, 2.0, 16.0, 8.0), None])

    def test_a_sheet_larger_than_its_shapes_shrinks_about_the_middle(self):
        rects = [(-32.0, -16.0, 64.0, 32.0), None]
        boxes = [box(-16.0, -8.0, 16.0, 8.0), None]
        self.assertEqual(effect_file.rects_on_their_shapes(sheet_with((1.0, 1.0), flag=0), rects, boxes), [(-16.0, -8.0, 32.0, 16.0), None])
        self.assertEqual(effect_file.rects_on_their_shapes(sheet_with((1.0, 1.0), flag=1), rects, boxes), rects)

    def test_a_sheet_wholly_outside_its_shapes_moves_onto_them(self):
        rects = [(100.0, 0.0, 10.0, 10.0), (102.0, 1.0, 10.0, 10.0)]
        boxes = [box(0.0, 0.0, 10.0, 10.0), box(2.0, 1.0, 12.0, 11.0)]
        self.assertEqual(effect_file.rects_on_their_shapes(sheet_with((1.0, 1.0)), rects, boxes), [(0.0, 0.0, 10.0, 10.0), (2.0, 1.0, 10.0, 10.0)])

    def test_a_sheet_that_touches_its_shapes_stays(self):
        rects = [(5.0, 0.0, 10.0, 10.0)]
        self.assertEqual(effect_file.rects_on_their_shapes(sheet_with((1.0, 1.0)), rects, [box(0.0, 0.0, 10.0, 10.0)]), rects)


if __name__ == "__main__":
    unittest.main()
