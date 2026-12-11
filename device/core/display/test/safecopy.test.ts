import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { rmSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { linuxC } from "../../../../host/testing.ts";
import { tmpDir } from "../../../../host/leftovers.ts";

const { test, after } = linuxC;
const tmp = tmpDir("safecopy-");
after(() => rmSync(tmp, { recursive: true, force: true }));

test("safe_copy reads valid multi-chunk memory and rejects unmapped pages without SIGSEGV", () => {
  const bin = join(tmp, "safecopy");
  execFileSync("cc", ["-O1", "-Wall", "-Wextra", "-Werror", "-o", bin, join(dirname(fileURLToPath(import.meta.url)), "safecopy_test.c")]);
  assert.match(execFileSync(bin).toString(), /safecopy OK/);
});
