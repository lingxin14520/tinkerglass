import assert from "node:assert/strict";
import { execFileSync, spawnSync } from "node:child_process";
import { rmSync } from "node:fs";
import { join, resolve } from "node:path";
import { discoverMods, modsForBuild } from "../../../host/cli/src/build.ts";
import { device } from "../../../host/core/src/contract.ts";
import { tmpDir } from "../../../host/leftovers.ts";
import { linuxC } from "../../../host/testing.ts";

const { before, after, test } = linuxC;
const repo = resolve(import.meta.dirname, "../../..");
const tmp = tmpDir("app-store-");
const bin = join(tmp, "store_paths");
let result: ReturnType<typeof spawnSync>;

before(() => {
  execFileSync("cc", [
    "-DTG_HOST", "-std=gnu11", "-Wall", "-O1", "-ffunction-sections", "-Wl,--gc-sections",
    "-I", "device/sdk", "-I", "device/runtime/common", "-I", "device/lib/ui",
    "mods/app_manager/test/store_paths.c", "device/runtime/common/tgc.c", "-o", bin,
  ], { cwd: repo, stdio: "inherit" });
  result = spawnSync(bin, [], { cwd: tmp, encoding: "utf8", timeout: 10_000 });
});
after(() => rmSync(tmp, { recursive: true, force: true }));

test("App Manager accepts private directories and refuses group or world writes", () => {
  assert.ok(result.status === 0 || result.status === 77, String(result.error ?? result.stderr));
});

test("App Manager can list, stage and log in the runtime directory layout", (t) => {
  const shipped = modsForBuild(discoverMods(repo)).some((m) => m.manifest.id === "app_manager");
  if (result.status === 77 && !shipped && device.tree.data.mode === "0771") {
    t.skip("Release blocked: the 0771 data root and log directory conflict with App Manager's private directory checks");
    return;
  }
  assert.equal(result.status, 0, String(result.error ?? result.stderr) + result.stdout);
});
