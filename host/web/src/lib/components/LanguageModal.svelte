<script lang="ts">
  import { i18n, type Lang } from "#web/i18n.svelte.ts";

  let picked = $state<Lang>(i18n.lang);

  function choose(lang: Lang) {
    picked = lang;
    i18n.select(lang, false);
  }

  function confirm() {
    i18n.select(picked, true);
  }
</script>

{#if i18n.pickerOpen}
  <div class="overlay" role="dialog" aria-modal="true" aria-labelledby="lang-title">
    <div class="sheet">
      <div class="badge" aria-hidden="true">G3</div>
      <h2 id="lang-title">{picked === "zh" ? "选择界面语言" : "Choose Language"}</h2>
      <p class="muted small">
        {picked === "zh" ? "默认使用简体中文，后续可随时在顶部栏切换。" : "Simplified Chinese is default. You can switch anytime from the top bar."}
      </p>

      <div class="options" role="radiogroup" aria-label="Language">
        <button
          type="button"
          class="opt"
          class:active={picked === "zh"}
          role="radio"
          aria-checked={picked === "zh"}
          onclick={() => choose("zh")}
        >
          <span class="opt-main">
            <strong>简体中文</strong>
            <span class="small muted">默认 · 中文界面</span>
          </span>
          <span class="check" aria-hidden="true">{picked === "zh" ? "✓" : ""}</span>
        </button>

        <button
          type="button"
          class="opt"
          class:active={picked === "en"}
          role="radio"
          aria-checked={picked === "en"}
          onclick={() => choose("en")}
        >
          <span class="opt-main">
            <strong>English</strong>
            <span class="small muted">Original English UI</span>
          </span>
          <span class="check" aria-hidden="true">{picked === "en" ? "✓" : ""}</span>
        </button>
      </div>

      <button type="button" class="primary big full" onclick={confirm}>
        {picked === "zh" ? "进入中文控制台" : "Continue in English"}
      </button>
    </div>
  </div>
{/if}

<style>
  .overlay {
    position: fixed;
    inset: 0;
    z-index: 200;
    display: grid;
    place-items: center;
    padding: 20px;
    background: rgba(28, 28, 30, 0.24);
    backdrop-filter: blur(14px) saturate(160%);
    -webkit-backdrop-filter: blur(14px) saturate(160%);
    animation: fadeOverlay 220ms var(--ease-out) both;
  }
  @keyframes fadeOverlay {
    from { opacity: 0; }
    to { opacity: 1; }
  }
  .sheet {
    width: min(400px, 100%);
    background: rgba(255, 255, 255, 0.96);
    border: 1px solid var(--line);
    border-radius: 24px;
    padding: 28px 24px 24px;
    box-shadow: 0 20px 60px rgba(0, 0, 0, 0.14), 0 4px 16px rgba(0, 0, 0, 0.06);
    display: grid;
    gap: 14px;
    justify-items: center;
    text-align: center;
    animation: popSheet 260ms var(--ease-out) both;
  }
  @keyframes popSheet {
    from { opacity: 0; transform: scale(0.94) translateY(10px); filter: blur(2px); }
    to { opacity: 1; transform: scale(1) translateY(0); filter: blur(0); }
  }
  .badge {
    width: 50px;
    height: 50px;
    border-radius: 15px;
    background: var(--grad);
    color: #fff;
    display: grid;
    place-items: center;
    font-weight: 760;
    font-size: 18px;
    letter-spacing: -0.02em;
    box-shadow: var(--glow);
  }
  .options {
    width: 100%;
    display: grid;
    gap: 10px;
    margin-block: 4px 6px;
  }
  .opt {
    width: 100%;
    border-radius: 16px;
    padding: 13px 16px;
    justify-content: space-between;
    text-align: left;
    background: var(--surface-2);
    border: 1.5px solid transparent;
  }
  .opt.active {
    background: var(--accent-soft);
    border-color: var(--accent-2);
  }
  .opt-main {
    display: grid;
    gap: 2px;
  }
  .check {
    width: 24px;
    height: 24px;
    border-radius: 50%;
    display: grid;
    place-items: center;
    font-size: 13px;
    font-weight: 700;
    color: #fff;
    background: transparent;
    border: 1.5px solid var(--line-strong);
    transition: background-color 160ms ease, border-color 160ms ease;
  }
  .opt.active .check {
    background: var(--accent-2);
    border-color: var(--accent-2);
  }
  .full {
    width: 100%;
  }
</style>
