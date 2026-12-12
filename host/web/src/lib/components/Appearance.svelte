<script lang="ts">
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { dataPath } from "#core/goggles.ts";
  import { FILE, PORTRAIT, artwork, decodeArt, defaults, encodeArt, preview, validText } from "../appearance.ts";
  import whale from "../whale.svg";
  import ring from "../../../../../device/core/settings/assets/settings-icon.svg";

  const supported = $derived(app.status?.mods?.some(m => m.id === "core.settings" &&
    m.version.split(".").reduce((v, n) => v * 1000 + Number(n), 0) >= 1003003));
  let form = $state(defaults());
  let loading = $state(true), busy = $state(false), failed = $state(false), saved = $state(false);
  let error = $state("");
  let retry = $state(0);
  const valid = $derived(validText(form.name, 19) && validText(form.subtitle, 35));
  const portrait = $derived.by(() => {
    if (form.portrait) return preview(form.portrait, false);
    const original = Array.from(app.bundle?.files ?? []).find(([path]) => path.endsWith("/whale.tgi"))?.[1];
    return original?.length === PORTRAIT + 8 ? preview(original.subarray(8), false) : "";
  });
  $effect(() => {
    const g = app.g;
    void retry;
    if (!g || !supported) return;
    let live = true;
    loading = true;
    failed = false;
    g.readFile(dataPath("core.settings", FILE)).then(bytes => {
      if (live) form = decodeArt(bytes);
    }).catch(() => { if (live) failed = true; }).finally(() => { if (live) loading = false; });
    return () => { live = false; };
  });
  function reset() {
    form = defaults();
    error = "";
    failed = saved = false;
  }
  async function changeImage(source: File | string, icon: boolean) {
    busy = true;
    saved = false;
    error = "";
    try {
      if (typeof source !== "string" && (!["image/png", "image/jpeg", "image/webp"].includes(source.type) ||
          source.size > 12 * 1024 * 1024)) throw new Error();
      const data = await artwork(source, icon);
      if (icon) form.icon = data;
      else form.portrait = data;
      if (source === whale) form.name = "deepsek";
    } catch {
      error = i18n.t("请使用 12 MB 以内、4000 万像素以下的 PNG、JPEG 或 WebP 图片。", "Choose a PNG, JPEG or WebP up to 12 MB and 40 MP.");
    } finally { busy = false; }
  }
  async function save() {
    const g = app.g;
    if (!g || app.busy || busy || !valid || !supported) return;
    saved = false;
    busy = true;
    error = "";
    try {
      const data = encodeArt(form);
      await app.setData("core.settings", FILE, data);
      if (app.error || g !== app.g) return;
      const read = await g.readFile(dataPath("core.settings", FILE));
      if (!read || read.length !== data.length || !read.every((v,i) => data[i] === v)) throw new Error();
      form = decodeArt(read);
      saved = true;
    } catch {
      error = i18n.t("未能核实眼镜上的外观文件，请重试。", "Could not verify the appearance file. Try again.");
    } finally { busy = false; }
  }
</script>

<section class="card stack">
  <div>
    <h3>{i18n.t("眼镜菜单外观", "Goggles appearance")}</h3>
    <p class="small muted">{i18n.t("保存到这副眼镜，重开「更多」和控制中心后生效。原厂菜单未刷新时，请重启模组。", "Saved on these goggles. Reopen More and the console. Restart the mods if the stock menu is cached.")}</p>
  </div>
  {#if !supported}
    <p>{i18n.t("请先将眼镜端更新到 0.4.19 或更高版本。", "Update the goggles to 0.4.19 or later.")}</p>
  {:else if !app.g || app.lost}
    <p>{i18n.t("请连接眼镜。", "Connect the goggles.")}</p>
  {:else if loading}
    <p>{i18n.t("正在读取眼镜外观…", "Loading appearance…")}</p>
  {:else if failed}
    <div class="row">
      <span>{i18n.t("无法读取已保存的外观。", "Cannot read saved appearance.")}</span>
      <button onclick={() => retry++}>{i18n.t("重试", "Retry")}</button>
      <button onclick={reset}>{i18n.t("从默认值重新编辑", "Edit from defaults")}</button>
    </div>
  {:else}
    <div class="editor">
      <div class="sample">
        <div class="entry">
          <img src={form.icon ? preview(form.icon,true) : ring} alt="" width="52" height="52" />
          <div><strong>{form.name}</strong><small>{form.subtitle}</small></div>
        </div>
        <div class="mini" class:still={form.reduced}>
          {#if portrait}<img src={portrait} alt={i18n.t("控制中心插画", "Console artwork")} />{/if}
          <div><b>{form.name}</b>
            {#key form.name + form.reduced}
              <span>{i18n.t("主页", "Home")}</span>
              <span>{i18n.t("应用", "Apps")}</span>
              <span>{i18n.t("设置", "Settings")}</span>
            {/key}
          </div>
        </div>
      </div>
      <fieldset class="stack" disabled={!!app.busy || busy} oninput={() => saved = false}>
        <div class="pair">
          <label>{i18n.t("入口名称", "Name")}<input type="text" maxlength="19" bind:value={form.name} /></label>
          <label>{i18n.t("副标题", "Subtitle")}<input type="text" maxlength="35" bind:value={form.subtitle} /></label>
        </div>
        <small class:invalid={!valid}>{i18n.t("两项必填，支持英文、数字及半角符号，分别最多 19 和 35 个字符。", "Use printable ASCII for both fields, up to 19 and 35 characters.")}</small>
        {#each ["icon", "portrait"] as kind}
          <div class="row">
            <label class="pick">
              {kind === "icon" ? i18n.t("更换图标", "Change icon") : i18n.t("更换左侧插画", "Change portrait")}
              <input type="file" accept="image/jpeg,image/png,image/webp" onchange={e => {
                const f = e.currentTarget.files?.[0];
                if (f) void changeImage(f, kind === "icon");
                e.currentTarget.value = "";
              }}/>
            </label>
            <small>{kind === "icon" ? "104 × 104" : "316 × 730"} · {i18n.t("居中裁切", "Center crop")}</small>
            <button class="ghost" onclick={() => {
              if (kind === "icon") form.icon = null; else form.portrait = null;
              saved = false;
            }}>{i18n.t("还原图片", "Restore image")}</button>
          </div>
        {/each}
        <label class="row"><input type="checkbox" bind:checked={form.reduced} />{i18n.t("减少动效（关闭眼镜标签和二级页面滑动）", "Reduce motion on tabs and settings pages")}</label>
        <div class="row">
          <button class="primary" disabled={!valid} onclick={save}>{i18n.t("保存到眼镜", "Save to goggles")}</button>
          <button onclick={() => changeImage(whale,true)}>deepsek · {i18n.t("白鲸", "Whale")}</button>
          <button class="ghost" onclick={reset}>{i18n.t("恢复默认", "Restore defaults")}</button>
        </div>
        {#if error}<span role="alert" class="invalid">{error}</span>{/if}
        {#if saved}<strong role="status">{i18n.t("已保存并核对，请重新打开眼镜菜单。", "Saved and verified. Reopen the menu.")}</strong>{/if}
      </fieldset>
    </div>
  {/if}
</section>

<style>
  .editor { display:grid; grid-template-columns:minmax(260px, 34%) 1fr; gap:24px; align-items:center }
  .sample { background:linear-gradient(145deg,#0d1826,#20365a); border-radius:20px; padding:20px; display:grid; gap:18px }
  .entry,.mini { display:flex; align-items:center; gap:16px; padding:16px; border-radius:10px; min-width:0 }
  .entry { background:#0a0d12; color:white; border:2px solid #ffdc36; min-height:102px }
  .entry small { display:block; margin-top:4px; color:#c4cfde }
  .entry div,.mini div { min-width:0; flex:1; overflow-wrap:anywhere }
  .mini { background:linear-gradient(135deg,#fff,#e6e9ff); color:#242740; border:1px solid #d9cfa8 }
  .mini img { width:28%; max-width:86px; aspect-ratio:316/730; border-radius:45px 45px 8px 8px }
  .mini span { display:block; margin-top:8px; font-size:12px; padding:6px 10px; background:#fff; border:1px solid #d7dfef; border-radius:6px }
  .mini span:first-of-type { background:#d5dfff; color:#3358bb; font-weight:600 }
  @media(prefers-reduced-motion:no-preference) {
    .mini:not(.still) span { animation:enter 160ms ease-out }
  }
  @keyframes enter { from { transform:translateX(10px); opacity:.35 } }
  fieldset { border:0; margin:0; padding:0; min-width:0 }
  .pair { display:grid; grid-template-columns:minmax(0,1fr) minmax(0,1.4fr); gap:14px }
  .pair input { box-sizing:border-box; display:block; min-width:0; width:100%; margin-top:6px }
  .pick { position:relative; overflow:hidden; cursor:pointer; font-weight:600; color:var(--accent,#0672dc) }
  .pick:focus-within { outline:2px solid currentColor }
  .pick input { position:absolute; inset:0; opacity:0; width:100%; cursor:pointer }
  .invalid { color:#d63038 }
  @media(max-width:850px) { .editor { grid-template-columns:1fr } .sample { max-width:420px } }
  @media(max-width:520px) { .pair { grid-template-columns:1fr } }
</style>
