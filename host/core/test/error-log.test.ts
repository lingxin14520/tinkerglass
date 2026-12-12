import assert from "node:assert/strict";
import { test } from "node:test";
import { errorLog } from "../src/error-log.ts";
import type { TgdStatus } from "../src/tgd.ts";

const session = { running: true, info: "tgd=17 ui=18 started=555 healthy=1", health: "pid=18 loaded=6 expected=6 frames=9 t=30" };
const info = { created: "2026-12-12T17:00:00.000Z", client: "web test", firmware: "01.00.1600",
  status: { session, version: "0.4.16", tree: "private" } as unknown as TgdStatus };
const start = "2026-12-12T16:00:00.000Z I tgd[17] boot: starting dji_glasses with 6 module(s)";
const crash = "2026-12-12T15:00:00.000Z E tgd[17] killed by signal 11 lib=/system/lib64/libapp_util.so offset=0x1acd94 symbol=example+0x30";
const warning = "2026-12-12T16:01:02.003Z W core.display[18] screencap: popup snapshot unavailable, retry";

test("error export separates reused PIDs, keeps UTC and full error details, and handles a date change", () => {
  const result = errorLog([crash, start, warning].join("\r\n"), info);
  assert.match(result, /本次启动 2026-12-13 00:00:00.000  ERR 0  WRN 1/);
  assert.match(result, /历史记录  ERR 1  WRN 0/);
  assert.ok(result.includes(crash) && result.includes(warning) && result.includes("00:01:02.003"));
  assert.ok(result.indexOf(warning) < result.indexOf(crash));
  assert.ok(!result.includes("private"));
});
test("pre-health errors, unknown boundaries, empty logs and zero counts", () => {
  assert.match(errorLog([start, crash, warning].join("\n"), info, "en"), /Current session .*ERR 1  WRN 1/);
  assert.match(errorLog([start, start.replace("[17]", "[22]"), warning].join("\n"), info), /无法确认/);
  assert.match(errorLog(start, info), /ERR 0  WRN 0/);
  assert.match(errorLog(warning, { ...info, status: null }), /无法确认/);
  assert.throws(() => errorLog("(unreadable)", info));
});
