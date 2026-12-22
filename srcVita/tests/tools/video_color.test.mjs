import assert from "node:assert/strict";
import { execFileSync, spawnSync } from "node:child_process";
import { mkdtempSync, readdirSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { after, test } from "node:test";
import { fileURLToPath } from "node:url";
import { commonColors, filterFor, framesOf, middleColor, videoNamed, WALKTHROUGHS } from "../../tools/video_color.mjs";

const TOOLS = fileURLToPath(new URL("../../tools", import.meta.url));
const BUTTON_ORANGE = [232, 85, 0];
const BOX = [8, 8, 16, 16];
const folder = mkdtempSync(join(tmpdir(), "video_color_"));
const hasFfmpeg = spawnSync("ffmpeg", ["-version"]).status === 0;
after(() => rmSync(folder, { recursive: true }));

const isNear = (read, wanted) => read.every((value, channel) => Math.abs(value - wanted[channel]) <= 4);

const clipLikeTheWalkthroughs = () => {
    const path = join(folder, "clip.mp4");
    execFileSync("ffmpeg", ["-v", "error", "-y", "-f", "lavfi", "-i", "color=0xE85500:s=64x64:r=30:d=1,format=rgb24", "-vf", "scale=out_color_matrix=bt601:out_range=tv,format=yuv420p", "-c:v", "libx264", "-qp", "8", "-bsf:v", "h264_metadata=colour_primaries=1:transfer_characteristics=1:matrix_coefficients=1", path]);
    return path;
};

test("both walkthroughs are read with BT.601", () => {
    assert.deepEqual(Object.values(WALKTHROUGHS).map(({ matrix }) => matrix), ["bt601", "bt601"]);
    assert.match(filterFor("bt601", BOX), /^scale=in_color_matrix=bt601:in_range=tv:out_range=pc,format=rgb24,crop=16:16:8:8$/);
});

test("another file needs its matrix named", () => {
    assert.throws(() => videoNamed("other.mp4"), /--matrix/);
    assert.equal(videoNamed("other.mp4", "bt709").matrix, "bt709");
});

test("a BT.601 clip with a BT.709 label gives its true color only through BT.601", { skip: !hasFfmpeg }, () => {
    const path = clipLikeTheWalkthroughs();
    const [right] = framesOf(videoNamed(path, "bt601"), 0.5, BOX);
    const [wrong] = framesOf(videoNamed(path, "bt709"), 0.5, BOX);
    assert.ok(isNear(middleColor(right), BUTTON_ORANGE), String(middleColor(right)));
    assert.ok(!isNear(middleColor(wrong), BUTTON_ORANGE), String(middleColor(wrong)));
    assert.ok(isNear(commonColors(right)[0].color, BUTTON_ORANGE));
});

test("no tool that reads a walkthrough uses BT.709", () => {
    const readers = readdirSync(TOOLS, { recursive: true }).filter((name) => /\.(py|mjs|js|sh)$/.test(name) && !name.endsWith("video_color.mjs")).filter((name) => /_longplay_/.test(readFileSync(join(TOOLS, name), "utf8")));
    assert.ok(readers.length > 0);
    readers.forEach((name) => {
        const source = readFileSync(join(TOOLS, name), "utf8");
        assert.doesNotMatch(source, /bt709/i, name);
        assert.match(source, /bt601/, name);
    });
});
