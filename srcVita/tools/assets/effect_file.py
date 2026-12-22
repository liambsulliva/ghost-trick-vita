import re
import struct

import numpy as np

TYPE_BITMAP = 0x615284D0
TYPE_SHEET = 0xC657A2FC
TYPE_MATRIX = 0x18841315
TYPE_COLOR = 0xEDFDC600
TYPE_PLACE = 0xE112D823
TYPE_SNAPSHOT = 0x399F1F5E
TYPE_FRAME = 0x96F7D38F
TYPE_SPRITE = 0xDC2F7D89
TYPE_ARG = 0x286B67D9
TYPE_ACTION = 0x8B2A055D
TYPE_DO_ACTION = 0xC54CBD5F
TYPE_RECT = 0x79A8148F
TYPE_FILL = 0xDBC1BFDD
TYPE_SHAPE = 0xEB46A06B
TYPE_STAGE = 0xF2E8CC44
TYPE_ROOT = 0x26F3F3E7
TYPE_PLAIN_ROOT = 0xE4FFB789

USR_RSZ_POSITION_OFFSET = 32
RSZ_INSTANCE_COUNT_OFFSET = 12
RSZ_TABLE_OFFSETS_OFFSET = 24

STAGE_ORIGIN = (128.0, 96.0)
BAKED_TEXELS_PER_DS_PIXEL = 2.0
TICKS_PER_SECOND = 60.0
SHAPE_BOX_SLACK = 1.0
NESTED_SPRITES_MOST = 4
FINISH_LABEL = "finish"
LAST_SHAPE_PIVOT = {"st01_onpu": (16.3, 28.8)}

OP_END = 0x00
OP_PLAY = 0x06
OP_STOP = 0x07
OP_NOT = 0x12
OP_POP = 0x17
OP_GET_VARIABLE = 0x1C
OP_SET_VARIABLE = 0x1D
OP_RANDOM = 0x30
OP_CALL_FUNCTION = 0x3D
OP_LESS = 0x48
OP_EQUALS = 0x49
OP_GREATER = 0x67
OP_CALL_METHOD = 0x52
OP_GOTO_LABEL = 0x8C
OP_PUSH = 0x96
OP_JUMP = 0x99
OP_IF = 0x9D
ARG_KIND_NAME = 4
STATUS_LABEL = re.compile(r"^status(\d+)$")
JUMP_ROLL_AND_SIDE = "roll_and_side"
JUMP_ALWAYS = "always"
JUMP_WHEN_EQUAL = "equal"
JUMP_ONE_TIME_IN = "one_time_in"
OUTCOME_GOTO = "goto"
OUTCOME_STOP = "stop"
NO_JUMP = None
UNRESOLVED = "unresolved"
FALL_THROUGH = -1
A_VALUE_NO_SCRIPT_COMPARES = object()


class EffectFormatError(ValueError):
    pass


class Reader:
    def __init__(self, data, position):
        self.data = data
        self.position = position

    def align(self, size):
        self.position = (self.position + size - 1) & ~(size - 1)

    def i32(self):
        self.align(4)
        value = struct.unpack_from("<i", self.data, self.position)[0]
        self.position += 4
        return value

    def f32(self):
        self.align(4)
        value = struct.unpack_from("<f", self.data, self.position)[0]
        self.position += 4
        return value

    def u16(self):
        self.align(2)
        value = struct.unpack_from("<H", self.data, self.position)[0]
        self.position += 2
        return value

    def s16(self):
        self.align(2)
        value = struct.unpack_from("<h", self.data, self.position)[0]
        self.position += 2
        return value

    def u8(self):
        value = self.data[self.position]
        self.position += 1
        return value

    def string(self):
        count = self.i32()
        if count < 0 or self.position + 2 * count > len(self.data):
            raise EffectFormatError("bad string length at " + hex(self.position))
        text = self.data[self.position:self.position + 2 * count].decode("utf-16-le")
        self.position += 2 * count
        return text.rstrip("\0")

    def i32_list(self):
        count = self.i32()
        if count < 0 or count > 1000000:
            raise EffectFormatError("bad list length at " + hex(self.position))
        return [self.i32() for _ in range(count)]

    def vec4(self):
        self.align(16)
        value = struct.unpack_from("<4f", self.data, self.position)
        self.position += 16
        return value

    def ivec4(self):
        self.align(16)
        value = struct.unpack_from("<4i", self.data, self.position)
        self.position += 16
        return value


def read_bitmap(r):
    return {"type": "bitmap", "ds_format": r.i32(), "width": r.i32(), "height": r.i32()}


def read_sheet(r):
    sheet = {"type": "sheet"}
    sheet["pages"] = [r.string() for _ in range(r.i32())]
    sheet["page_size"] = (r.i32(), r.i32())
    sheet["cell_size"] = (r.i32(), r.i32())
    sheet["cells_per_page"] = r.i32_list()
    grid = r.vec4()
    sheet["grid"] = (int(grid[0]), int(grid[1]))
    sheet["cell_count"] = r.i32()
    r.u8()
    r.u8()
    r.align(4)
    sheet["bitmap_refs"] = r.i32_list()
    sheet["unknown_one"] = r.i32()
    offset_count = r.i32()
    sheet["offsets"] = [r.vec4()[:2] for _ in range(offset_count)]
    sheet["frame_cells"] = r.i32_list()
    sheet["stage"] = (r.i32(), r.i32())
    sheet["flag"] = r.i32()
    sheet["scale"] = r.f32() or 1.0
    sheet["shift"] = r.vec4()[:2]
    sheet["mode"] = r.ivec4()[0]
    sheet["unknown_v2"] = r.vec4()[:2]
    return sheet


def read_matrix(r):
    return {"type": "matrix", "values": tuple(r.f32() for _ in range(6))}


def read_color(r):
    red, green, blue, zero_a, alpha, zero_b = [r.s16() for _ in range(6)]
    return {"type": "color", "rgba": (red / 256.0, green / 256.0, blue / 256.0, alpha / 256.0), "unknown": (zero_a, zero_b)}


def read_place(r):
    tag, has_character, has_matrix, has_color, always_one, depth_word = [r.i32() for _ in range(6)]
    character, frame = r.i32(), r.i32()
    for _ in range(3):
        r.i32()
    r.i32()
    r.i32()
    matrix_ref, color_ref = r.i32(), r.i32()
    r.i32()
    return {"type": "place", "tag": tag, "has_character": has_character, "has_matrix": has_matrix, "has_color": has_color, "depth": (depth_word >> 16) & 0xFFFF, "character": character, "frame": frame, "matrix_ref": matrix_ref, "color_ref": color_ref}


def read_snapshot(r):
    slot, character = r.u16(), r.u16()
    depth, _ = r.s16(), r.s16()
    first = r.i32()
    for _ in range(6):
        r.i32()
    matrix_ref, color_ref = r.i32(), r.i32()
    return {"type": "snapshot", "slot": slot, "character": character, "depth": depth, "first": first, "matrix_ref": matrix_ref, "color_ref": color_ref}


def read_frame(r):
    label = r.string()
    label_id = r.i32()
    return {"type": "frame", "label": label, "label_id": label_id, "places": r.i32_list(), "snapshots": r.i32_list()}


def read_sprite(r):
    fps, frame_count, sprite_id = r.i32(), r.i32(), r.i32()
    frames = r.i32_list()
    r.i32()
    return {"type": "sprite", "fps": fps, "frame_count": frame_count, "sprite_id": sprite_id, "frames": frames, "do_actions": r.i32_list()}


def read_arg(r):
    kind, index, _, _, value = [r.i32() for _ in range(5)]
    return {"type": "arg", "kind": kind, "index": index, "value": value, "text": r.string()}


def read_action(r):
    op, _, push_count, arg_count = [r.i32() for _ in range(4)]
    return {"type": "action", "op": op, "push_count": push_count, "arg_count": arg_count, "args": r.i32_list()}


def read_do_action(r):
    frame = r.i32()
    for _ in range(8):
        r.i32()
    actions = r.i32_list()
    r.i32()
    return {"type": "do_action", "frame": frame, "actions": actions}


def read_rect(r):
    return {"type": "rect", "x_min": r.i32(), "x_max": r.i32(), "y_min": r.i32(), "y_max": r.i32()}


def read_fill(r):
    return {"type": "fill", "bitmap": r.i32(), "matrix_ref": r.i32()}


def read_shape(r):
    shape = {"type": "shape", "id": r.i32(), "rect_ref": r.i32(), "fills": r.i32_list()}
    count = r.i32()
    shape["unknown_u16"] = [r.u16() for _ in range(count)]
    r.align(4)
    shape["last_fill_ref"] = r.i32()
    return shape


def read_stage(r):
    r.i32()
    r.i32()
    stage = {"type": "stage", "size": (r.i32(), r.i32()), "max_depth": r.i32(), "sprites": r.i32_list(), "shapes": r.i32_list()}
    r.i32()
    stage["bitmap_ids"] = r.i32_list()
    stage["names"] = [r.string() for _ in range(r.i32())]
    return stage


def read_root(r):
    return {"type": "root", "unknown": r.i32(), "stage_ref": r.i32()}


RECORD_READERS = {
    TYPE_BITMAP: read_bitmap,
    TYPE_SHEET: read_sheet,
    TYPE_MATRIX: read_matrix,
    TYPE_COLOR: read_color,
    TYPE_PLACE: read_place,
    TYPE_SNAPSHOT: read_snapshot,
    TYPE_FRAME: read_frame,
    TYPE_SPRITE: read_sprite,
    TYPE_ARG: read_arg,
    TYPE_ACTION: read_action,
    TYPE_DO_ACTION: read_do_action,
    TYPE_RECT: read_rect,
    TYPE_FILL: read_fill,
    TYPE_SHAPE: read_shape,
    TYPE_STAGE: read_stage,
    TYPE_ROOT: read_root,
}


def read_records(data):
    if data[:4] != b"USR\0":
        raise EffectFormatError("not a USR file")
    rsz_offset = struct.unpack_from("<Q", data, USR_RSZ_POSITION_OFFSET)[0]
    if data[rsz_offset:rsz_offset + 4] != b"RSZ\0":
        raise EffectFormatError("no RSZ block")
    instance_count = struct.unpack_from("<I", data, rsz_offset + RSZ_INSTANCE_COUNT_OFFSET)[0]
    instance_offset, data_offset = struct.unpack_from("<QQ", data, rsz_offset + RSZ_TABLE_OFFSETS_OFFSET)
    type_ids = [struct.unpack_from("<I", data, rsz_offset + instance_offset + 8 * index)[0] for index in range(instance_count)]
    if TYPE_PLAIN_ROOT in type_ids:
        raise EffectFormatError("plain texture file, not a movie (23_smoke_a2, timeloop)")
    reader = Reader(data, rsz_offset + data_offset)
    records = [None]
    for type_id in type_ids[1:]:
        read_one = RECORD_READERS.get(type_id)
        if read_one is None:
            raise EffectFormatError("unknown record type " + hex(type_id))
        records.append(read_one(reader))
    if reader.position != len(data):
        raise EffectFormatError(str(len(data) - reader.position) + " unread bytes")
    return records


def first_of(records, type_name):
    for record in records[1:]:
        if record["type"] == type_name:
            return record
    raise EffectFormatError("no " + type_name + " record")


def run_script(records, do_action):
    """Small stack machine: enough to name the calls a frame script makes."""
    stack = []
    calls = []
    previous_text = ""
    for action_ref in do_action["actions"]:
        action = records[action_ref]
        op = action["op"]
        if op == OP_PUSH:
            for arg_ref in action["args"]:
                arg = records[arg_ref]
                if arg["kind"] == 4:
                    stack.append(arg["text"])
                    previous_text = arg["text"]
                elif arg["text"] and arg["text"] != previous_text:
                    stack.append(arg["text"])
                    previous_text = arg["text"]
                else:
                    stack.append(arg["value"])
        elif op == OP_GET_VARIABLE:
            name = stack.pop() if stack else None
            stack.append(("variable", name))
        elif op == OP_CALL_FUNCTION:
            name = stack.pop() if stack else None
            count = stack.pop() if stack else 0
            count = count if isinstance(count, int) else 0
            args = [stack.pop() for _ in range(min(count, len(stack)))]
            calls.append({"name": name, "args": args})
            stack.append(None)
        elif op == OP_CALL_METHOD:
            name = stack.pop() if stack else None
            target = stack.pop() if stack else None
            count = stack.pop() if stack else 0
            count = count if isinstance(count, int) else 0
            args = [stack.pop() for _ in range(min(count, len(stack)))]
            target_name = target[1] if isinstance(target, tuple) else target
            calls.append({"name": name, "target": target_name, "args": args})
            stack.append(None)
        elif op == OP_POP:
            if stack:
                stack.pop()
        elif op == OP_GOTO_LABEL:
            for arg_ref in action["args"]:
                calls.append({"name": "gotoLabel", "args": [records[arg_ref]["text"]]})
        elif op == OP_PLAY:
            calls.append({"name": "play", "args": []})
        elif op == OP_STOP:
            calls.append({"name": "stop", "args": []})
        elif op != OP_END:
            calls.append({"name": "op_" + hex(op), "args": []})
    return calls


def skip_count_of(records, action):
    return records[action["args"][0]]["value"] if action["args"] else 0


BRANCH_OPS = {OP_IF, OP_JUMP}
OPS_A_BRANCHING_SCRIPT_MAY_USE = {OP_END, OP_PLAY, OP_STOP, OP_NOT, OP_POP, OP_GET_VARIABLE, OP_SET_VARIABLE, OP_RANDOM, OP_EQUALS, OP_GOTO_LABEL, OP_PUSH, OP_JUMP, OP_IF}


class OutsideVariable:

    def __init__(self, name):
        self.name = name


class RandomRoll:
    def __init__(self, sides):
        self.sides = sides


class ScriptFacts:
    def __init__(self):
        self.numbers = set()
        self.compared_variables = set()
        self.compared_roll_sides = set()


def values_are_equal(first, second, outside_value, roll_value, facts):
    for value, other in ((first, second), (second, first)):
        if isinstance(value, OutsideVariable):
            facts.compared_variables.add(value.name)
            return outside_value == other
        if isinstance(value, RandomRoll):
            facts.compared_roll_sides.add(value.sides)
            return roll_value == other
    return first == second


def frame_script_outcome(records, do_action, outside_value, roll_value, facts, variables=None):
    actions = do_action["actions"]
    stack = []
    set_here = {} if variables is None else variables
    is_stopped = False
    previous_text = ""
    index = 0

    def pop():
        return stack.pop() if stack else None

    while index < len(actions):
        action = records[actions[index]]
        index += 1
        op = action["op"]
        if op == OP_PUSH:
            for arg_ref in action["args"]:
                arg = records[arg_ref]
                if arg["kind"] == ARG_KIND_NAME or (arg["text"] and arg["text"] != previous_text):
                    stack.append(arg["text"])
                    previous_text = arg["text"]
                else:
                    stack.append(arg["value"])
                    facts.numbers.add(arg["value"])
        elif op == OP_GET_VARIABLE:
            name = pop()
            stack.append(set_here[name] if name in set_here else OutsideVariable(name))
        elif op == OP_SET_VARIABLE:
            value = pop()
            set_here[pop()] = value
        elif op == OP_RANDOM:
            sides = pop()
            if variables is None:
                stack.append(RandomRoll(sides))
            else:
                facts.compared_roll_sides.add(sides)
                stack.append(roll_value)
        elif variables is not None and op in (OP_LESS, OP_GREATER):
            second, first = pop(), pop()
            if not isinstance(first, int) or not isinstance(second, int):
                return UNRESOLVED
            stack.append(first < second if op == OP_LESS else first > second)
        elif variables is not None and op == OP_CALL_METHOD:
            method, target, count, label = pop(), pop(), pop(), pop()
            if method != "gotoAndPlay" or count != 1 or not isinstance(target, OutsideVariable):
                return UNRESOLVED
            return OUTCOME_GOTO, label, target.name
        elif op == OP_EQUALS:
            second = pop()
            stack.append(values_are_equal(pop(), second, outside_value, roll_value, facts))
        elif op == OP_NOT:
            stack.append(not pop())
        elif op == OP_IF:
            if pop():
                index += skip_count_of(records, action)
        elif op == OP_JUMP:
            index += skip_count_of(records, action)
        elif op == OP_GOTO_LABEL:
            if action["args"]:
                return (OUTCOME_GOTO, records[action["args"][0]]["text"])
        elif op == OP_STOP:
            is_stopped = True
        elif op == OP_PLAY:
            is_stopped = False
        elif op == OP_POP:
            pop()
    return (OUTCOME_STOP, None) if is_stopped else NO_JUMP


def rolled_paths(scripts):
    actions = [(records, records[ref]) for _, records, script in scripts for ref in script["actions"]]
    ops = [action["op"] for _, action in actions]
    if ops.count(OP_RANDOM) != 1 or OP_CALL_METHOD not in ops or set(ops) - OPS_A_BRANCHING_SCRIPT_MAY_USE - {OP_CALL_METHOD, OP_LESS, OP_GREATER}:
        return []
    if any(skip_count_of(records, action) < 0 for records, action in actions if action["op"] in BRANCH_OPS):
        return []
    facts = ScriptFacts()

    def path(roll, side):
        variables = {"flipH": side}
        calls = {}
        for frame, records, script in scripts:
            outcome = frame_script_outcome(records, script, A_VALUE_NO_SCRIPT_COMPARES, roll, facts, variables)
            if outcome is not None:
                if outcome == UNRESOLVED or len(outcome) != 3:
                    return None
                calls[frame] = outcome
        return calls

    first = path(0, 0)
    if first is None or len(facts.compared_roll_sides) != 1:
        return []
    sides = next(iter(facts.compared_roll_sides))
    if not isinstance(sides, int) or not 1 <= sides <= 32:
        return []
    paths = [path(roll, side) for roll in range(sides) for side in (0, 1)]
    return paths if None not in paths else []


def frame_script_rows(records, do_action):
    ops = set(records[ref]["op"] for ref in do_action["actions"])
    if ops & BRANCH_OPS and ops - OPS_A_BRANCHING_SCRIPT_MAY_USE:
        paths = rolled_paths([(0, records, do_action)])
        if not paths or not all(0 in path and path[0][2] == "this" for path in paths):
            return UNRESOLVED
        return [(JUMP_ROLL_AND_SIDE, index, path[0][:2]) for index, path in enumerate(paths)]
    facts = ScriptFacts()
    otherwise = frame_script_outcome(records, do_action, A_VALUE_NO_SCRIPT_COMPARES, A_VALUE_NO_SCRIPT_COMPARES, facts)
    if len(facts.compared_variables) > 1 or len(facts.compared_roll_sides) > 1 or (facts.compared_variables and facts.compared_roll_sides):
        return UNRESOLVED
    rows = []
    for number in sorted(facts.numbers):
        if facts.compared_variables:
            outcome = frame_script_outcome(records, do_action, number, A_VALUE_NO_SCRIPT_COMPARES, facts)
            if outcome != otherwise:
                rows.append((JUMP_WHEN_EQUAL, number, outcome))
        if facts.compared_roll_sides:
            outcome = frame_script_outcome(records, do_action, A_VALUE_NO_SCRIPT_COMPARES, number, facts)
            if outcome != otherwise:
                rows.append((JUMP_ONE_TIME_IN, next(iter(facts.compared_roll_sides)), outcome))
    if len([row for row in rows if row[0] == JUMP_ONE_TIME_IN]) > 1:
        return UNRESOLVED
    if otherwise is not NO_JUMP:
        rows.append((JUMP_ALWAYS, 0, otherwise))
    return rows


def resolve_character(records, character, sprites_by_id, shapes_by_id):
    if character in sprites_by_id:
        return "sprite"
    if character in shapes_by_id:
        return "shape"
    return "bitmap_or_unknown"


def read_timeline(user_bytes):
    return timeline_of_records(read_records(user_bytes))


def timeline_of_records(records):
    stage = first_of(records, "stage")
    sprites = []
    sprites_by_id = {}
    for record in records[1:]:
        if record["type"] == "sprite":
            sprites.append(record)
            sprites_by_id[record["sprite_id"]] = record
    shapes_by_id = {records[ref]["id"]: records[ref] for ref in stage["shapes"]}
    out_sprites = []
    for sprite in sprites:
        frames = []
        for frame_ref in sprite["frames"]:
            frame = records[frame_ref]
            items = []
            for snapshot_ref in frame["snapshots"]:
                snapshot = records[snapshot_ref]
                items.append({
                    "slot": snapshot["slot"],
                    "character": snapshot["character"],
                    "character_kind": resolve_character(records, snapshot["character"], sprites_by_id, shapes_by_id),
                    "depth": snapshot["depth"],
                    "matrix": records[snapshot["matrix_ref"]]["values"],
                    "rgba": records[snapshot["color_ref"]]["rgba"],
                })
            frames.append({"label": frame["label"], "items": items})
        scripts = [{"frame": records[ref]["frame"], "calls": run_script(records, records[ref]), "rows": frame_script_rows(records, records[ref])} for ref in sprite["do_actions"]]
        out_sprites.append({"sprite_id": sprite["sprite_id"], "fps": sprite["fps"], "frames": frames, "scripts": scripts})
    out_shapes = {}
    for shape_id, shape in shapes_by_id.items():
        rect = records[shape["rect_ref"]]
        fills = [{"bitmap": records[ref]["bitmap"], "matrix": records[records[ref]["matrix_ref"]]["values"]} for ref in shape["fills"]]
        out_shapes[shape_id] = {"rect": (rect["x_min"], rect["x_max"], rect["y_min"], rect["y_max"]), "fills": fills}
    bitmaps = [record for record in records[1:] if record["type"] == "bitmap"]
    return {"stage": stage["size"], "max_depth": stage["max_depth"], "names": stage["names"], "sprites": out_sprites, "shapes": out_shapes, "bitmaps": bitmaps}


def ticks_per_baked_frame(fps, movie_frames, baked_frames):
    ticks_per_movie_frame = TICKS_PER_SECOND / fps
    if movie_frames <= 0 or baked_frames <= movie_frames:
        return ticks_per_movie_frame
    per_entry = ticks_per_movie_frame * movie_frames / baked_frames
    return max(1.0, per_entry)


def stem_from_page(page_name):
    file_name = page_name.replace("\\", "/").split("/")[-1]
    if file_name.lower().startswith("23_"):
        file_name = file_name[3:]
    lowered = file_name.lower()
    for suffix in ("_iml4.tex", ".tex"):
        if lowered.endswith(suffix):
            lowered = lowered[:-len(suffix)]
    pieces = lowered.rsplit("_", 1)
    if len(pieces) == 2 and pieces[1].isdigit():
        return pieces[0]
    return lowered


def pack_path_of_page(page_name):
    return "natives/android/" + page_name.lower() + ".691230823"


def source_of_cell(sheet, cell):
    remaining = cell
    for page, count in enumerate(sheet["cells_per_page"]):
        if remaining < count:
            columns = sheet["grid"][0]
            cell_width, cell_height = sheet["cell_size"]
            return page, (remaining % columns * cell_width, remaining // columns * cell_height, cell_width, cell_height)
        remaining -= count
    raise EffectFormatError("cell " + str(cell) + " is on no page")


def corners_of_rect(x, y, width, height):
    return ((x, y), (x + width, y), (x + width, y + height), (x, y + height))


def last_shape_points(timeline, main_sprite, pivot):
    points = []
    for frame in main_sprite["frames"]:
        point = None
        for item in frame["items"]:
            if item["character_kind"] == "shape":
                scale_x, scale_y, skew_a, skew_b, move_x, move_y = item["matrix"]
                matrix = np.array([[scale_x, skew_b, move_x], [skew_a, scale_y, move_y]])
                point = matrix @ np.array([pivot[0], pivot[1], 1.0])
        points.append(point)
    return points


def movie_jumps(scripts, labels, baked_per_movie_frame, baked_frames):
    rows = []
    for script in scripts:
        if script["rows"] is UNRESOLVED:
            continue
        last_baked_frame = int(round((script["frame"] + 1) * baked_per_movie_frame)) - 1
        if last_baked_frame < 0:
            continue
        for condition, value, outcome in script["rows"]:
            if outcome is NO_JUMP:
                target = FALL_THROUGH
            elif outcome[0] == OUTCOME_STOP:
                target = last_baked_frame
            elif outcome[1] in labels:
                target = labels[outcome[1]]
            else:
                continue
            rows.append({"frame": last_baked_frame, "condition": condition, "value": value, "target": target})
    if all(row["condition"] == JUMP_ALWAYS for row in rows):
        if len(rows) == 0:
            return []
        if len(rows) == 1 and (rows[0]["target"] != rows[0]["frame"] or rows[0]["frame"] >= baked_frames - 1):
            return []
    return rows


def jumps_only_reach_the_last_frame(jumps, last_frame_start):
    """A movie that sends every branch to its last frame has ended there."""
    targets = [row["target"] for row in jumps if row["target"] != FALL_THROUGH and row["condition"] != JUMP_ROLL_AND_SIDE]
    return bool(targets) and all(target >= last_frame_start for target in targets)


def loop_jump_rows(playback, baked_frames):
    loops_inside = playback["after_last"] == "loop" and playback["loop_start"] is not None and playback["loop_start"] < playback["frame_count"] < baked_frames
    if playback["jumps"] or not loops_inside:
        return playback["jumps"]
    return [{"frame": playback["frame_count"] - 1, "condition": JUMP_ALWAYS, "value": 0, "target": playback["loop_start"]}]


def finish_span(main, labels, baked_per_movie_frame, baked_frames):
    if FINISH_LABEL not in labels:
        return None
    first = labels[FINISH_LABEL]
    last = baked_frames - 1
    for script in main["scripts"]:
        baked_last_of_frame = int(round((script["frame"] + 1) * baked_per_movie_frame)) - 1
        if baked_last_of_frame >= first and any(call["name"] in ("stop", "removeMovieClip") for call in script["calls"]):
            last = min(last, baked_last_of_frame)
    return (first, last) if first <= last else None


def playback_of(timeline, main, baked_frames):
    movie_frames = len(main["frames"])
    baked_per_movie_frame = baked_frames / float(movie_frames) if movie_frames else 1.0
    labels = {}
    for index, frame in enumerate(main["frames"]):
        if frame["label"]:
            labels[frame["label"]] = int(round(index * baked_per_movie_frame))

    statuses = {}
    for label, frame in labels.items():
        found = STATUS_LABEL.match(label)
        if found:
            statuses[int(found.group(1))] = frame
    jumps = movie_jumps(main["scripts"], labels, baked_per_movie_frame, baked_frames)

    vertices = {}
    sounds = []
    loop_start = None
    loop_jump_frame = None
    removes_itself_at = None
    stops_at = None
    for sprite in timeline["sprites"]:
        for script in sprite["scripts"]:
            baked_index = int(round(script["frame"] * baked_per_movie_frame))
            baked_last_of_frame = int(round((script["frame"] + 1) * baked_per_movie_frame)) - 1
            for call in script["calls"]:
                name = call["name"]
                if name == "setVertex" and len(call["args"]) == 3:
                    vertices[int(call["args"][0])] = (float(call["args"][1]), float(call["args"][2]))
                elif name == "fscommand2" and call["args"] and call["args"][0] == "sound":
                    sounds.append({"frame": baked_index, "name": call["args"][1]})
                elif name in ("gotoAndPlay", "gotoLabel") and sprite["sprite_id"] == 0 and call["args"]:
                    target = call["args"][0]
                    if target in labels:
                        loop_start = labels[target]
                        loop_jump_frame = baked_last_of_frame
                elif name == "removeMovieClip":
                    removes_itself_at = baked_last_of_frame
                elif name == "stop" and removes_itself_at is None:
                    stops_at = baked_last_of_frame

    quad_vertices = None
    if len(vertices) == 4:
        quad_vertices = (vertices[0], vertices[3], vertices[2], vertices[1])

    if loop_start is not None:
        after_last = "loop"
    elif removes_itself_at is not None:
        after_last = "end"
    elif stops_at is not None or movie_frames == 1:
        after_last = "hold"
    else:
        after_last = "end"

    frame_count = baked_frames
    if jumps:
        after_last = "end" if removes_itself_at is not None or jumps_only_reach_the_last_frame(jumps, int(round((movie_frames - 1) * baked_per_movie_frame))) else "loop"
        loop_start = 0
    elif loop_jump_frame is not None:
        frame_count = min(frame_count, loop_jump_frame + 1)
    if removes_itself_at is not None:
        frame_count = min(frame_count, removes_itself_at + 1)

    return {"labels": labels, "statuses": statuses, "jumps": jumps, "sounds": sounds, "vertices": quad_vertices, "loop_start": loop_start, "after_last": after_last, "frame_count": frame_count, "finish": finish_span(main, labels, baked_per_movie_frame, baked_frames)}


def frames_the_movie_reaches(main, sheet_frames):
    finish = next((index for index, frame in enumerate(main["frames"]) if frame["label"] == FINISH_LABEL), None)
    return len(main["frames"]) if finish is not None and finish >= sheet_frames else sheet_frames


def cells_the_movie_plays(sheet, movie_frames):
    """Some sheets run on past their timeline with blank cells or part of one more step, which the movie never shows."""
    cells = sheet["frame_cells"]
    drawn = len(cells)
    if movie_frames <= 0 or drawn % movie_frames == 0:
        return cells
    if any(x != 0.0 or y != 0.0 for x, y in sheet["offsets"]):
        while drawn and tuple(sheet["offsets"][cells[drawn - 1]]) == (0.0, 0.0):
            drawn -= 1
    cells_per_movie_frame, left_over = divmod(drawn, movie_frames)
    if cells_per_movie_frame == 0 or left_over > cells_per_movie_frame:
        return cells
    return cells[:cells_per_movie_frame * movie_frames]


def alpha_of_movie_frame(main, index):
    return max((item["rgba"][3] for item in main["frames"][index]["items"]), default=0.0)


def placed_shape_points(timeline, sprite, matrix, depth=0):
    sprites = {each["sprite_id"]: each for each in timeline["sprites"]}
    points = []
    for frame in sprite["frames"]:
        for item in frame["items"]:
            scale_x, scale_y, skew_a, skew_b, move_x, move_y = item["matrix"]
            placed = matrix @ np.array([[scale_x, skew_b, move_x], [skew_a, scale_y, move_y], [0.0, 0.0, 1.0]])
            if item["character_kind"] == "shape":
                x_min, x_max, y_min, y_max = timeline["shapes"][item["character"]]["rect"]
                points.extend(placed[:2] @ np.array([x, y, 1.0]) for x, y in corners_of_rect(x_min, y_min, x_max - x_min, y_max - y_min))
            elif item["character_kind"] == "sprite" and depth < NESTED_SPRITES_MOST:
                points.extend(placed_shape_points(timeline, sprites[item["character"]], placed, depth + 1))
    return points


def rect_on_placed_shapes(timeline, main, cell_size):
    """A sheet without offsets fills the box of the shapes its timeline places."""
    at_two = [side / BAKED_TEXELS_PER_DS_PIXEL for side in cell_size]
    if at_two == [2 * STAGE_ORIGIN[0], 2 * STAGE_ORIGIN[1]]:
        return -STAGE_ORIGIN[0], -STAGE_ORIGIN[1], at_two[0], at_two[1]
    points = np.array(placed_shape_points(timeline, main, np.eye(3)))
    if len(points) == 0:
        raise EffectFormatError("a sheet without offsets whose timeline places no shape")
    low, high = points.min(axis=0), points.max(axis=0)
    fits = all(side <= room + SHAPE_BOX_SLACK for side, room in zip(at_two, high - low))
    width, height = at_two if fits else [side / 2.0 for side in at_two]
    center = (low + high) / 2.0
    return float(center[0] - width / 2.0 - STAGE_ORIGIN[0]), float(center[1] - height / 2.0 - STAGE_ORIGIN[1]), width, height


def placed_rects(sheet, sheet_frames, baked_frames):
    shift_x, shift_y = sheet["shift"]
    texels = BAKED_TEXELS_PER_DS_PIXEL / sheet["scale"]
    rects = []
    for index in range(baked_frames):
        cell = sheet["frame_cells"][min(index, sheet_frames - 1)]
        offset_x, offset_y = sheet["offsets"][cell]
        _, source = source_of_cell(sheet, cell)
        is_blank = offset_x == 0.0 and offset_y == 0.0
        rects.append(None if is_blank else ((offset_x + shift_x) / texels - STAGE_ORIGIN[0], (offset_y + shift_y) / texels - STAGE_ORIGIN[1], source[2] / texels, source[3] / texels))
    return rects


def shape_boxes(timeline, main, baked_frames, baked_per_movie_frame):
    boxes = []
    for frame in main["frames"]:
        points = np.array(placed_shape_points(timeline, {"frames": [frame]}, np.eye(3)))
        boxes.append(None if len(points) == 0 else (points.min(axis=0) - STAGE_ORIGIN, points.max(axis=0) - STAGE_ORIGIN))
    return [boxes[min(int(index / baked_per_movie_frame), len(boxes) - 1)] for index in range(baked_frames)]


def moved(rects, move_x, move_y):
    return [None if rect is None else (float(rect[0] + move_x), float(rect[1] + move_y), rect[2], rect[3]) for rect in rects]


def share_on_box(rect, box):
    sides = [min(near + side, high) - max(near, low) for near, side, low, high in zip(rect[:2], rect[2:], *box)]
    return max(0.0, sides[0]) * max(0.0, sides[1]) / (rect[2] * rect[3])


def middle_of_box(box):
    return (box[0] + box[1]) / 2.0


def shift_takes_sheet_off_its_shapes(sheet, pairs, shift):
    if sheet["shift"] == (0.0, 0.0):
        return False
    as_shifted = sum(share_on_box(rect, box) for rect, box in pairs)
    without_shift = sum(share_on_box(rect, box) for rect, box in zip(moved([rect for rect, _ in pairs], -shift[0], -shift[1]), [box for _, box in pairs]))
    return without_shift > 2.0 * as_shifted


def rects_on_their_shapes(sheet, rects, boxes):
    """Two sheets hold twice the size without saying so, one counts its shift from the middle of its shapes, and three lie wholly outside the shapes their timeline places."""
    pairs = [(rect, box) for rect, box in zip(rects, boxes) if rect is not None and box is not None]
    if not pairs:
        return rects
    if sheet["flag"] == 0 and sheet["scale"] == 1.0 and any(side > room + SHAPE_BOX_SLACK for rect, (low, high) in pairs for side, room in zip(rect[2:], high - low)):
        return [None if rect is None else tuple(value / 2.0 for value in rect) for rect in rects]
    shift = [value * sheet["scale"] / BAKED_TEXELS_PER_DS_PIXEL for value in sheet["shift"]]
    if shift_takes_sheet_off_its_shapes(sheet, pairs, shift):
        return moved(rects, *np.median(np.array([middle_of_box(box) for _, box in pairs]), axis=0))
    outside = [box[0] - rect[:2] for rect, box in pairs if share_on_box(rect, box) == 0.0]
    if 2 * len(outside) <= len(pairs):
        return rects
    return moved(rects, *np.max(np.array(outside), axis=0))


def read_effect(user_bytes):
    records = read_records(user_bytes)
    sheet = first_of(records, "sheet")
    timeline = read_timeline(user_bytes)
    main = next(sprite for sprite in timeline["sprites"] if sprite["sprite_id"] == 0)
    movie_frames = len(main["frames"])
    sheet["frame_cells"] = cells_the_movie_plays(sheet, movie_frames)
    sheet_frames = len(sheet["frame_cells"])
    baked_frames = frames_the_movie_reaches(main, sheet_frames)
    ticks = ticks_per_baked_frame(main["fps"], movie_frames, baked_frames)
    has_offsets = any(x != 0.0 or y != 0.0 for x, y in sheet["offsets"])
    baked_per_movie_frame = baked_frames / float(movie_frames) if movie_frames else 1.0

    playback = playback_of(timeline, main, baked_frames)
    quad_vertices = playback["vertices"]

    stem = stem_from_page(sheet["pages"][0])
    pivot = LAST_SHAPE_PIVOT.get(stem)
    pivot_points = last_shape_points(timeline, main, pivot) if pivot else None
    pivot_start = next((p for p in pivot_points if p is not None), None) if pivot else None

    if has_offsets:
        rects = rects_on_their_shapes(sheet, placed_rects(sheet, sheet_frames, baked_frames), shape_boxes(timeline, main, baked_frames, baked_per_movie_frame))
    frames = []
    for index in range(baked_frames):
        cell = sheet["frame_cells"][min(index, sheet_frames - 1)]
        alpha = 1.0
        if index >= sheet_frames:
            alpha = alpha_of_movie_frame(main, index) / (alpha_of_movie_frame(main, sheet_frames - 1) or 1.0)
        page, source = source_of_cell(sheet, cell)
        rect = rects[index] if has_offsets else rect_on_placed_shapes(timeline, main, source[2:])
        quads = []
        if rect is not None:
            left, top, width, height = rect
            if pivot_points is not None:
                movie_index = min(int(index / baked_per_movie_frame), movie_frames - 1)
                point = pivot_points[movie_index]
                if point is not None:
                    left += float(point[0] - pivot_start[0])
                    top += float(point[1] - pivot_start[1])
            if quad_vertices is not None:
                corners = quad_vertices
                matrix = None
            else:
                corners = corners_of_rect(left, top, width, height)
                matrix = (width / source[2], 0.0, 0.0, height / source[3], left, top)
            quads.append({"page": page, "source": source, "corners": corners, "matrix": matrix, "rgba": (1.0, 1.0, 1.0, alpha), "blend": "alpha"})
        frames.append({"index": index, "cell": cell, "quads": quads})

    return {
        "name": stem,
        "pages": sheet["pages"],
        "page_paths": [pack_path_of_page(page) for page in sheet["pages"]],
        "page_size": sheet["page_size"],
        "cell_size": sheet["cell_size"],
        "grid": sheet["grid"],
        "cells_per_page": sheet["cells_per_page"],
        "stage": sheet["stage"],
        "origin_in_stage": STAGE_ORIGIN,
        "shift": sheet["shift"],
        "mode": sheet["mode"],
        "movie_fps": main["fps"],
        "movie_frames": movie_frames,
        "frame_count": playback["frame_count"],
        "ticks_per_frame": ticks,
        "frame_rate": TICKS_PER_SECOND / ticks,
        "loop_start": playback["loop_start"],
        "after_last": playback["after_last"],
        "labels": playback["labels"],
        "statuses": playback["statuses"],
        "finish": playback["finish"],
        "jumps": loop_jump_rows(playback, baked_frames),
        "sounds": playback["sounds"],
        "vertices": quad_vertices,
        "last_shape_pivot": pivot,
        "frames": frames,
    }
