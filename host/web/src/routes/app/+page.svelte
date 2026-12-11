<script lang="ts">
  import { resolve } from "$app/paths";
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import Connect from "#web/components/Connect.svelte";
  import FirmwareDialog from "#web/components/FirmwareDialog.svelte";
  import Icon from "#web/components/Icon.svelte";
  import Install from "#web/components/Install.svelte";
  import Message from "#web/components/Message.svelte";
  import Overview from "#web/components/Overview.svelte";
  import Working from "#web/components/Working.svelte";

  const ua = typeof navigator !== "undefined" ? navigator.userAgent : "";
  const webusb = typeof navigator !== "undefined" && "usb" in navigator && window.isSecureContext;
  // every iOS browser is Safari underneath (iPadOS also says "Macintosh", but has touch)
  const ios = /iPhone|iPad|iPod/.test(ua) || (/Macintosh/.test(ua) && navigator.maxTouchPoints > 1);

  // dev server only (stripped from builds): ?demo=<screen> shows a screen with made-up state
  if (import.meta.env.DEV && typeof location !== "undefined" && location.search.includes("demo="))
    void import("#web/demo.ts").then((m) => m.demo(new URLSearchParams(location.search).get("demo") ?? ""));
</script>

<svelte:head><title>{i18n.t("tinkerglass — G3 控制台", "tinkerglass — app")}</title></svelte:head>

<section class="wrap stack page">
  <div><a href={resolve("/mods")}>{i18n.t("查看模拟图传、HDZero 与应用管理器的支持状态", "Check support for Analog FPV, HDZero and App Manager")}</a></div>
  <div><a href={`${resolve("/mods")}#n3-analog`}>{i18n.t("查看 Goggles N3 模拟图传实验适配", "View Goggles N3 experimental analog support")}</a></div>
  {#if app.error && app.screen !== "working"}
    <div class="note bad" role="alert">
      <Icon name="alert" />
      <strong>{i18n.t("操作未完成", "Something went wrong")}</strong>
      <Message text={i18n.err(app.error)} />
      <div><button class="link" onclick={() => (app.error = null)}>{i18n.t("关闭", "Dismiss")}</button></div>
    </div>
  {/if}

  {#if !webusb && !app.dev}
    <div class="stack unsupported">
      <span class="ico bad"><Icon name="unlink" size={24} /></span>
      {#if ios}
        <h1>{i18n.t("iPhone / iPad 暂不支持直接连接眼镜", "iPhone and iPad can't connect to the goggles")}</h1>
        <p class="lead">{i18n.t("苹果 iOS / iPadOS 系统限制了所有浏览器访问 USB（不支持 WebUSB），包括 iOS 版 Chrome 与 Edge。请改用电脑或安卓手机打开本页。", "Apple lets no browser on iOS or iPadOS talk to USB devices (WebUSB), not even Chrome or Edge there.")}</p>
      {:else if typeof window !== "undefined" && !window.isSecureContext}
        <h1>{i18n.t("请通过 HTTPS 安全地址打开本页", "Open this page over https")}</h1>
        <p class="lead">{i18n.t("浏览器仅允许在 HTTPS 安全页面或 localhost 本地地址中访问 USB 设备。", "Browsers allow USB access only on secure pages (https, or localhost).")}</p>
      {:else}
        <h1>{i18n.t("当前浏览器不支持连接 USB 设备", "This browser can't talk to USB devices")}</h1>
        <p class="lead">{i18n.t("tinkerglass 需要通过浏览器的 WebUSB 接口直连飞行眼镜。微信 / QQ 内置浏览器、Safari、Firefox 均不支持 WebUSB。", "tinkerglass connects to the goggles over USB from the page, and that needs WebUSB. Only Chromium-based browsers have it; Firefox and Safari don't.")}</p>
      {/if}

      <h2>{i18n.t("最简单的方法：换一个支持的浏览器打开", "Easiest: another browser")}</h2>
      <p class="muted">
        {#if i18n.lang === "zh"}
          如果你正在 <strong>微信 / QQ</strong> 中打开，请点击右上角 <strong>「···」→「在默认浏览器中打开」</strong>。推荐在 Windows / macOS / Linux 电脑上使用 <strong>Chrome</strong> 或 <strong>Edge</strong>，或在安卓手机上使用 <strong>Chrome</strong> 浏览器打开本网址，插上眼镜点击「连接设备」即可，无需安装任何插件。
        {:else}
          Open this page in <strong>Chrome</strong>, <strong>Edge</strong>, Brave or Opera on a Windows, macOS or Linux computer, or in Chrome on an Android phone, plug in the goggles and click Connect. Nothing needs installing.
        {/if}
      </p>

      <h2>{i18n.t("或者使用命令行 / 开源源码安装", "No such browser? Install with the command line")}</h2>
      <p class="muted">
        {#if i18n.lang === "zh"}
          也可以直接从 <a href="https://github.com/lingxin14520/tinkerglass" target="_blank" rel="noopener noreferrer">开源仓库</a> 使用命令行工具 <code>tg</code>（需要电脑安装 <a href="https://nodejs.org" target="_blank" rel="noopener noreferrer">Node.js 24+</a>、<a href="https://pnpm.io" target="_blank" rel="noopener noreferrer">pnpm</a>、git 与 <code>adb</code>）：
        {:else}
          The same install is available as a command, <code>tg</code>, from the <a href="https://github.com/lingxin14520/tinkerglass" target="_blank" rel="noopener noreferrer">source repository</a>. You need <a href="https://nodejs.org">Node.js</a> 24+, <a href="https://pnpm.io">pnpm</a>, git and <code>adb</code>:
        {/if}
      </p>
      <pre class="cmd">git clone https://github.com/lingxin14520/tinkerglass
cd tinkerglass
pnpm install
./tg doctor     # {i18n.t("检查本机环境与眼镜连接", "checks this computer's tools and the goggles")}
./tg adb        # {i18n.t("开启眼镜 USB 调试（ADB）", "turns on ADB over USB (the goggles on, plugged in)")}
./tg install    # {i18n.t("安装 tinkerglass 及默认模组", "installs tinkerglass with its default mods")}</pre>
      <p class="small muted">
        {#if i18n.lang === "zh"}
          Windows 环境下请用 <code>.\tg</code> 代替 <code>./tg</code>。<code>tg status</code> 可查看已装模组状态，<code>tg logs -f</code> 可实时查看日志，完整说明见 <a href="https://github.com/lingxin14520/tinkerglass/blob/main/docs/dev.md" target="_blank" rel="noopener noreferrer">docs/dev.md</a>。
        {:else}
          On Windows use <code>.\tg</code> instead of <code>./tg</code>. <code>tg status</code> shows what is installed, and <code>tg logs -f</code> follows the goggles' log. Details: <a href="https://github.com/lingxin14520/tinkerglass/blob/main/docs/dev.md">docs/dev.md</a>.
        {/if}
      </p>
    </div>
  {:else if app.screen === "start" || app.screen === "connecting"}
    <Connect />
  {:else if app.screen === "working"}
    <Working />
  {:else if app.screen === "install"}
    <Install />
  {:else}
    <Overview />
  {/if}
</section>

{#if app.fwQuestion}<FirmwareDialog />{/if}

<style>
  .page { padding-block: 28px 40px; }
  .unsupported { max-width: 680px; gap: 14px; }
  .lead { font-size: 1.05rem; margin: 0; }
  .unsupported h2 { margin: 14px 0 0; font-size: 1.1rem; }
  .unsupported p { margin: 0; }
  .cmd { margin: 0; padding: 14px 16px; border: 1px solid var(--line); border-radius: 10px; background: var(--surface-2); overflow-x: auto; font-size: 0.9rem; line-height: 1.6; }
  .ico { display: inline-grid; place-items: center; width: 48px; height: 48px; border-radius: 14px; }
  .ico.bad { background: var(--bad-soft); color: var(--bad); }
</style>
