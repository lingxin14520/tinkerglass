import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { linuxC } from "../../../host/testing.ts";
import { device } from "../../../host/core/src/contract.ts";
import manifest from "../mod.json" with { type: "json" };

const { after, before, test } = linuxC;

const HERE = dirname(fileURLToPath(import.meta.url));
const BRIDGE = resolve(HERE, "../bridge");
const SDK = resolve(HERE, "../../../device/sdk");
const TMP = mkdtempSync(join(tmpdir(), "screencast-control-"));
const BIN = join(TMP, "control_driver");

before(() => {
  execFileSync("cc", ["-O1", "-Wall", "-Wextra", "-Werror", "-std=gnu11", "-I", SDK, "-o", BIN, resolve(HERE, "control_driver.c"),
    join(BRIDGE, "control.c"), join(BRIDGE, "http.c"), join(BRIDGE, "cast_config.c")], { stdio: "inherit" });
});
after(() => rmSync(TMP, { recursive: true, force: true }));

const run = (...args: string[]) => execFileSync(BIN, args, { timeout: 10000, env: { ...process.env, TG_CONFIG_FILE: join(TMP, "screencast.conf") } }).toString().trim();

test("POST /control: frame rate and bitrate, each optional, within the contract's limits", () => {
  assert.equal(run("parse", "POST /control?fps=30&mbit=6"), "fps 30 mbit 6 stop 0 link_down 0");
  assert.equal(run("parse", "POST /control?mbit=2"), "fps -1 mbit 2 stop 0 link_down 0");
  assert.equal(run("parse", `POST /control?fps=${device.hevc_enc.fps_max}`), `fps ${device.hevc_enc.fps_max} mbit -1 stop 0 link_down 0`);
  assert.match(run("parse", `POST /control?fps=${device.hevc_enc.fps_max + 1}`), /^refused: fps must be/);
  assert.match(run("parse", "POST /control?fps=0"), /^refused: fps must be/);
  assert.match(run("parse", `POST /control?mbit=${device.hevc_enc.mbit_max + 1}`), /^refused: mbit must be/);
  assert.match(run("parse", "POST /control?fps=3x"), /^refused: fps/);
  assert.match(run("parse", "POST /control"), /^refused: nothing to change/);
});

test("POST /control: stop, optionally with the network down; network=down alone is refused", () => {
  assert.equal(run("parse", "POST /control?stop=1"), "fps -1 mbit -1 stop 1 link_down 0");
  assert.equal(run("parse", "POST /control?stop=1&network=down"), "fps -1 mbit -1 stop 1 link_down 1");
  assert.match(run("parse", "POST /control?network=down"), /^refused: network=down only with stop=1/);
  assert.match(run("parse", "POST /control?stop=1&network=up"), /^refused: network must be down/);
  assert.match(run("parse", "POST /control?stop=2"), /^refused: stop must be 1/);
});

test("/control answers POST only, and POST nothing else (a prefetch or a link never stops the bridge)", () => {
  assert.equal(run("parse", "GET /control?stop=1"), "route 1");
  assert.equal(run("parse", "POST /stream"), "route 1");
  assert.equal(run("parse", "POST /status"), "route 1");
});

test("the settings in effect: an override replaces the mod's setting field by field", () => {
  assert.deepEqual(run("effective").split("\n"), ["24 4", "50 12"]);
});

test("the mod's settings: enc_fps is read and clamped, defaults from the contract", () => {
  writeFileSync(join(TMP, "screencast.conf"), "");
  assert.equal(run("config"), `${device.hevc_enc.screen_fps} ${device.hevc_enc.mbit_default}`);
  writeFileSync(join(TMP, "screencast.conf"), "enc_fps=24\nenc_mbit=6\n");
  assert.equal(run("config"), "24 6");
  writeFileSync(join(TMP, "screencast.conf"), "enc_fps=500\n");
  assert.equal(run("config"), `${device.hevc_enc.fps_max} ${device.hevc_enc.mbit_default}`);
  assert.equal(manifest.config.enc_mbit.default, device.hevc_enc.mbit_default);
  assert.equal(manifest.config.enc_fps.max, device.hevc_enc.fps_max);
  assert.equal(manifest.config.enc_fps.min, device.hevc_enc.fps_min);
});

test("the listeners follow the settings the bridge reads on each pass: a bool off closes its port, a new port moves it", () => {
  writeFileSync(join(TMP, "screencast.conf"), "");
  assert.equal(run("listen"), "47800 47801 47802 47803");
  writeFileSync(join(TMP, "screencast.conf"), "http=0\ndiscovery=false\nhttps_port=8443\n");
  assert.equal(run("listen"), "47800 0 0 8443");
  writeFileSync(join(TMP, "screencast.conf"), "https=0\nport=5000\nhttp_port=99999\n");
  assert.equal(run("listen"), "5000 47801 47802 0");
});

test("the frame rate: a 50 fps source thinned evenly to what was asked, never above the source", () => {
  for (const [fps, kept] of [[50, 100], [30, 60], [24, 48], [15, 30]] as const) assert.equal(run("pace", String(fps), "50"), `${fps} ${kept}`);
  assert.equal(run("pace", "60", "50"), "50 100");
  assert.equal(run("pace", "60", "30"), "30 60");
});
