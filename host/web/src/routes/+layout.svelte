<script lang="ts">
  import "../app.css";
  import { onMount } from "svelte";
  import { resolve } from "$app/paths";
  import { page } from "$app/state";
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import Icon from "#web/components/Icon.svelte";
  import LanguageModal from "#web/components/LanguageModal.svelte";
  import ToastStack from "#web/components/ToastStack.svelte";
  import UpdateNotice from "#web/components/UpdateNotice.svelte";
  import { connection } from "#web/connection.svelte.ts";
  import { firmwareWarning } from "#web/firmware.ts";
  import { COLORS, DARK } from "#web/pwa.ts";
  import { DISCORD_URL, IS_DEV, PREVIEW_PR, PREVIEW_TITLE, PREVIEW_URL, REPO_URL, SOURCE, VERSION } from "#web/site.ts";
  import { updates } from "#web/update.svelte.ts";
  let { children } = $props();

  onMount(() => {
    updates.idle = () => !app.dev && !app.busy;   // nothing connected, nothing running: a switch costs nothing
    void updates.start();
  });
  // phones: the firmware warning stays on screen, its explanation opens on a tap
  let explain = $state(typeof matchMedia === "undefined" || matchMedia("(min-width: 600px)").matches);
  const fwWarn = $derived(firmwareWarning(connection.fw, connection.connected, connection.enforcing));
  const here = (p: string) => page.url.pathname.endsWith(p) ? "page" : undefined;
  // the app's state is in this bundle anyway (UpdateNotice); the header shows whether the mods run
  const running = $derived(connection.connected && app.running && !app.lost);
</script>

<svelte:head>
  <title>{i18n.brandName}</title>
  <!-- browser and installed-app title bar: the page background (app.css --bg; previews: --warn-soft) -->
  <meta name="theme-color" media="(prefers-color-scheme: light)" content={SOURCE === "preview" ? COLORS.warnSoft : COLORS.bg} />
  <meta name="theme-color" media="(prefers-color-scheme: dark)" content={SOURCE === "preview" ? DARK.warnSoft : DARK.bg} />
</svelte:head>

<div class="banners">
  {#if SOURCE === "preview"}
    <div class="preview" role="alert">
      <div class="wrap">
        <div class="pv-top"><Icon name="alert" size={18} /><span class="pv-head">
          {#if IS_DEV}
            <strong>Development build: latest main branch, not a release.</strong>
          {:else}
            <strong>Unchecked code: a preview of
              {#if PREVIEW_URL}<a href={PREVIEW_URL} target="_blank" rel="noopener">pull request #{PREVIEW_PR}</a>{:else}a pull request{PREVIEW_PR ? ` (#${PREVIEW_PR})` : ""}{/if}.</strong>
            {#if PREVIEW_TITLE}<span class="pv-title" title={PREVIEW_TITLE}>{PREVIEW_TITLE}</span>{/if}
          {/if}
        </span></div>
        <span class="pv-body">{IS_DEV ? "This build may be unstable. Use it at your own risk." : "Nobody has reviewed it yet. Use it only if you trust the change."} "Try" runs it until the goggles restart.</span>
      </div>
    </div>
  {/if}
  {#if fwWarn}
    <div class="fw" role="alert" data-testid="fw-warning">
      <details class="wrap fw-in" bind:open={explain}>
        <summary><Icon name="alert" size={24} /><strong>{fwWarn.title}: mods may not work</strong><span class="why">Why?</span></summary>
        <span>{fwWarn.body}</span>
      </details>
    </div>
  {/if}
</div>

<header class="top">
  <div class="wrap top-in">
    <a class="brand" href={resolve("/")}>
      <!-- the two-lens mark of docs/images/mark.svg, in the theme's colours -->
      <svg viewBox="66 132 380 248" width="46" height="30" aria-hidden="true"><defs><linearGradient id="brand" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="var(--accent)"/><stop offset="1" stop-color="var(--accent-2)"/></linearGradient></defs><circle cx="190" cy="256" r="104" fill="none" stroke="url(#brand)" stroke-width="40"/><circle cx="190" cy="256" r="38" fill="var(--accent)"/><circle cx="322" cy="256" r="104" fill="none" stroke="url(#brand)" stroke-width="40" opacity="0.45"/></svg>
      {i18n.brandName}
    </a>
    <!-- the app is the centrepiece: always in the middle, the same on every page; it is lit
         while you are in it, and a green dot on its corner says the mods run (the dot is out of
         the layout flow, so the header never changes size or moves) -->
    <a class="app" href={resolve("/app")} aria-current={here("/app/")}>
      <Icon name={connection.connected ? "monitor" : "plug"} size={18} /> {i18n.t("控制台", "App")}
      {#if running}<span class="dot live" title={i18n.t("模组运行中", "The mods are running")}></span><span class="sr">(running)</span>{/if}
    </a>
    <nav class="row">
      <a href={resolve("/console")} aria-current={here("/console/")}>{i18n.t("VR与投屏", "VR & Cast")}</a>
      <a href={resolve("/mods")} aria-current={here("/mods/")}>{i18n.t("模组", "Mods")}</a>
      <a class="hide-xs" href={resolve("/about")} aria-current={here("/about/")}>{i18n.t("关于", "About")}</a>
      <button type="button" class="lang-btn" onclick={() => i18n.openPicker()} title={i18n.t("切换语言", "Switch language")}>
        {i18n.isZh ? "中文" : "EN"}
      </button>
    </nav>
  </div>
</header>

<main>{@render children()}</main>

<footer>
  <div class="wrap foot">
    <div class="cols">
      <div class="col">
        <h3>{i18n.t("控制台导航", "tinkerglass")}</h3>
        <ul>
          <li><a href={resolve("/app")}>{i18n.t("设备控制台", "App")}</a></li>
          <li><a href={resolve("/console")}>{i18n.t("VR 操控与投屏", "VR & Cast")}</a></li>
          <li><a href={resolve("/mods")}>{i18n.t("模组库", "Mods")}</a></li>
          <li><a href={resolve("/about")}>{i18n.t("关于、致谢与开源许可", "About, credits and licenses")}</a></li>
        </ul>
      </div>
      <div class="col">
        <h3>{i18n.t("开源代码", "Source")}</h3>
        <ul>
          <li><a href="https://github.com/lingxin14520/tinkerglass" target="_blank" rel="noopener">lingxin14520/tinkerglass <span class="muted">· {i18n.t("中文控制台、VR 手柄与安卓端", "Chinese UI, VR & Android app")}</span></a></li>
          <li><a href="https://github.com/lingxin14520/g3-console" target="_blank" rel="noopener">lingxin14520/g3-console <span class="muted">· {i18n.t("G3 中文独立控制台", "Standalone G3 Console")}</span></a></li>
          <li><a href={REPO_URL} target="_blank" rel="noopener">tinkerglass (上游) <span class="muted">· {i18n.t("模组、运行时与 CLI", "mods, runtime, CLI")}</span></a></li>
          <li><a href="https://github.com/tinkerglass-org/eyepiece-pc" target="_blank" rel="noopener">eyepiece-pc <span class="muted">· {i18n.t("电脑硬解投屏端", "the PC side of PC Display")}</span></a></li>
        </ul>
      </div>
      <div class="col">
        <h3>{i18n.t("社区与反馈", "Community")}</h3>
        <ul>
          <li><a class="ext" href={DISCORD_URL}><Icon name="discord" size={16} /> Discord <span class="muted">· {i18n.t("交流与求助", "chat and help")}</span></a></li>
          <li><a class="ext" href="{REPO_URL}/issues"><Icon name="github" size={16} /> Issues <span class="muted">· {i18n.t("问题反馈", "report a problem")}</span></a></li>
        </ul>
      </div>
    </div>
    <!-- toolya's attribution must stay in the footer (its AGPL section 7(b) term, see NOTICE) -->
    <p class="fine muted">
      <span>
        {#if i18n.isZh}
          tinkerglass {VERSION} 为<a class="plain" href="{REPO_URL}/blob/main/LICENSE">开源自由软件</a>，基于
          toolya - <a class="plain" href="https://toolya.dev">https://toolya.dev</a> 与 <a class="plain" href="https://github.com/grom-labs/natartos">natartos</a>，
          与大疆（DJI）无任何官方关联或授权关系。
        {:else}
          tinkerglass {VERSION} is <a class="plain" href="{REPO_URL}/blob/main/LICENSE">free software</a>, based on
          toolya - <a class="plain" href="https://toolya.dev">https://toolya.dev</a> and <a class="plain" href="https://github.com/grom-labs/natartos">natartos</a>,
          not affiliated with, authorized, or endorsed by DJI.
        {/if}
      </span>
    </p>
  </div>
</footer>

<UpdateNotice />
<ToastStack />
<LanguageModal />

<style>
  /* stay on screen while scrolling, on every page */
  .banners { position: sticky; top: 0; z-index: 10; }
  .preview { background: var(--warn-soft); color: var(--ink); font-size: 15px; padding-block: 8px; border-bottom: 3px solid var(--warn); }
  .preview a { color: inherit; text-decoration: underline; }
  .preview .pv-top { padding-block: 4px; display: flex; gap: 8px; align-items: center; color: var(--ink); }
  .preview .pv-top :global(svg) { color: var(--warn); flex: none; }
  .preview span { display: block; padding-bottom: 4px; }
  /* always shown (the banner does not collapse), lined up with the text next to the icon */
  .preview .pv-body { padding-left: 26px; }
  /* the PR's title on a second line, one line long (the full title on hover and on the PR) */
  .preview .pv-head { display: flex; flex-direction: column; min-width: 0; padding-bottom: 0; }
  .preview .pv-title { padding-bottom: 0; font-size: 0.93em; color: var(--muted); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .fw { background: var(--warn); color: var(--surface); padding-block: 12px; box-shadow: 0 4px 14px rgb(0 0 0 / 0.15); }
  .fw summary { display: flex; gap: 12px; align-items: center; font-weight: inherit; list-style: none; }
  .fw summary::-webkit-details-marker { display: none; }
  .fw summary :global(svg) { flex: none; }
  .fw .why { margin-left: auto; padding: 0 0 0 8px; font-size: 13.5px; text-decoration: underline; }
  .fw details[open] .why { display: none; }
  .fw strong { font-size: 16.5px; }
  .fw span { display: block; font-size: 14px; max-width: 90ch; padding: 4px 0 2px 36px; }
  .top { border-bottom: 1px solid var(--line); background: color-mix(in srgb, var(--surface) 80%, transparent); backdrop-filter: blur(20px) saturate(180%); -webkit-backdrop-filter: blur(20px) saturate(180%); }
  /* brand left, the app in the middle, the rest right: three columns, so nothing moves between pages */
  .top-in { display: grid; grid-template-columns: 1fr auto 1fr; align-items: center; gap: 16px; padding-block: 12px; }
  .brand { display: inline-flex; gap: 10px; align-items: center; font-weight: 760; font-size: 19px; color: var(--ink); text-decoration: none; letter-spacing: -0.02em; justify-self: start; transition: transform 220ms var(--ease-spring), opacity 150ms ease; }
  .brand svg { transition: transform 320ms var(--ease-spring); }
  .brand:hover svg { transform: scale(1.08) rotate(-4deg); }
  nav { gap: 4px; justify-self: end; flex-wrap: nowrap; }
  nav a { color: var(--muted); text-decoration: none; font-weight: 600; padding: 8px 12px; border-radius: 10px; transition: transform 180ms var(--ease-spring), background-color 180ms ease, color 160ms ease; }
  nav a:hover { color: var(--ink); background: var(--accent-soft); transform: translateY(-1px); }
  nav a:active { transform: scale(0.96); }
  nav a[aria-current="page"] { color: var(--accent); background: var(--accent-soft); }
  .lang-btn { min-height: 32px; padding: 4px 12px; font-size: 12.5px; background: var(--surface-2); border-color: var(--line); }
  .app { position: relative; display: inline-flex; align-items: center; gap: 8px; padding: 10px 26px; border-radius: 999px; font-weight: 720; font-size: 16px; text-decoration: none;
    background: var(--accent) var(--grad); color: var(--accent-ink); box-shadow: inset 0 1px 0 rgb(255 255 255 / 0.2), var(--glow);
    transition: box-shadow 220ms var(--ease-smooth), transform 180ms var(--ease-spring), filter 160ms ease; }
  .app:hover { filter: brightness(1.07) saturate(1.1); transform: translateY(-1.5px) scale(1.02); box-shadow: inset 0 1px 0 rgb(255 255 255 / 0.28), 0 8px 24px rgb(0 122 255 / 0.32); }
  .app:active { transform: scale(0.96); }
  /* on its page: a ring in the header's colour, then the accent */
  .app[aria-current="page"] { box-shadow: 0 0 0 3px var(--surface), 0 0 0 5px var(--accent), var(--glow); }
  /* running: a bright green dot with a white rim on the pill's corner */
  .app .dot { position: absolute; top: 3px; right: 3px; color: #3ee08a; width: 10px; height: 10px; outline: 2px solid rgb(255 255 255 / 0.9); }
  .sr { position: absolute; width: 1px; height: 1px; overflow: hidden; clip-path: inset(50%); white-space: nowrap; }
  main { min-height: 62vh; }
  footer { border-top: 1px solid var(--line); margin-top: 56px; background: linear-gradient(180deg, var(--surface-2), var(--bg) 70%); position: relative; }
  footer::before { content: ""; position: absolute; inset: -1px 0 auto; height: 2px; background: var(--grad); opacity: 0.7; }
  .foot { padding-block: 32px 36px; display: grid; gap: 24px; }
  .cols { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(210px, 100%), 1fr)); gap: 24px; }
  .col h3 { font-size: 12px; letter-spacing: 0.1em; text-transform: uppercase; color: var(--muted); font-weight: 650; margin-bottom: 10px; }
  .col ul { list-style: none; margin: 0; padding: 0; display: grid; gap: 6px; }
  .col a { text-decoration: none; font-weight: 580; }
  .col a:hover { text-decoration: underline; }
  .col .muted { font-weight: 400; }
  .col .ext { display: inline-flex; align-items: center; gap: 7px; }
  .fine a.plain { color: inherit; text-decoration: none; }
  .fine a.plain:hover { text-decoration: underline; }
  .fine { width: 100%; max-width: none; font-size: 12.5px; padding-top: 16px; border-top: 1px solid var(--line); }
  .fine > span { display: block; max-width: 90ch; margin-inline: auto; text-align: center; }
  @media (max-width: 600px) {
    .preview { font-size: 14px; padding-block: 4px; }
    .fw { padding-block: 10px; }
    .fw strong { font-size: 15px; }
    .fw span { font-size: 13.5px; }
    .fw summary { min-height: 44px; }
    .top-in { padding-block: 8px; gap: 8px; }
    /* touch targets: the brand and the nav links get the full 44 px row; the brand shrinks to its mark */
    .brand, nav a, .app { min-height: 44px; display: inline-flex; align-items: center; }
    .brand { font-size: 0; gap: 0; }
    nav a { padding-inline: 10px; }
    .app { padding-inline: 18px; }
  }
  @media (max-width: 400px) { .hide-xs { display: none !important; } }
</style>
