import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { rmSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { linuxC } from "../../../../host/testing.ts";
import { tmpDir } from "../../../../host/leftovers.ts";
const { test, after } = linuxC;
const tmp = tmpDir("motion-");
after(() => rmSync(tmp, {recursive: true, force: true}));
test("Motion frames use complete coordinates and a popup consumes the whole gesture", () => {
  const bin = join(tmp, "motion");
  execFileSync("cc", ["-O1", "-Wall", "-Wextra", "-Werror", "-o", bin, join(dirname(fileURLToPath(import.meta.url)), "motion_test.c")]);
  assert.match(execFileSync(bin).toString(), /modal capture OK/);
});
