import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { linuxC } from "../../../host/testing.ts";

const { after, before, test } = linuxC;

const HERE = dirname(fileURLToPath(import.meta.url));
const TMP = mkdtempSync(join(tmpdir(), "screencast-status-"));
const BIN = join(TMP, "status_driver");

before(() => {
  execFileSync("cc", ["-O1", "-Wall", "-Wextra", "-Werror", "-std=gnu11", "-o", BIN, resolve(HERE, "status_driver.c"), resolve(HERE, "../bridge/status.c")], { stdio: "inherit" });
});
after(() => rmSync(TMP, { recursive: true, force: true }));

function ask(mode: string) {
  const [json, ids, trace] = execFileSync(BIN, [mode], { timeout: 10000 }).toString().trim().split("\n");
  return { status: JSON.parse(json), raw: json, ids, trace };
}

const WIFI_KEYS = ["link", "mode", "band", "channel", "rssi_dbm", "link_mbps", "signal_error"];

function checkStatus(s: any) {
  assert.equal(Number.isInteger(s.schema), true);
  assert.match(s.version, /^[\x20-\x7e]{1,40}$/);
  assert.equal(Number.isInteger(s.uptime_s) && s.uptime_s >= 0, true);
  assert.deepEqual(s.sources, ["liveview", "hevc"]);
  assert.ok(s.sources.includes(s.source));
  assert.ok(["h264", "hevc"].includes(s.codec));
  for (const k of ["width", "height", "fps", "kbit_s", "target_kbit_s"]) {
    assert.ok(k in s, k);
    if (s[k] !== null) assert.equal(Number.isFinite(s[k]), true, k);
  }
  for (const k of ["drops", "stale_drops", "write_ms_max", "clients", "https"]) assert.equal(Number.isInteger(s[k]) && s[k] >= 0, true, k);
  assert.ok(s.clients === 0 || s.clients === 1);
  assert.equal(typeof s.busy, "boolean");
  assert.deepEqual(Object.keys(s.wifi), WIFI_KEYS);
  const w = s.wifi;
  assert.ok(w.rssi_dbm === null || (w.rssi_dbm >= -127 && w.rssi_dbm <= 0));
  assert.ok(["2.4", "5", "6", null].includes(w.band));
  assert.ok(w.signal_error === null || typeof w.signal_error === "string");
}

test("/status: an idle bridge answers with the whole schema, nulls where nothing is known, and no recent link reading", () => {
  const { status, ids } = ask("idle");
  checkStatus(status);
  assert.deepEqual([status.schema, status.source, status.codec, status.clients, status.busy, status.https], [1, "liveview", "h264", 0, false, 0]);
  assert.deepEqual([status.width, status.fps, status.kbit_s, status.target_kbit_s, status.source_fps, status.control], [null, null, null, null, null, false]);
  assert.deepEqual([status.wifi.rssi_dbm, status.wifi.signal_error], [null, "no recent reading"]);
  assert.equal(ids, "0 1 -1");
});

test("/status: a streaming bridge reports its source, rates, drops and the wifi object `network signal` printed", () => {
  const { status } = ask("streaming");
  checkStatus(status);
  assert.deepEqual([status.source, status.codec, status.width, status.height, status.fps, status.kbit_s, status.target_kbit_s],
    ["hevc", "hevc", 1920, 1080, 50, 8120, 8000]);
  assert.deepEqual([status.drops, status.stale_drops, status.write_ms_max, status.clients, status.busy, status.https], [3, 2, 9, 1, true, 47803]);
  assert.deepEqual([status.wifi.link, status.wifi.mode, status.wifi.band, status.wifi.channel, status.wifi.rssi_dbm, status.wifi.link_mbps], ["wifi", "ap", "2.4", 6, -52, 72]);
  assert.equal(status.uptime_s, 812);
  assert.deepEqual([status.source_fps, status.enc_fps, status.enc_mbit, status.control], [50, 30, 8, true]);
});

test("/status: a link reading older than 6 s is not reported; an idle bridge names its configured source", () => {
  const { status } = ask("stale");
  checkStatus(status);
  assert.equal(status.wifi.rssi_dbm, null);
  assert.deepEqual([status.source, status.codec, status.target_kbit_s], ["hevc", "hevc", 8000]);
});

test("/status: output of the network program that is not one JSON object is ignored", () => {
  const { status } = ask("badwifi");
  assert.equal(status.wifi.rssi_dbm, null);
});

test("/status: a session process that dies with the HEVC encoder open turns the encoder off for the bridge's run", () => {
  const { status, trace } = ask("fallback");
  checkStatus(status);
  // another process's death and an orderly close change nothing; a death with the encoder open does, once
  const [other, before, orderly, died, again, hevc, liveview] = trace.split(" ").map(Number);
  assert.deepEqual([other, before, orderly, died, again], [0, 1, 0, 1, 0]);
  assert.deepEqual([hevc, liveview], [0, 0]);
  // idle, the configured HEVC source reads as what a viewer would get now
  assert.deepEqual([status.fallback, status.source, status.codec, status.target_kbit_s], ["enc_failed", "liveview", "h264", null]);
});

test("/status: fallback is null while the encoder has not failed", () => {
  for (const mode of ["idle", "streaming", "stale"]) assert.equal(ask(mode).status.fallback, null, mode);
});

test("enc_judge: a key frame over 10 frames of the bitrate or under half the offered frames out is bad; re-exec is capped", () => {
  const { status, trace } = ask("judge");
  // WAIT=0 OK=1 BIG_IDR=2 SLOW=3
  const [early, bigIdr, healthy, slow, sleeping, bigOk, due, busy, capped, fine] = trace.split(" ").map(Number);
  assert.deepEqual([early, bigIdr, healthy, slow, sleeping, bigOk], [0, 2, 1, 3, 1, 0]);
  assert.deepEqual([due, busy, capped, fine], [1, 0, 0, 0]);
  assert.deepEqual([status.fallback, status.codec], ["enc_slow", "h264"]);
});

test("source_paused: no frame for over 1 s since the last one is a pause; no frame yet is not", () => {
  const [none, short, long, clock] = ask("pause").trace.split(" ").map(Number);
  assert.deepEqual([none, short, long, clock], [0, 0, 1, 0]);
});

test("bridge_exec_self: the same pid, and the process keeps its name (bridge_alive and the menu toggle find it by that name)", () => {
  const [before, after, comm] = execFileSync(BIN, ["reexec"], { timeout: 10000 }).toString().trim().split(" ");
  assert.equal(after, before);
  assert.equal(comm, "status_driver");
});
