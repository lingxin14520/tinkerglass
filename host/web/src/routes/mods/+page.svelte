<script lang="ts">
  import { resolve } from "$app/paths";
  import { i18n } from "#web/i18n.svelte.ts";
  import { VERSION } from "#web/site.ts";
  import ModCatalog from "#web/components/ModCatalog.svelte";

  const found = import.meta.glob("../../../../../mods/*/mod.json", { eager: true, import: "default" });
</script>

<svelte:head><title>{i18n.brandName} — {i18n.t("模组库", "mods")}</title></svelte:head>

<section class="wrap stack page">
  <h1>{i18n.t("模组库", "Mods")}</h1>
  <h2>{i18n.t("功能支持状态", "Feature availability")} · {VERSION}</h2>
  <div class="status-grid">
    <article class="card" id="analog">
      <h3>{i18n.t("5.8 GHz 模拟图传", "5.8 GHz analog FPV")}</h3>
      <strong>{i18n.t("0.4.3 已内置模拟接收 · Beta", "Built-in analog receiver in 0.4.3 · Beta")}</strong>
      <p>{i18n.t("升级到 0.4.3 并启用模拟图传后，在 G3 固件 01.00.1600 的「状态 → 切换」选择 ANALOG，会启动内置接收程序和频道工具。本次补回机型图片，并修正遥控光标的点击位置、重复确认和菜单穿透。原厂入口已由用户确认可见；接收画面和遥控交互仍待本版实机验收。", "Upgrade to 0.4.3 and enable Analog on Goggles 3 firmware 01.00.1600. Status → Switch → ANALOG starts the bundled receiver and channel tool. This build restores the aircraft image and fixes pointer hit testing, duplicate confirmation and input leaking behind menus. The user confirmed the stock entry is visible; reception and remote interaction in this build still require device validation.")}</p>
      <a href={resolve("/app")}>{i18n.t("到控制台选择频道工具", "Select the channel tool in the app")}</a>
    </article>
    <article class="card" id="hdzero">
      <h3>HDZero</h3>
      <strong>{i18n.t("离线研究已完成首轮验证", "First offline trials complete")}</strong>
      <p>{i18n.t("在模拟约 20 MHz 带宽下，540p60 解出 12 帧，末帧与基准逐像素一致。眼镜实机接收和延迟仍待验证，目前没有可安装模组。", "At a simulated 20 MHz bandwidth, 540p60 produced 12 frames with a pixel-identical final frame. Reception and latency on the goggles await testing. No installable mod is available.")}</p>
      <a href="https://github.com/lingxin14520/tinkerglass/blob/36c87b56847b171df0e62087fd4f39a03285afc3/research/hdzero/README.md">{i18n.t("查看实验数据和测试图", "Read the results and view the test card")}</a>
    </article>
    <article class="card" id="app-manager">
      <h3>{i18n.t("ELF 应用管理器", "ELF App Manager")}</h3>
      <strong>{i18n.t("0.4.6 已开放安装 · Beta", "Available to install in 0.4.6 · Beta")}</strong>
      <p>{i18n.t("已加入正式安装包与控制台模组列表。可在眼镜「更多 → 应用管理器」中通过五向摇杆或穿越摇杆 3 启动、退出与卸载原生 ARM64 ELF 应用，并内置「G3 硬件实时仪表盘」演示应用。", "Included in the release bundle and installer. Launch, exit and remove native ARM64 ELF apps from More → App Manager using the joystick or Motion Controller 3, including the built-in G3 hardware telemetry demo.")}</p>
      <a href={resolve("/app")}>{i18n.t("前往控制台安装应用管理器", "Install App Manager from the app")}</a>
    </article>
  </div>
  <h2>{i18n.t("其他已发布模组", "Other released mods")}</h2>
  <ModCatalog {found} lang={i18n.lang} />
  <div><a class="btn primary" href={resolve("/app")}>{i18n.t("前往控制台安装", "Install from the app")}</a></div>
</section>

<style>
  .status-grid { display: grid; gap: 16px; grid-template-columns: repeat(auto-fit, minmax(min(270px, 100%), 1fr)); }
  .status-grid a { margin-top: auto; }
  .page { padding-block: 32px 40px; }
</style>
