import { execFileSync } from "node:child_process";
import { existsSync, writeFileSync } from "node:fs";
import { homedir } from "node:os";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { parseArgs } from "node:util";

const USAGE = `usage: node video_color.mjs pc|ds|<file> <seconds> <x,y,width,height> [--follow seconds] [--png file] [--matrix bt601|bt709]
       node video_color.mjs --check

Prints the commonest colors in one box of a frame, in the video's own pixels.
--follow prints the box's middle color for each frame, with runs counted.
--check reads two known colors to prove the matrix.`;

//! both walkthroughs hold BT.601 color under a BT.709 label, so a plain ffmpeg or player reads them wrong
export const WALKTHROUGHS = {
    pc: { file: "pc_longplay_720p60.mp4", matrix: "bt601", rate: 60 },
    ds: { file: "ds_longplay_360p30.mp4", matrix: "bt601", rate: 30 },
};
const FOLDERS = [process.env.GHOST_TRICK_RECORDINGS, join(homedir(), "ghost-trick-recordings"), fileURLToPath(new URL("../../extracted/reference", import.meta.url))].filter(Boolean);
//* the Rewind Time button's art is (232, 85, 0), and native's look for a dead body is (78, 38, 218)
const KNOWN_COLORS = [
    { video: "pc", seconds: 860.62, box: [500, 330, 30, 6], color: [232, 85, 0] },
    { video: "ds", seconds: 706, box: [410, 276, 40, 8], color: [78, 38, 218] },
];
const MOST_OFF = 6;
const BIN = 6;

const middleOf = (values) => values.sort((a, b) => a - b)[values.length >> 1];

export const videoNamed = (name, matrix) => {
    const known = WALKTHROUGHS[name];
    if (known === undefined) {
        if (matrix === undefined) {
            throw new Error(`${name} isn't one of the walkthroughs, so say how it was encoded with --matrix`);
        }
        return { path: name, matrix, rate: 60 };
    }
    const path = FOLDERS.map((folder) => join(folder, known.file)).find(existsSync);
    if (path === undefined) {
        throw new Error(`${known.file} isn't in ${FOLDERS.join(" or ")}`);
    }
    return { path, matrix: matrix ?? known.matrix, rate: known.rate };
};

export const filterFor = (matrix, [x, y, width, height]) => `scale=in_color_matrix=${matrix}:in_range=tv:out_range=pc,format=rgb24,crop=${width}:${height}:${x}:${y}`;

const readFrames = ({ path, matrix }, seconds, box, count, output) => execFileSync("ffmpeg", ["-v", "error", "-threads", "2", "-ss", String(seconds), "-i", path, "-frames:v", String(count), "-vf", filterFor(matrix, box), ...output], { maxBuffer: 2 ** 30 });

export const framesOf = (video, seconds, box, count = 1) => {
    const bytes = readFrames(video, seconds, box, count, ["-f", "rawvideo", "-"]);
    const size = box[2] * box[3] * 3;
    return Array.from({ length: Math.floor(bytes.length / size) }, (_, index) => bytes.subarray(index * size, (index + 1) * size));
};

export const middleColor = (frame) => [0, 1, 2].map((channel) => middleOf(Array.from({ length: frame.length / 3 }, (_, pixel) => frame[pixel * 3 + channel])));

export const commonColors = (frame, most = 8) => {
    const bins = new Map();
    for (let index = 0; index < frame.length; index += 3) {
        const color = [frame[index], frame[index + 1], frame[index + 2]];
        const key = color.map((value) => Math.round(value / BIN)).join();
        const bin = bins.get(key) ?? { count: 0, sum: [0, 0, 0] };
        bin.count += 1;
        bin.sum = bin.sum.map((value, channel) => value + color[channel]);
        bins.set(key, bin);
    }
    return [...bins.values()].sort((a, b) => b.count - a.count).slice(0, most).map(({ count, sum }) => ({ count, color: sum.map((value) => Math.round(value / count)) }));
};

const runsOf = (colors) => colors.reduce((runs, color) => {
    const text = color.join();
    if (runs.at(-1)?.text === text) {
        runs.at(-1).count += 1;
        return runs;
    }
    return [...runs, { text, count: 1 }];
}, []);

const checkKnownColors = () => KNOWN_COLORS.map(({ video, seconds, box, color }) => {
    const read = middleColor(framesOf(videoNamed(video), seconds, box)[0]);
    const isRight = read.every((value, channel) => Math.abs(value - color[channel]) <= MOST_OFF);
    console.log(`${video} at ${seconds} s reads ${read.join()}, and the game's color is ${color.join()}: ${isRight ? "right" : "wrong"}`);
    return isRight;
}).every(Boolean);

const main = () => {
    const { values, positionals } = parseArgs({ allowPositionals: true, options: { follow: { type: "string" }, png: { type: "string" }, matrix: { type: "string" }, check: { type: "boolean", default: false }, help: { type: "boolean", default: false } } });
    if (values.check) {
        return checkKnownColors() ? 0 : 1;
    }
    const box = positionals[2]?.split(",").map(Number);
    if (values.help || positionals.length !== 3 || box.length !== 4 || box.some((value) => !Number.isInteger(value))) {
        console.log(USAGE);
        return values.help ? 0 : 2;
    }
    const video = videoNamed(positionals[0], values.matrix);
    const seconds = Number(positionals[1]);
    if (values.png !== undefined) {
        writeFileSync(values.png, readFrames(video, seconds, box, 1, ["-f", "image2pipe", "-c:v", "png", "-"]));
    }
    if (values.follow !== undefined) {
        const frames = framesOf(video, seconds, box, Math.round(Number(values.follow) * video.rate));
        console.log(runsOf(frames.map(middleColor)).map(({ text, count }) => `${text} x${count}`).join("  "));
        return 0;
    }
    commonColors(framesOf(video, seconds, box)[0]).forEach(({ color, count }) => console.log(`${color.join().padEnd(12)} ${count}`));
    return 0;
};

if (process.argv[1] !== undefined && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
    try {
        process.exitCode = main();
    } catch (error) {
        console.error(error.message);
        process.exitCode = 2;
    }
}
