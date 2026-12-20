import { readdirSync, readFileSync } from "node:fs";
import { join } from "node:path";

const [folder, mostSeconds] = process.argv.slice(2);
const parts = readdirSync(folder).filter((name) => /^part_\d+\.txt$/.test(name)).sort();
const scenes = new Map();
const late = new Map();
const holds = [];
for (const part of parts) {
    for (const line of readFileSync(join(folder, part), "utf8").split("\n")) {
        const fields = line.split(" ");
        if (fields[0] === "hold") {
            const us = Number(fields[3].slice(3));
            const scene = scenes.get(fields[2]) ?? { us: 0, holds: 0, longest: 0 };
            scene.us += us;
            scene.holds += 1;
            scene.longest = Math.max(scene.longest, us);
            scenes.set(fields[2], scene);
            holds.push(us);
        } else if (fields[0] === "late") {
            const kind = fields[4].endsWith("=-1") ? "never planned" : Number(fields[4].split("=")[1]) > 60 ? "planned long ago" : "planned lately";
            late.set(kind, (late.get(kind) ?? 0) + 1);
        }
    }
}
const total = holds.reduce((sum, us) => sum + us, 0);
for (const [name, scene] of [...scenes].sort((a, b) => b[1].us - a[1].us).slice(0, 12)) {
    console.log(`${(scene.us / 1e6).toFixed(1)} s in ${scene.holds} holds, longest ${(scene.longest / 1e6).toFixed(2)} s, ${name}`);
}
console.log([...late].map(([kind, count]) => `${kind} ${count}`).join(", "));
console.log(`holds ${holds.length}, over 0.1 s ${holds.filter((us) => us > 100000).length}, total ${(total / 1e6).toFixed(1)} s`);
if (mostSeconds !== undefined && total / 1e6 > Number(mostSeconds)) {
    console.error(`FAIL the picture stands still for longer than ${mostSeconds} s`);
    process.exit(1);
}
