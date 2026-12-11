import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { rmSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { linuxC } from "../../../../host/testing.ts";
import { tmpDir } from "../../../../host/leftovers.ts";
const { test, after } = linuxC;
const root = resolve(dirname(fileURLToPath(import.meta.url)), "../../../..");
const tmp = tmpDir("pointer-ui-");
after(() => rmSync(tmp, {recursive: true, force: true}));
test("pointer targets follow visible rows, popup origin, scrolling and modal boundaries", () => {
  const bin = join(tmp, "pointer");
  execFileSync("cc", ["-DTG_HOST", "-O1", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Wno-format-truncation",
    "-I", join(root, "device/sdk"), "-I", join(root, "device/runtime/common"), "-I", join(root, "device/lib/ui"),
    "-o", bin, ...["device/core/settings/test/pointer_driver.c", "device/lib/ui/ui.c", "device/lib/ui/draw.c", "device/runtime/common/tgc.c"].map(p => join(root, p)), "-lm", "-lpthread"]);
  assert.match(execFileSync(bin, [join(root, "device/lib/ui/font")]).toString(), /modal targets OK/);
});
