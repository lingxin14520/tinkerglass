// Builds bridge/viewer.c (the page the bridge serves) from bridge/viewer.html:
//   node mods/screencast/tools/embed_viewer.ts        # rewrite it
// test/viewer.test.ts fails while the .c file differs from this output.
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const BRIDGE = join(dirname(fileURLToPath(import.meta.url)), "../bridge");

export function embed(html: string, name = "viewer"): string {
  const lines = html.split("\n").map((l) => l.trim()).filter((l) => l !== "");
  const literal = lines.map((l) => `    "${l.replace(/[\\"]/g, "\\$&")}\\n"`).join("\n");
  return `// SPDX-License-Identifier: AGPL-3.0-or-later
// Generated from ${name}.html by tools/embed_viewer.ts; do not edit.
#include "http.h"

const char ${name}_html[] =
${literal};
const size_t ${name}_html_len = sizeof ${name}_html - 1;
`;
}

export const sources = {
  html: join(BRIDGE, "viewer.html"),
  c: join(BRIDGE, "viewer.c"),
};

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  writeFileSync(sources.c, embed(readFileSync(sources.html, "utf8")));
}
