import effect_file

OP_GET_MEMBER = 0x4E
OP_SET_MEMBER = 0x4F
GOTO = "gotoAndPlay"
REMOVE = "removeMovieClip"
ROLL_SIDES_MOST = 32
NODES_MOST = 4096
END = ("end", None)


class MovieScriptRefused(ValueError):
    pass


class Clip:
    def __init__(self, sprite, state=None):
        self.sprite = sprite
        self.frame, self.is_stopped, variables = state or (0, False, ())
        self.variables = dict(variables)

    def state(self):
        return self.frame, self.is_stopped, tuple(sorted(self.variables.items()))

    def go_to(self, label):
        frame = next((index for index, frame in enumerate(self.sprite["frames"]) if frame["label"] == label), None)
        if frame is None:
            raise MovieScriptRefused("a movie goes to an unknown label %s" % label)
        self.frame = frame
        self.is_stopped = False


class Step:
    """One movie frame of the root and its sprites, for one value of the roll its scripts may make."""

    def __init__(self, root, clips, roll):
        self.root = root
        self.clips = clips
        self.roll = roll
        self.sides = None
        self.is_removed = False
        self.root_jumped = False

    def run(self, clip, script):
        records = script["records"]
        actions = [records[ref] for ref in script["action"]["actions"]]
        stack = []
        index = 0

        def pop():
            if not stack:
                raise MovieScriptRefused("a movie's script pops an empty stack")
            return stack.pop()

        while index < len(actions):
            action = actions[index]
            op = action["op"]
            index += 1
            if op == effect_file.OP_PUSH:
                for ref in action["args"]:
                    stack.append(records[ref]["text"] if records[ref]["kind"] == effect_file.ARG_KIND_NAME else records[ref]["value"])
            elif op == effect_file.OP_GET_VARIABLE:
                name = pop()
                stack.append(self.clips[name] if clip is self.root and name in self.clips else clip.variables.get(name, 0))
            elif op == effect_file.OP_SET_VARIABLE:
                value = pop()
                clip.variables[pop()] = value
            elif op == OP_GET_MEMBER:
                name, target = pop(), pop()
                stack.append(self.clip_of(target).variables.get(name, 0))
            elif op == OP_SET_MEMBER:
                value, name, target = pop(), pop(), pop()
                self.clip_of(target).variables[name] = value
            elif op == effect_file.OP_EQUALS:
                stack.append(int(pop() == pop()))
            elif op == effect_file.OP_NOT:
                stack.append(1 - pop())
            elif op == effect_file.OP_IF:
                if pop():
                    index += effect_file.skip_count_of(records, action)
            elif op == effect_file.OP_JUMP:
                index += effect_file.skip_count_of(records, action)
            elif op == effect_file.OP_RANDOM:
                sides = pop()
                if self.sides is not None or not 1 <= sides <= ROLL_SIDES_MOST:
                    raise MovieScriptRefused("a movie rolls more than once in a frame, or with %s sides" % sides)
                self.sides = sides
                stack.append(self.roll % sides)
            elif op == effect_file.OP_CALL_METHOD:
                self.call_method(clip, pop(), pop(), [pop() for _ in range(pop())])
                stack.append(None)
            elif op == effect_file.OP_CALL_FUNCTION:
                name, count = pop(), pop()
                if count or name not in clip.sprite["functions"]:
                    raise MovieScriptRefused("a movie calls %s, which it does not hold" % name)
                self.run(clip, clip.sprite["functions"][name])
                stack.append(None)
            elif op == effect_file.OP_POP:
                pop()
            elif op == effect_file.OP_GOTO_LABEL:
                clip.go_to(records[action["args"][0]]["text"])
                self.root_jumped = self.root_jumped or clip is self.root
            elif op == effect_file.OP_STOP:
                clip.is_stopped = True
            elif op == effect_file.OP_PLAY:
                clip.is_stopped = False
            elif op == effect_file.OP_END:
                return
            else:
                raise MovieScriptRefused("a movie's script uses op 0x%x" % op)

    def clip_of(self, target):
        if not isinstance(target, Clip):
            raise MovieScriptRefused("a movie reads a member of something that is not a sprite")
        return target

    def call_method(self, clip, method, target, args):
        if method == GOTO and len(args) == 1 and isinstance(target, Clip):
            target.go_to(args[0])
        elif method == REMOVE and target == 0 and clip is self.root:
            self.is_removed = True
        else:
            raise MovieScriptRefused("a movie calls %s in a way the converter does not follow" % method)

    def run_frame(self, clip):
        if not clip.is_stopped:
            for script in clip.sprite["scripts"]:
                if script["frame"] == clip.frame:
                    self.run(clip, script)


def runs_its_own_loop(movie):
    return any(sprite["functions"] for sprite in movie["sprites"])


def next_frame(clip):
    if clip.is_stopped:
        return
    clip.frame += 1
    if clip.frame >= len(clip.sprite["frames"]):
        raise MovieScriptRefused("a movie with its own loop runs past its last frame")


def step_from(root_sprite, clip_sprites, state, roll):
    """func_0202d06c runs the root's scripts, then draws, then each sprite ends its own frame before the root's next one."""
    root_state, clip_states = state
    root = Clip(root_sprite, root_state)
    clips = {name: Clip(clip_sprites[name], clip_state) for name, clip_state in clip_states}
    step = Step(root, clips, roll)
    step.run_frame(root)
    if step.is_removed:
        return END + (step.sides,)
    shown = tuple((name, clip.frame) for name, clip in sorted(clips.items()))
    for clip in clips.values():
        step.run_frame(clip)
        next_frame(clip)
    if not step.root_jumped:
        next_frame(root)
    return shown, (root.state(), tuple((name, clip.state()) for name, clip in sorted(clips.items()))), step.sides


def ways_on(root_sprite, clip_sprites, state):
    """The node each value of the roll leads to, or one node when nothing rolls."""
    first = step_from(root_sprite, clip_sprites, state, 0)
    return (first[:2],) + tuple(step_from(root_sprite, clip_sprites, state, roll)[:2] for roll in range(1, first[2] or 1))


def graph_of(root_sprite, clip_sprites):
    start = ((0, False, ()), tuple((name, (0, False, ())) for name in sorted(clip_sprites)))
    first = ways_on(root_sprite, clip_sprites, start)
    if len(first) > 1 or first[0] == END:
        raise MovieScriptRefused("a movie with its own loop rolls or ends on its first frame")
    ways = {}
    waiting = [first[0]]
    while waiting:
        node = waiting.pop()
        if node in ways or node == END:
            continue
        ways[node] = ways_on(root_sprite, clip_sprites, node[1])
        waiting.extend(ways[node])
        if len(ways) > NODES_MOST:
            raise MovieScriptRefused("a movie with its own loop has more than %d states" % NODES_MOST)
    return first[0], ways


def visible(shown, clip_sprites):
    return tuple((name, frame) for name, frame in shown if clip_sprites[name]["frames"][frame]["items"])


def merged(first, ways, clip_sprites):
    """Joins states that show the same pictures from here on, whatever their scripts still remember."""
    groups = {node: visible(node[0], clip_sprites) for node in ways}
    count = 0
    while len(set(groups.values())) != count:
        numbers = {group: index for index, group in enumerate(dict.fromkeys(groups.values()))}
        count = len(numbers)
        numbered = {node: numbers[group] for node, group in groups.items()}
        numbered[END] = END
        led_to = {node: tuple(numbered[way] for way in ways[node]) for node in ways}
        groups = {node: (numbered[node], led_to[node] if len(set(led_to[node])) > 1 else led_to[node][:1]) for node in ways}
    chosen = {}
    for node, group in groups.items():
        chosen.setdefault(group, node)
    stand_in = {node: chosen[group] for node, group in groups.items()}
    stand_in[END] = END
    return stand_in[first], {node: usual_and_rare([stand_in[way] for way in ways[node]]) for node in chosen.values()}


def usual_and_rare(outcomes):
    """The player's rows can send a movie one way by default and another one time in so many."""
    usual = max(outcomes, key=outcomes.count)
    others = [outcome for outcome in outcomes if outcome != usual]
    if len(others) > 1:
        raise MovieScriptRefused("a movie's roll leads away from the usual frame %d times in %d" % (len(others), len(outcomes)))
    return (usual, others[0], len(outcomes)) if others else (usual, None, 0)


def in_playing_order(first, ways):
    order = []
    placed = set()
    waiting = [first]
    while waiting:
        node = waiting.pop()
        while node in ways and node not in placed:
            placed.add(node)
            order.append(node)
            node, rare, _ = ways[node]
            if rare is not None:
                waiting.append(rare)
    return order


def expand(root, sprites):
    """The root's frames and jumps with every state its scripts reach written out as a frame of its own."""
    named = {}
    for frame in root["frames"]:
        for item in frame["items"]:
            if item["character"] in sprites and item["character"] != root["sprite_id"]:
                named[item["name"]] = sprites[item["character"]]
    layouts = [[(item["name"], item["character"], item["matrix"], item["rgba"]) for item in frame["items"]] for frame in root["frames"]]
    if not named or "" in named or any(layout != layouts[0] for layout in layouts):
        raise MovieScriptRefused("a movie with its own loop moves its sprites or leaves one without a name")
    if any(item["character"] in sprites for sprite in named.values() for frame in sprite["frames"] for item in frame["items"]):
        raise MovieScriptRefused("a movie with its own loop nests a sprite in a sprite")
    first, ways = merged(*graph_of(root, named), named)
    order = in_playing_order(first, ways)
    places = {node: index for index, node in enumerate(order)}
    ends = any(END in way[:2] for way in ways.values())
    places[END] = len(order)
    items = root["frames"][0]["items"]
    frames = [{"label": "", "items": [dict(item, play_frame=dict(node[0])[item["name"]]) if item["name"] in named else item for item in items]} for node in order]
    if ends:
        frames.append({"label": "", "items": []})
    jumps = []
    for index, node in enumerate(order):
        usual, rare, sides = ways[node]
        if rare is not None:
            jumps.append({"frame": index, "target": places[rare], "condition": effect_file.JUMP_ONE_TIME_IN, "value": sides})
        if places[usual] != index + 1:
            jumps.append({"frame": index, "target": places[usual], "condition": effect_file.JUMP_ALWAYS, "value": 0})
    return frames, jumps, "end" if ends else "loop"
