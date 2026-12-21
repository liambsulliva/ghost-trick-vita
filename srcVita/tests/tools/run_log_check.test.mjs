import assert from "node:assert/strict";
import { execFileSync, spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { after, test } from "node:test";
import { fileURLToPath } from "node:url";
import { ACCEPTED_PATH, checkRunLog, CHECKS, clock, readAccepted, report } from "../../tools/run_log_check.mjs";

const TOOL_PATH = fileURLToPath(new URL("../../tools/run_log_check.mjs", import.meta.url));
const folder = mkdtempSync(join(tmpdir(), "run_log_check_"));
after(() => rmSync(folder, { recursive: true }));

const GRAIN = 4096;
const WINDOW_FRAMES = 11 * GRAIN;
const LOOP_START = 100000;
const LOOP_LAST = 399999;
const LAST_SECOND = 40;

const line = (at, message) => `[${at.toFixed(3).padStart(11)}] ${message}`;

const sourceAt = (position) => {
    const queued = Math.max(0, position - GRAIN);
    return queued <= LOOP_LAST ? queued : LOOP_START + ((queued - LOOP_START) % (LOOP_LAST + 1 - LOOP_START));
};
const loopsAt = (position) => Math.max(0, Math.floor((position - GRAIN - LOOP_START) / (LOOP_LAST + 1 - LOOP_START)));

const musicWindow = (index, { speed = 1, from = 0, late = 0 } = {}) => {
    const position = index * WINDOW_FRAMES;
    const played = (at) => at + Math.max(0, at - from * WINDOW_FRAMES) * (speed - 1);
    return `music window name=bgm index=${index} at=${position} source_frame=${Math.round(sourceAt(played(position)))} frames=${WINDOW_FRAMES} late=${late} loops=${loopsAt(played(position + WINDOW_FRAMES))}`;
};

const cleanEvents = (music = {}) => {
    const events = [
        [0, "--- launch"],
        [0.001, "log start_us=348637"],
        [0.002, "build id=abc-1"],
        [0.5, "frame long us=300000 update_us=290000 draw_us=1 present_us=1"],
        [1, "title open save=1 cleared=0"],
        [2, "script started name=route"],
        [3, "stats fps=20.0 frames=20 slow=20 held=20 held_us=900000"],
        [4, "script ready name=route preload_us=1 texture_bytes=1 missing=0"],
        [4.1, "script script_begun name=st01-st01_game000_Expand tick=0"],
        [5, "cue tick=60 kind=music name=bgm"],
        [5.01, `music started name=bgm looping=1 loop_start=${LOOP_START} loop_last=${LOOP_LAST}`],
        [6, "cue tick=120 kind=sound name=sys_001"],
        [6.006, "sound started name=sys_001 voice=0 at=1 waited_us=5800"],
        [7, "script route_step_done name=0:wait:cicel:0 tick=180"],
        [8, "script route_step_done name=1:move:tv:0 tick=240"],
        [9, "save chapter=1 script=st01-st01_root ok=1"],
    ];
    for (let second = 5; second < LAST_SECOND; second++) {
        events.push([second + 0.5, "stats fps=59.9 frames=60 slow=0 held=0 held_us=0"]);
        events.push([second + 0.51, "textures bytes=1 loads=1 evictions=0 missing=0 retries=0 read_ahead_dropped=0"]);
        events.push([second + 0.52, "sound window index=1 at=1 late=0 voices_max=1 gap_us_max=200"]);
    }
    for (let index = 0; index < 34; index++) {
        events.push([5.01 + (index + 1) * 1.0217, musicWindow(index, music)]);
    }
    return events;
};

const check = async (events, options) => {
    const path = join(folder, "run.log");
    writeFileSync(path, events.toSorted((a, b) => a[0] - b[0]).map(([at, message]) => (at < 0 ? message : line(at, message))).join("\n") + "\n");
    return checkRunLog(path, options);
};

const checksIn = (result) => [...new Set(result.findings.map((finding) => finding.check))];

test("a clean log has no faults, across loop points and the loading screen", async () => {
    const result = await check(cleanEvents());
    assert.deepEqual(result.findings, []);
    assert.equal(result.chosen[0].build, "abc-1");
    assert.ok(loopsAt(34 * WINDOW_FRAMES) > 3);
});

const FAULTS = [
    ["long_frame", "frame long us=120000 update_us=110000 draw_us=1 present_us=1"],
    ["dropped_time", "script time_dropped us=400000"],
    ["held_picture", "stats fps=59.9 frames=60 slow=0 held=30 held_us=500000"],
    ["pose_absent", "pose absent object=tv frames=12 waited_for=st01_tv_00"],
    ["pose_held", "pose held object=tv frames=12 waited_for=st01_tv_00"],
    ["slow_read", "texture loaded name=pause_people_thumbs width=1 height=1 wait_us=1832000"],
    ["read_dropped", "textures bytes=1 loads=1 evictions=0 missing=0 retries=0 read_ahead_dropped=4"],
    ["heap_retry", "texture retry name=st01-02 reason=heap retries=1"],
    ["heap_retry", "music loaded_after_retry name=bgm tries=2"],
    ["card_animation", "animation read_from_card name=t_st13_limo_401_00a"],
    ["late_sound", "sound started name=gim_430 voice=0 at=1 waited_us=1192757"],
    ["lost_sound", "cue tick=900 kind=sound name=gim_343"],
    ["sound_gap", "sound window index=2 at=1 late=1 voices_max=1 gap_us_max=212000"],
    ["warning", "music out_of_memory name=bgm10_new"],
    ["warning", "sound dropped name=gim_434 reason=not_loaded"],
    ["warning", "sound dropped name=gim_434 reason=all_voices_busy"],
    ["warning", "script route_step_failed name=5:move:tv:0 tick=900"],
    ["warning", "script no_talk_row name=st06_m0000 tick=900"],
    ["warning", "script no_motion_row name=lamp"],
    ["warning", "music stopped name=bgm reason=end submitted=1"],
    ["warning", "save stored slot=0 script=st01-st01_root serial=1 ok=0"],
    ["new_kind", "script something_nobody_listed name=x"],
];

for (const [name, message] of FAULTS) {
    test(`${name} is found: ${message.split(" ").slice(0, 3).join(" ")}`, async () => {
        const result = await check([...cleanEvents(), [20.4, message]]);
        assert.deepEqual(checksIn(result), [name]);
        assert.equal(result.findings[0].scene, "st01_game000");
    });
}

test("music that starts late after its cue is found", async () => {
    const events = cleanEvents().map(([at, message]) => [message.startsWith("cue tick=60 ") ? 4.5 : at, message]);
    const result = await check(events);
    assert.deepEqual(result.findings.map((finding) => [finding.check, finding.detail]), [["late_music_start", "510 ms"]]);
});

test("music at another speed is found, with the speed", async () => {
    const result = await check(cleanEvents({ speed: 1.43, from: 12 }));
    assert.deepEqual(checksIn(result), ["music_speed"]);
    assert.match(result.findings.at(-1).detail, /^1\.43 times/);
});

test("a late music block is found once, where the count goes up", async () => {
    const events = cleanEvents().map(([at, message]) => [at, /music window .*index=(1\d|2\d|3\d) /.test(message) ? message.replace("late=0", "late=2") : message]);
    const result = await check(events);
    assert.deepEqual(result.findings.map((finding) => [finding.check, finding.detail]), [["late_music_block", "2 late"]]);
});

test("a route step with no done line and lost log lines are found", async () => {
    const result = await check([...cleanEvents(), [21, "script route_step_done name=3:trick:tv:0 tick=900"], [-1, "log dropped_bytes=512"]]);
    assert.deepEqual(result.findings.map((finding) => finding.what), ["step=2"]);
    const path = join(folder, "dropped.log");
    writeFileSync(path, [...cleanEvents().map(([at, message]) => line(at, message)), "log dropped_bytes=512"].join("\n"));
    assert.deepEqual(checksIn(await checkRunLog(path)), ["log_gap"]);
});

const FAST = [[15, "script fast_forward ticks_per_frame=8"]];
const STOPPED = [[25, "script reached tick=900 point=5"], [26, "script fast_forward ticks_per_frame=0"], [26.1, "script resumed"]];

test("a fast stretch is left out of the timing checks but still reports its errors", async () => {
    const timing = FAULTS.filter(([name]) => ["long_frame", "held_picture", "pose_absent", "late_sound", "sound_gap", "read_dropped", "slow_read"].includes(name)).map(([, message]) => [20.4, message]);
    const events = [...cleanEvents(), ...FAST, ...STOPPED, ...timing.filter(([, message]) => !message.startsWith("textures")), [20.6, "sound dropped name=gim_434 reason=all_voices_busy"], [20.7, "music out_of_memory name=bgm10_new"]];
    const result = await check(events);
    assert.deepEqual(result.findings.map((finding) => [finding.check, finding.what, finding.detail]), [["warning", "music out_of_memory name=bgm10_new", "in fast forward"]]);
});

test("music that stays fast after ff_until stops is found", async () => {
    const result = await check([...cleanEvents({ speed: 2.25, from: 10 }), ...FAST, [20, "script reached tick=900 point=5"], [20.1, "script resumed"]]);
    assert.deepEqual(checksIn(result), ["music_speed"]);
    assert.ok(result.findings.every((finding) => finding.at > 20));
});

test("a pose that began to wait in fast forward is not judged", async () => {
    const result = await check([...cleanEvents(), ...FAST, ...STOPPED, [27, "pose absent object=tv frames=90 waited_for=st01_tv_00"]]);
    assert.deepEqual(result.findings, []);
});

test("only the last launch is judged, and an earlier one without a clean exit is noted", async () => {
    const path = join(folder, "two.log");
    const first = [...cleanEvents(), [20, "music out_of_memory name=bgm10_new"]].toSorted((a, b) => a[0] - b[0]);
    writeFileSync(path, [...first, ...cleanEvents().toSorted((a, b) => a[0] - b[0])].map(([at, message]) => line(at, message)).join("\n"));
    const last = await checkRunLog(path);
    assert.deepEqual(last.findings, []);
    assert.ok(report(last).some((text) => text.startsWith("note: launch 1 ended without")));
    assert.equal((await checkRunLog(path, { launch: "all" })).findings.length, 1);
});

test("a log the sink split is read from its earlier part on", async () => {
    const path = join(folder, "split.log");
    const lines = [...cleanEvents(), [10, "music out_of_memory name=bgm10_new"]].toSorted((a, b) => a[0] - b[0]).map(([at, message]) => line(at, message));
    writeFileSync(`${path}.earlier`, lines.slice(0, 60).join("\n") + "\n");
    writeFileSync(path, ["log continued_after_bytes=1", ...lines.slice(60)].join("\n"));
    assert.deepEqual((await checkRunLog(path)).findings.map((finding) => finding.what), ["music out_of_memory name=bgm10_new"]);
});

test("a full run has to hold every chapter and the end", async () => {
    const short = await check(cleanEvents(), { isFull: true });
    assert.equal(short.findings.length, 18);
    const chapters = Array.from({ length: 18 }, (_, index) => [10 + index, `save chapter=${index + 1} script=x ok=1`]);
    const whole = await check([...cleanEvents(), ...chapters, [39, "script finished name=route tick=9"]], { isFull: true });
    assert.deepEqual(whole.findings, []);
});

test("an earlier log marks what is new, and a fault it shares still fails", async () => {
    const shared = [20, "music out_of_memory name=bgm10_new"];
    const earlier = await check([...cleanEvents(), shared, [22, "animation read_from_card name=t_a"]]);
    const now = await check([...cleanEvents(), shared, [21, "music out_of_memory name=bgm11_new"]]);
    const text = report(now, { earlier, videoStart: 5 }).join("\n");
    assert.match(text, /\[new\]  21\.000, video 0:00:16\.0, .*bgm11_new/);
    assert.match(text, /\[same\] 20\.000, .*bgm10_new/);
    assert.match(text, /gone  card_animation: 0, 1 in the earlier log/);
    assert.equal(now.findings.length, 2);
});

test("accepted lines need a known check and a root cause or finding", () => {
    assert.throws(() => readAccepted("warning script no_motion_row name=tv | it looks fine"), /names no root cause/);
    assert.throws(() => readAccepted("nothing script no_motion_row name=tv | root cause 333"), /no check and pattern/);
    const accepted = readAccepted(readFileSync(ACCEPTED_PATH, "utf8"));
    assert.ok(accepted.length > 0);
    assert.ok(accepted.every((rule) => !rule.line.split(" | ")[0].includes("*")));
});

test("an accepted line passes and is counted, and its neighbour does not", async () => {
    const result = await check([...cleanEvents(), [20, "script stored_only name=0xee"], [21, "script stored_only name=0x99"]]);
    assert.deepEqual(result.findings.map((finding) => finding.what), ["script stored_only name=0x99"]);
    assert.equal(result.acceptedCount, 1);
});

test("a line accepted in one set still fails in the other", async () => {
    const acceptedText = "warning@remastered script no_motion_row name=wine | root cause 480\n";
    const inSets = (...running) => [...cleanEvents(), ...running.map((set) => [0.003, `asset sets remastered=1 ds=1 running=ux0:data/ghosttrick/${set}`]), [20, "script no_motion_row name=wine"]];
    const faults = async (...running) => (await check(inSets(...running), { acceptedText })).findings.length;
    assert.equal(await faults("assets"), 0);
    assert.equal(await faults("assets_ds"), 1);
    assert.equal(await faults("assets", "assets_ds"), 1);
    assert.equal(await faults(), 1);
    assert.throws(() => readAccepted("warning@pc script no_motion_row name=wine | root cause 480"), /no check and pattern/);
});

test("the command exits 0, 1 and 2, and takes the video time from the recording", async () => {
    const run = (...options) => spawnSync(process.execPath, [TOOL_PATH, ...options], { encoding: "utf8" });
    const path = join(folder, "run.log");
    const recording = join(folder, "run.json");
    const table = join(folder, "run.tsv");
    writeFileSync(recording, JSON.stringify({ zeroIsProcessTimeUs: 2348637 }));
    await check(cleanEvents());
    assert.equal(run(path).status, 0);
    await check([...cleanEvents(), [20, "music out_of_memory name=bgm10_new"]]);
    const failed = run(path, "--recording", recording, "--table", table);
    assert.equal(failed.status, 1);
    assert.match(failed.stdout, /20\.000, video 0:00:18\.0/);
    assert.equal(readFileSync(table, "utf8").trim().split("\n").length, 2);
    writeFileSync(path, line(0, "--- launch") + "\n");
    assert.equal(run(path).status, 2);
    assert.equal(run(join(folder, "none.log")).status, 2);
    assert.equal(run().status, 2);
});

test("every check has a fault that reaches it", () => {
    const tested = new Set([...FAULTS.map(([name]) => name), "late_music_start", "late_music_block", "music_speed", "route", "log_gap", "not_full"]);
    assert.deepEqual(Object.keys(CHECKS).filter((name) => !tested.has(name)), []);
    assert.equal(clock(3725.04), "1:02:05.0");
});

test("the tool reads a day of log lines in well under a minute", async () => {
    const path = join(folder, "long.log");
    const many = Array.from({ length: 300000 }, (_, index) => line(10 + index / 10, `frame_change object=tv from=${index} to=1 passed_over=0`));
    writeFileSync(path, [...cleanEvents().slice(0, 9).map(([at, message]) => line(at, message)), ...many].join("\n"));
    const started = performance.now();
    execFileSync(process.execPath, [TOOL_PATH, path]);
    assert.ok(performance.now() - started < 15000);
});
