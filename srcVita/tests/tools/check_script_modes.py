import glob
import os
import re
import sys

REPO = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")
sys.path.insert(0, os.path.join(REPO, "tools"))
import lmg_decode

import check_unrouted_ops

SEND_OP = 0x1D
BEAM_CREATE_OP = 0xBB
BEAM_PLACES = (0, 1)
BEAM_PLACE_OPERAND = 15
BEAM_RAMP_OP = 0xBC
LIGHT_RAMP_OP = 0xBF
MODE_OPERAND = 7
MOTION_WORDS_ALWAYS_HANDLED = (0xFFFE, 0xFFFF)
#* root cause 573 gives the native code behind each reason, and a command that is neither here nor in the engine is a new gap
EXCEPTIONS_NOT_PORTED = {
    "AnimFixed": "sets bit 28 of game+0xc, which no native code reads",
    "CloseSubScreen": "closes the DS bottom screen's panel, whose hourglass PC keeps up",
    "EnforceExchange": "waits behind the event move4, which no script sends",
    "KillPlayerHere": "is not in native's table, so native ignores it too",
    "OpenSubScreen": "opens the DS bottom screen's panel",
    "ShutterFadeIn": "fades the DS bottom screen to its shutter",
}

#* root cause 602 gives the native code behind each reason
ARGUMENTS_NOT_PORTED = {
    ("Button", "Talk:On"): "registers the Talk prompt, which the port leaves out",
    ("Button", "TalkCancel:On"): "registers the Talk prompt's Cancel half, which the port leaves out",
    ("CustomSoulVision", "CloseStatus"): "closes the DS bottom screen's status panel",
    ("CustomSoulVision", "OpenStatus"): "opens the DS bottom screen's status panel",
    ("System", "ResetEndingMode"): "gives the DS bottom screen back to the status panel after the credits",
}

#* the engine takes these through the branch its other names leave
ARGUMENTS_WITHOUT_A_NAME = {("EventFrame", "Off"), ("FreeCamera", "TutorialEnd"), ("Message", "Forward"), ("SoulVision", "On")}


def source(name):
    return open(os.path.join(REPO, "srcVita/src/app", name)).read()


def body_of(code, name):
    start = re.search(r"^(?:static )?void %s\([^;]*?\)\n\{" % name, code, re.M)
    return code[start.start():code.index("\n}\n", start.start())]


def arguments_by_verb(table):
    code = source("script_soul.c") + source("script_exchange.c")
    return {verb: set(re.findall(r'strcmp\(arg, "([^"]+)"\)', body_of(code, function))) for verb, function in re.findall(r'\{ "(\w+)", (\w+) \}', table)}


def engine_modes():
    soul = source("script_soul.c")
    view = source("script_ops_view.c")
    motion = source("script_motion.c")
    table = soul[soul.index("gameapp_commands[] = {"):]
    eyecatch = soul[soul.index("static void start_eye_catch("):]
    exceptions = soul[soul.index("static int set_flames("):soul.index("static void return_from_soul_view(")]
    lengths = motion[motion.index("static unsigned int table_word_length("):]
    return {
        "gameapp": set(re.findall(r'\{ "(\w+)",', table[:table.index("};")])),
        "arguments": arguments_by_verb(table[:table.index("};")]),
        "ops": check_unrouted_ops.routed_ops(),
        "eyecatch": set(re.findall(r'strcmp\(kind, "(\w+)"\)', eyecatch[:eyecatch.index("eyecatch_kind_not_ported")])),
        "exception": set(re.findall(r'(?:\{ |strcmp\(arg, )"([\w:]+)"', exceptions)),
        "beam": set(int(value) for value in re.findall(r"#define BEAM_MODE_\w+ (\d+)", view)),
        "light": set(int(value) for value in re.findall(r"#define IRIS_MODE_\w+ (\d+)", view)),
        "motion": set(int(value, 16) for value in re.findall(r"case 0x(fff[0-9a-f])u:", lengths[:lengths.index("default:")])) | set(MOTION_WORDS_ALWAYS_HANDLED),
    }


def modes_the_engine_lacks(script_name, strings, items, engine):
    lacking = []
    for item in items:
        if item[1] == "motion":
            for record in item[2]:
                if isinstance(record[1], int) and (record[1] & 0xFFFF) not in engine["motion"]:
                    lacking.append((script_name, "motion word", hex(record[1] & 0xFFFF)))
            continue
        if item[1] != "op":
            continue
        opcode = item[2]
        operands = item[3]
        if opcode not in engine["ops"]:
            lacking.append((script_name, "op", hex(opcode)))
        if opcode == SEND_OP and len(operands) >= 3 and strings.get(operands[0]) == "GameApp":
            verb = strings.get(operands[1])
            if verb not in engine["gameapp"]:
                lacking.append((script_name, "GameApp", verb))
            elif verb == "EyeCatch" and strings.get(operands[2]) not in engine["eyecatch"]:
                lacking.append((script_name, "EyeCatch", strings.get(operands[2])))
            elif verb == "Exception" and strings.get(operands[2]) not in engine["exception"] | set(EXCEPTIONS_NOT_PORTED):
                lacking.append((script_name, "Exception", strings.get(operands[2])))
            elif verb not in ("EyeCatch", "Exception") and strings.get(operands[2]) not in engine["arguments"][verb] and (verb, strings.get(operands[2])) not in ARGUMENTS_WITHOUT_A_NAME | set(ARGUMENTS_NOT_PORTED):
                lacking.append((script_name, verb, strings.get(operands[2])))
        elif opcode == BEAM_CREATE_OP and operands[BEAM_PLACE_OPERAND] not in BEAM_PLACES:
            lacking.append((script_name, "beam place", str(operands[BEAM_PLACE_OPERAND])))
        elif opcode in (BEAM_RAMP_OP, LIGHT_RAMP_OP) and len(operands) > MODE_OPERAND + 1:
            mode = operands[MODE_OPERAND] | (operands[MODE_OPERAND + 1] << 16)
            kind = "beam" if opcode == BEAM_RAMP_OP else "light"
            if mode not in engine[kind]:
                lacking.append((script_name, kind + " mode", str(mode)))
    return lacking


def scan(folder, engine):
    lacking = []
    for path in sorted(glob.glob(os.path.join(folder, "*.lmg"))):
        decoded = lmg_decode.decode(open(path, "rb").read())
        lacking.extend(modes_the_engine_lacks(os.path.basename(path)[:-4], decoded[1], decoded[3], engine))
        for problem in decoded[4]:
            if "motion" in str(problem):
                lacking.append((os.path.basename(path)[:-4], "motion word", str(problem)))
    return lacking


if __name__ == "__main__":
    folders = sys.argv[1:] or [os.path.join(REPO, "extracted/vita_assets", name, "scripts") for name in ("game", "game_ds")]
    engine = engine_modes()
    found = []
    for folder in folders:
        found.extend(scan(folder, engine))
    for script_name, kind, value in sorted(set(found)):
        print("not handled: %s %s in %s" % (kind, value, script_name))
    print("script modes the engine lacks: %d" % len(set(found)))
    sys.exit(1 if found else 0)
