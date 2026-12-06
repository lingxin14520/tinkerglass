import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { linuxC } from "../../../host/testing.ts";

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

test("POST /control: stop, optionally with the network down; network=down alone is refused", () => {
  assert.equal(run("parse", "POST /control?stop=1"), "stop 1 link_down 0");
  assert.equal(run("parse", "POST /control?stop=1&network=down"), "stop 1 link_down 1");
  assert.match(run("parse", "POST /control?network=down"), /^refused: network=down only with stop=1/);
  assert.match(run("parse", "POST /control?stop=1&network=up"), /^refused: network must be down/);
  assert.match(run("parse", "POST /control?stop=2"), /^refused: stop must be 1/);
  assert.match(run("parse", "POST /control"), /^refused: nothing to do/);
});

test("/control answers POST only, and POST nothing else (a prefetch or a link never stops the bridge)", () => {
  assert.equal(run("parse", "GET /control?stop=1"), "route 1");
  assert.equal(run("parse", "POST /stream"), "route 1");
  assert.equal(run("parse", "POST /status"), "route 1");
});

test("the listeners follow the settings the bridge reads on each pass: a bool off closes its port, a new port moves it", () => {
  writeFileSync(join(TMP, "screencast.conf"), "");
  assert.equal(run("listen"), "47800 47801 47802");
  writeFileSync(join(TMP, "screencast.conf"), "http=0\ndiscovery=false\n");
  assert.equal(run("listen"), "47800 0 0");
  writeFileSync(join(TMP, "screencast.conf"), "port=5000\nhttp_port=99999\n");
  assert.equal(run("listen"), "5000 47801 47802");
});
