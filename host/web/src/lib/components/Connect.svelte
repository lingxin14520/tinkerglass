<script lang="ts">
  // Start: connect the goggles. Defaults to Chinese (i18n.t), seamlessly switches to English.
  import { app, type ConnectStage } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import Icon from "./Icon.svelte";

  const ua = typeof navigator !== "undefined" ? navigator.userAgent : "";
  const mobile = /iPhone|iPad|iPod|Android/.test(ua);
  const downloads = "https://github.com/lingxin14520/tinkerglass/releases/latest";
  let desktop = $state(false);
  let copied = $state(false);
  let showUrl = $state(false);
  $effect(() => { desktop = location.protocol === "tg-desktop:"; });
  async function copyDownloads() {
    try {
      await navigator.clipboard.writeText(downloads);
      copied = true;
      showUrl = false;
    } catch {
      copied = false;
      showUrl = true;
    }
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
    <span class="badge" class:pulsing={connecting}><Icon name="goggles" size={30} /></span>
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
    {#if desktop}
      <button class="ghost" onclick={copyDownloads}>{copied ? i18n.t("下载地址已复制", "Download link copied") : i18n.t("复制客户端下载地址", "Copy download link")}</button>
      {#if showUrl}<input aria-label={i18n.t("下载地址", "Download link")} readonly value={downloads} onfocus={(e) => e.currentTarget.select()} />{/if}
    {:else}
      <a class="ghost" href={downloads} target="_blank" rel="noopener noreferrer">{i18n.t("桌面与手机客户端下载", "Desktop and Android downloads")}</a>
    {/if}
    {#if !mobile && !connecting}
      <a class="ghost zadig-btn" href="https://zadig.akeo.ie/" target="_blank" rel="noopener noreferrer"><Icon name="download" size={16} /> {i18n.t("从 Zadig 官网下载 WinUSB 工具", "Download Zadig from its official website")}</a>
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
              "接口 4 需要安装 WinUSB 驱动。从下方官网链接下载并打开 Zadig → Options → 勾选 List All Devices → 选择 BULK Interface (Interface 4) (2CA3 0020 04) → 目标驱动选 WinUSB → 点击 Replace Driver 后重插眼镜。同时关闭 DJI Studio / DJI Assistant。",
              "Interface 4 needs the WinUSB driver via Zadig (BULK Interface 4, 2CA3 0020 04), and close DJI Studio / DJI Assistant or adb.",
            )}
          </li>
        {:else}
          <li>{i18n.t("手机上可能有其他应用占用了 USB，请重插数据线后重试。", "Another app may hold the USB connection. Unplug and replug, then try again.")}</li>
        {/if}
      </ul>
      <div class="row">
        {#if !mobile}
          <a class="primary" href="https://zadig.akeo.ie/" target="_blank" rel="noopener noreferrer"><Icon name="download" size={16} /> {i18n.t("从 Zadig 官网下载 WinUSB 工具", "Download Zadig from its official website")}</a>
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
  .badge { display: inline-grid; place-items: center; width: 58px; height: 58px; border-radius: 18px; background: var(--accent-soft); color: var(--accent); flex: none; position: relative; transition: transform 240ms var(--ease-spring), box-shadow 240ms ease; }
  .badge.pulsing::before, .badge.pulsing::after {
    content: ""; position: absolute; inset: -4px; border-radius: 22px; border: 2px solid var(--accent-2); opacity: 0; pointer-events: none;
    animation: radarRing 1.8s var(--ease-smooth) infinite;
  }
  .badge.pulsing::after { animation-delay: 0.7s; }
  @keyframes radarRing {
    0% { transform: scale(0.95); opacity: 0.55; }
    100% { transform: scale(1.38); opacity: 0; }
  }
  .tight { gap: 4px; }
  .how { margin: 0; padding-left: 22px; display: grid; gap: 6px; color: var(--muted); }
  .how li::marker { color: var(--accent); font-weight: 700; }
  .stages { list-style: none; margin: 0; padding: 0; display: grid; gap: 10px; color: var(--muted); }
  .stages li { display: flex; gap: 12px; align-items: center; transition: color 200ms ease, transform 220ms var(--ease-smooth); }
  .mark { width: 22px; height: 22px; border-radius: 50%; border: 2px solid var(--line-strong); display: inline-grid; place-items: center; flex: none; transition: background-color 220ms ease, border-color 220ms ease, transform 260ms var(--ease-spring); }
  .done { color: var(--ink); }
  .done .mark { background: var(--ok); border-color: var(--ok); color: var(--surface); animation: iosPop 320ms var(--ease-spring) both; }
  .now { color: var(--ink); font-weight: 620; transform: translateX(3px); }
  .now .mark { border-color: var(--accent); border-top-color: transparent; animation: spin 0.9s linear infinite; }
  @keyframes spin { to { transform: rotate(360deg); } }
  .help { display: grid; gap: 4px; border-top: 1px solid var(--line); padding-top: 12px; }
  .help p { padding: 6px 0 4px; }
  .claim-list { margin: 4px 0 0; padding-left: 18px; display: grid; gap: 6px; min-width: 0; }
  .claim-list li { min-width: 0; }
  @media (max-width: 600px) { .connect { padding: 20px; } .connect .big { width: 100%; } }
</style>
