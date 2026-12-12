// Local text export of the shared runtime log. Never include the full status,
// console history, network settings or unrelated diagnostic files.
import type { Report } from "./report.ts";
import { kv } from "./session.ts";

const entry = /^(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\.\d{3}Z) ([DIWE]) ([^\s[]+)\[(\d+)\] (.*)$/;
const start = /^(?:boot|start): (?:starting dji_glasses with |reloading the UI \(|switching to v)/;

function beijing(utc: string) {
  const n = Date.parse(utc);
  return Number.isFinite(n) ? new Date(n + 8 * 3600000).toISOString().slice(0, 23).replace("T", " ") : utc;
}

type Info = Pick<Report, "created" | "client" | "firmware" | "status">;
export function errorLog(text: string, info: Info, lang: "zh" | "en" = "zh"): string {
  const t = (zh: string, en: string) => lang === "zh" ? zh : en;
  const rows = text.split(/\r?\n/).map(line => entry.exec(line)).filter((m): m is RegExpExecArray => !!m);
  if (!rows.length) throw new Error(t("未读到有效的眼镜运行日志，请刷新后重试。", "No readable goggles log. Refresh and retry."));
  const session = info.status?.session;
  const p = kv(session?.info);
  // 'started' is rewritten by the health check. Use the last explicit start,
  // not the healthy timestamp or a UI respawn, so early crashes stay visible.
  let boundary = -1;
  for (let i = rows.length - 1; i >= 0; i--) {
    const m = rows[i];
    if (m[2] !== "I" || m[3] !== "tgd" || !start.test(m[5])) continue;
    if (session?.running && p.tgd === Number(m[4])) boundary = i;
    break;
  }
  const out = [
    t("Tinkerglass 眼镜错误日志", "Tinkerglass goggles error log"),
    t("导出时间 ", "Exported ") + info.created,
    t("控制台 ", "Client ") + info.client + t("  眼镜端 ", "  Device ") + (info.status?.version ?? "?") +
      t("  固件 ", "  Firmware ") + (info.firmware ?? "?"),
    session?.running ? (session.info ?? "") : t("会话未运行或状态未知", "Session stopped or unavailable"),
    session?.health ?? "",
    t("时间为北京时间（UTC+8），原始行保留 UTC。按时间倒序列出错误和警告，附相邻记录。", "Headers use UTC+8, original lines use UTC. Errors and warnings newest first, with adjacent entries."),
  ];
  function section(title: string, from: number, to: number) {
    const indexes: number[] = [];
    let errors = 0;
    for (let i = to - 1; i >= from; i--) {
      if (rows[i][2] === "E") errors++;
      else if (rows[i][2] !== "W") continue;
      indexes.push(i);
    }
    out.push("", "===== " + title + "  ERR " + errors + "  WRN " + (indexes.length - errors) + " =====");
    for (const i of indexes) {
      const m = rows[i];
      out.push("", "[" + (m[2] === "E" ? "ERR" : "WRN") + "] " + beijing(m[1]) + "  " + m[3]);
      if (i > from && !/^[WE]$/.test(rows[i - 1][2])) out.push("  " + rows[i - 1][0]);
      out.push("> " + m[0]);
      if (i + 1 < to && !/^[WE]$/.test(rows[i + 1][2])) out.push("  " + rows[i + 1][0]);
    }
  }
  if (boundary >= 0) {
    section(t("本次启动 ", "Current session ") + beijing(rows[boundary][1]), boundary, rows.length);
    section(t("历史记录", "History"), 0, boundary);
  } else section(t("全部记录（无法确认本次启动范围）", "All entries (session boundary unknown)"), 0, rows.length);
  return out.join("\r\n") + "\r\n";
}
