import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { linuxC } from "../../../host/testing.ts";

const { after, before, test } = linuxC;

const HERE = dirname(fileURLToPath(import.meta.url));
const BRIDGE = resolve(HERE, "../bridge");
const TMP = mkdtempSync(join(tmpdir(), "screencast-http-"));
const BIN = join(TMP, "http_driver");

let out: string[] = [];
before(() => {
  execFileSync("cc", ["-O1", "-Wall", "-Wextra", "-Werror", "-std=gnu11", "-o", BIN, resolve(HERE, "http_driver.c"),
    join(BRIDGE, "http.c"), join(BRIDGE, "viewer.c"), join(BRIDGE, "trust.c"), join(BRIDGE, "net.c")], { stdio: "inherit" });
  out = execFileSync(BIN, { timeout: 30000 }).toString().trim().split("\n");
});
after(() => rmSync(TMP, { recursive: true, force: true }));

test("the browser side: routes, response heads, the unit record, the built-in pages, and who counts as local", () => {
  assert.deepEqual(out, [
    "routes: page, stream, status, TLS info, CA downloads, control (POST only), 404, 405, 400, incomplete, too large",
    "query: source value, absent, malformed",
    "heads: with and without a length, extra headers, too small",
    "unit head: length, key, codec, pts",
    "stale units: dropped until the next key unit",
    "pages built in",
    "local networks: private ranges only",
  ]);
});
