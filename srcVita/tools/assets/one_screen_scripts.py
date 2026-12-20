import json
import os
import struct
import sys
import zlib

ASSET_TOOLS_FOLDER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(ASSET_TOOLS_FOLDER))), "tools"))

import lmg_decode

TABLE_PATH = os.path.join(ASSET_TOOLS_FOLDER, "one_screen_scripts.json")
CODE_FILES = ["one_screen_scripts.py", "one_screen_scripts.json"]
SECOND_SCREEN_OPS = (0x08, 0x09, 0xc5, 0xc6, 0xd4)
NULL_WORD = b"\0\0"


class OneScreenScriptError(ValueError):
    pass


def load_table(path=TABLE_PATH):
    with open(path, encoding="utf-8") as source:
        return json.load(source)


def mark_of(op):
    return op.get("mark") if isinstance(op, dict) else None


def words_of_operand(operand, string_offsets, marks):
    if isinstance(operand, str):
        if operand not in string_offsets:
            raise OneScreenScriptError("the script has no string " + operand)
        return [string_offsets[operand]]
    if isinstance(operand, dict):
        target = operand["at"] if "at" in operand else operand["long"]
        value = marks[target] if isinstance(target, str) else target
        return [value & 0xffff, value >> 16 & 0xffff]
    return [operand & 0xffff]


def op_words(op, string_offsets, marks):
    code = int(op[0], 16)
    words = [code] + [word for operand in op[1:] for word in words_of_operand(operand, string_offsets, marks)]
    if len(words) != lmg_decode.LENGTHS.get(code):
        raise OneScreenScriptError("op %s holds %d words" % (op[0], len(words)))
    return words


def mark_offsets(spans, string_offsets):
    names = {mark_of(op): 0 for span in spans for op in span["ops"] if mark_of(op)}
    found = {}
    for span in spans:
        offset = span["from"]
        for op in span["ops"]:
            if mark_of(op):
                found[mark_of(op)] = offset
            else:
                offset = offset + 2 * len(op_words(op, string_offsets, names))
    return found


def rewritten(path, plain, row):
    if zlib.crc32(plain) != row["crc32"]:
        raise OneScreenScriptError("%s is not the script its one-screen version was written for (crc32 %d)" % (path, zlib.crc32(plain)))
    _, strings, _, items, _ = lmg_decode.decode(plain)
    starts = {item[0] for item in items}
    string_offsets = {text: offset for offset, text in strings.items()}
    marks = mark_offsets(row["spans"], string_offsets)
    data = bytearray(plain)
    for span in row["spans"]:
        if span["from"] not in starts or span["until"] not in starts:
            raise OneScreenScriptError("%s has no op at %d or %d" % (path, span["from"], span["until"]))
        words = [word for op in span["ops"] if not mark_of(op) for word in op_words(op, string_offsets, marks)]
        code = struct.pack("<%dH" % len(words), *words)
        room = span["until"] - span["from"]
        if len(code) > room:
            raise OneScreenScriptError("%s needs %d bytes at %d and has %d" % (path, len(code), span["from"], room))
        data[span["from"]:span["until"]] = code + NULL_WORD * ((room - len(code)) // len(NULL_WORD))
    return bytes(data)


def uses_the_second_screen(plain):
    return any(item[1] == "op" and item[2] in SECOND_SCREEN_OPS for item in lmg_decode.decode(plain)[3])


def one_screen_script(path, plain, table=None):
    if not uses_the_second_screen(plain):
        return plain
    row = (load_table() if table is None else table).get(path)
    if row is not None:
        plain = rewritten(path, plain, row)
    if uses_the_second_screen(plain):
        raise OneScreenScriptError(path + " draws on the DS's second screen and has no one-screen version")
    return plain
