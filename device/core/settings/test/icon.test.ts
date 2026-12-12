import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";

test("More launches the settings console with a native premultiplied icon", () => {
  const root = new URL("../", import.meta.url);
  const manifest = JSON.parse(readFileSync(new URL("mod.json", root), "utf8"));
  const entry = manifest.menu[0];
  assert.equal(entry.label, "Tinkerglass");
  assert.equal(entry.subtitle, "G3 Control Center");
  assert.equal(entry.run, "tinkerglass_settings");
  assert.ok(manifest.assets.includes(entry.icon));
  const data = readFileSync(new URL(entry.icon, root));
  assert.equal(data.toString("ascii", 0, 4), "NC01");
  assert.equal(data.readUInt32LE(4), 104);
  assert.equal(data.readUInt32LE(8), 104);
  const pixels = data.subarray(12);
  assert.equal(pixels.length, 104 * 104 * 4);
  assert.equal(pixels[3], 0);
  assert.equal(pixels[4 * (52 * 104 + 52) + 3], 255);
  for (let i = 0; i < pixels.length; i += 4) {
    assert.ok(Math.max(pixels[i], pixels[i + 1], pixels[i + 2]) <= pixels[i + 3]);
  }
});
