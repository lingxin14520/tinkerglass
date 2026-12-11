<script lang="ts">
  import { resolve } from "$app/paths";
  import { i18n } from "#web/i18n.svelte.ts";
  import ModCatalog from "#web/components/ModCatalog.svelte";

  const found = import.meta.glob("../../../../../mods/*/mod.json", { eager: true, import: "default" });
</script>

<svelte:head><title>{i18n.brandName} — {i18n.t("模组库", "mods")}</title></svelte:head>

<section class="wrap stack page">
  <h1>{i18n.t("模组库", "Mods")}</h1>
  <p class="muted">
    {i18n.t(
      "所有模组均基于开源代码构建，可直接通过控制台一键安装到 DJI Goggles 3；显示与菜单核心服务会随安装自动包含。",
      "Every mod is built from this project's source and installed from the app. The display and menu services are part of every install.",
    )}
  </p>
  <ModCatalog {found} lang={i18n.lang} />
  <div><a class="btn primary" href={resolve("/app")}>{i18n.t("前往控制台安装", "Install from the app")}</a></div>
</section>

<style>
  .page { padding-block: 32px 40px; }
</style>
