<script lang="ts">
  // Goggles Screen Capture & Live Cast to PC (with PNG snapshot, fullscreen, and optional remote controls).
  import { onMount } from "svelte";
  import { RemoteSession } from "#web/remote-session.ts";
  import type { WebAdbDevice } from "#web/webadb.ts";
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { toasts } from "#web/toast.svelte.ts";
  import { pressKeys, type KeyName } from "#core/input.ts";
  import { screenshot, type Shot } from "#core/screen.ts";

  let canvas: HTMLCanvasElement | undefined = $state();
  let frame: HTMLDivElement | undefined = $state();
  let live = $state(false);
  let intervalMs = $state(250);
  let scale = $state<1 | 2>(2);
  let showPad = $state(true);
  let shot = $state<{ w: number; h: number; at: number; ms: number } | null>(null);
  let note = $state<string | null>(null);
  let pressed = $state<KeyName | null>(null);
  let busy = $state(false);
  let mounted = false;
  let flash: ReturnType<typeof setTimeout> | undefined;
  const connected = $derived(!app.lost && !app.disconnected && !!(app.usb || app.dev));
  const ready = $derived(connected && !!app.status?.session.running && !app.busy);
  const problem = $derived(!connected
    ? i18n.t("眼镜连接已断开，请重新连接 USB。", "Goggles disconnected. Reconnect USB.")
    : !app.status?.session.running
      ? i18n.t("请先启动模组，再抓取眼镜画面。", "Start the mods before capturing the screen.")
      : note);

  function failure(e: unknown) {
    live = false;
    const msg = e instanceof Error ? e.message : String(e);
    if (/ADB is in use|claim interface/i.test(msg))
      note = i18n.t("ADB 被占用，请关闭其他控制台或调试工具后重试。", "ADB is busy. Close other consoles or debugging tools and retry.");
    else if (/not in ADB mode|no goggles in ADB mode/i.test(msg))
      note = i18n.t("USB 已连接，但当前眼镜的 ADB 接口不可用。请断开控制台并重新连接眼镜。", "USB is connected, but ADB is unavailable. Disconnect and reconnect the goggles.");
    else if (/^no screenshot: is a session/i.test(msg))
      note = i18n.t("画面读取超时，请检查模组运行状态后重试。", "Capture timed out. Check the mods and retry.");
    else note = msg;
  }

  const remote = new RemoteSession<WebAdbDevice>(app.screenAdb, () => intervalMs, failure, v => { busy = v; });
  const current = (dev: WebAdbDevice) => mounted && ready && app.dev === dev;

  function draw(s: Shot) {
    if (!canvas) return;
    canvas.width = s.w;
    canvas.height = s.h;
    canvas.getContext("2d")?.putImageData(
      new ImageData(new Uint8ClampedArray(s.rgba.buffer as ArrayBuffer, s.rgba.byteOffset, s.rgba.byteLength), s.w, s.h),
      0,
      0,
    );
  }

  async function capture(dev: WebAdbDevice, hd = false) {
    if (!current(dev)) return;
    const t0 = performance.now();
    const s = await screenshot(dev, { scale: hd ? 1 : scale });
    if (!current(dev)) return;
    draw(s);
    shot = { w: s.w, h: s.h, at: Date.now(), ms: Math.round(performance.now() - t0) };
    note = null;
    if (hd && canvas) {
      const a = document.createElement("a");
      a.href = canvas.toDataURL("image/png");
      a.download = `goggles-${new Date().toISOString().replace(/[:.]/g, "-")}.png`;
      a.click();
      toasts.show(i18n.t(`已生成截图（${s.w}×${s.h}）`, `Created ${s.w}×${s.h} PNG`), "success");
    }
  }

  function refresh() {
    if (!ready || busy) return;
    note = null;
    remote.run(dev => capture(dev));
  }

  function press(k: KeyName) {
    if (!ready) return;
    clearTimeout(flash);
    pressed = k;
    flash = setTimeout(() => { pressed = null; }, 260);
    remote.run(async dev => {
      if (!current(dev)) return;
      await pressKeys(dev, [k]);
      if (!live) {
        await new Promise(resolve => setTimeout(resolve, 280));
        await capture(dev);
      }
    });
  }

  function toggleLive() {
    if (live) {
      live = false;
      remote.pause();
    } else if (ready) {
      note = null;
      live = true;
      remote.play(dev => capture(dev));
    }
  }

  function save() {
    if (!ready) return;
    note = null;
    remote.run(dev => capture(dev, true));
  }

  function toggleFullscreen() {
    if (!frame) return;
    if (document.fullscreenElement) void document.exitFullscreen();
    else void frame.requestFullscreen?.();
  }

  const KEYMAP: Record<string, KeyName> = {
    ArrowUp: "UP", ArrowDown: "DOWN", ArrowLeft: "LEFT", ArrowRight: "RIGHT",
    Enter: "OK", " ": "OK", Backspace: "BACK", Escape: "BACK",
  };

  function onKey(e: KeyboardEvent) {
    const k = KEYMAP[e.key];
    if (!k || e.repeat || !frame?.contains(document.activeElement) || ((e.key === "Enter" || e.key === " ") && !document.activeElement?.classList.contains("screen"))) return;
    e.preventDefault();
    void press(k);
  }

  onMount(() => {
    mounted = true;
    if (ready) refresh();
    return () => {
      mounted = false;
      remote.close();
      clearTimeout(flash);
    };
  });

  $effect(() => {
    if (!ready) {
      remote.cancel();
      live = false;
    }
    if (!connected || !app.status?.session.running) {
      shot = null;
      note = null;
      if (canvas) canvas.getContext("2d")?.clearRect(0, 0, canvas.width, canvas.height);
    }
  });

  const age = $derived(shot ? `${shot.w}×${shot.h}${shot.ms ? ` · ${shot.ms} ms` : ""}` : "");
</script>

<svelte:window onkeydown={onKey} />

<div class="remote">
  <div class="toolbar">
    <button type="button" class="primary" onclick={toggleLive} disabled={!live && !ready}>
      <span class="dot-inline" class:on={live} class:pulse={live}></span>
      {live ? i18n.t("停止实时投屏", "Stop live view") : i18n.t("持续读取眼镜画面（实时投屏）", "Start live view")}
    </button>
    <button type="button" onclick={() => refresh()} disabled={busy || !ready}>
      {i18n.t("抓取一帧", "Grab frame")}
    </button>
    <button type="button" onclick={save} disabled={!ready}>
      {i18n.t("保存高清截图 (PNG)", "Save HD PNG")}
    </button>
    <button type="button" class="ghost" onclick={toggleFullscreen}>
      {i18n.t("全屏", "Fullscreen")}
    </button>
    <label class="ctrl small">
      {i18n.t("清晰度", "Quality")}
      <select bind:value={scale}>
        <option value={2}>{i18n.t("流畅 960×540", "Fast 960×540")}</option>
        <option value={1}>{i18n.t("原画 1920×1080", "HD 1920×1080")}</option>
      </select>
    </label>
    <label class="ctrl small">
      {i18n.t("刷新频率", "Speed")}
      <select bind:value={intervalMs}>
        <option value={80}>{i18n.t("极速连续", "Fastest (80ms)")}</option>
        <option value={250}>{i18n.t("标准流畅", "Balanced (250ms)")}</option>
        <option value={700}>{i18n.t("低占用", "Low CPU (700ms)")}</option>
      </select>
    </label>
    <label class="check small">
      <input type="checkbox" bind:checked={showPad} /> {i18n.t("虚拟摇杆", "On-screen pad")}
    </label>
  </div>

  <div class="frame" bind:this={frame}>
    <button class="screen" disabled={!ready} onclick={() => refresh()} aria-label={i18n.t("眼镜画面：点击刷新，支持方向键/回车/退格键遥控", "Goggles screen: click to refresh")}>
      <canvas bind:this={canvas} width="960" height="540" class:dim={!!problem}></canvas>
    </button>

    {#if problem}
      <div class="empty">
        <p role="status">{problem}</p>
        <div class="row">
          <button onclick={refresh} disabled={!ready || busy}>{i18n.t("重试抓取", "Try again")}</button>
          {#if connected && !app.status?.session.running}
            <button class="primary" onclick={app.restart} disabled={!!app.busy}>{i18n.t("启动模组", "Start the mods")}</button>
          {/if}
        </div>
      </div>
    {/if}

    <div class="bar">
      <button class="chip" class:on={live} onclick={toggleLive} aria-pressed={live} disabled={!live && !ready}>
        <span class="dot" class:pulse={live}></span>{live ? i18n.t("实时投屏中", "Live") : i18n.t("已暂停", "Paused")}
      </button>
      <button class="chip" onclick={() => refresh()} disabled={busy || !ready} title={i18n.t("立即抓取一帧", "Refresh now")} aria-label={i18n.t("刷新", "Refresh")}>
        <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M20 12a8 8 0 1 1-2.34-5.66M20 4v5h-5" /></svg>
      </button>
      <button class="chip" onclick={save} disabled={!ready} title={i18n.t("保存 1080p PNG 截图", "Save full-size PNG")} aria-label={i18n.t("保存截图", "Save PNG")}>
        <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 4v11m0 0-4-4m4 4 4-4M5 20h14" /></svg>
      </button>
      {#if busy && !shot && !problem}<span class="meta" role="status">{i18n.t("正在读取画面…", "Reading screen…")}</span>{/if}
      {#if age}<span class="meta">{age}</span>{/if}
    </div>

    {#if showPad && ready && !problem}
      <div class="controls">
        <button class="back" class:hit={pressed === "BACK"} onclick={() => press("BACK")} aria-label={i18n.t("返回", "Back")} title={i18n.t("返回 (Backspace)", "Back (Backspace)")}>
          <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M9 14 4 9l5-5" /><path d="M4 9h10.5a5.5 5.5 0 0 1 0 11H11" /></svg>
        </button>
        <div class="pad" aria-label={i18n.t("五维摇杆", "Joystick")}>
          <button class="dir up" class:hit={pressed === "UP"} onclick={() => press("UP")} aria-label={i18n.t("上", "Up")}><svg viewBox="0 0 24 24" aria-hidden="true"><path d="m6 15 6-6 6 6" /></svg></button>
          <button class="dir right" class:hit={pressed === "RIGHT"} onclick={() => press("RIGHT")} aria-label={i18n.t("右", "Right")}><svg viewBox="0 0 24 24" aria-hidden="true"><path d="m9 6 6 6-6 6" /></svg></button>
          <button class="dir down" class:hit={pressed === "DOWN"} onclick={() => press("DOWN")} aria-label={i18n.t("下", "Down")}><svg viewBox="0 0 24 24" aria-hidden="true"><path d="m6 9 6 6 6-6" /></svg></button>
          <button class="dir left" class:hit={pressed === "LEFT"} onclick={() => press("LEFT")} aria-label={i18n.t("左", "Left")}><svg viewBox="0 0 24 24" aria-hidden="true"><path d="m15 6-6 6 6 6" /></svg></button>
          <button class="ok" class:hit={pressed === "OK"} onclick={() => press("OK")} aria-label={i18n.t("确定", "OK")} title={i18n.t("确定 (Enter)", "Press (Enter)")}></button>
        </div>
      </div>
    {/if}
  </div>
  <p class="small muted">
    {i18n.t(
      "实时抓取眼镜系统菜单与 Tinkerglass 界面画面（不含图传视频层）。点击画面后可直接用电脑方向键、回车（确定）、退格（返回）远程操作眼镜。",
      "Captures the goggles' UI/menu layer over USB. Click the screen to control with arrow keys, Enter and Backspace.",
    )}
  </p>
</div>

<style>
  .remote { display: grid; gap: 12px; }
  .toolbar { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; }
  .ctrl { display: inline-flex; gap: 6px; align-items: center; color: var(--muted); }
  .dot-inline { width: 8px; height: 8px; border-radius: 50%; background: rgba(255, 255, 255, 0.55); display: inline-block; }
  .dot-inline.on { background: #ff453a; box-shadow: 0 0 8px rgba(255, 69, 58, 0.8); }
  .frame {
    --glass: rgba(18, 22, 26, 0.62);
    --glass-line: rgba(255, 255, 255, 0.18);
    --glyph: #f2f4f7;
    position: relative; aspect-ratio: 16 / 9; width: 100%;
    background: #0b0e11; border-radius: 14px; overflow: hidden;
    box-shadow: inset 0 0 0 1px rgba(255, 255, 255, 0.08), 0 10px 28px rgba(0, 0, 0, 0.18);
  }
  .frame:focus-within { box-shadow: 0 0 0 2px var(--accent), 0 10px 28px rgba(0, 0, 0, 0.18); }
  .screen { all: unset; display: block; width: 100%; height: 100%; cursor: pointer; }
  canvas { display: block; width: 100%; height: 100%; object-fit: contain; transition: opacity 0.2s; }
  canvas.dim { opacity: 0.25; }

  .empty {
    position: absolute; inset: 0; display: grid; place-content: center; justify-items: center; gap: 12px;
    padding: 24px; text-align: center; color: var(--glyph);
  }
  .empty p { max-width: 46ch; font-size: 14px; }

  .bar { position: absolute; top: 10px; left: 10px; right: 10px; display: flex; gap: 6px; align-items: center; }
  .chip {
    display: inline-flex; align-items: center; gap: 7px; padding: 6px 11px; min-height: 30px;
    font: 600 12px/1 var(--f-ui); color: var(--glyph); background: var(--glass); border: 1px solid var(--glass-line);
    border-radius: 999px; backdrop-filter: blur(10px); -webkit-backdrop-filter: blur(10px);
  }
  .chip:hover:not(:disabled) { border-color: var(--accent); }
  .chip svg { width: 15px; height: 15px; }
  .chip.on { color: #fff; }
  .dot { width: 7px; height: 7px; border-radius: 50%; background: #8e8e93; }
  .on .dot { background: #ff453a; }
  .pulse { animation: pulse 1.2s ease-in-out infinite; }
  @keyframes pulse { 50% { opacity: 0.35; } }
  .meta { margin-left: auto; font: 500 11px/1 var(--f-mono); color: rgba(242, 244, 247, 0.8); text-shadow: 0 1px 2px #000; }

  svg { fill: none; stroke: currentColor; stroke-width: 2.2; stroke-linecap: round; stroke-linejoin: round; }

  .controls {
    --pad: clamp(92px, 16vw, 122px);
    position: absolute; right: 14px; bottom: 14px; display: flex; align-items: flex-end; gap: 12px;
    opacity: 0.85; transition: opacity 0.2s;
  }
  .frame:hover .controls, .frame:focus-within .controls { opacity: 1; }
  .controls button { padding: 0; border: 0; color: var(--glyph); background: none; cursor: pointer; min-height: 0; }
  .controls button:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }

  .back {
    width: calc(var(--pad) * 0.42); height: calc(var(--pad) * 0.42); border-radius: 50% !important;
    display: grid; place-items: center; margin-bottom: 4px;
    background: var(--glass) !important; border: 1px solid var(--glass-line) !important;
    backdrop-filter: blur(10px); -webkit-backdrop-filter: blur(10px);
    transition: transform 0.08s, box-shadow 0.15s;
  }
  .back svg { width: 46%; height: 46%; }

  .pad {
    position: relative; width: var(--pad); height: var(--pad); border-radius: 50%;
    background: radial-gradient(circle at 50% 38%, rgba(255, 255, 255, 0.10), transparent 62%), var(--glass);
    border: 1px solid var(--glass-line); backdrop-filter: blur(10px); -webkit-backdrop-filter: blur(10px);
    box-shadow: 0 6px 18px rgba(0, 0, 0, 0.35);
  }
  .dir {
    position: absolute; width: 34%; height: 34%; display: grid; place-items: center; border-radius: 10px;
    transition: transform 0.08s, color 0.15s;
  }
  .dir svg { width: 62%; height: 62%; }
  .dir:hover { color: #fff; }
  .up { top: 2%; left: 33%; }
  .down { bottom: 2%; left: 33%; }
  .left { left: 2%; top: 33%; }
  .right { right: 2%; top: 33%; }
  .ok {
    position: absolute; inset: 31%; border-radius: 50% !important;
    background: linear-gradient(160deg, rgba(255, 255, 255, 0.28), rgba(255, 255, 255, 0.06)) !important;
    border: 1px solid rgba(255, 255, 255, 0.22) !important;
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, 0.25), 0 2px 6px rgba(0, 0, 0, 0.4);
    transition: transform 0.08s, box-shadow 0.15s;
  }
  .hit { color: var(--accent) !important; }
  .ok.hit, .back.hit { transform: scale(0.92); box-shadow: 0 0 0 3px color-mix(in srgb, var(--accent) 55%, transparent) !important; }
  .dir.hit { transform: scale(0.88); }

  @media (pointer: coarse) {
    .chip { min-height: 44px; padding: 6px 14px; }
    .controls { --pad: 146px; }
  }
  @media (max-width: 560px) {
    .frame { aspect-ratio: auto; }
    .screen { height: auto; aspect-ratio: 16 / 9; }
    .empty { bottom: auto; aspect-ratio: 16 / 9; padding: 12px; }
    .bar { position: static; padding: 10px 14px 0; gap: 8px; }
    .controls { position: static; justify-content: center; align-items: center; gap: 28px; opacity: 1; padding: 12px 14px 16px; }
    .back { margin-bottom: 0; }
    .meta { display: none; }
  }
  @media (prefers-reduced-motion: reduce) {
    .pulse { animation: none; }
  }
</style>
