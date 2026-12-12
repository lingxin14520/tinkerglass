<script lang="ts">
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { devPath } from "#core/contract.ts";
  import { ALL_LINES, collectReport } from "#core/report.ts";

  import { errorLog } from "#core/error-log.ts";

  let exporting = $state(false);
  async function exportErrors() {
    const g = app.g;
    if (!g || exporting) return;
    exporting = true;
    try {
      const logs = await g.log(ALL_LINES);
      const status = await g.status();
      if (g !== app.g) throw new Error(i18n.t("连接已更改，请重试。", "Connection changed. Try again."));
      const created = new Date().toISOString();
      const content = errorLog(logs, {
        created, status, firmware: app.fw?.version ?? null,
        client: "web " + (app.bundle?.meta.version ?? "?") + " (" + (app.bundle?.meta.git ?? "?") + ")",
      }, i18n.lang);
      const url = URL.createObjectURL(new Blob(["\uFEFF", content], { type: "text/plain;charset=utf-8" }));
      const a = document.createElement("a");
      a.href = url;
      a.download = "tinkerglass-errors-" + created.replace(/[:.]/g, "-") + ".txt";
      try { a.click(); } finally { setTimeout(() => URL.revokeObjectURL(url), 10000); }
    } catch (e) {
      app.error = i18n.t("错误日志导出失败 ", "Error log export failed ") + (e instanceof Error ? e.message : String(e));
    } finally { exporting = false; }
  }

  let source = $state<"tinkerglass" | "bridge" | "pc">("tinkerglass");
  let comp = $state("all");
  let level = $state<"all" | "warn">("all");
  let follow = $state(false);
  let text = $state("");
  let copied = $state(false);

  async function load() {
    if (source === "pc") { text = app.lines.join("\n"); return; }
    const g = app.g;
    if (!g) { text = ""; return; }
    text = source === "bridge" ? await g.tail(devPath("run", "pcdisplay/bridge.log"), 400) : await app.deviceLog(600);
  }
  // the browser's own log needs no connection: it is what shows why there is none
  // a lost connection makes these fail: the overview says why, the log just stays as it is
  $effect(() => { void source; void app.g; void app.lines; void load().catch(() => {}); });
  $effect(() => {
    if (!follow || source === "pc") return;
    const t = setInterval(() => void load().catch(() => {}), 3000);
    return () => clearInterval(t);
  });

  const lines = $derived(text.split("\n").filter(Boolean));
  const comps = $derived([...new Set(lines.map((l) => l.match(/^\S+ [DIWE] ([^[\s]+)\[/)?.[1]).filter(Boolean))] as string[]);
  const shown = $derived(source === "pc" ? lines : lines.filter((l) =>
    (comp === "all" || l.includes(` ${comp}[`)) && (level === "all" || / [WE] /.test(l.slice(24, 28)))));

  /** Every log, whole and unfiltered (not just what this page shows), as JSON. The bridge's
   *  logs and the state files need a root shell: ADB for this one step. */
  async function report(): Promise<string> {
    const r = await app.adb((dev) => collectReport(dev, {
      client: `web ${app.bundle?.meta.version ?? "?"} (${app.bundle?.meta.git ?? "?"})`,
      firmware: app.fw?.version ?? null, status: app.status, host: app.hostLog,
    }));
    return JSON.stringify(r, null, 2);
  }
  async function copy() {
    try { await navigator.clipboard.writeText(await report()); copied = true; setTimeout(() => (copied = false), 2000); }
    catch { app.error = "copy failed; use Download instead"; }
  }
  async function download() {
    try {
      const a = document.createElement("a");
      a.href = URL.createObjectURL(new Blob([await report()], { type: "application/json" }));
      a.download = `tinkerglass-report-${Date.now()}.json`;
      a.click();
      URL.revokeObjectURL(a.href);
    } catch (e) { app.error = `report: ${e instanceof Error ? e.message : e}`; }
  }
</script>

<div class="card">
  <div class="row">
    <select id="log-source" bind:value={source} aria-label="Log">
      <option value="tinkerglass">{i18n.t("tinkerglass 运行日志", "tinkerglass log")}</option>
      <option value="bridge">{i18n.t("电脑投屏桥接日志", "PC Display bridge")}</option>
      <option value="pc">{i18n.t("本机控制台日志", "this computer")}</option>
    </select>
    {#if source === "tinkerglass"}
      <select id="log-comp" bind:value={comp} aria-label="Component">
        <option value="all">{i18n.t("全部组件", "all components")}</option>
        {#each comps as c (c)}<option>{c}</option>{/each}
      </select>
      <select id="log-level" bind:value={level} aria-label="Level">
        <option value="all">{i18n.t("全部级别", "all levels")}</option>
        <option value="warn">{i18n.t("仅警告与错误", "warnings and errors")}</option>
      </select>
    {/if}
    <label class="check small"><input type="checkbox" id="log-follow" bind:checked={follow} disabled={source === "pc"} /> {i18n.t("自动刷新", "follow")}</label>
    <button onclick={load}>{i18n.t("刷新", "Reload")}</button>
  </div>
  <pre class="log">{shown.join("\n") || i18n.t("（暂无日志）", "(empty)")}</pre>
  <div class="row">
    <button class="primary" onclick={exportErrors} disabled={exporting || !app.g}>
      {exporting ? i18n.t("正在导出…", "Exporting…") : i18n.t("导出错误日志", "Export error log")}
    </button>
    <span class="small muted">{i18n.t("TXT 包含眼镜运行日志中的错误、警告和相邻记录，按本次启动与历史记录分组。", "TXT includes runtime errors, warnings and nearby entries, grouped by session and history.")}</span>
  </div>
  <div class="row">
    <button onclick={copy}>{copied ? i18n.t("已复制", "Copied") : i18n.t("复制诊断报告", "Copy report")}</button>
    <button onclick={download}>{i18n.t("下载诊断报告", "Download report")}</button>
    <span class="small muted">{i18n.t("诊断报告包含眼镜与本机的完整日志，不含设备序列号。", "The report has full logs and contains no serial numbers.")}</span>
  </div>
</div>
