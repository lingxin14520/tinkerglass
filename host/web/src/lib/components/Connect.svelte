<script lang="ts">
  // Start: connect the goggles. Defaults to Chinese (i18n.t), seamlessly switches to English.
  import { app, type ConnectStage } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { toasts } from "#web/toast.svelte.ts";
  import Icon from "./Icon.svelte";

  const ua = typeof navigator !== "undefined" ? navigator.userAgent : "";
  const mobile = /iPhone|iPad|iPod|Android/.test(ua);
  const desktopBridge = typeof window !== "undefined"
    ? (window as unknown as { g3Telemetry?: { launchZadig?: () => Promise<{ ok: boolean; error?: string }> } }).g3Telemetry
    : undefined;
  const hasDesktopZadig = Boolean(desktopBridge?.launchZadig);
  const zadigUrl = "/downloads/zadig-2.9.exe";

  async function openOrDownloadZadig() {
    if (desktopBridge?.launchZadig) {
      const res = await desktopBridge.launchZadig();
      if (res.ok) {
        toasts.show(i18n.t("已启动 Zadig 2.9 驱动工具，请按下方步骤安装 WinUSB", "Launched Zadig 2.9 — follow the WinUSB steps below"), "success");
        return;
      }
      toasts.show(res.error || i18n.t("启动失败，正在改用下载", "Launch failed, downloading instead"), "error");
    }
    const a = document.createElement("a");
    a.href = zadigUrl;
    a.download = "zadig-2.9.exe";
    document.body.appendChild(a);
    a.click();
    a.remove();
    toasts.show(i18n.t("开始下载 zadig-2.9.exe（WinUSB 驱动工具）", "Downloading zadig-2.9.exe (WinUSB driver tool)"), "info");
  }
  const stages = $derived<[ConnectStage, string][]>([
    ["usb", i18n.t("正在解锁眼镜 USB 访问（DUML）", "Unlocking the goggles' USB access")],
    ["waiting", i18n.t("等待眼镜重新枚举连接", "Waiting for the goggles to reconnect")],
    ["reading", i18n.t("正在读取眼镜上的已装模组与状态", "Reading what's on the goggles")],
  ]);
  const at = $derived(stages.findIndex(([k]) => k === app.stage));
  const connecting = $derived(app.screen === "connecting");
</script>

<div class="connect card ios-enter">
  <div class="head">
    <span class="badge"><Icon name="goggles" size={30} /></span>
    <div class="stack tight">
      <span class="eyebrow">{i18n.t("开始使用", "Get started")}</span>
      <h2>
        {app.needClick
          ? i18n.t("再点一次完成授权", "One more click")
          : connecting
            ? i18n.t("正在连接眼镜…", "Connecting…")
            : i18n.t("连接你的 DJI Goggles 3", "Connect your goggles")}
      </h2>
    </div>
  </div>

  {#if app.disconnected && !connecting && !app.needClick}
    <div class="note info" role="status">
      <Icon name="unlink" />
      <strong>{i18n.t("已断开 USB 连接", "Disconnected")}</strong>
      <span>
        {i18n.t(
          "已释放 USB 占用，眼镜上已运行的模组和所有设置均保持不变。其他程序（adb、eyepiece-pc 等）现在可以直接使用眼镜，随时可再次连接。",
          "This page let go of the USB connection, nothing else. Nothing on the goggles changed. Other programs can use the connection now.",
        )}
      </span>
    </div>
  {/if}

  {#if app.needClick}
    <p>
      {i18n.t(
        "眼镜已切换至新 USB 模式，请再次点击下方按钮并在列表中选中眼镜。",
        "The goggles restarted their USB connection in a new mode. Click below and choose them in the list once more.",
      )}
    </p>
  {:else if connecting}
    <ol class="stages" aria-live="polite">
      {#each stages as [key, label], i (key)}
        <li class:done={i < at} class:now={i === at}>
          <span class="mark">{#if i < at}<Icon name="check" size={14} />{/if}</span>{label}
        </li>
      {/each}
    </ol>
  {:else}
    <ol class="how">
      <li>{i18n.t("打开 DJI Goggles 3 电源，等待进入主界面。", "Switch the goggles on and wait for their menu.")}</li>
      <li>{i18n.t(`用 USB-C 数据线将眼镜连接到本${mobile ? "手机" : "电脑"}。`, `Plug them into this ${mobile ? "phone" : "computer"} with a USB-C cable.`)}</li>
      <li>{i18n.t("点击下方「连接设备」，在弹窗中选中飞行眼镜即可。", "Click Connect and choose the goggles in the list.")}</li>
    </ol>
  {/if}

  <div class="row">
    {#if app.needClick}
      <button class="primary big" onclick={app.pickDevice} disabled={!!app.busy}>
        <Icon name="plug" /> {i18n.t("选择飞行眼镜", "Choose the goggles")}
      </button>
    {:else}
      <button class="primary big" onclick={app.connect} disabled={!!app.busy}>
        <Icon name="plug" /> {connecting ? i18n.t("连接中…", "Connecting…") : i18n.t("连接设备", "Connect")}
      </button>
    {/if}
    {#if !mobile && !connecting}
      <button type="button" class="ghost zadig-btn" onclick={openOrDownloadZadig}>
        <Icon name="download" size={16} />
        {hasDesktopZadig
          ? i18n.t("一键启动 WinUSB 驱动工具（Zadig）", "Launch WinUSB Driver Tool (Zadig)")
          : i18n.t("下载 WinUSB 驱动工具（Zadig 2.9）", "Download WinUSB Tool (Zadig 2.9)")}
      </button>
    {/if}
  </div>

  {#if app.claimError !== null && !connecting}
    <div class="note bad" role="alert">
      <Icon name="alert" />
      <strong>{i18n.t("无法通过 USB 访问飞行眼镜", "Could not access the goggles over USB")}</strong>
      {#if app.claimError}<span class="small muted">{app.claimError}</span>{/if}
      <ul class="claim-list small">
        {#if !mobile}
          <li>
            <strong>Windows：</strong>
            {i18n.t(
              "接口 4 需要安装 WinUSB 驱动。点击下方按钮启动/下载 Zadig → Options → 勾选 List All Devices → 选择 BULK Interface (Interface 4) (2CA3 0020 04) → 目标驱动选 WinUSB → 点击 Replace Driver 后重插眼镜。同时关闭 DJI Studio / DJI Assistant。",
              "Interface 4 needs the WinUSB driver via Zadig (BULK Interface 4, 2CA3 0020 04), and close DJI Studio / DJI Assistant or adb.",
            )}
          </li>
        {:else}
          <li>{i18n.t("手机上可能有其他应用占用了 USB，请重插数据线后重试。", "Another app may hold the USB connection. Unplug and replug, then try again.")}</li>
        {/if}
      </ul>
      <div class="row">
        {#if !mobile}
          <button type="button" class="primary" onclick={openOrDownloadZadig}>
            <Icon name="download" size={16} />
            {hasDesktopZadig ? i18n.t("打开内置 Zadig 2.9", "Open bundled Zadig 2.9") : i18n.t("下载 zadig-2.9.exe", "Download zadig-2.9.exe")}
          </button>
        {/if}
        <button class="link" onclick={() => (app.claimError = null)}>{i18n.t("关闭提示", "Dismiss")}</button>
      </div>
    </div>
  {/if}

  {#if !connecting}
    <div class="help">
      {#if !mobile && app.claimError === null}
        <details>
          <summary>{i18n.t("Windows：首次使用安装 WinUSB 驱动教程（含 Zadig 2.9 下载）", "Windows: First-time WinUSB driver guide (Zadig 2.9)")}</summary>
          <p class="small">
            {i18n.t(
              "1. 点击上方「下载/启动 WinUSB 驱动工具（Zadig）」运行 zadig-2.9.exe；2. 顶部菜单 Options → 勾选 List All Devices；3. 下拉列表选中 BULK Interface (Interface 4)（USB ID 为 2CA3 0020 04）；4. 右侧目标驱动选 WinUSB，点击 Install / Replace Driver，完成后重插眼镜数据线即可。",
              "1. Open Zadig 2.9; 2. Options → List All Devices; 3. Pick BULK Interface (Interface 4) (2CA3 0020 04); 4. Select WinUSB and click Install / Replace Driver, then replug.",
            )}
          </p>
        </details>
      {/if}
      <details>
        <summary>{i18n.t("连接操作会对眼镜做什么？", "What does connecting do?")}</summary>
        <p class="small">
          {i18n.t(
            "仅通过标准 DUML 指令临时开启 USB 调试（ADB）并读取眼镜状态。在你主动点击「安装」之前不会修改任何文件，眼镜重启后自动恢复原状。",
            "It turns on developer USB access (ADB) and reads what is installed. Nothing changes until you install; restarting turns ADB off again.",
          )}
        </p>
      </details>
    </div>
  {/if}

  {#if app.lines.length && (app.needClick || app.error)}
    <details><summary>{i18n.t("详细日志", "Details")}</summary><pre class="log">{app.lines.join("\n")}</pre></details>
  {/if}
</div>

<style>
  .connect { max-width: 620px; margin-inline: auto; width: 100%; padding: 28px; gap: 18px; }
  .head { display: flex; gap: 16px; align-items: center; }
  .badge { display: inline-grid; place-items: center; width: 58px; height: 58px; border-radius: 16px; background: var(--accent-soft); color: var(--accent); flex: none; }
  .tight { gap: 4px; }
  .how { margin: 0; padding-left: 22px; display: grid; gap: 6px; color: var(--muted); }
  .how li::marker { color: var(--accent); font-weight: 700; }
  .stages { list-style: none; margin: 0; padding: 0; display: grid; gap: 10px; color: var(--muted); }
  .stages li { display: flex; gap: 12px; align-items: center; }
  .mark { width: 22px; height: 22px; border-radius: 50%; border: 2px solid var(--line-strong); display: inline-grid; place-items: center; flex: none; }
  .done { color: var(--ink); }
  .done .mark { background: var(--ok); border-color: var(--ok); color: var(--surface); }
  .now { color: var(--ink); font-weight: 620; }
  .now .mark { border-color: var(--accent); border-top-color: transparent; animation: spin 0.9s linear infinite; }
  @keyframes spin { to { transform: rotate(360deg); } }
  .help { display: grid; gap: 4px; border-top: 1px solid var(--line); padding-top: 12px; }
  .help p { padding: 6px 0 4px; }
  .claim-list { margin: 4px 0 0; padding-left: 18px; display: grid; gap: 6px; min-width: 0; }
  .claim-list li { min-width: 0; }
  @media (max-width: 600px) { .connect { padding: 20px; } .connect .big { width: 100%; } }
</style>
