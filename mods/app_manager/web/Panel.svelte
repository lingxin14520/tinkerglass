<script lang="ts">
  // ELF App Manager web/desktop panel: install, update, uninstall ARM64 ELF apps
  // in /data/tinkerglass/apps/<id>/ and inspect stdout/stderr logs on the PC.
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { toasts } from "#web/toast.svelte.ts";
  import { shq } from "#core/device.ts";

  interface ElfApp {
    id: string;
    name: string;
    version: string;
    summary: string;
    bin: string;
  }

  const APPS_DIR = "/data/tinkerglass/apps";
  const LOG_DIR = "/data/tinkerglass/log";
  const DEMO_BIN = "/vendor/tinkerglass/current/mods/app_manager/bin/demo_hud";

  let apps = $state<ElfApp[]>([]);
  let loading = $state(false);
  let busy = $state(false);
  let logFor = $state<string | null>(null);
  let logText = $state("");

  // Install / Update form
  let appId = $state("");
  let appName = $state("");
  let appVersion = $state("1.0.0");
  let appSummary = $state("");
  let fileInput: HTMLInputElement | undefined = $state();
  let pickedFile = $state<File | null>(null);

  const safeId = (s: string) => s.trim().toLowerCase().replace(/[^a-z0-9_-]/g, "_").slice(0, 48);

  async function refresh() {
    if (!app.dev) return;
    loading = true;
    try {
      const r = await app.dev.sh(
        `mkdir -p ${APPS_DIR}; for f in ${APPS_DIR}/*/app.json; do [ -f "$f" ] || continue; echo "===APP==="; cat "$f"; echo ""; done`,
      );
      const chunks = r.out.split("===APP===").map((s) => s.trim()).filter(Boolean);
      const parsed: ElfApp[] = [];
      for (const c of chunks) {
        try {
          const j = JSON.parse(c) as Partial<ElfApp>;
          if (j.id) {
            parsed.push({
              id: String(j.id),
              name: String(j.name || j.id),
              version: String(j.version || "1.0"),
              summary: String(j.summary || ""),
              bin: String(j.bin || "bin"),
            });
          }
        } catch { /* skip malformed */ }
      }
      apps = parsed;
    } catch (e) {
      toasts.show(i18n.t(`读取应用列表失败：${e instanceof Error ? e.message : e}`, "Failed to read apps"), "error");
    } finally {
      loading = false;
    }
  }

  $effect(() => {
    if (app.dev) void refresh();
  });

  function onFileChange(el: HTMLInputElement) {
    const f = el.files?.[0] ?? null;
    pickedFile = f;
    if (f) {
      const stem = f.name.replace(/\.(elf|bin|out)$/i, "");
      if (!appId) appId = safeId(stem);
      if (!appName) appName = stem;
    }
  }

  async function installOrUpdate() {
    if (!app.dev) {
      toasts.show(i18n.t("需要 USB ADB 连接才能管理 ELF 应用（请确认眼镜已连接）。", "USB ADB connection required."), "error");
      return;
    }
    if (!pickedFile) {
      toasts.show(i18n.t("请先选择一个 ARM64 ELF 可执行文件。", "Choose an ARM64 ELF binary first."), "error");
      return;
    }
    const id = safeId(appId || pickedFile.name);
    if (!id) {
      toasts.show(i18n.t("请输入有效的应用 ID（仅限字母/数字/下划线）。", "Invalid app ID."), "error");
      return;
    }
    busy = true;
    try {
      const bytes = new Uint8Array(await pickedFile.arrayBuffer());
      if (bytes.length < 4 || bytes[0] !== 0x7f || bytes[1] !== 0x45 || bytes[2] !== 0x4c || bytes[3] !== 0x46) {
        throw new Error(i18n.t("所选文件不是有效的 ELF 可执行文件（缺少 0x7F ELF 文件头）", "Not a valid ELF binary"));
      }
      const dir = `${APPS_DIR}/${id}`;
      await app.dev.sh(`mkdir -p ${shq(dir)}`);
      await app.dev.push(`${dir}/bin`, bytes, 0o755);
      const meta: ElfApp = {
        id,
        name: appName.trim() || id,
        version: appVersion.trim() || "1.0.0",
        summary: appSummary.trim() || i18n.t("自定义原生 ARM64 ELF 应用", "Custom ARM64 ELF app"),
        bin: "bin",
      };
      await app.dev.push(`${dir}/app.json`, new TextEncoder().encode(JSON.stringify(meta, null, 2) + "\n"), 0o644);
      await app.dev.sh(`chmod 755 ${shq(`${dir}/bin`)}`);
      toasts.show(i18n.t(`已安装/更新「${meta.name}」(v${meta.version})，可在眼镜「更多 → 应用管理器」中启动！`, `Installed ${meta.name}`), "success");
      pickedFile = null;
      if (fileInput) fileInput.value = "";
      appId = ""; appName = ""; appSummary = "";
      await refresh();
    } catch (e) {
      toasts.show(i18n.t(`安装失败：${e instanceof Error ? e.message : e}`, "Install failed"), "error");
    } finally {
      busy = false;
    }
  }

  async function installDemo() {
    if (!app.dev) return;
    busy = true;
    try {
      const dir = `${APPS_DIR}/demo_hud`;
      const meta = JSON.stringify({
        id: "demo_hud",
        name: "G3 硬件实时仪表盘（演示应用）",
        version: "1.0.0",
        summary: "实时查看电量、温度、内存、存储及摇杆按键测试",
        bin: "bin",
      }, null, 2) + "\n";
      await app.dev.sh(`mkdir -p ${shq(dir)} && cp ${shq(DEMO_BIN)} ${shq(`${dir}/bin`)} && chmod 755 ${shq(`${dir}/bin`)}`);
      await app.dev.push(`${dir}/app.json`, new TextEncoder().encode(meta), 0o644);
      toasts.show(i18n.t("已安装演示应用「G3 硬件实时仪表盘」", "Installed demo_hud"), "success");
      await refresh();
    } catch (e) {
      toasts.show(i18n.t(`安装演示应用失败：${e instanceof Error ? e.message : e}`, "Demo install failed"), "error");
    } finally {
      busy = false;
    }
  }

  async function uninstall(a: ElfApp) {
    if (!app.dev) return;
    busy = true;
    try {
      await app.dev.sh(`rm -rf ${shq(`${APPS_DIR}/${a.id}`)}`);
      toasts.show(i18n.t(`已卸载「${a.name}」`, `Uninstalled ${a.name}`), "info");
      if (logFor === a.id) { logFor = null; logText = ""; }
      await refresh();
    } catch (e) {
      toasts.show(i18n.t(`卸载失败：${e instanceof Error ? e.message : e}`, "Uninstall failed"), "error");
    } finally {
      busy = false;
    }
  }

  async function viewLog(a: ElfApp) {
    if (!app.dev) return;
    logFor = a.id;
    logText = i18n.t("正在读取日志…", "Loading log…");
    try {
      const r = await app.dev.sh(`tail -n 120 ${shq(`${LOG_DIR}/app-${a.id}.log`)} 2>/dev/null || true`);
      logText = r.out.trim() || i18n.t("（暂无运行日志，请先在眼镜「更多 → 应用管理器」中运行该应用）", "(No log output yet)");
    } catch (e) {
      logText = String(e);
    }
  }

  function prefillUpdate(a: ElfApp) {
    appId = a.id;
    appName = a.name;
    appVersion = a.version;
    appSummary = a.summary;
    fileInput?.click();
  }
</script>

<div class="stack elf-panel">
  <div class="row between">
    <strong>{i18n.t("眼镜上已安装的原生 ELF 应用", "Installed ELF apps on goggles")}</strong>
    <div class="row">
      <button type="button" class="ghost small" onclick={installDemo} disabled={busy || !app.dev}>
        {i18n.t("安装/恢复演示应用", "Install Demo HUD")}
      </button>
      <button type="button" class="ghost small" onclick={refresh} disabled={loading || !app.dev}>
        {loading ? i18n.t("刷新中…", "Loading…") : i18n.t("刷新列表", "Refresh")}
      </button>
    </div>
  </div>

  {#if !app.dev}
    <p class="small muted">{i18n.t("提示：ELF 应用上传与调试日志需要 USB ADB 连接。", "Connect via USB ADB to manage ELF apps.")}</p>
  {:else if apps.length === 0}
    <p class="small muted">{i18n.t("当前暂无已安装应用，点击上方「安装/恢复演示应用」或在下方上传 ARM64 ELF 文件。", "No ELF apps installed yet.")}</p>
  {:else}
    <div class="app-list">
      {#each apps as a (a.id)}
        <div class="app-row">
          <div class="app-info">
            <div class="row">
              <strong>{a.name}</strong>
              <span class="pill idle">v{a.version}</span>
              <span class="small muted mono">{a.id}</span>
            </div>
            {#if a.summary}<span class="small muted">{a.summary}</span>{/if}
          </div>
          <div class="row">
            <button type="button" class="ghost small" onclick={() => prefillUpdate(a)} disabled={busy}>{i18n.t("更新", "Update")}</button>
            <button type="button" class="ghost small" onclick={() => viewLog(a)} disabled={busy}>{i18n.t("调试日志", "Logs")}</button>
            <button type="button" class="danger small" onclick={() => uninstall(a)} disabled={busy}>{i18n.t("卸载", "Remove")}</button>
          </div>
        </div>
      {/each}
    </div>
  {/if}

  {#if logFor}
    <div class="log-box">
      <div class="row between">
        <span class="small"><strong>{i18n.t(`应用调试日志（${logFor}）`, `App log (${logFor})`)}</strong></span>
        <button type="button" class="link small" onclick={() => (logFor = null)}>{i18n.t("关闭", "Close")}</button>
      </div>
      <pre class="log">{logText}</pre>
    </div>
  {/if}

  <div class="upload-box">
    <strong>{i18n.t("安装 / 更新自定义 ARM64 ELF 应用", "Install / Update ARM64 ELF App")}</strong>
    <div class="form-grid">
      <label class="small">{i18n.t("应用 ID（唯一目录名）", "App ID")}
        <input type="text" bind:value={appId} placeholder="例如 my_tool" />
      </label>
      <label class="small">{i18n.t("显示名称", "Display name")}
        <input type="text" bind:value={appName} placeholder="例如 我的工具" />
      </label>
      <label class="small">{i18n.t("版本号", "Version")}
        <input type="text" bind:value={appVersion} placeholder="1.0.0" />
      </label>
      <label class="small">{i18n.t("简介", "Summary")}
        <input type="text" bind:value={appSummary} placeholder="一句话说明应用功能" />
      </label>
    </div>
    <input bind:this={fileInput} class="hidden-file" type="file" onchange={(e) => onFileChange(e.currentTarget)} />
    <div class="row">
      <button type="button" onclick={() => fileInput?.click()} disabled={busy || !app.dev}>
        {pickedFile ? `${i18n.t("已选：", "Picked: ")}${pickedFile.name}` : i18n.t("选择 ARM64 ELF 文件", "Choose ARM64 ELF binary")}
      </button>
      <button type="button" class="primary" onclick={installOrUpdate} disabled={busy || !pickedFile || !app.dev}>
        {busy ? i18n.t("正在推送到眼镜…", "Pushing…") : i18n.t("推送安装 / 更新", "Push & Install")}
      </button>
    </div>
  </div>
</div>

<style>
  .elf-panel { gap: 14px; }
  .app-list { display: grid; gap: 8px; }
  .app-row {
    display: flex; flex-wrap: wrap; gap: 10px; justify-content: space-between; align-items: center;
    padding: 12px 14px; border: 1px solid var(--line); border-radius: var(--r-sm); background: var(--surface-2);
  }
  .app-info { display: grid; gap: 3px; min-width: 0; }
  .upload-box {
    display: grid; gap: 10px; padding: 14px;
    border: 1px dashed var(--line-strong); border-radius: var(--r-sm); background: var(--surface-2);
  }
  .form-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 10px; }
  .form-grid label { display: grid; gap: 4px; font-weight: 560; }
  .hidden-file { display: none; }
  .log-box { display: grid; gap: 6px; }
</style>
