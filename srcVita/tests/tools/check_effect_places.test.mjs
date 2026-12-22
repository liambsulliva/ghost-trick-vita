import assert from "node:assert/strict";
import { test } from "node:test";
import { pixelsApart, readEffects } from "./check_effect_places.mjs";

const movieAt = (name, places, ticks = 1) =>
  [`fxmovie ${name} ${ticks} 0 0 -1 1`, "fxpiece 0 0 0 1 1 0 0 1 1", ...places.map((place) => (place ? `fxframe 0 1 ${place[0]} ${place[1]} ${place[0] + 8} ${place[1]} ${place[0] + 8} ${place[1] + 8} ${place[0]} ${place[1] + 8}` : "fxframe 0 0 0 0 0 0 0 0 0 0"))].join("\n");

const apart = (places, wanted) => {
  const { movies } = readEffects(`${movieAt("new", places)}\n${movieAt("old", wanted)}`);
  return pixelsApart(movies.get("new"), movies.get("old"));
};

const path = Array.from({ length: 40 }, (_, tick) => [tick * 2, 0]);

test("an effect in the cartridge's place is no pixels from it", () => assert.equal(apart(path, path), 0));

test("an effect that sits too low is as many pixels from it", () => assert.equal(apart(path.map(([x]) => [x, 46]), path), 46));

test("an effect that drifts twice as far is found", () => assert.ok(apart(path.map(([x]) => [x * 2, 0]), path) > 6));

test("a sheet that starts a few ticks early is in its place", () => assert.equal(apart(path, [null, null, null, ...path]), 0));

test("an effect reads its movie from its row", () => {
  const { movieOfEffect } = readEffects("effect 253 movie smoke 0");
  assert.equal(movieOfEffect.get("253"), "smoke");
});
