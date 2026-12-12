import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { rmSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { linuxC } from "../../../../host/testing.ts";
import { tmpDir } from "../../../../host/leftovers.ts";

const { test } = linuxC;
test("screen capture restores a missing popup once, rejects torn, invalid and truncated frames", () => {
  const tmp = tmpDir("popup-capture-");
  const dir = dirname(fileURLToPath(import.meta.url));
  const bin = join(tmp, "capture");
  try {
    execFileSync("cc", ["-O2", "-Wall", "-Wextra", "-Werror", "-I", join(dir, "../../../sdk"), "-o", bin, join(dir, "capture_card_test.c")]);
    assert.match(execFileSync(bin).toString(), /popup capture OK/);
  } finally {
    rmSync(tmp, { recursive: true, force: true });
  }
});
