<script lang="ts">
  // PC Display panel: localized Chinese + English support.
  import { onDestroy } from "svelte";
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import Message from "#web/components/Message.svelte";
  import { describe, refusal, type AccelPref, type CodecPref, type Selection } from "./encoder.ts";
  import { PoseView } from "./posegfx.ts";
  import { H, W, measureRefresh, probeEncoders, startStream, type ActualEncoder, type StreamHandle, type StreamStats } from "./stream.ts";

  const EYEPIECE_URL = "http://127.0.0.1:4174/";
  let handle: StreamHandle | null = $state(null);
  let starting = $state(false);
  let fps = $state(60);
  let mbps = $state(20);
  let codec = $state<CodecPref>("auto");
  let accel = $state<AccelPref>("hardware");
  let head = $state(false);
  let stats = $state<StreamStats | null>(null);
  let running = $state<ActualEncoder | null>(null);
  let note = $state("");
  let canvas: HTMLCanvasElement | undefined = $state();
  let pose: PoseView | null = null;

  $effect(() => { if (canvas && !pose) pose = new PoseView(canvas); });
  const capture = typeof navigator !== "undefined" && !!navigator.mediaDevices?.getDisplayMedia;
  const webcodecs = typeof window !== "undefined" && "VideoEncoder" in window;
  const linux = typeof navigator !== "undefined" && /Linux/.test(navigator.userAgent) && !/Android/.test(navigator.userAgent);

  const want = $derived({ codec, accel, fps, bitrate: mbps * 1e6, width: W, height: H });
  let probe = $state<Selection | undefined>(undefined);
  $effect(() => {
    const w = want;
    probe = undefined;
    if (!webcodecs) return;
    let current = true;
    probeEncoders(w.fps, w.bitrate, w.codec, w.accel).then((s) => { if (current) probe = s; });
    return () => { current = false; };
  });
  const planned = $derived(probe?.candidates[0]);
  const hwRefused = $derived(!!probe?.refused.some(([, a]) => a === "hardware"));

  let refresh = $state<number | null>(null);
  $effect(() => { measureRefresh().then((r) => (refresh = r)); });

  async function start() {
    const usb = app.usb ?? app.dev?.usb;
    if (!usb) return;
    note = ""; starting = true;
    try {
      handle = await startStream({
        usb, control: app.link, fps, bitrate: mbps * 1e6, codec, accel, headTracking: head,
        onEncoder: (e) => (running = e),
        onStatus: (s) => (stats = s),
        onPose: (p) => pose?.set(p.yaw, p.pitch, p.roll),
        onLog: (l) => app.log(`pcdisplay: ${l}`),
        onStop: (r) => { note = `${i18n.t("已停止：", "stopped: ")}${r}`; handle = null; stats = null; running = null; pose?.reset(); },
      });
    } catch (e) {
      note = e instanceof Error ? e.message : String(e);
      handle = null; running = null;
    } finally {
      starting = false;
    }
  }
  const stop = () => handle?.stop(i18n.t("用户停止", "stopped"));
  onDestroy(() => { void handle?.stop("page left"); });

  const slowCapture = $derived(!!stats && stats.captureFps > 0 && stats.captureFps < fps * 0.9);
</script>

{#if app.usbStock}
<div class="stack tight">
  <div class="note warn small">
    <strong>{i18n.t("眼镜当前处于大疆原厂 USB 模式。", "The goggles are in DJI's USB mode.")}</strong>
    <span>
      {i18n.t(
        "电脑投屏需要切换至 Tinkerglass USB 视频通道（开机自启模式下会自动进入）。点击下方按钮可立即切换，几秒后自动重连，眼镜重启前一直有效。",
        "PC Display needs the tinkerglass USB mode. Switch now: this page reconnects automatically after a few seconds.",
      )}
    </span>
  </div>
  <div>
    <button class="primary" onclick={app.switchUsb} disabled={!!app.busy}>
      {app.busy === "Switching USB" ? i18n.t("正在切换 USB 模式…", "Switching…") : i18n.t("切换为电脑投屏 USB 模式", "Switch USB for PC apps")}
    </button>
  </div>
  <p class="small muted">{i18n.t("若正在使用 eyepiece-pc，切换完成后重新连接即可。", "If eyepiece-pc was waiting, reconnect it afterwards.")}</p>
</div>
{:else}
<div class="stack tight">
  <p class="small muted">
    {i18n.t(
      "通过 USB 将电脑屏幕或窗口低延迟硬解推流到飞行眼镜（最高 1080p 100fps），并支持头追回传。",
      "Streams a screen or window of this computer to the goggles over USB with hardware decoding and optional head tracking.",
    )}
  </p>
  <div class="row small">
    <a class="btn" href={EYEPIECE_URL} target="_blank" rel="noopener noreferrer">{i18n.t("打开 eyepiece-pc", "Open eyepiece-pc")}</a>
    <span class="muted">
      {i18n.t("本机运行", "when")} <code>eyepiece-pc --web</code> {i18n.t("时可访问（", "runs (")}<a href="https://github.com/tinkerglass-org/eyepiece-pc/releases" target="_blank" rel="noopener noreferrer">{i18n.t("下载客户端", "get it")}</a>{i18n.t("），网页推流与客户端不能同时占用。", "). Only one can stream at a time.")}
    </span>
  </div>
  {#if !capture && !handle}
    <div class="note warn small">
      <strong>{i18n.t("电脑投屏需要在电脑端打开。", "Streaming needs a computer.")}</strong>
      <span>{i18n.t("当前浏览器不支持屏幕捕获（手机端请使用「VR 操控 · Via · 手机投屏」分页）。", "This browser can't share a screen. Open this page on a computer.")}</span>
    </div>
  {:else if !webcodecs && !handle}
    <div class="note warn small">
      <strong>{i18n.t("当前浏览器不支持 WebCodecs 视频编码。", "This browser has no WebCodecs video encoder.")}</strong>
      <span>{i18n.t("请使用桌面版、Chrome 或 Edge 浏览器。", "Use Chrome or Edge, or eyepiece-pc.")}</span>
    </div>
  {:else if !handle}
    <div class="row small">
      <label>{i18n.t("帧率", "fps")} <select id="pc-fps" bind:value={fps} disabled={starting}><option value={60}>60 fps</option><option value={100}>100 fps</option></select></label>
      <label>{i18n.t("码率", "Mbit/s")} <select id="pc-mbps" bind:value={mbps} disabled={starting}><option value={10}>10 Mbps</option><option value={20}>20 Mbps</option><option value={40}>40 Mbps</option></select></label>
      <label>{i18n.t("编码格式", "codec")} <select id="pc-codec" bind:value={codec} disabled={starting}><option value="auto">{i18n.t("自动（优先 H.265）", "Auto (H.265, else H.264)")}</option><option value="h264">H.264</option><option value="hevc">H.265</option></select></label>
      <label>{i18n.t("加速方式", "encoder")} <select id="pc-accel" bind:value={accel} disabled={starting}><option value="auto">{i18n.t("自动（优先硬解）", "Auto (hardware, else software)")}</option><option value="hardware">{i18n.t("硬件编码", "Hardware")}</option><option value="software">{i18n.t("软件编码", "Software")}</option></select></label>
      <label class="check"><input type="checkbox" id="pc-head" bind:checked={head} disabled={starting} /> {i18n.t("开启头追回传", "head tracking")}</label>
    </div>
    {#if probe === undefined}
      <p class="small muted">{i18n.t("正在检测浏览器可用的视频编码器…", "Asking the browser which encoders it can use…")}</p>
    {:else if planned}
      <p class="small"><span class="muted">{i18n.t("将使用编码器：", "Will use: ")}</span> <span class="mono">{describe(planned, want)}</span></p>
      {#if planned.accel === "software"}
        <p class="small muted">{i18n.t(`当前为软件编码，${W}x${H} ${fps}fps 下 CPU 占用较高。`, `A software encoder may not keep up at ${W}x${H} and ${fps} fps.`)}</p>
      {/if}
    {:else}
      <div class="note warn small">
        <strong>{i18n.t("浏览器未确认支持该编码参数。", "Not confirmed by this browser.")}</strong>
        <span>{refusal(want, probe.refused)}.</span>
        {#if hwRefused}
          <span>{i18n.t("可尝试将「加速方式」切为「自动」或「软件编码」，或在 chrome://gpu 检查硬件编码状态。", "Try switching encoder to Auto or Software, or check chrome://gpu.")}{#if linux} (Linux VA-API){/if}</span>
        {/if}
      </div>
    {/if}
    <div><button class="primary" onclick={start} disabled={!planned || starting}>{starting ? i18n.t("正在启动投屏…", "Starting…") : i18n.t("开始投屏到眼镜", "Stream to the goggles")}</button></div>
  {:else}
    <div class="row">
      <button onclick={stop}>{i18n.t("停止投屏", "Stop")}</button>
      <label class="check small"><input type="checkbox" id="pc-head-live" bind:checked={head} onchange={() => handle?.setHeadTracking(head)} /> {i18n.t("头追回传", "head tracking")}</label>
      {#if head}<button class="link" onclick={() => handle?.recenter()}>{i18n.t("头追归中", "Recenter")}</button>{/if}
    </div>
    {#if running}
      <p class="small"><span class="muted">{i18n.t("编码器：", "Encoder: ")}</span> <span class="mono">{running.summary}</span><br />
        <span class="muted">{i18n.t("输出流：", "Its output: ")}</span> <span class="mono">{running.codecString}, {running.width}x{running.height}</span></p>
    {/if}
    {#if stats}
      <p class="small mono">{i18n.t("采集", "capture")} {stats.captureFps.toFixed(0)} fps{#if stats.source} / {stats.source}{/if}{#if stats.trackFps} ({i18n.t("头追", "track")} {stats.trackFps.toFixed(0)}){/if}
        · {i18n.t("编码", "encoded")} {stats.fps.toFixed(0)} fps · {stats.mbps.toFixed(1)} Mbps{#if stats.encDropped} · {i18n.t("跳帧", "skipped")} {stats.encDropped}{/if}
        · {i18n.t("延迟", "latency")} {stats.sendToShownP50.toFixed(0)}/{stats.sendToShownP95.toFixed(0)} ms</p>
      {#if slowCapture}
        <p class="small muted">{i18n.t(`当前屏幕采集 ${stats.captureFps.toFixed(0)} fps（目标 ${fps} fps），可能受显示器刷新率${refresh ? `（约 ${refresh} Hz）` : ""}或静态画面限制。`, `Capture delivers ${stats.captureFps.toFixed(0)} of ${fps} fps.`)}</p>
      {/if}
    {/if}
  {/if}
  <canvas bind:this={canvas} width="160" height="120" class:hidden={!head || !handle} aria-label={i18n.t("头部姿态", "Head pose")}></canvas>
  {#if note}<div class="small muted"><Message text={note} /></div>{/if}
</div>
{/if}

<style>
  .tight { gap: 8px; }
  label { display: inline-flex; gap: 6px; align-items: center; }
  .hidden { display: none; }
</style>
