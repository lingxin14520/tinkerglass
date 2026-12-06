import assert from "node:assert/strict";
import { test } from "node:test";
import "../src/commands.ts";
import { twoWord } from "../src/registry.ts";

test("a registered two-word command is told from a command with an argument", () => {
  assert.equal(twoWord("screencast", ["stop"]), true);
  assert.equal(twoWord("screencast", []), false);
  assert.equal(twoWord("screencast", ["--discover"]), false);
  assert.equal(twoWord("network", ["status"]), false);
});
