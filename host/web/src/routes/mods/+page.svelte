<script lang="ts">
  import { resolve } from "$app/paths";
  import { i18n } from "#web/i18n.svelte.ts";
  import { VERSION } from "#web/site.ts";
  import ModCatalog from "#web/components/ModCatalog.svelte";

  const found = import.meta.glob("../../../../../mods/*/mod.json", { eager: true, import: "default" });
  const n3Source = "https://github.com/LAP87/OpenDJI/blob/abff20b7e24c0e219d2ee7fbb09680f2dbfe99cf";
</script>

<svelte:head><title>{i18n.brandName} — {i18n.t("模组库", "mods")}</title></svelte:head>

<section class="wrap stack page">
  <h1>{i18n.t("模组库", "Mods")}</h1>
  <h2>{i18n.t("功能支持状态", "Feature availability")} · {VERSION}</h2>
  <div class="status-grid">
    <article class="card" id="analog">
      <h3>{i18n.t("Goggles 3 · 5.8 GHz 模拟图传", "Goggles 3 · 5.8 GHz analog FPV")}</h3>
      <strong>{i18n.t("原厂 ANALOG 入口已加入 0.4.2", "Stock ANALOG entry included in 0.4.2")}</strong>
      <p>{i18n.t("升级到 0.4.2 并启用模拟图传后，在固件 01.00.1600 的「状态 → 切换」选择 ANALOG 可打开频道工具。实际搜频与画面接收需要已运行的兼容接收服务。该入口已通过主机测试，眼镜实测待完成。", "Upgrade to 0.4.2 and enable Analog to open its channel tool through Status → Switch → ANALOG on firmware 01.00.1600. Scanning and video require a running compatible receiver service. Host tests pass. Validation on goggles is pending.")}</p>
      <a href={resolve("/app")}>{i18n.t("到控制台选择频道工具", "Select the channel tool in the app")}</a>
    </article>
    <article class="card" id="n3-analog">
      <h3>{i18n.t("Goggles N3 · 5.8 GHz 模拟图传", "Goggles N3 · 5.8 GHz analog FPV")}</h3>
      <strong>{i18n.t("上游实验适配 · 暂未集成安装", "Experimental upstream support · not integrated")}</strong>
      <p>{i18n.t("OpenDJI 已公布 N3（ZV300）、固件 01.00.0900 的内置模拟接收源码。上游 2026-12-09 实测收到黑白 NTSC 画面，但撕裂明显、未锁定彩色；眼镜内完整显示仍待验证。", "OpenDJI publishes internal analog receiver code for N3 (ZV300), firmware 01.00.0900. Its 2026-12-09 test received monochrome NTSC with heavy tearing and no colour lock. Full presentation inside the goggles remains unverified.")}</p>
      <p>{i18n.t("目前没有上游正式 Release 安装包，本站尚未集成 N3 安装。现有 0.4.2 设备包仅供 Goggles 3 使用。", "There is no upstream Release package, and this site does not yet install N3 support. The current 0.4.2 device bundle is for Goggles 3 only.")}</p>
      <div class="stack">
        <a href={`${n3Source}/README.md`}>{i18n.t("查看 OpenDJI N3 源码与构建说明", "View OpenDJI N3 source and build instructions")}</a>
        <a href={`${n3Source}/findings/sdr/analog-fm-cvbs-and-ui.md`}>{i18n.t("查看 N3 接收实测与已知限制", "Read N3 reception tests and known limitations")}</a>
      </div>
      <p class="small muted">{i18n.t("资料核对日期：", "Sources checked: ")}<time datetime="2026-12-11">2026-12-11</time></p>
    </article>
    <article class="card" id="hdzero">
      <h3>HDZero</h3>
      <strong>{i18n.t("离线研究已完成首轮验证", "First offline trials complete")}</strong>
      <p>{i18n.t("在模拟约 20 MHz 带宽下，540p60 解出 12 帧，末帧与基准逐像素一致。眼镜实机接收和延迟仍待验证，目前没有可安装模组。", "At a simulated 20 MHz bandwidth, 540p60 produced 12 frames with a pixel-identical final frame. Reception and latency on the goggles await testing. No installable mod is available.")}</p>
      <a href="https://github.com/lingxin14520/tinkerglass/blob/36c87b56847b171df0e62087fd4f39a03285afc3/research/hdzero/README.md">{i18n.t("查看实验数据和测试图", "Read the results and view the test card")}</a>
    </article>
    <article class="card" id="app-manager">
      <h3>{i18n.t("ELF 应用管理器", "ELF App Manager")}</h3>
      <strong>{i18n.t("暂停发布 · 等待实机验收", "Release paused pending device tests")}</strong>
      <p>{i18n.t("应用路径和 ARM64 文件校验已修复。安装、启动和卸载仍待眼镜实机验收，因此正式包和安装列表暂未提供此模组。", "Application path and ARM64 file checks have been fixed. Installation, launch and removal still need goggles testing before this mod returns to the release and installer.")}</p>
      <a href="https://github.com/lingxin14520/tinkerglass/releases/tag/g3-v0.4.1">{i18n.t("阅读停用说明", "Read the release notes")}</a>
    </article>
  </div>
  <h2>{i18n.t("其他已发布的 Goggles 3 模组", "Other released Goggles 3 mods")}</h2>
  <ModCatalog {found} lang={i18n.lang} />
  <div><a class="btn primary" href={resolve("/app")}>{i18n.t("前往控制台安装 Goggles 3 模组", "Install Goggles 3 mods from the app")}</a></div>
</section>

<style>
  .status-grid { display: grid; gap: 16px; grid-template-columns: repeat(auto-fit, minmax(min(270px, 100%), 1fr)); }
  .status-grid a { margin-top: auto; }
  .page { padding-block: 32px 40px; }
</style>
