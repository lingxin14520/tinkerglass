<script lang="ts">
  // Integrated G3 Console Hub inside tinkerglass:
  // - DJI RC Motion 3 (200Hz ext_touch 1920x1080 AR cursor + trigger + wheel_keys) VR hand controller
  // - Goggles 3 5-way joystick -> Windows PC / USB Android phone control
  // - Built-in minimalist Via browser (direct capture & cast to goggles)
  // - Phone-to-Goggles casting (LAN HTTP receiver + Android USB ADB + standalone Android app)
  import { startStream, type StreamHandle } from "#mods/pcdisplay/web/stream.ts";
  import { onDestroy } from "svelte";
  import type { Adb } from "@yume-chan/adb";
  import { app } from "#web/app.svelte.ts";
  import { toasts } from "#web/toast.svelte.ts";

  interface G3DesktopBridge {
    sendStickEvent?: (text: string) => void;
    sendMotion3Pointer?: (nx: number, ny: number) => void;
    sendMotion3Action?: (action: string) => void;
    startPcControl?: (opts: { mode: "mouse" | "scroll"; headMouse: boolean }) => Promise<{ ok?: boolean; error?: string }>;
    updatePcControl?: (opts: { mode?: "mouse" | "scroll"; headMouse?: boolean }) => Promise<{ ok?: boolean; error?: string }>;
    stopPcControl?: () => Promise<{ ok?: boolean }>;
    startPhoneLan?: (port: number) => Promise<{ ok?: boolean; urls?: string[]; error?: string }>;
    stopPhoneLan?: () => Promise<{ ok?: boolean }>;
    listAndroidPhones?: () => Promise<{ devices: Array<{ serial: string; label: string }>; error?: string }>;
    startPhoneUsb?: (serial?: string) => Promise<{ ok?: boolean; serial?: string; error?: string }>;
    stopPhoneUsb?: () => Promise<{ ok?: boolean }>;
    onPhoneFrame?: (cb: (payload: { data: Uint8Array; mime: "image/jpeg" | "image/png" }) => void) => () => void;
    openVia?: (url?: string) => Promise<{ ok?: boolean; error?: string }>;
    navigateVia?: (url: string) => Promise<{ ok?: boolean; error?: string }>;
    actionVia?: (name: "back" | "forward" | "reload" | "home") => Promise<{ ok?: boolean; error?: string }>;
    startViaStream?: (fps: number, quality: number) => Promise<{ ok?: boolean; error?: string }>;
    stopViaStream?: () => Promise<{ ok?: boolean }>;
    onViaFrame?: (cb: (jpeg: Uint8Array) => void) => () => void;
    onViaState?: (cb: (state: { open: boolean; streaming: boolean; url: string }) => void) => () => void;
  }

  const desktop: G3DesktopBridge | undefined =
    typeof window !== "undefined" ? (window as unknown as { g3Telemetry?: G3DesktopBridge }).g3Telemetry : undefined;

  const adb = $derived<Adb | undefined>(app.dev?.adb);

  // RC Motion 3 & PC Control state
  let pcControlActive = $state(false);
  let controlMode = $state<"mouse" | "scroll">("mouse");
  let motion3Active = $state(false);
  let motion3Status = $state("点击「开启穿越摇杆 3 VR 手柄」，空中指向移动光标，扣扳机点击/拖拽，拨滚轮翻页。");
  let laserNx = $state(0.5);
  let laserNy = $state(0.5);
  let laserDown = $state(false);
  let lastEventText = $state("—");
  let probeOutput = $state("");
  let probing = $state(false);
  let motion3Abort: AbortController | undefined;

  // Via browser state
  let viaUrl = $state("");
  let viaOpen = $state(false);
  let viaStreaming = $state(false);
  let viaStatus = $state(desktop ? "点击「打开 Via」启动极简白浏览窗口，支持一键预览与投屏。" : "桌面端（Electron）支持内置 Via 窗口、局域网/USB 手机投屏与 Windows 鼠标操控。");

  // Phone cast state
  let lanPort = $state(8775);
  let lanActive = $state(false);
  let lanUrls = $state<string[]>([]);
  let usbDevices = $state<Array<{ serial: string; label: string }>>([]);
  let usbSerial = $state("");
  let usbActive = $state(false);
  let phoneStatus = $state("支持局域网无线投屏、Android USB 抓取，也可编译仓库内 android-app/ 通过 Type-C 直连眼镜。");
  let previewCanvas = $state<HTMLCanvasElement | null>(null);
  let framesReceived = $state(0);

  const off: Array<(() => void) | undefined> = [];
  let cast = $state<StreamHandle | undefined>();
  let starting = $state(false);
  let disposed = false;
  let castStatus = $state("");
  async function toggleCast() {
    if (cast) { await cast.stop(); return; }
    const usb = app.usb ?? app.dev?.usb;
    if (!usb || !previewCanvas || starting || !framesReceived) return;
    starting = true;
    try {
      const h = await startStream({ usb, control:app.link, sourceCanvas:previewCanvas, fps:30, bitrate:6e6, codec:"auto",accel:"auto",
        onStatus:s => {castStatus = `发送 ${s.fps} 帧/秒`;}, onStop:reason => {cast=undefined; castStatus=reason;} });
      if (disposed) await h.stop(); else if (h.active) cast=h;
    } catch(e) {castStatus=String(e);} finally {starting=false;}
  }
  let rendering = false;
  if (desktop) {
    off.push(desktop.onViaState?.((st) => {
      viaOpen = st.open;
      viaStreaming = st.streaming;
      if (st.url && st.url !== "via://home") viaUrl = st.url;
      viaStatus = st.streaming
        ? `Via 极简浏览器正在画面采集（${st.url || "主页"}）`
        : st.open ? `Via 极简浏览器已打开（${st.url || "主页"}）` : "Via 浏览器未打开。";
    }));
    off.push(desktop.onViaFrame?.((jpeg) => void drawPreview(jpeg, "image/jpeg")));
    off.push(desktop.onPhoneFrame?.(({ data, mime }) => {
      void drawPreview(data, mime);
    }));
  }

  async function drawPreview(bytes: Uint8Array, mime: "image/jpeg" | "image/png") {
    if (rendering || !previewCanvas) return;
    rendering = true;
    try {
      const copy = new Uint8Array(bytes.byteLength);
      copy.set(bytes);
      const bmp = await createImageBitmap(new Blob([copy], { type: mime }));
      try {
        if (disposed || !previewCanvas) return;
        const ctx = previewCanvas.getContext("2d");
        if (ctx) {
          ctx.fillStyle = "#111214";
          ctx.fillRect(0, 0, previewCanvas.width, previewCanvas.height);
          const scale = Math.min(previewCanvas.width / bmp.width, previewCanvas.height / bmp.height);
          const dw = Math.round(bmp.width * scale);
          const dh = Math.round(bmp.height * scale);
          framesReceived++;
          ctx.drawImage(bmp, Math.round((previewCanvas.width - dw) / 2), Math.round((previewCanvas.height - dh) / 2), dw, dh);
        }
      } finally {
        bmp.close();
      }
    } catch { /* discard undecodable frames */ } finally {
      rendering = false;
    }
  }

  function readInputRecords(
    data: Uint8Array,
    size: 16 | 24,
    onRecord: (r: { type: number; code: number; value: number }) => void,
  ): Uint8Array {
    const view = new DataView(data.buffer, data.byteOffset, data.byteLength);
    let offset = 0;
    while (offset + size <= view.byteLength) {
      const f = offset + size - 8;
      onRecord({
        type: view.getUint16(f, true),
        code: view.getUint16(f + 2, true),
        value: view.getInt32(f + 4, true),
      });
      offset += size;
    }
    return data.slice(offset);
  }

  async function watchInputNode(
    conn: Adb,
    nodePath: string,
    size: 16 | 24,
    signal: AbortSignal,
    onRecord: (r: { type: number; code: number; value: number }) => void,
  ) {
    const proc = await conn.subprocess.noneProtocol.spawn(`exec cat ${nodePath} 2>/dev/null`);
    const reader = proc.output.getReader();
    const cancel = () => { void reader.cancel().catch(() => {}); };
    signal.addEventListener("abort", cancel, { once: true });
    try {
      let pending: Uint8Array = new Uint8Array(0);
      for (;;) {
        const chunk = await reader.read();
        if (chunk.done || signal.aborted) break;
        const merged = new Uint8Array(pending.length + chunk.value.length);
        merged.set(pending);
        merged.set(chunk.value, pending.length);
        pending = readInputRecords(merged, size, onRecord);
      }
    } finally {
      signal.removeEventListener("abort", cancel);
      reader.releaseLock();
      await Promise.resolve().then(() => proc.kill()).catch(() => {});
    }
  }

  async function toggleMotion3() {
    if (motion3Abort) {
      motion3Abort.abort();
      motion3Abort = undefined;
      motion3Active = false;
      motion3Status = "已停止穿越摇杆 3 VR 手柄。";
      toasts.show("已停止穿越摇杆 3 VR 手柄", "info");
      return;
    }
    const conn = adb;
    if (!conn || !app.dev) {
      toasts.show("请先通过 USB 连接 DJI Goggles 3", "error");
      return;
    }
    if (desktop && !pcControlActive) {
      const res = await desktop.startPcControl?.({ mode: controlMode, headMouse: false });
      if (!res?.error) pcControlActive = true;
    }
    const controller = new AbortController();
    motion3Abort = controller;
    motion3Active = true;
    motion3Status = "正在连接穿越摇杆 3（ext_touch / ext_key / wheel_keys）…";
    try {
      const [namesRes, abiRes] = await Promise.all([
        app.dev.sh('for d in /sys/class/input/event*; do [ -e "$d" ] && printf "%s=%s\\n" "$(basename "$d")" "$(cat "$d/device/name" 2>/dev/null)"; done'),
        app.dev.sh("uname -m"),
      ]);
      if (namesRes.code !== 0 || abiRes.code !== 0) throw new Error("设备未返回输入设备或系统架构");
      const size: 16 | 24 = abiRes.out.includes("64") ? 24 : 16;
      const byName = new Map<string, string>();
      for (const line of namesRes.out.split(/\r?\n/)) {
        const [ev, name] = line.trim().split("=");
        if (ev && name) byName.set(name, `/dev/input/${ev}`);
      }
      const touchPath = byName.get("ext_touch");
      const keyPath = byName.get("ext_key");
      const wheelPath = byName.get("wheel_keys");
      if (!touchPath) throw new Error("未找到 ext_touch 节点，请确认穿越摇杆 3 已开机并与 G3 配对。");

      let curX = 960, curY = 540, dirty = false, lastSent = 0, trackingDown = false;
      motion3Status = desktop
        ? "穿越摇杆 3 VR 手柄运行中：空中指哪点哪控制电脑，扣扳机点击/拖拽，拨滚轮翻页！"
        : "穿越摇杆 3 实时坐标已连通（右侧画板实时显示；使用桌面端可直接控制 Windows 鼠标）。";
      toasts.show("穿越摇杆 3 VR 手柄已激活", "success");

      const tasks: Promise<void>[] = [];
      tasks.push(watchInputNode(conn, touchPath, size, controller.signal, (r) => {
        if (r.type === 3) {
          if (r.code === 0x35) { curX = r.value; dirty = true; }
          else if (r.code === 0x36) { curY = r.value; dirty = true; }
          else if (r.code === 0x39) {
            if (r.value >= 0 && !trackingDown) {
              trackingDown = true;
              laserDown = true;
              lastEventText = "扳机 · 按下";
              desktop?.sendMotion3Action?.("ldown");
            } else if (r.value < 0 && trackingDown) {
              trackingDown = false;
              laserDown = false;
              lastEventText = "扳机 · 松开";
              desktop?.sendMotion3Action?.("lup");
            }
          }
        } else if (r.type === 0 && r.code === 0 && dirty) {
          const now = performance.now();
          if (now - lastSent >= 16) {
            lastSent = now;
            dirty = false;
            const nx = Math.max(0, Math.min(1, curX / 1919));
            const ny = Math.max(0, Math.min(1, curY / 1079));
            laserNx = nx;
            laserNy = ny;
            desktop?.sendMotion3Pointer?.(nx, ny);
          }
        }
      }));

      const onKey = (src: string) => (r: { type: number; code: number; value: number }) => {
        if (r.type !== 1 || r.value === 0) return;
        lastEventText = `${src} · code ${r.code}`;
        if (r.code === 103 || r.code === 104 || r.code === 115) desktop?.sendMotion3Action?.("wheel_up");
        else if (r.code === 108 || r.code === 109 || r.code === 114) desktop?.sendMotion3Action?.("wheel_down");
        else if (r.code === 1 || r.code === 14 || r.code === 158) desktop?.sendMotion3Action?.("back");
        else if (r.code === 28 || r.code === 57 || r.code === 96 || r.code === 352) desktop?.sendMotion3Action?.("click");
      };
      if (wheelPath) tasks.push(watchInputNode(conn, wheelPath, size, controller.signal, onKey("滚轮")));
      if (keyPath) tasks.push(watchInputNode(conn, keyPath, size, controller.signal, onKey("按键")));
      await Promise.all(tasks);
    } catch (e) {
      if (!controller.signal.aborted) {
        const msg = e instanceof Error ? e.message : String(e);
        motion3Status = `启动失败：${msg}`;
        toasts.show(msg, "error");
      }
    } finally {
      if (motion3Abort === controller) {
        motion3Abort = undefined;
        motion3Active = false;
      }
    }
  }

  async function probeMotion3() {
    if (!app.dev || probing) return;
    probing = true;
    probeOutput = "正在探测眼镜输入设备（5 秒内请晃动穿越摇杆 3 并按扳机/滚轮）…";
    try {
      const r = await app.dev.sh(
        'for d in /sys/class/input/event*; do [ -e "$d" ] && printf "%s: %s\\n" "$(basename "$d")" "$(cat "$d/device/name" 2>/dev/null)"; done; echo "---"; timeout 4 getevent -lt 2>&1 | head -n 40',
      );
      probeOutput = r.out.trim() || "（无输出）";
      toasts.show("穿越摇杆 3 探测完成", "success");
    } catch (e) {
      probeOutput = e instanceof Error ? e.message : String(e);
    } finally {
      probing = false;
    }
  }

  async function togglePcControl() {
    if (!desktop) return;
    if (pcControlActive) {
      await desktop.stopPcControl?.();
      pcControlActive = false;
      toasts.show("已关闭眼镜操控电脑", "info");
    } else {
      const res = await desktop.startPcControl?.({ mode: controlMode, headMouse: false });
      if (res?.error) { toasts.show(res.error, "error"); return; }
      pcControlActive = true;
      toasts.show("已开启眼镜操控电脑", "success");
    }
  }

  async function toggleLan() {
    if (!desktop) return;
    if (lanActive) {
      await desktop.stopPhoneLan?.();
      lanActive = false;
      lanUrls = [];
      phoneStatus = "局域网手机投屏已停止。";
    } else {
      const res = await desktop.startPhoneLan?.(lanPort);
      if (res?.error) { phoneStatus = res.error; toasts.show(res.error, "error"); return; }
      lanActive = true;
      lanUrls = res?.urls ?? [];
      phoneStatus = `在新版 Android 应用中粘贴配对链接 ${lanUrls.join(" 或 ")}。请勿分享。`;
      toasts.show("局域网手机投屏接收端已启动", "success");
    }
  }

  async function scanUsbPhones() {
    if (!desktop) return;
    const res = await desktop.listAndroidPhones?.();
    if (res?.error) { phoneStatus = res.error; toasts.show(res.error, "error"); return; }
    usbDevices = res?.devices ?? [];
    usbSerial = usbDevices[0]?.serial ?? "";
    phoneStatus = usbDevices.length ? `已发现 ${usbDevices.length} 台 Android 手机` : "未检测到开启 USB 调试的 Android 手机。";
  }

  async function toggleUsbPhone() {
    if (!desktop) return;
    if (usbActive) {
      await desktop.stopPhoneUsb?.();
      usbActive = false;
      phoneStatus = "Android USB 手机抓取已停止。";
    } else {
      const res = await desktop.startPhoneUsb?.(usbSerial || undefined);
      if (res?.error) { phoneStatus = res.error; toasts.show(res.error, "error"); return; }
      usbActive = true;
      phoneStatus = `正在通过 USB 抓取手机画面（${res?.serial}）`;
      toasts.show("已开启 Android USB 手机投屏", "success");
    }
  }

  onDestroy(() => {
    disposed = true;
    for (const unsubscribe of off) unsubscribe?.();
    void cast?.stop();
    if (lanActive) void desktop?.stopPhoneLan?.();
    if (usbActive) void desktop?.stopPhoneUsb?.();
    if (viaStreaming) void desktop?.stopViaStream?.();
    if (pcControlActive) void desktop?.stopPcControl?.();
    motion3Abort?.abort();
  });
</script>

<div class="stack ios-enter">
  <!-- 1. RC Motion 3 VR Hand Controller -->
  <section class="card">
    <div class="row between">
      <div>
        <h3>穿越摇杆 3 · VR 体感手柄</h3>
        <p class="muted small">{motion3Status}</p>
      </div>
      <div class="row">
        <button class="primary" onclick={toggleMotion3} disabled={!adb && !motion3Active}>
          {motion3Active ? "停止 VR 手柄" : "开启穿越摇杆 3 VR 手柄"}
        </button>
        <button onclick={probeMotion3} disabled={!adb || probing}>探测输入节点</button>
      </div>
    </div>

    <div class="hub-grid">
      <div class="stack">
        <div class="row">
          <label class="small muted">
            操控模式
            <select bind:value={controlMode} onchange={() => { if (pcControlActive) void desktop?.updatePcControl?.({ mode: controlMode }); }}>
              <option value="mouse">光标移动 + 扳机点击</option>
              <option value="scroll">网页上下滚动 + 后退</option>
            </select>
          </label>
          {#if desktop}
            <button onclick={togglePcControl}>
              {pcControlActive ? "停止电脑鼠标控制" : "开启电脑鼠标控制"}
            </button>
          {/if}
        </div>
        <div class="meta-row">
          <span class="pill accent">最近事件：{lastEventText}</span>
          <span class="pill idle">坐标：{Math.round(laserNx * 1919)}, {Math.round(laserNy * 1079)}</span>
        </div>
        {#if probeOutput}
          <pre class="log">{probeOutput}</pre>
        {/if}
      </div>

      <div class="laser-pad" aria-label="穿越摇杆 3 实时激光坐标画板">
        <span class="pad-label">1920 × 1080 AR 激光坐标</span>
        <span
          class="laser-dot"
          class:down={laserDown}
          style="transform: translate3d({(laserNx * 100).toFixed(2)}%, {(laserNy * 100).toFixed(2)}%, 0)"
        ></span>
      </div>
    </div>
  </section>

  <!-- 2. Via Minimalist Browser + Phone Cast -->
  <div class="hub-grid">
    <section class="card">
      <h3>Via 极简浏览器（桌面直投）</h3>
      <div class="row">
        <input class="grow" type="text" bind:value={viaUrl} placeholder="输入网址或搜索词…"
          onkeydown={(e) => { if (e.key === "Enter") void desktop?.navigateVia?.(viaUrl); }} />
        <button class="primary" disabled={!desktop} onclick={() => void desktop?.openVia?.(viaUrl || undefined)}>
          {viaOpen ? "聚焦 Via" : "打开 Via"}
        </button>
      </div>
      <div class="row">
        <button disabled={!desktop} onclick={() => void desktop?.navigateVia?.(viaUrl)}>前往</button>
        <button disabled={!desktop} onclick={() => void desktop?.actionVia?.("back")}>后退</button>
        <button disabled={!desktop} onclick={() => void desktop?.actionVia?.("forward")}>前进</button>
        <button class:primary={viaStreaming} disabled={!desktop}
          onclick={() => void (viaStreaming ? desktop?.stopViaStream?.() : desktop?.startViaStream?.(20, 72))}>
          {viaStreaming ? "停止采集 Via" : "采集 Via 画面"}
        </button>
      </div>
      <p class="muted small">{viaStatus}</p>
    </section>

    <section class="card">
      <h3>手机投屏到眼镜（局域网 + Android USB）</h3>
      <div class="row">
        <label class="small muted">端口 <input class="port" type="number" min="1024" max="65535" bind:value={lanPort} /></label>
        <button class="primary" disabled={!desktop} onclick={toggleLan}>
          {lanActive ? "停止局域网接收" : "开启局域网投屏"}
        </button>
      </div>
      <div class="row">
        <button disabled={!desktop} onclick={scanUsbPhones}>扫描 USB 手机</button>
        <select bind:value={usbSerial} disabled={!desktop || !usbDevices.length}>
          {#if !usbDevices.length}<option value="">自动选择 Android 手机</option>{/if}
          {#each usbDevices as d (d.serial)}<option value={d.serial}>{d.serial} ({d.label})</option>{/each}
        </select>
        <button disabled={!desktop} onclick={toggleUsbPhone}>
          {usbActive ? "停止 USB 手机" : "抓取 USB 手机"}
        </button>
      </div>
      <p class="muted small">{phoneStatus}{framesReceived > 0 ? ` · 已接收 ${framesReceived} 帧` : ""}</p>
      <button type="button" onclick={toggleCast} disabled={starting || (!cast && (!(app.usb ?? app.dev?.usb) || !framesReceived))}>{cast ? "停止发送到眼镜" : "将预览发送到眼镜"}</button>
      <span class="muted small" role="status">{castStatus}</span>
      <canvas class="preview" bind:this={previewCanvas} width="1280" height="720"></canvas>
    </section>
  </div>
</div>

<style>
  .hub-grid {
    display: grid;
    gap: 16px;
    grid-template-columns: repeat(auto-fit, minmax(min(100%, 300px), 1fr));
    align-items: start;
  }
  .grow { flex: 1; min-width: 150px; }
  .port { width: 88px; }
  .meta-row { display: flex; flex-wrap: wrap; gap: 8px; }
  .laser-pad {
    position: relative;
    width: 100%;
    aspect-ratio: 16 / 9;
    border-radius: 14px;
    border: 1px solid var(--line);
    background:
      linear-gradient(to right, rgba(0, 122, 255, 0.05) 1px, transparent 1px) 0 0 / 25% 25%,
      linear-gradient(to bottom, rgba(0, 122, 255, 0.05) 1px, transparent 1px) 0 0 / 25% 25%,
      var(--surface-2);
    overflow: hidden;
  }
  .pad-label {
    position: absolute;
    left: 10px;
    top: 8px;
    font-size: 11.5px;
    color: var(--muted);
    font-variant-numeric: tabular-nums;
  }
  .laser-dot {
    position: absolute;
    inset: 0;
    pointer-events: none;
    will-change: transform;
  }
  .laser-dot::after {
    content: "";
    position: absolute;
    left: -7px;
    top: -7px;
    width: 14px;
    height: 14px;
    border-radius: 50%;
    background: var(--accent-2);
    border: 2.5px solid #fff;
    box-shadow: 0 2px 10px rgba(0, 122, 255, 0.45);
    transition: background-color 120ms ease, box-shadow 120ms ease;
  }
  .laser-dot.down::after {
    background: #34c759;
    box-shadow: 0 0 0 6px rgba(52, 199, 89, 0.28);
  }
  .preview {
    width: 100%;
    height: auto;
    border-radius: 12px;
    background: #141416;
    border: 1px solid var(--line);
    display: block;
  }
</style>
