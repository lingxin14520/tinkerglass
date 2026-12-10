<script lang="ts">
  import { i18n } from "#web/i18n.svelte.ts";
</script>

<svelte:head><title>{i18n.brandName} — {i18n.t("关于", "about")}</title></svelte:head>

<section class="wrap stack page">
  <h1>{i18n.t("关于", "About")} {i18n.brandName}</h1>
  <p>
    {i18n.t(
      `${i18n.brandName} 是面向 DJI Goggles 3 的开源模组与控制台平台：在原厂系统旁安全加载轻量模组（不修改 /system 分区），并可随时一键恢复原厂状态。`,
      "tinkerglass is a mod platform for the DJI Goggles 3: it installs small modules next to the stock software, starts them, and gives the goggles back their stock state when asked.",
    )}
  </p>

  <h2>{i18n.t("致谢", "Credits")}</h2>
  <p>{i18n.t("本项目基于以下开源项目构建与二次开发：", "Based on open-source projects by grom-labs and contributors:")}</p>
  <ul>
    <li><strong>toolya</strong> — <a href="https://toolya.dev" target="_blank" rel="noopener noreferrer">https://toolya.dev</a>，by grom-labs (AGPL-3.0)</li>
    <li><strong>natartos</strong> — by grom-labs (AGPL-3.0)</li>
    <li><strong>Analog FPV</strong> — by MacieGx / tinkerglass-org (AGPL-3.0)</li>
    <li><strong>中文控制台与扩展</strong> — <a href="https://github.com/lingxin14520/tinkerglass" target="_blank" rel="noopener noreferrer">lingxin14520/tinkerglass</a> · <a href="https://github.com/lingxin14520/g3-console" target="_blank" rel="noopener noreferrer">lingxin14520/g3-console</a></li>
  </ul>
  <p class="small muted">
    {i18n.t(
      "上游版权声明完整保留于源码 NOTICE 文件中，随包分发的第三方库与字库许可详见 THIRD-PARTY-NOTICES。",
      "Their copyright notices are kept in the NOTICE file that comes with the source. Libraries and fonts are listed in THIRD-PARTY-NOTICES.",
    )}
  </p>

  <h2>{i18n.t("开源许可", "License")}</h2>
  <p>
    {i18n.t(
      "本软件为自由开源软件，遵循 GNU Affero 通用公共许可证第 3 版（AGPL-3.0）或更新版本分发，按「原样」提供且不附带任何担保，详情参阅 ",
      "This is free software under GNU AGPL v3 or later, with no warranty; see ",
    )}
    <a href="https://www.gnu.org/licenses/agpl-3.0.html" target="_blank" rel="noopener noreferrer">GNU AGPL-3.0</a>{i18n.t("。", ".")}
  </p>
  <p>
    {i18n.t("开源代码仓库：", "Source code: ")}<a href="https://github.com/lingxin14520/tinkerglass" target="_blank" rel="noopener noreferrer">https://github.com/lingxin14520/tinkerglass</a>
  </p>

  <h2>{i18n.t("商标声明", "Trademarks")}</h2>
  <p class="small muted">
    {i18n.t(
      "本项目与深圳市大疆创新科技有限公司（DJI）无任何官方关联、授权或背书。DJI、Goggles 3 及相关产品名称均为其各自所有者的商标。",
      "Not affiliated with, authorized, or endorsed by DJI. DJI, Goggles 3, and related product names are trademarks of SZ DJI Technology Co., Ltd.",
    )}
  </p>
</section>
