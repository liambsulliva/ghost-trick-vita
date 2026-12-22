// compares where both baked sets draw each effect: node check_effect_places.mjs <remastered set> <ds set>
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { inflateRawSync } from "node:zlib";
import { pathToFileURL } from "node:url";

//* redrawn art overlaps the cartridge's by a few pixels, and some sheets start up to 8 ticks early
const MOST_PIXELS_APART = 6;
const MOST_TICKS_EARLY = 8;
//* on PC the guitar's notes drift twice as far (4:31.8), and the meteor follows the shift its own sheet gives
const APART_IN_THE_REMASTER = new Map([["86", 31], ["248", 12]]);

export const readEffects = (text) => {
  const movies = new Map();
  const movieOfEffect = new Map();
  let movie = null;
  text.split("\n").forEach((line) => {
    const words = line.trim().split(/\s+/);
    if (words[0] === "effect" && words.includes("movie")) {
      movieOfEffect.set(words[1], words[words.indexOf("movie") + 1]);
    } else if (words[0] === "fxmovie") {
      movie = { ticksPerFrame: Number(words[2]), pieces: [], frames: [] };
      movies.set(words[1], movie);
    } else if (words[0] === "fxpiece") {
      movie.pieces.push(words.slice(1).map(Number));
    } else if (words[0] === "fxframe") {
      movie.frames.push(words.slice(1).map(Number));
    }
  });
  return { movies, movieOfEffect };
};

const leftAndTop = (movie, tick) => {
  const frame = movie.frames[Math.floor(tick / movie.ticksPerFrame)];
  if (!frame || frame[1] === 0) return null;
  const [first, count, x0, y0, x1, y1, , , x3, y3] = frame;
  const points = movie.pieces.slice(first, first + count).flatMap(([, , , , , s0, t0, s1, t1]) =>
    [[s0, t0], [s1, t0], [s1, t1], [s0, t1]].map(([s, t]) => [x0 + (x1 - x0) * s + (x3 - x0) * t, y0 + (y1 - y0) * s + (y3 - y0) * t]),
  );
  return [Math.min(...points.map(([x]) => x)), Math.min(...points.map(([, y]) => y))];
};

const middleOf = (values) => values.toSorted((a, b) => a - b)[values.length >> 1];

export const pixelsApart = (movie, original) => {
  const length = Math.min(movie.frames.length * movie.ticksPerFrame, original.frames.length * original.ticksPerFrame);
  const ticks = Array.from({ length: Math.floor(length) }, (_, tick) => tick);
  const places = ticks.map((tick) => leftAndTop(movie, tick));
  const originals = Array.from({ length: Math.floor(length) + MOST_TICKS_EARLY }, (_, tick) => leftAndTop(original, tick));
  const distances = Array.from({ length: MOST_TICKS_EARLY + 1 }, (_, early) => {
    const pairs = ticks.filter((tick) => places[tick] && originals[tick + early]).map((tick) => [places[tick], originals[tick + early]]);
    if (pairs.length === 0) return null;
    return Math.max(...[0, 1].map((axis) => Math.abs(middleOf(pairs.map(([place, wanted]) => place[axis] - wanted[axis])))));
  }).filter((distance) => distance !== null);
  return distances.length === 0 ? null : Math.min(...distances);
};

const readSet = (folder) => {
  const bytes = readFileSync(join(folder, "scripts", "effects.txt"));
  return readEffects((bytes.subarray(0, 4).toString() === "GPK1" ? inflateRawSync(bytes.subarray(8)) : bytes).toString());
};

const main = ([remasteredFolder, dsFolder]) => {
  const remastered = readSet(remasteredFolder);
  const original = readSet(dsFolder);
  const rows = [...remastered.movieOfEffect].flatMap(([id, name]) => {
    const movie = remastered.movies.get(name);
    const wanted = original.movies.get(original.movieOfEffect.get(id));
    const apart = movie && wanted ? pixelsApart(movie, wanted) : null;
    return apart === null ? [] : [{ id, name, apart }];
  });
  const failures = rows.filter(({ id, apart }) => apart > (APART_IN_THE_REMASTER.get(id) ?? MOST_PIXELS_APART)).sort((a, b) => b.apart - a.apart);
  process.stdout.write(`effects compared ${rows.length}\n`);
  failures.forEach(({ id, name, apart }) => process.stdout.write(`FAIL effect ${id} ${name} is ${apart.toFixed(1)} pixels from the cartridge's place\n`));
  process.exitCode = failures.length > 0 || rows.length === 0 ? 1 : 0;
};

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) main(process.argv.slice(2));
