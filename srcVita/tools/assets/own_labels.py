SCRIPT_MARK = "-"
LABEL_MAX_LENGTH = 31
EXPAND_SUFFIX = "_Expand"


class OwnLabelError(ValueError):
    pass


def script_tag(path):
    return path.rsplit("/", 1)[-1].split(".", 1)[0].removesuffix(EXPAND_SUFFIX)


def own_row_name(label, path):
    name = label + SCRIPT_MARK + script_tag(path)
    if SCRIPT_MARK in label or len(name) > LABEL_MAX_LENGTH:
        raise OwnLabelError("the label %s of %s cannot have a row of its own" % (label, path))
    return name


def label_of(row_name):
    return row_name.split(SCRIPT_MARK, 1)[0]


def found_row(rows, label, path):
    own = label + SCRIPT_MARK + script_tag(path)
    return rows.get(own, rows.get(label))


class RowNames:
    def __init__(self, says_the_same):
        self.says_the_same = says_the_same
        self.first_text = {}

    def name_for(self, label, path, text):
        if self.says_the_same(self.first_text.setdefault(label, text), text):
            return label
        return own_row_name(label, path)


def check_every_script_finds_its_text(rows, wanted, says_the_same):
    wrong = []
    for label, path, text in wanted:
        row = found_row(rows, label, path)
        if row is None or not says_the_same(row, text):
            wrong.append("%s in %s" % (label, script_tag(path)))
    if wrong:
        raise OwnLabelError("labels that print another script's text: %d (%s)" % (len(wrong), ", ".join(wrong[:12])))
