import assert from "node:assert/strict";
import { test } from "node:test";
import { RemoteSession } from "../src/lib/remote-session.ts";

test("live frames, input and PNG use a single serial ADB session; pause releases it", { timeout: 2000 }, async () => {
  const done = Promise.withResolvers<void>();
  const log: string[] = [];
  const remote = new RemoteSession<string>(async work => {
    log.push("open");
    await work("selected");
    log.push("close");
  }, () => 1, done.reject, busy => { if (!busy) done.resolve(); });
  let frames = 0;
  remote.play(async device => {
    assert.equal(device, "selected");
    log.push("frame");
    if (++frames === 2) {
      remote.run(async () => { log.push("key"); });
      remote.run(async () => { log.push("PNG"); remote.pause(); });
    }
  });
  await done.promise;
  assert.deepEqual(log, ["open", "frame", "frame", "key", "PNG", "close"]);
});

test("a failed connection stops live capture; retry opens a new one", { timeout: 2000 }, async () => {
  const failed = Promise.withResolvers<unknown>();
  const retry = Promise.withResolvers<void>();
  let tries = 0;
  const remote = new RemoteSession<number>(async work => {
    if (++tries === 1) throw Error("ADB busy");
    await work(tries);
  }, () => 1, failed.resolve, () => {});
  remote.play(async () => assert.fail("failed stream must not restart"));
  assert.match(String(await failed.promise), /ADB busy/);
  remote.run(async device => { assert.equal(device, 2); retry.resolve(); });
  await retry.promise;
  remote.close();
});

test("leaving the screen cancels a pending key and a late first frame", { timeout: 2000 }, async () => {
  const opened = Promise.withResolvers<void>();
  const done = Promise.withResolvers<void>();
  let used = 0;
  const remote = new RemoteSession(async work => {
    await opened.promise;
    await work({});
  }, () => 1, done.reject, busy => { if (!busy) done.resolve(); });
  remote.play(async () => { used++; });
  remote.run(async () => { used++; });
  remote.close();
  opened.resolve();
  await done.promise;
  assert.equal(used, 0);
});
