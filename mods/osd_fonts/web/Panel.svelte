<script module lang="ts">
  /** The settings this panel shows itself; the mod card's form leaves them out. */
  export const handles = ["font", "icons", "goggles_font"];
</script>

<script lang="ts">
  // osd_fonts: full Chinese localization + reliable iOS button-triggered file upload with inline & toast feedback.
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { toasts } from "#web/toast.svelte.ts";
  import type { Manifest } from "#core/mod/manifest.ts";
  import { dataPath } from "#core/goggles.ts";
  import { drawRow, fontToTextLayer, loadFontFace, readSheets } from "./dpf.ts";
  import { buildOfa, drawSample, fontToFaces, ofaGlyphs } from "./ofa.ts";

  let { manifest }: { manifest: Manifest } = $props();

  const ID = "osd_fonts";
  const DPF = "osd_fonts.dpf";
  const OFA = "osd_fonts.ofa";
  const ASSETS = `/vendor/tinkerglass/current/mods/${ID}/assets`;
  const fonts = $derived(manifest.config?.font?.options ?? []);
  const icons = $derived(manifest.config?.icons?.options ?? []);
  const gfonts = $derived(manifest.config?.goggles_font?.options ?? []);
  const maxKb = $derived(manifest.data?.goggles_pack?.max_kb ?? 512);
  let font = $state("auto");
  let icon = $state("auto");
  let gfont = $state("dji");
  let working = $state("");
  let note = $state({ part: "", text: "", err: false });
  let canvas: HTMLCanvasElement | undefined = $state();
  let gcanvas: HTMLCanvasElement | undefined = $state();
  let overlayInput: HTMLInputElement | undefined = $state();
  let gogglesInput: HTMLInputElement | undefined = $state();
  let previewError = $state("");
  let gpreviewNote = $state("");

  const PRESET_FONTS = [
    { id: "orbitron", name: "科幻 HUD", en: "Orbitron HUD", file: "Orbitron-HUD.ttf" },
    { id: "rajdhani", name: "竞速窄体", en: "Rajdhani Racing", file: "Rajdhani-Racing.ttf" },
    { id: "jetbrains", name: "极客等宽", en: "JetBrains Mono", file: "JetBrainsMono-Bold.ttf" },
    { id: "atkinson-bold", name: "极清粗体", en: "Atkinson Bold", file: "Atkinson-Bold.ttf" },
    { id: "atkinson-mono", name: "易读等宽", en: "Atkinson Mono", file: "Atkinson-Mono.ttf" },
  ] as const;

  const errText = (e: unknown) => (e instanceof Error ? e.message : String(e));

  const SAMPLE = "ALT 32M  LQ 99  0.0V 99%";
  const native = (name: string) => (name === "auto" ? "inav" : name);
  const layerPath = (name: string) => (name === "uploaded" ? dataPath(ID, DPF) : `${ASSETS}/text-${name}.dpf`);

  $effect(() => {
    const g = app.g;
    const name = native(font);
    void app.configTick;
    if (!g || !canvas) return;
    let live = true;
    previewError = "";
    (async () => {
      const bytes = await g.readFile(layerPath(name));
      if (!bytes?.length) throw new Error(i18n.t("眼镜上尚未找到该字体层", "no such layer on the goggles"));
      const sheet = readSheets(bytes)[0];
      if (!live) return;
      drawRow(canvas!, sheet, [...SAMPLE].map((ch) => ch.charCodeAt(0)));
    })().catch((e) => { if (live) previewError = errText(e); });
    return () => { live = false; };
  });

  const GSAMPLE = "15.2V 99% 12:34 RC 9 Mbps";
  $effect(() => {
    const g = app.g;
    const name = gfont;
    void app.configTick;
    if (!g || !gcanvas) return;
    let live = true;
    gpreviewNote = "";
    if (name === "dji") {
      gcanvas.width = gcanvas.height = 0;
      gpreviewNote = i18n.t("当前使用大疆原厂状态字体。", "DJI's own typeface: nothing is served.");
      return;
    }
    (async () => {
      const bytes = await g.readFile(name === "uploaded" ? dataPath(ID, OFA) : `${ASSETS}/goggles-${name}.ofa`);
      if (!bytes?.length) throw new Error(name === "uploaded" ? i18n.t("尚未上传自定义字体", "nothing uploaded yet") : i18n.t("眼镜上未找到字体包", "not on the goggles"));
      if (live) drawSample(gcanvas!, bytes, 2, GSAMPLE);
    })().catch((e) => { if (live) { gcanvas!.width = gcanvas!.height = 0; gpreviewNote = `${i18n.t("暂无预览：", "no preview: ")}${errText(e)}`; } });
    return () => { live = false; };
  });

  $effect(() => {
    const g = app.g;
    void app.configTick;
    if (!g) return;
    g.getConfig(ID).then((c) => {
      font = c.font ?? String(manifest.config?.font?.default ?? "auto");
      icon = c.icons ?? String(manifest.config?.icons?.default ?? "auto");
      gfont = c.goggles_font ?? String(manifest.config?.goggles_font?.default ?? "dji");
    }, () => {});
  });

  async function set(key: "font" | "icons" | "goggles_font", value: string) {
    if (!app.g) return;
    await app.setConfig(ID, { [key]: value });
    if (app.error) return;
    if (key === "font") font = value; else if (key === "icons") icon = value; else gfont = value;
  }

  async function convertOverlay(file: File) {
    toasts.show(i18n.t(`正在转换字体 ${file.name}…`, `Converting ${file.name}…`), "info");
    const layer = fontToTextLayer(await loadFontFace(file));
    await app.setData(ID, DPF, layer);
    if (app.error) throw new Error(app.error);
    await set("font", "uploaded");
    const msg = i18n.t(
      `${file.name} 已转换并写入眼镜（${(layer.length / 1024).toFixed(0)} KB），已切换为「已上传自定义字体」。`,
      `${file.name}: ${(layer.length / 1024).toFixed(0)} KB written to the goggles.`,
    );
    note = { part: "overlay", text: msg, err: false };
    toasts.show(msg, "success");
  }

  async function convertGoggles(file: File) {
    toasts.show(i18n.t(`正在转换眼镜状态字体 ${file.name}…`, `Converting ${file.name}…`), "info");
    let atlas: Uint8Array;
    if (/\.ofa$/i.test(file.name)) {
      atlas = new Uint8Array(await file.arrayBuffer());
      if (!ofaGlyphs(atlas)) throw new Error(i18n.t(`${file.name} 不是有效的 .ofa 字体图集`, `${file.name} is not an .ofa atlas`));
    } else {
      atlas = buildOfa(fontToFaces(await loadFontFace(file)));
    }
    if (atlas.length > maxKb * 1024) {
      throw new Error(i18n.t(`转换后的字体包 ${(atlas.length / 1024).toFixed(0)} KB 超过上限 ${maxKb} KB`, `the atlas is ${(atlas.length / 1024).toFixed(0)} KB, more than ${maxKb} KB`));
    }
    await app.setData(ID, OFA, atlas);
    if (app.error) throw new Error(app.error);
    if (gfont !== "uploaded") await set("goggles_font", "uploaded");
    else if (app.status?.session.running) await app.restart();
    if (app.error) throw new Error(app.error);
    const msg = i18n.t(
      `${file.name} 已写入眼镜（${ofaGlyphs(atlas)![0]} 字形，${(atlas.length / 1024).toFixed(0)} KB）。`,
      `${file.name}: ${ofaGlyphs(atlas)![0]} glyphs, ${(atlas.length / 1024).toFixed(0)} KB on the goggles.`,
    );
    note = { part: "goggles", text: msg, err: false };
    toasts.show(msg, "success");
  }

  async function applyPreset(preset: (typeof PRESET_FONTS)[number], part: "overlay" | "goggles") {
    if (!app.g) {
      const msg = i18n.t("请先通过 USB 连接飞行眼镜后再应用字体。", "Connect the goggles over USB first.");
      note = { part, text: msg, err: true };
      toasts.show(msg, "error");
      return;
    }
    working = `${part}:${preset.id}`;
    note = { part: "", text: "", err: false };
    try {
      const res = await fetch(`/fonts/${preset.file}`);
      if (!res.ok) throw new Error(i18n.t(`预设字体下载失败（HTTP ${res.status}）`, `Failed to load preset (${res.status})`));
      const blob = await res.blob();
      const file = new File([blob], preset.file, { type: "font/ttf" });
      await (part === "overlay" ? convertOverlay(file) : convertGoggles(file));
    } catch (e) {
      const msg = errText(e);
      note = { part, text: `${i18n.t("应用预设失败：", "Preset failed: ")}${msg}`, err: true };
      app.error = msg;
      toasts.show(note.text, "error");
    } finally {
      working = "";
    }
  }

  async function picked(el: HTMLInputElement, part: "overlay" | "goggles") {
    const f = el.files?.[0];
    el.value = "";
    if (!f) return;
    if (!app.g) {
      const msg = i18n.t("请先通过 USB 连接飞行眼镜后再上传字体。", "Connect the goggles over USB before uploading.");
      note = { part, text: msg, err: true };
      toasts.show(msg, "error");
      return;
    }
    working = part;
    note = { part: "", text: "", err: false };
    try {
      await (part === "overlay" ? convertOverlay(f) : convertGoggles(f));
    } catch (e) {
      const msg = errText(e);
      note = { part, text: `${i18n.t("上传失败：", "Upload failed: ")}${msg}`, err: true };
      app.error = msg;
      toasts.show(note.text, "error");
    } finally {
      working = "";
    }
  }
</script>

<div class="stack fields">
  <h4>{i18n.t("飞控 OSD 叠加层（Betaflight / INAV）", "Flight controller overlay")}</h4>
  <div class="field">
    <span class="small">{i18n.t("实时效果预览", "Preview")}</span>
    <canvas bind:this={canvas} class="preview" aria-label={i18n.t("飞控 OSD 字体预览", "Preview of the overlay typeface")}></canvas>
    {#if previewError}<span class="small muted">{i18n.t("暂无预览：", "no preview: ")}{previewError}</span>{/if}
  </div>
  <div class="field">
    <label class="small">{i18n.t("飞控 OSD 字体", "Typeface")}
      <select value={font} onchange={(e) => set("font", e.currentTarget.value)} disabled={!!app.busy}>
        {#each fonts as o (o)}<option value={o}>{i18n.cfgOption(o)}</option>{/each}
      </select></label>
    {#if manifest.config?.font?.help}<span class="small muted">{i18n.cfgHelp(manifest.config.font.help)}</span>{/if}
  </div>
  <div class="field">
    <label class="small">{i18n.t("飞控 OSD 图标样式", "Symbols")}
      <select value={icon} onchange={(e) => set("icons", e.currentTarget.value)} disabled={!!app.busy}>
        {#each icons as o (o)}<option value={o}>{i18n.cfgOption(o)}</option>{/each}
      </select></label>
    {#if manifest.config?.icons?.help}<span class="small muted">{i18n.cfgHelp(manifest.config.icons.help)}</span>{/if}
  </div>
  <div class="field">
    <span class="small label-txt">{i18n.t("内置精选字体（点一下直接刷入，无需找字体文件）", "Built-in preset fonts (one-click apply)")}</span>
    <div class="preset-row">
      {#each PRESET_FONTS as p (p.id)}
        <button type="button" class="preset-btn" onclick={() => applyPreset(p, "overlay")} disabled={!!working || !!app.busy}>
          {working === `overlay:${p.id}` ? i18n.t("写入中…", "Applying…") : i18n.t(p.name, p.en)}
        </button>
      {/each}
    </div>
  </div>
  <div class="field">
    <span class="small label-txt">{i18n.t("上传自定义字体（.ttf / .otf）", "Your own typeface (.ttf, .otf)")}</span>
    <input bind:this={overlayInput} class="hidden-file" type="file" accept=".ttf,.otf,.woff,.woff2,font/ttf,font/otf" onchange={(e) => picked(e.currentTarget, "overlay")} />
    <div class="row">
      <button type="button" class="btn" onclick={() => overlayInput?.click()} disabled={!!working || !!app.busy}>
        {working === "overlay" ? i18n.t("正在转换并写入…", "Converting…") : i18n.t("选择字体文件并上传", "Choose font file & upload")}
      </button>
    </div>
    <span class="small muted">
      {i18n.t(
        "在本地自动转换为眼镜专用字体图集并切换为「已上传自定义字体」，图标仍按上方设置保留。",
        "Converted here into the goggles' own atlas format and chosen as uploaded; symbols keep coming from the setting above.",
      )}
    </span>
    {#if note.part === "overlay"}<span class="small" class:err-txt={note.err} class:ok-txt={!note.err}>{note.text}</span>{/if}
  </div>

  <h4>{i18n.t("眼镜自带状态读数（电压 / 电量 / 码率）", "Goggles' own readouts")}</h4>
  <div class="field">
    <span class="small">{i18n.t("状态字体预览", "Preview")}</span>
    <canvas bind:this={gcanvas} class="preview" aria-label={i18n.t("眼镜状态字体预览", "Preview of the goggles' OSD typeface")}></canvas>
    {#if gpreviewNote}<span class="small muted">{gpreviewNote}</span>{/if}
  </div>
  <div class="field">
    <label class="small">{i18n.t("眼镜状态字体", "Typeface")}
      <select value={gfont} onchange={(e) => set("goggles_font", e.currentTarget.value)} disabled={!!app.busy}>
        {#each gfonts as o (o)}<option value={o}>{i18n.cfgOption(o)}</option>{/each}
      </select></label>
    {#if manifest.config?.goggles_font?.help}<span class="small muted">{i18n.cfgHelp(manifest.config.goggles_font.help)}</span>{/if}
  </div>
  <div class="field">
    <span class="small label-txt">{i18n.t("内置精选状态字体（一键刷入眼镜）", "Built-in goggles readout fonts (one-click apply)")}</span>
    <div class="preset-row">
      {#each PRESET_FONTS as p (p.id)}
        <button type="button" class="preset-btn" onclick={() => applyPreset(p, "goggles")} disabled={!!working || !!app.busy}>
          {working === `goggles:${p.id}` ? i18n.t("写入中…", "Applying…") : i18n.t(p.name, p.en)}
        </button>
      {/each}
    </div>
  </div>
  <div class="field">
    <span class="small label-txt">{i18n.t("上传眼镜状态字体（.ttf / .otf / .ofa）", "Your own typeface (.ttf, .otf or .ofa)")}</span>
    <input bind:this={gogglesInput} class="hidden-file" type="file" accept=".ttf,.otf,.ofa,.woff,.woff2,font/ttf,font/otf,application/octet-stream" onchange={(e) => picked(e.currentTarget, "goggles")} />
    <div class="row">
      <button type="button" class="btn" onclick={() => gogglesInput?.click()} disabled={!!working || !!app.busy}>
        {working === "goggles" ? i18n.t("正在转换并写入…", "Converting…") : i18n.t("选择状态字体并上传", "Choose font / .ofa & upload")}
      </button>
    </div>
    <span class="small muted">
      {i18n.t(
        "自动生成眼镜四档字号图集并写入，写入后眼镜界面会自动重载以生效（仅替换数字与字母，保留原厂图标）。",
        "Converted into an atlas for the four OSD sizes and chosen as uploaded; the goggles' UI reloads to pick it up.",
      )}
    </span>
    {#if note.part === "goggles"}<span class="small" class:err-txt={note.err} class:ok-txt={!note.err}>{note.text}</span>{/if}
  </div>
</div>

<style>
  .preview { max-width: 100%; border-radius: var(--r-sm); border: 1px solid var(--line); }
  .fields { gap: 14px; }
  .field { display: grid; gap: 6px; max-width: 500px; }
  h4 { margin: 6px 0 0; font-size: 0.96em; }
  label.small, .label-txt { display: grid; gap: 5px; font-weight: 600; }
  .hidden-file { display: none; }
  .preset-row { display: flex; flex-wrap: wrap; gap: 8px; }
  .preset-btn {
    padding: 6px 12px;
    border-radius: 999px;
    border: 1px solid var(--line-strong);
    background: var(--surface-alt, #f5f5f7);
    color: var(--ink);
    font-size: 0.86rem;
    font-weight: 560;
    cursor: pointer;
    transition: transform 0.16s cubic-bezier(0.23, 1, 0.32, 1), background-color 0.18s ease, border-color 0.18s ease;
  }
  .preset-btn:hover:not(:disabled) { border-color: var(--accent); background: var(--accent-soft); color: var(--accent); }
  .preset-btn:active:not(:disabled) { transform: scale(0.96); }
  .preset-btn:disabled { opacity: 0.55; cursor: not-allowed; }
  .ok-txt { color: var(--ok); font-weight: 560; }
  .err-txt { color: var(--bad); font-weight: 560; }
</style>
