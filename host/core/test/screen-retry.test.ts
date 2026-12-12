import assert from "node:assert/strict";
import { test } from "node:test";
import type { Device } from "../src/device.ts";
import { screenshot } from "../src/screen.ts";

test("a busy popup gets one fresh capture, never a loop or a stale file", async () => {
  const busy = "popup snapshot unavailable, retry";
  let requests = 0, pulls = 0, replies = [busy, "ok"];
  const dev = {
    async sh(cmd: string) {
      if (cmd.startsWith("rm -f")) { requests++; return { out: "" }; }
      return { out: replies.shift() ?? "unexpected" };
    },
    async pull() { pulls++; return new Uint8Array(960 * 540 * 4); },
  } as unknown as Device;
  assert.equal((await screenshot(dev, { scale: 2 })).w, 960);
  assert.equal(requests, 2);
  replies = [busy, busy];
  await assert.rejects(screenshot(dev), /popup snapshot unavailable/);
  assert.equal(requests, 4);
  replies = ["no framebuffer"];
  await assert.rejects(screenshot(dev), /no framebuffer/);
  assert.equal(requests, 5);
  assert.equal(pulls, 1);
});
