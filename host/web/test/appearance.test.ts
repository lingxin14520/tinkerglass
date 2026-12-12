import { test } from "node:test";
import assert from "node:assert/strict";
import { defaults, encodeArt, decodeArt, ICON, PORTRAIT } from "../src/lib/appearance.ts";

test("the factory look is optional to override, each asset survives the round trip", () => {
  assert.equal(decodeArt(null).name, "Tinkerglass");
  for (let flags = 0; flags < 8; flags++) {
    const art = { ...defaults(), name: "deepsek", reduced: !!(flags & 4),
      icon: flags & 1 ? new Uint8Array(ICON).fill(255) : null,
      portrait: flags & 2 ? new Uint8Array(PORTRAIT).fill(75) : null };
    const encoded = encodeArt(art);
    assert.equal(encoded[4], flags);
    assert.deepEqual(decodeArt(encoded), art);
    assert.throws(() => decodeArt(encoded.slice(0,-1)));
  }
});

test("reject empty, unsafe or oversized fields and unknown artwork revisions", () => {
  for (const name of ["", "   ", "中文", "X\tY", "a".repeat(20)]) assert.throws(() => encodeArt({...defaults(), name}));
  assert.throws(() => encodeArt({...defaults(), icon: new Uint8Array(4)}));
  const bytes = encodeArt(defaults());
  bytes[4] = 8;
  assert.throws(() => decodeArt(bytes));
  bytes[4] = 0;
  bytes[3] = 50;
  assert.throws(() => decodeArt(bytes));
});
