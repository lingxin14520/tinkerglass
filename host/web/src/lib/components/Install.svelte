<script lang="ts">
  // Install (or change the mods): the mods to choose from, already ticked as recommended,
  // one primary action. "Try" (until the goggles restart) is the secondary one, except on
  // PR previews, where it comes first.
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { isCore, isExperimental, modMaturity, requiredIds, supportsFirmware, type Manifest } from "#core/mod/manifest.ts";
  import { device } from "#core/contract.ts";
  import { IS_DEV } from "#web/site.ts";
  import Icon, { type IconName } from "./Icon.svelte";

  const mods = $derived(
    (app.bundle?.meta.mods ?? []).filter(
      (m) => !isCore(m.manifest.id) && (app.devMode || m.manifest.id === "analog" || !isExperimental(m.manifest)),
    ),
  );
  let chosen = $state<string[]>(app.selection());
  /** What the chosen mods require (the install adds it whatever its box says): id → the name of a mod that needs it */
  const required = $derived.by(() => {
    const byId = new Map((app.bundle?.meta.mods ?? []).map((m) => [m.manifest.id, m.manifest]));
    const out = new Map<string, string>();
    const add = (m: Manifest | undefined) => {
      for (const r of m ? requiredIds(m) : []) if (!isCore(r) && !out.has(r)) { out.set(r, m!.name); add(byId.get(r)); }
    };
    for (const id of chosen) add(byId.get(id));
    return out;
  });
  /** What the install adds, counted from the whole bundle: a chosen experimental mod stays chosen with Developer mode off */
  const picked = $derived(
    (app.bundle?.meta.mods ?? []).filter((m) => !isCore(m.manifest.id) && (chosen.includes(m.manifest.id) || required.has(m.manifest.id))),
  );
  const selected = $derived(picked.length);
  const hidden = $derived(picked.filter((m) => !mods.some((x) => x.manifest.id === m.manifest.id)).length);
  const reinstall = $derived(!!app.status?.installed);
  const blocked = $derived(!!app.busy);
  const icon = (m: Manifest): IconName => m.id === "pcdisplay" ? "monitor" : m.id === "background" ? "image" : m.id === "sounds" ? "bolt" : "puzzle";

  function toggle(id: string, on: boolean) {
    chosen = on ? [...new Set([...chosen, id])] : chosen.filter((x) => x !== id);
  }
  const go = (ram: boolean) => app.install([...new Set([...chosen, ...required.keys()])], { ram });
</script>

<div class="stack">
  {#if app.status?.mods?.some(m => m.id === "app_manager") && app.bundle && !app.bundle.meta.mods.some(m => m.manifest.id === "app_manager")}
    <div class="note warn">
      <Icon name="alert" />
      <strong>{i18n.t("应用管理器已暂停发布", "App Manager is temporarily unavailable")}</strong>
      <span>{i18n.t("本次安装不包含应用管理器，安装后将无法从眼镜菜单启动其中的应用。", "This installation leaves out App Manager. Its apps will no longer be accessible from the goggles menu.")}</span>
    </div>
  {/if}
  {#if app.legacy?.running}
    <div class="note warn">
      <Icon name="alert" />
      <strong>The older mod framework natartos is running.</strong>
      <span>Restart the goggles (it doesn't start by itself), then connect again.</span>
    </div>
  {:else if app.legacy?.present}
    <div class="note plain">
      <Icon name="info" />
      <strong>natartos{app.legacy.version ? ` ${app.legacy.version}` : ""} is on the goggles.</strong>
      <span>Installing tinkerglass replaces it. Trying first leaves it alone.</span>
    </div>
  {/if}

  {#if !reinstall}
    <div class="note warn" data-testid="experimental-warning">
      <Icon name="alert" />
      <strong>{i18n.t("实验性开源软件提示", "Experimental software.")}</strong>
      <span>
        {i18n.t(
          "tinkerglass 与大疆（DJI）无官方关联，已在 01.00.1600 固件通过验证。安装过程不会修改系统 /system 分区，如遇异常会自动回退原厂菜单。",
          "tinkerglass is early and not made or supported by DJI. Stock system files are never changed and failures fall back to stock menu.",
        )}
      </span>
    </div>
  {/if}

  <div class="card main">
    <div class="row between head">
      <div class="stack tight">
        <span class="eyebrow">{reinstall ? i18n.t("模组管理", "Your mods") : i18n.t("准备就绪", "Ready to install")}</span>
        <h2>{reinstall ? i18n.t("选择要安装的模组", "Choose your mods") : i18n.t("安装 tinkerglass", "Install tinkerglass")} <span class="ver">{app.bundle?.meta.version ?? ""}</span></h2>
      </div>
      {#if reinstall}<button class="ghost" onclick={() => (app.screen = "overview")} disabled={!!app.busy}>{i18n.t("取消", "Cancel")}</button>{/if}
    </div>
    <p class="muted">
      {#if app.tryDefault}
        {i18n.t("「试跑」仅加载到内存，重启眼镜即恢复原厂，不留痕迹。", "Try runs it until the goggles restart; nothing stays on them.")}
      {:else if reinstall}
        {i18n.t("眼镜界面将按新选择重启一次，原有设置会被保留。", "The goggles' menu restarts once with the new choice. Your settings stay.")}
      {:else}
        {i18n.t("安装后模组会立即生效并出现在眼镜菜单中；后续可随时开启开机自启。", "The mods start right away and appear in the goggles' menu.")}
      {/if}
    </p>

    <ul class="mods" aria-label="Mods">
      {#each mods as m, i (m.manifest.id)}
        {@const x = m.manifest}
        {@const needed = required.get(x.id)}
        {@const on = chosen.includes(x.id) || !!needed}
        <li class="mod-row" style="--i: {i}">
          <label class="mod" class:on>
            <input type="checkbox" checked={on} disabled={!!needed} onchange={(e) => toggle(x.id, e.currentTarget.checked)} />
            <span class="mico"><Icon name={icon(x)} size={22} /></span>
            <span class="body">
              <span class="name"><strong>{i18n.modName(x.id, x.name)}</strong>
                {#if x.default}<span class="pill accent">{i18n.t("推荐", "Recommended")}</span>{/if}
                {#if modMaturity(x) !== "stable"}<span class="pill warn">{modMaturity(x).toUpperCase()}</span>{/if}</span>
              <span class="muted small">{i18n.modSummary(x)}</span>
              {#if needed}<span class="small">{i18n.t(`被「${needed}」依赖，将随之一并安装。`, `Required by ${needed}: installed with it.`)}</span>{/if}
              {#if x.schema === 3 && (!app.fw?.version || !supportsFirmware(x, device.platform, app.fw.version))}
                <span class="small warn">Requires platform / firmware: {Object.entries(x.platforms).map(([platform, range]) => `${platform} ${range}`).join(", ")}.</span>
              {:else if x.schema === 2 && x.firmware && app.fw?.status === "supported" && app.fw.version && !x.firmware.includes(app.fw.version)}
                <span class="small warn">Tested on firmware {x.firmware.join(", ")} only.</span>
              {/if}
            </span>
            <span class="tick" aria-hidden="true"><Icon name="check" size={16} /></span>
          </label>
        </li>
      {/each}
    </ul>

    {#if hidden}
      <p class="muted small" data-testid="hidden-selection">
        {hidden} chosen experimental mod{hidden === 1 ? " is" : "s are"} not listed while Developer mode is off, and
        {hidden === 1 ? "is" : "are"} installed with the rest.
      </p>
    {/if}

    <!-- natartos running: nothing can be installed until the goggles restart (see the note above) -->
    {#if !app.legacy?.running}
    <div class="row actions">
      {#if app.tryDefault}
        <button class="primary big" onclick={() => go(true)} disabled={blocked}><Icon name="play" /> {i18n.t("内存试跑（重启还原）", "Try until restart")}</button>
        <button class="big" onclick={() => go(false)} disabled={blocked}>{i18n.t("永久安装", "Install")}</button>
      {:else}
        <button class="primary big" onclick={() => go(false)} disabled={blocked}>
          <Icon name="download" /> {reinstall ? i18n.t(`安装所选 ${selected} 个模组`, `Install ${selected} mod${selected === 1 ? "" : "s"}`) : i18n.t("一键安装", "Install")}
        </button>
        <!-- not when installed: a try would hide the installed mods until the next restart -->
        {#if !reinstall}<button class="big ghost" onclick={() => go(true)} disabled={blocked}>{i18n.t("仅内存试跑（重启还原）", "Just try it (until restart)")}</button>{/if}
      {/if}
    </div>
    {/if}
    <p class="small muted">{i18n.t(`已选 ${selected - hidden} / ${mods.length} 个模组（核心显示与菜单服务将随安装自动包含）。`, `${selected - hidden} of ${mods.length} selected. The display and menu services come with every install.`)}</p>
  </div>

  {#if app.lines.length}
    <details class="small"><summary>{i18n.t("连接详情", "Connection details")}</summary><pre class="log">{app.lines.join("\n")}</pre></details>
  {/if}
</div>

<style>
  .main { padding: 26px; gap: 18px; }
  .tight { gap: 4px; }
  .head { align-items: flex-start; }
  .ver { color: var(--muted); font-weight: 500; font-size: 0.7em; }
  .mods { list-style: none; margin: 0; padding: 0; display: grid; gap: 10px; grid-template-columns: repeat(auto-fit, minmax(min(320px, 100%), 1fr)); }
  .mod-row { animation: iosEnter 320ms var(--ease-smooth) calc(var(--i, 0) * 40ms) both; }
  .mod { display: flex; gap: 14px; align-items: flex-start; padding: 14px 16px; border: 1.5px solid var(--line); border-radius: 16px; cursor: pointer;
    transition: transform 220ms var(--ease-spring), border-color 180ms ease, background-color 180ms ease, box-shadow 220ms var(--ease-smooth); height: 100%; min-height: 44px; }
  .mod:hover { border-color: var(--line-strong); transform: translateY(-2px); box-shadow: var(--shadow); }
  .mod:active { transform: scale(0.985); }
  .mod.on { border-color: var(--accent); background: color-mix(in srgb, var(--accent-soft) 45%, var(--surface)); box-shadow: 0 4px 14px rgb(0 122 255 / 0.12); }
  .mod input { position: absolute; opacity: 0; width: 1px; height: 1px; }
  .mod:has(input:focus-visible) { outline: 2px solid var(--accent); outline-offset: 2px; }
  .mico { display: inline-grid; place-items: center; width: 40px; height: 40px; border-radius: 12px; background: var(--surface-2); color: var(--muted); flex: none;
    transition: transform 240ms var(--ease-spring), background-color 180ms ease, color 180ms ease; }
  .on .mico { background: var(--accent-soft); color: var(--accent); transform: scale(1.06); }
  .body { display: grid; gap: 3px; flex: 1; min-width: 0; }
  .name { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; }
  .tick { width: 24px; height: 24px; border-radius: 50%; border: 1.5px solid var(--line-strong); display: inline-grid; place-items: center; flex: none; color: transparent;
    transition: transform 260ms var(--ease-spring), background-color 180ms ease, border-color 180ms ease, color 160ms ease; }
  .on .tick { background: var(--accent); border-color: var(--accent); color: var(--accent-ink); transform: scale(1.08); }
  .warn { color: var(--warn); }
  .actions { gap: 12px; }
  @media (max-width: 600px) {
    .main { padding: 18px; }
    .mod { padding: 12px; gap: 12px; }
    .mico { width: 34px; height: 34px; }
    /* the primary action stays in reach while the list scrolls */
    .actions { position: sticky; bottom: 0; z-index: 2; margin-inline: -18px; padding: 12px 18px max(12px, env(safe-area-inset-bottom, 0px));
      background: color-mix(in srgb, var(--surface) 92%, transparent); backdrop-filter: blur(6px); border-top: 1px solid var(--line); gap: 8px; }
    .actions .big { width: 100%; min-height: 48px; padding-block: 12px; }
  }
</style>
