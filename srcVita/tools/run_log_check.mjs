import { createReadStream, existsSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { fileURLToPath } from "node:url";
import { parseArgs } from "node:util";

const SMOKE_FOLDER = join(dirname(fileURLToPath(import.meta.url)), "..", "tests", "smoke");
export const LOG_KINDS_PATH = join(SMOKE_FOLDER, "log_kinds.txt");
export const ACCEPTED_PATH = join(SMOKE_FOLDER, "run_log_accepted.txt");

const LAUNCH_MARKER = "--- launch";
const EARLIER_PART_SUFFIX = ".earlier";
const LINE_PATTERN = /^\[\s*(\d+\.\d+)\] (.*)$/;
const DROPPED_BY_FAST_FORWARD = /^sound dropped .*reason=(all_voices_busy|queue_full|stop_queue_full)$/;
const EXPLAINED_PATTERN = /\b(root cause|finding) [A-Z]*\d+/;
const CHAPTER_COUNT = 18;
const MUSIC_GRAIN_FRAMES = 4096;
const FRAMES_PER_SECOND = 60;
const STATS_WINDOW_SECONDS = 1.1;
const ROWS_SHOWN = 8;

const HELD_MS_MOST = 100;
const AUDIO_WAIT_MS_MOST = 100;
const SOUND_GAP_MS_MOST = 30;
const SLOW_READ_MS_MOST = 1000;
const SPEED_TOLERANCE = 0.01;
//* a sound whose cue got neither a start nor a drop line by then is lost
const SECONDS_UNTIL_A_SOUND_IS_LOST = 5;

export const CHECKS = {
    long_frame: "frames of 50 ms or more",
    dropped_time: "game time thrown away after a long frame",
    held_picture: `picture held for art, ${HELD_MS_MOST} ms or more in a second`,
    pose_absent: "objects not drawn while their art loaded",
    pose_held: "objects held in an old pose while their art loaded",
    slow_read: `menu, face and text art read ${SLOW_READ_MS_MOST} ms or more after it was wanted`,
    read_dropped: "read-ahead textures dropped",
    heap_retry: "reads tried again because memory was short",
    card_animation: "animations read from the card one by one",
    late_sound: `sounds started ${AUDIO_WAIT_MS_MOST} ms or more after their cue`,
    lost_sound: "sounds asked for that never started",
    sound_gap: `effects port left empty for ${SOUND_GAP_MS_MOST} ms or more`,
    late_music_start: `music started ${AUDIO_WAIT_MS_MOST} ms or more after its cue`,
    late_music_block: "music blocks submitted late",
    music_speed: "music away from normal speed",
    route: "route steps not finished",
    log_gap: "lines missing from the log",
    warning: "other warnings the game wrote",
    new_kind: "lines log_kinds.txt doesn't list",
    not_full: "parts of the story missing from the run",
};

const fieldsOf = (message) => {
    const fields = {};
    for (const word of message.split(" ")) {
        const equals = word.indexOf("=");
        if (equals > 0 && fields[word.slice(0, equals)] === undefined) {
            fields[word.slice(0, equals)] = word.slice(equals + 1);
        }
    }
    return fields;
};

const kindOf = (message) =>
    message
        .split(" ", 2)
        .map((word) => word.split("=")[0])
        .join(" ");

const wildcard = (pattern) => new RegExp(`^${pattern.replace(/[.+^${}()|[\]\\]/g, "\\$&").replaceAll("*", ".*").replaceAll("?", ".")}$`);

const ruleLines = (text) =>
    text
        .split("\n")
        .map((line) => line.trim())
        .filter((line) => line !== "" && !line.startsWith("#"));

export const readLogKinds = (text) =>
    ruleLines(text).map((line) => {
        const [level, first, second, ...rest] = line.split(" | ")[0].split(" ");
        return { level, kind: wildcard(`${first} ${second}`), rest: rest.length > 0 ? wildcard(rest.join(" ")) : null };
    });

const SETS = ["remastered", "ds"];

export const readAccepted = (text) =>
    ruleLines(text).map((line) => {
        const [rule, reason] = line.split(" | ");
        const [checkAndSet, ...pattern] = rule.split(" ");
        const [check, set = ""] = checkAndSet.split("@");
        if (CHECKS[check] === undefined || pattern.length === 0 || (set !== "" && !SETS.includes(set))) {
            throw new Error(`no check and pattern in the accepted line: ${line}`);
        }
        if (reason === undefined || !EXPLAINED_PATTERN.test(reason)) {
            throw new Error(`the accepted line names no root cause or finding: ${line}`);
        }
        return { check, set, pattern: wildcard(pattern.join(" ")), reason, line, count: 0 };
    });

const levelReader = (rules) => {
    const rulesOf = new Map();
    return (message) => {
        const kind = kindOf(message);
        let known = rulesOf.get(kind);
        if (known === undefined) {
            known = rules.filter((rule) => rule.kind.test(kind));
            rulesOf.set(kind, known);
        }
        return known.find((rule) => rule.rest === null || rule.rest.test(message))?.level ?? "new";
    };
};

const shortScene = (name) => name.replace(/^st\d+-/, "").replace(/_Expand$/, "");

class LaunchCheck {
    isFast = false;
    isStopped = false;
    isLoading = false;
    skipped = [];
    skippedFrom = null;

    constructor(levelOf, number) {
        this.levelOf = levelOf;
        this.info = { number, build: "", set: "", startUs: null, exited: false, finished: false, played: false, chapters: new Set(), stepsDone: new Set(), steps: null, slowSeconds: 0, lines: 0, end: 0, normalSeconds: 0, fastSeconds: 0 };
        this.findings = [];
        this.tick = 0;
        this.scene = "";
        this.hold = null;
        this.totals = null;
        this.soundWindow = null;
        this.musicCues = new Map();
        this.soundCues = [];
        this.play = null;
        this.stepBegun = null;
    }

    add(check, what, at, detail = "", size = 0) {
        this.findings.push({ check, what, at, tick: this.tick, scene: this.scene, detail, size });
    }

    beginSkip(at) {
        this.skippedFrom ??= at;
    }

    endSkip(at) {
        if (this.skippedFrom !== null && !this.isFast && !this.isLoading) {
            this.skipped.push([this.skippedFrom, at]);
            this.skippedFrom = null;
        }
    }

    //* fast forward, the stop until it is resumed and the loading screen are not judged on timing
    isSkipped(from, to) {
        if (this.skippedFrom !== null && to >= this.skippedFrom) {
            return true;
        }
        return this.skipped.some(([start, end]) => start < to && end > from);
    }

    line(at, message) {
        this.info.lines += 1;
        this.info.end = at;
        const kind = kindOf(message);
        const fields = fieldsOf(message);
        if (fields.tick !== undefined) {
            this.tick = Number(fields.tick);
        }
        this.followStretches(at, message, kind, fields);
        const handler = HANDLERS[kind];
        if (handler !== undefined) {
            handler.call(this, at, fields, message);
            return;
        }
        this.judgeByKind(at, message, kind, fields);
    }

    judgeByKind(at, message, kind, fields) {
        const level = this.levelOf(message);
        if (level === "ok") {
            return;
        }
        if (this.isSkipped(at, at) && DROPPED_BY_FAST_FORWARD.test(message)) {
            this.soundCues = this.soundCues.filter((cue) => cue.name !== fields.name);
            return;
        }
        const what = message.replace(/( (tick|code|took_us|bytes_in_use|needed|budget|wait_us)=\S+)+/g, "");
        this.add(level === "new" ? "new_kind" : "warning", what, at, this.isFast ? "in fast forward" : "");
        if (kind === "sound dropped" || kind === "sound out_of_memory") {
            this.soundCues = this.soundCues.filter((cue) => cue.name !== fields.name);
        }
    }

    followStretches(at, message, kind, fields) {
        if (kind === "script fast_forward") {
            this.isFast = Number(fields.ticks_per_frame) > 0;
            this.isStopped = false;
        } else if (kind === "script reached") {
            this.isStopped = this.isFast;
        } else if (kind === "script resumed" && this.isStopped) {
            this.isFast = false;
            this.isStopped = false;
        } else if (message === LAUNCH_MARKER || kind === "script started") {
            this.isLoading = true;
        } else if (kind === "title open" || kind === "script ready") {
            this.isLoading = false;
            this.info.played ||= kind === "script ready";
        } else {
            return;
        }
        if (this.isFast || this.isLoading) {
            this.beginSkip(at);
        } else {
            this.endSkip(at);
        }
    }

    endHold() {
        const hold = this.hold;
        this.hold = null;
        if (hold !== null) {
            this.findings.push({ check: "held_picture", what: `scene=${hold.scene}`, at: hold.at, tick: hold.tick, scene: hold.scene, detail: `${Math.round(hold.ms)} ms`, size: hold.ms });
        }
    }

    judgeMusicWindow(at, fields) {
        const window = { index: Number(fields.index), submittedAt: Number(fields.at), source: Number(fields.source_frame), loops: Number(fields.loops), late: Number(fields.late), at };
        const play = this.play;
        if (play === null || play.name !== fields.name) {
            this.play = { name: fields.name, length: 0, startedAt: null, windows: [window] };
            return;
        }
        const [older, last] = [play.windows.at(-2), play.windows.at(-1)];
        const lateBefore = last?.late ?? 0;
        const from = last?.at ?? play.startedAt ?? at;
        if (window.late > lateBefore && !this.isSkipped(from, at)) {
            this.add("late_music_block", `name=${fields.name}`, at, `${window.late - lateBefore} late`, window.late - lateBefore);
        }
        if (last !== undefined && last.index + 1 !== window.index) {
            this.add("log_gap", `music window name=${fields.name}`, at, `index ${window.index} after ${last.index}`);
        } else if (last !== undefined && play.length > 0) {
            const startOfLast = older?.at ?? play.startedAt ?? last.at;
            //* source_frame is from the start of a window and loops from its end
            const queued = (position) => Math.max(0, position - MUSIC_GRAIN_FRAMES);
            const played = queued(window.submittedAt) - queued(last.submittedAt);
            const moved = window.source - last.source + (last.loops - (older?.loops ?? 0)) * play.length;
            const speed = moved / played;
            if (played > 0 && Math.abs(speed - 1) > SPEED_TOLERANCE && !this.isSkipped(startOfLast, at)) {
                this.add("music_speed", `name=${fields.name}`, startOfLast, `${speed.toFixed(2)} times normal`, Math.abs(speed - 1));
            }
        }
        play.windows = [last, window].filter(Boolean);
    }

    judgeRunningTotals(at, fields) {
        const now = Number(fields.read_ahead_dropped);
        if (this.totals !== null && now > this.totals && !this.isSkipped(at - STATS_WINDOW_SECONDS, at)) {
            this.add("read_dropped", `scene=${this.scene}`, at, `${now - this.totals} dropped`, now - this.totals);
        }
        this.totals = now;
    }

    judgeSoundWindow(at, fields) {
        const gapMs = Number(fields.gap_us_max) / 1000;
        const voices = Number(fields.voices_max);
        const last = this.soundWindow;
        const from = last?.at ?? at - STATS_WINDOW_SECONDS;
        if (gapMs >= SOUND_GAP_MS_MOST && !this.isSkipped(from, at)) {
            const isHeard = voices > 0 || (last?.voices ?? 0) > 0;
            this.add("sound_gap", isHeard ? "while a sound played" : "with no sound playing", at, `${Math.round(gapMs)} ms`, gapMs);
        }
        this.soundWindow = { at, voices };
    }

    dropLostSounds(at) {
        while (this.soundCues.length > 0 && at - this.soundCues[0].at > SECONDS_UNTIL_A_SOUND_IS_LOST) {
            const cue = this.soundCues.shift();
            if (!this.isSkipped(cue.at, cue.at)) {
                this.findings.push({ check: "lost_sound", what: `name=${cue.name}`, at: cue.at, tick: cue.tick, scene: cue.scene, detail: "", size: 0 });
            }
        }
    }

    finish(isFull) {
        this.endHold();
        this.dropLostSounds(this.info.end);
        if (this.skippedFrom !== null) {
            this.skipped.push([this.skippedFrom, this.info.end]);
        }
        this.info.fastSeconds = this.skipped.reduce((sum, [from, to]) => sum + to - from, 0);
        this.info.normalSeconds = this.info.end - this.info.fastSeconds;
        const done = this.info.stepsDone;
        const highest = Math.max(-1, ...done);
        const lowest = Math.min(highest, ...done);
        for (let step = lowest; step < highest; step++) {
            if (!done.has(step)) {
                this.add("route", `step=${step}`, this.info.end, "no route_step_done line");
            }
        }
        this.info.steps = done.size > 0 ? [lowest, highest] : null;
        if (isFull) {
            this.judgeWholeStory(lowest);
        }
    }

    judgeWholeStory(lowestStep) {
        for (let chapter = 1; chapter <= CHAPTER_COUNT; chapter++) {
            if (!this.info.chapters.has(chapter)) {
                this.add("not_full", `chapter=${chapter}`, this.info.end, "never began");
            }
        }
        if (lowestStep !== 0) {
            this.add("not_full", "step=0", this.info.end, "the route did not begin at its first step");
        }
        if (!this.info.finished) {
            this.add("not_full", "story", this.info.end, "no script finished line");
        }
    }
}

const poseHandler = (check) =>
    function (at, fields) {
        const frames = Number(fields.frames);
        if (!this.isSkipped(at - frames / FRAMES_PER_SECOND, at)) {
            this.add(check, `object=${fields.object} art=${fields.waited_for}`, at, `${frames} frames`, frames);
        }
    };

const HANDLERS = {
    "asset sets"(at, fields) {
        const set = fields.running?.endsWith("assets_ds") ? "ds" : "remastered";
        this.info.set = this.info.set === "" || this.info.set === set ? set : "both";
    },
    "build id"(at, fields) {
        this.info.build = fields.id;
    },
    "log start_us"(at, fields) {
        this.info.startUs = Number(fields.start_us);
    },
    "exit clean"() {
        this.info.exited = true;
    },
    "script finished"() {
        this.info.finished = true;
    },
    "save chapter"(at, fields, message) {
        this.info.chapters.add(Number(fields.chapter));
        if (fields.ok !== "1") {
            this.add("warning", message, at);
        }
    },
    "save stored"(at, fields, message) {
        if (fields.ok !== "1") {
            this.add("warning", message, at);
        }
    },
    "script script_begun"(at, fields) {
        this.scene = shortScene(fields.name);
    },
    "script route_step_done"(at, fields) {
        this.info.stepsDone.add(Number.parseInt(fields.name, 10));
    },
    "frame long"(at, fields) {
        const ms = Number(fields.us) / 1000;
        if (!this.isSkipped(at - ms / 1000, at)) {
            this.add("long_frame", `scene=${this.scene}`, at - ms / 1000, `${Math.round(ms)} ms (update ${Math.round(Number(fields.update_us) / 1000)})`, ms);
        }
    },
    "script time_dropped"(at, fields) {
        const ms = Number(fields.us) / 1000;
        if (!this.isSkipped(at, at)) {
            this.add("dropped_time", `scene=${this.scene}`, at, `${Math.round(ms)} ms`, ms);
        }
    },
    "stats fps"(at, fields) {
        const heldMs = Number(fields.held_us ?? 0) / 1000;
        const from = at - STATS_WINDOW_SECONDS;
        const isJudged = !this.isSkipped(from, at);
        if (isJudged && Number(fields.slow) > 0) {
            this.info.slowSeconds += 1;
        }
        this.dropLostSounds(at);
        if (!isJudged || heldMs < HELD_MS_MOST) {
            this.endHold();
            return;
        }
        if (this.hold !== null && this.hold.scene !== this.scene) {
            this.endHold();
        }
        this.hold ??= { at: from, tick: this.tick, scene: this.scene, ms: 0 };
        this.hold.ms += heldMs;
    },
    "pose absent": poseHandler("pose_absent"),
    "pose held": poseHandler("pose_held"),
    //* rooms, objects and films show a slow read as a held picture or a missing pose
    "texture loaded"(at, fields) {
        const ms = Number(fields.wait_us) / 1000;
        if (ms >= SLOW_READ_MS_MOST && !/^(st\d|fx_|movie_|film_)/.test(fields.name) && !this.isSkipped(at - ms / 1000, at)) {
            this.add("slow_read", `name=${fields.name}`, at, `${Math.round(ms)} ms`, ms);
        }
    },
    "texture retry"(at, fields) {
        this.add("heap_retry", `texture name=${fields.name}`, at, `reason ${fields.reason}, try ${fields.retries}`);
    },
    "music loaded_after_retry"(at, fields) {
        this.add("heap_retry", `music name=${fields.name}`, at, `${fields.tries} tries`);
    },
    "animation read_from_card"(at, fields) {
        this.add("card_animation", `name=${fields.name}`, at);
    },
    "textures bytes"(at, fields) {
        this.judgeRunningTotals(at, fields);
    },
    "cue tick"(at, fields) {
        if (fields.kind === "music") {
            this.musicCues.set(fields.name, at);
        } else if (fields.kind === "music_stop") {
            this.musicCues.clear();
        } else if (fields.kind === "sound") {
            this.soundCues.push({ name: fields.name, at, tick: this.tick, scene: this.scene });
        }
        this.dropLostSounds(at);
    },
    "sound started"(at, fields) {
        const ms = Number(fields.waited_us) / 1000;
        if (ms >= AUDIO_WAIT_MS_MOST && !this.isSkipped(at - ms / 1000, at)) {
            this.add("late_sound", `name=${fields.name}`, at - ms / 1000, `${Math.round(ms)} ms`, ms);
        }
        const cue = this.soundCues.findIndex((waiting) => waiting.name === fields.name);
        if (cue >= 0) {
            this.soundCues.splice(cue, 1);
        }
        this.dropLostSounds(at);
    },
    "sound port"() {
        this.soundWindow = null;
    },
    "sound window"(at, fields) {
        this.judgeSoundWindow(at, fields);
    },
    "music started"(at, fields) {
        const cueAt = this.musicCues.get(fields.name);
        this.musicCues.delete(fields.name);
        const ms = cueAt === undefined ? 0 : (at - cueAt) * 1000;
        if (ms >= AUDIO_WAIT_MS_MOST && !this.isSkipped(cueAt, at)) {
            this.add("late_music_start", `name=${fields.name}`, cueAt, `${Math.round(ms)} ms`, ms);
        }
        const length = Number(fields.loop_last) + 1 - Number(fields.loop_start);
        this.play = { name: fields.name, length: length > 1 ? length : Number.MAX_SAFE_INTEGER, startedAt: at, windows: [] };
    },
    "music window"(at, fields) {
        this.judgeMusicWindow(at, fields);
    },
    "music stopped"(at, fields, message) {
        this.play = null;
        if (fields.reason !== "stop") {
            this.add("warning", `music stopped name=${fields.name} reason=${fields.reason}`, at, message);
        }
    },
};

const readLaunches = async (path, levelOf) => {
    const launches = [];
    const parts = [path + EARLIER_PART_SUFFIX, path].filter((part) => part === path || existsSync(part));
    let current = null;
    for (const part of parts) {
        for await (const line of createInterface({ input: createReadStream(part), crlfDelay: Infinity })) {
            const match = LINE_PATTERN.exec(line);
            if (match?.[2] === LAUNCH_MARKER || (current === null && match !== null)) {
                current = new LaunchCheck(levelOf, launches.length + 1);
                launches.push(current);
            }
            if (match !== null) {
                current.line(Number(match[1]), match[2]);
            } else if (current !== null && line.startsWith("log dropped_bytes=")) {
                current.add("log_gap", "log dropped_bytes", current.info.end, line);
            }
        }
    }
    return launches;
};

const sortOut = (findings, accepted) => {
    const kept = [];
    let acceptedCount = 0;
    for (const finding of findings) {
        const rule = accepted.find((entry) => entry.check === finding.check && (entry.set === "" || entry.set === finding.set) && entry.pattern.test(finding.what));
        if (rule === undefined) {
            kept.push(finding);
        } else {
            rule.count += 1;
            acceptedCount += 1;
        }
    }
    return { kept, acceptedCount };
};

export const checkRunLog = async (path, { kindsText = readFileSync(LOG_KINDS_PATH, "utf8"), acceptedText = readFileSync(ACCEPTED_PATH, "utf8"), launch = "last", isFull = false } = {}) => {
    const accepted = readAccepted(acceptedText);
    const launches = await readLaunches(path, levelReader(readLogKinds(kindsText)));
    const chosen = launch === "all" ? launches : launches.filter((one) => one.info.number === (launch === "last" ? launches.length : Number(launch)));
    chosen.forEach((one) => one.finish(isFull));
    const findings = chosen.flatMap((one) => one.findings.map((finding) => ({ ...finding, launch: one.info.number, set: one.info.set })));
    const { kept, acceptedCount } = sortOut(findings, accepted);
    return { launches: launches.map((one) => one.info), chosen: chosen.map((one) => one.info), findings: kept, acceptedCount, accepted: accepted.filter((rule) => rule.count > 0) };
};

export const clock = (seconds) => {
    const tenths = Math.round(seconds * 10);
    const two = (value) => String(value).padStart(2, "0");
    return `${tenths < 0 ? "-" : ""}${Math.floor(Math.abs(tenths) / 36000)}:${two(Math.floor(Math.abs(tenths) / 600) % 60)}:${two(Math.floor(Math.abs(tenths) / 10) % 60)}.${Math.abs(tenths) % 10}`;
};

const videoStartOf = (recordingPath, info) => {
    const zeroUs = JSON.parse(readFileSync(recordingPath, "utf8")).zeroIsProcessTimeUs;
    if (zeroUs === undefined || info.startUs === null) {
        throw new Error("the recording has no zeroIsProcessTimeUs, or the log has no start_us line; pass --video-start");
    }
    return (zeroUs - info.startUs) / 1e6;
};

const keyOf = (finding) => `${finding.check} ${finding.what}`;

const describe = (finding, videoStart, before) => {
    const video = videoStart === null ? "" : `, video ${clock(finding.at - videoStart)}`;
    const mark = before === null ? "" : before.has(keyOf(finding)) ? "[same] " : "[new]  ";
    return `    ${mark}${finding.at.toFixed(3)}${video}, tick ${finding.tick}, ${finding.scene || "no scene"}: ${finding.what}${finding.detail === "" ? "" : `, ${finding.detail}`}`;
};

const summaryOf = (check, rows, earlierRows) => {
    const sum = rows.reduce((total, row) => total + row.size, 0);
    const unit = ["long_frame", "dropped_time", "held_picture"].includes(check) ? `, ${(sum / 1000).toFixed(1)} s in all` : "";
    const earlier = earlierRows === null ? "" : `, ${earlierRows} in the earlier log`;
    return `${check}: ${rows.length}${unit}${earlier} (${CHECKS[check]})`;
};

const shownRows = (rows, before, isAll) => {
    const isNew = (row) => before !== null && !before.has(keyOf(row));
    const ranked = isAll ? rows : [...rows].sort((a, b) => Number(isNew(b)) - Number(isNew(a)) || b.size - a.size || a.at - b.at);
    return isAll ? ranked : ranked.slice(0, ROWS_SHOWN);
};

export const report = (result, { videoStart = null, earlier = null, isAll = false } = {}) => {
    const lines = [];
    const before = earlier === null ? null : new Set(earlier.findings.map(keyOf));
    for (const info of result.chosen) {
        const steps = info.steps === null ? "no route steps" : `steps ${info.steps[0]} to ${info.steps[1]}`;
        lines.push(`launch ${info.number} of ${result.launches.length}, build ${info.build || "unknown"}: ${clock(info.normalSeconds)} judged, ${clock(info.fastSeconds)} of loading and fast forward left out of the timing checks, ${steps}${info.finished ? ", story finished" : ""}, ${info.slowSeconds} seconds with a slow frame`);
    }
    for (const info of result.launches.slice(0, -1).filter((one) => !one.exited)) {
        lines.push(`note: launch ${info.number} ended without "exit clean", so it may have crashed; --launch ${info.number} checks it`);
    }
    for (const check of Object.keys(CHECKS)) {
        const rows = result.findings.filter((finding) => finding.check === check);
        const earlierRows = earlier === null ? null : earlier.findings.filter((finding) => finding.check === check).length;
        if (rows.length === 0) {
            if (earlierRows > 0) {
                lines.push(`gone  ${check}: 0, ${earlierRows} in the earlier log`);
            }
            continue;
        }
        lines.push(`FAIL  ${summaryOf(check, rows, earlierRows)}`);
        const shown = shownRows(rows, before, isAll);
        lines.push(...shown.map((row) => describe(row, videoStart, before)));
        if (shown.length < rows.length) {
            lines.push(`    and ${rows.length - shown.length} more, --all shows them`);
        }
    }
    for (const rule of result.accepted) {
        lines.push(`known ${rule.count} of ${rule.line}`);
    }
    lines.push(result.findings.length === 0 ? `clean, ${result.acceptedCount} accepted lines` : `${result.findings.length} faults, ${result.acceptedCount} accepted lines`);
    return lines;
};

const tableOf = (findings, videoStart) =>
    [
        ["check", "launch", "log_s", "video_time", "tick", "scene", "what", "detail"],
        ...findings.map((row) => [row.check, row.launch, row.at.toFixed(3), videoStart === null ? "" : clock(row.at - videoStart), row.tick, row.scene, row.what, row.detail]),
    ]
        .map((cells) => cells.join("\t"))
        .join("\n") + "\n";

const USAGE = `usage: node tools/run_log_check.mjs <run.log> [options]
  --before <log>       mark each fault as new or same against an earlier log
  --recording <json>   take video times from the recorder's file beside the video
  --video-start <s>    or give the log time at which the video starts
  --launch <n|all>     check another launch than the last one
  --full               also fail when the log doesn't hold the whole story
  --all                print every fault, in the order they happened
  --table <file>       write every fault to a tab-separated file
exit 0 for a clean log, 1 for faults, 2 when the log can't be judged`;

const main = async () => {
    const { values, positionals } = parseArgs({
        allowPositionals: true,
        options: { before: { type: "string" }, recording: { type: "string" }, "video-start": { type: "string" }, launch: { type: "string", default: "last" }, full: { type: "boolean", default: false }, all: { type: "boolean", default: false }, table: { type: "string" }, help: { type: "boolean", default: false } },
    });
    if (values.help || positionals.length !== 1) {
        console.log(USAGE);
        return values.help ? 0 : 2;
    }
    const [result, earlier] = await Promise.all([
        checkRunLog(positionals[0], { launch: values.launch, isFull: values.full }),
        values.before === undefined ? null : checkRunLog(values.before),
    ]);
    if (!result.chosen.some((info) => info.played)) {
        console.error("no script ran in this launch, so there is nothing to judge");
        return 2;
    }
    const videoStart = values["video-start"] !== undefined ? Number(values["video-start"]) : values.recording !== undefined ? videoStartOf(values.recording, result.chosen.at(-1)) : null;
    console.log(report(result, { videoStart, earlier, isAll: values.all }).join("\n"));
    if (values.table !== undefined) {
        writeFileSync(values.table, tableOf(result.findings, videoStart));
    }
    return result.findings.length > 0 ? 1 : 0;
};

if (process.argv[1] !== undefined && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
    try {
        process.exitCode = await main();
    } catch (error) {
        console.error(error.message);
        process.exitCode = 2;
    }
}
