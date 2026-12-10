<script lang="ts">
  import { isExperimental, validateManifest } from "#core/mod/manifest.ts";
  import { i18n } from "#web/i18n.svelte.ts";

  let { found }: { found: Record<string, unknown> } = $props();

  const zhDesc: Record<string, string> = {
    analog: "免外接模块接收 5.8G 模拟图传：在「切换机型」菜单中选 ANALOG 即可进入模拟模式，在「更多 → 模拟图传」中一键搜频与切换频点，支持原厂录像与相册回放（仅限 Goggles 3 固件 01.00.1600）。",
    background: "可在眼镜菜单（更多 → Tinkerglass → 设置 → 自定义背景）中切换极光、星空、等高线或默认主题，也可在控制台上传自定义 1920×1080 壁纸，不修改原厂系统文件。",
    sounds: "替换眼镜按键导航与连接提示音，提供轻柔滴答、清脆风铃、水滴气泡、木鱼敲击、极简轻点或静音，并支持 10%～200% 音量调节；低电量等告警音始终保留原厂声音。",
    osd_fonts: "独立自定义 Betaflight / INAV 飞控 OSD 字体与图标，以及眼镜自带状态读数（电压、电量、计时、码率）字体；内置 5 款精选开源字体一键刷入，也支持上传本地 .ttf/.otf 字体。",
    pcdisplay: "通过 USB 将电脑屏幕或窗口以 H.264/H.265 硬件解码低延迟投屏到飞行眼镜，支持头追回传；可直接在网页控制台或搭配 eyepiece-pc 客户端使用。",
  };

  const zhCaps: Record<string, string> = {
    analog: "内置 5.8G 射频直收模拟图传 · 新增切换机型 ANALOG 入口 · 支持原厂录像与中文搜频界面",
    background: "动态替换主页背景图 · 自定义图片保存在独立数据目录",
    sounds: "通过大疆蜂鸣器接口播放自定义按键音效",
    osd_fonts: "替换飞控 OSD 叠加层字体与图标 · 替换眼镜状态读数字体",
    pcdisplay: "硬件视频层解码 · 投屏时自动隐藏菜单 · 支持头追回传",
  };

  const catalog = $derived.by(() => {
    try {
      return {
        mods: Object.entries(found).map(([path, value]) => validateManifest(value, path))
          .filter((m) => m.id === "analog" || !isExperimental(m)).sort((a, b) => a.name.localeCompare(b.name)),
        error: null,
      };
    } catch (error) {
      return { mods: [], error: error instanceof Error ? error.message : String(error) };
    }
  });
</script>

{#if catalog.error}
  <div class="note bad" role="alert">{catalog.error}</div>
{:else}
  <div class="grid">
    {#each catalog.mods as m (m.id)}
      <article class="card">
        <h2>{i18n.modName(m.id, m.name)}</h2>
        <p>{i18n.modSummary(m.id, m.summary)}</p>
        {#if i18n.lang === "zh" && zhDesc[m.id]}
          <p class="small muted">{zhDesc[m.id]}</p>
        {:else if m.description}
          <p class="small muted">{m.description}</p>
        {/if}
        {#if i18n.lang === "zh" && zhCaps[m.id]}
          <p class="small">{i18n.t("功能：", "Does: ")}{zhCaps[m.id]}</p>
        {:else if m.capabilities?.length}
          <p class="small">{i18n.t("功能：", "Does: ")}{m.capabilities.join(" · ")}</p>
        {/if}
        <p class="small muted">{i18n.t("版本", "Version")} {m.version}{m.schema === 2 && m.firmware ? ` · ${i18n.t("已验证固件", "tested on firmware")} ${m.firmware.join(", ")}` : ""}</p>
        <div class="row small links">
          {#if m.links?.source}<a href={m.links.source} target="_blank" rel="noopener noreferrer">{i18n.t("查看源码", "Source")}</a>{/if}
          {#each m.links?.companions ?? [] as c (c.url)}<a href={c.url} target="_blank" rel="noopener noreferrer">{c.label}</a>{/each}
        </div>
      </article>
    {/each}
  </div>
{/if}

<style>
  .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(300px, 100%), 1fr)); gap: 16px; }
  @media (pointer: coarse), (max-width: 600px) { .links a { display: inline-flex; align-items: center; min-height: 44px; min-width: 44px; } }
</style>
