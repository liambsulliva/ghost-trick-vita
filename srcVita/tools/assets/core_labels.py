import collections
import json
import os
import re

import message_file
import pack_files

TABLE_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "core_labels.json")
ID_FILE = "natives/android/gamedesign/text/%s/%s_id.msg.22"
SHARED_ID_FILES = (("android", "cmn"), ("android", "rb"))
NAME_MARK = "_gn_"
ACTION_MARK = "_acn_"
SHARED_PREFIXES = tuple(prefix for _, prefix in SHARED_ID_FILES)
UNKNOWN_WORDS = "???"
UNKNOWN_TEXTURE = "core_unknown"
NEW_CORE_INFO = 0
PACKAGE_ROW = re.compile(r"^(ST\d\d)([A-Z]?)_([0-9A-F]+)_(CMN|[0-9A-F]+_[0-9A-F]+)_[0-9A-F]+$")
PLAIN_MARKS = {0x2018: "'", 0x2019: "'", 0x2010: "-", 0x2011: "-", 0x2013: "-"}


class CoreLabelError(ValueError):
    pass


def load_table(path=TABLE_FILE):
    with open(path, encoding="utf-8") as source:
        table = json.load(source)
    for row, (name, _) in enumerate(table["rows"]):
        if name not in table["names"]:
            raise CoreLabelError("core info row %d names no label" % row)
    if len(table["package_rows"]) != len(table["rows"]):
        raise CoreLabelError("core info rows and package rows differ in number")
    return table


def entries_of_package_row(package_row):
    match = PACKAGE_ROW.match(package_row)
    if match is None:
        return None, None, None
    stage, letter, name, action = (part.lower() if part else "" for part in match.groups())
    start = "%s_id_%s%s" % (stage, stage, letter)
    return stage, start + NAME_MARK + name, None if action == "cmn" else start + ACTION_MARK + action


def stages_by_info(infos_by_script):
    stages = collections.defaultdict(list)
    stages[NEW_CORE_INFO] = []
    for path, infos in infos_by_script.items():
        stage = path.split("/", 1)[0]
        for info in infos:
            if stage not in stages[info]:
                stages[info].append(stage)
    return dict(sorted(stages.items()))


def plain_words(text):
    message = message_file.parse_message(text, ignores_other_tags=True)
    return " ".join(" ".join(line for paragraph in message["paragraphs"] for line in paragraph).split()).translate(PLAIN_MARKS).casefold()


class LabelEntries:
    def __init__(self, packs, text_key, stages):
        self.paths = {}
        self.entries = {}
        for folder, prefix in [(stage, stage) for stage in stages] + list(SHARED_ID_FILES):
            path = ID_FILE % (folder, prefix)
            if pack_files.path_hash_key(path) not in packs.entries:
                continue
            data = packs.read(path)
            names = message_file.read_entry_names(data, text_key)
            texts = message_file.read_entries(data, names, text_key)
            self.paths[prefix] = path
            self.entries[prefix] = [(name, plain_words(texts[name])) for name in names]

    def matching(self, prefix, words, mark):
        found = [name for name, text in self.entries[prefix] if text == words.casefold()]
        marked = [name for name in found if mark in name]
        return marked or (found if prefix in SHARED_PREFIXES else [])

    def exact(self, prefix, name, words):
        return (prefix, name) if name is not None and (name, words.casefold()) in self.entries.get(prefix, ()) else None

    def search_order(self, own_stages):
        own = [stage for stage in own_stages if stage in self.paths]
        return own + [prefix for prefix in self.paths if prefix not in own]


def name_entries(table, stages, entries):
    chosen = {}
    times_used = collections.Counter()
    for info in stages:
        name = table["rows"][info][0]
        prefix, entry, _ = entries_of_package_row(table["package_rows"][info])
        found = entries.exact(prefix, entry, table["names"][name])
        if found:
            chosen[name] = found
    for info, own_stages in stages.items():
        name = table["rows"][info][0]
        words = table["names"][name]
        if name in chosen or words == UNKNOWN_WORDS:
            continue
        for prefix in entries.search_order(own_stages):
            found = entries.matching(prefix, words, NAME_MARK)
            if found:
                chosen[name] = (prefix, found[min(times_used[prefix, words], len(found) - 1)])
                times_used[prefix, words] += 1
                break
    return chosen


def action_entry(entries, words, own_stages, name_entry):
    if name_entry is not None:
        prefix, name = name_entry
        group = name.replace(NAME_MARK, ACTION_MARK) + "_"
        for found in entries.matching(prefix, words, ACTION_MARK):
            if found.startswith(group):
                return prefix, found
        own_stages = [prefix] + [stage for stage in own_stages if stage != prefix]
    for prefix in entries.search_order(own_stages):
        found = entries.matching(prefix, words, ACTION_MARK)
        if found:
            return prefix, found[0]
    return None


def message_labels(packs, text_key, style, infos_by_script, table):
    stages = {info: own for info, own in stages_by_info(infos_by_script).items() if info < len(table["rows"])}
    package_stages = {entries_of_package_row(table["package_rows"][info])[0] for info in stages} - {None}
    entries = LabelEntries(packs, text_key, sorted(package_stages | {stage for own in stages.values() for stage in own}))
    chosen = name_entries(table, stages, entries)
    requests = {UNKNOWN_TEXTURE: dict(style, name=UNKNOWN_TEXTURE, literal=UNKNOWN_WORDS)}
    rows = []
    missing = set()

    def texture_of(entry):
        if entry is None:
            return None
        prefix, name = entry
        requests["core_" + name] = dict(style, name="core_" + name, file=entries.paths[prefix], entry=name, joins_lines=True, single_line=True)
        return "core_" + name

    for info, own_stages in stages.items():
        name, action = table["rows"][info]
        words = table["names"][name]
        action_words = table["actions"].get(action)
        name_texture = UNKNOWN_TEXTURE if words == UNKNOWN_WORDS else texture_of(chosen.get(name))
        prefix, _, package_action = entries_of_package_row(table["package_rows"][info])
        action_texture = None if action_words is None else texture_of(entries.exact(prefix, package_action, action_words) or action_entry(entries, action_words, own_stages, chosen.get(name)))
        if name_texture is None:
            missing.add(words)
            continue
        if action_words is not None and action_texture is None:
            missing.add(words + ": " + action_words)
        rows.append([info, name_texture, action_texture])
    if missing:
        print("core labels with no message entry: %d (%s)" % (len(missing), ", ".join(sorted(missing))))
    return rows, list(requests.values())
