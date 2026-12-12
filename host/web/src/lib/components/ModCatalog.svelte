<script lang="ts">
  import { isExperimental, validateManifest } from "#core/mod/manifest.ts";

  let { found, lang = "zh" }: { found: Record<string, unknown>; lang?: "zh" | "en" } = $props();

  const t = (zh: string, en: string) => (lang === "zh" ? zh : en);
  const zhName: Record<string, string> = {
    background: "自定义背景",
    osd_fonts: "OSD 字体",
    pcdisplay: "电脑投屏",
    sounds: "按键音效",
  };
  const zhSummary: Record<string, string> = {
    background: "替换眼镜主页背景，支持内置极简预设或上传自定义图片。",
    osd_fonts: "自定义 Betaflight / INAV 飞控 OSD 字体以及眼镜自带的状态读数字体。",
    pcdisplay: "通过 USB 将电脑画面硬件解码投屏到眼镜，支持实时头追。",
    sounds: "自定义眼镜按键导航与蜂鸣器全局音效和音量。",
  };
  const zhDesc: Record<string, string> = {
    background: "可在眼镜菜单（更多 → Tinkerglass → 设置 → 自定义背景）中切换极光、星空、等高线或默认主题，也可在控制台上传自定义 1920×1080 壁纸，不修改原厂系统文件。",
    sounds: "替换眼镜按键导航与蜂鸣器提示音，提供轻柔滴答、清脆风铃、水滴气泡、木鱼敲击、极简轻点或静音，并支持 10%～200% 全局音量调节。",
    osd_fonts: "独立自定义 Betaflight / INAV 飞控 OSD 字体与图标，以及眼镜自带状态读数（电压、电量、计时、码率）字体；内置 5 款精选开源字体一键刷入，也支持上传本地 .ttf/.otf 字体。",
    pcdisplay: "通过 USB 将电脑屏幕或窗口以 H.264/H.265 硬件解码低延迟投屏到飞行眼镜，支持头追回传；可直接在网页控制台或搭配 eyepiece-pc 客户端使用。",
  };
  const zhCaps: Record<string, string> = {
    background: "动态替换主页背景图 · 自定义图片保存在独立数据目录",
    sounds: "通过大疆蜂鸣器接口播放自定义按键音效并支持全局音量调节",
    osd_fonts: "替换飞控 OSD 叠加层字体与图标 · 替换眼镜状态读数字体",
    pcdisplay: "硬件视频层解码 · 投屏时自动隐藏菜单 · 支持头追回传",
  };

  const catalog = $derived.by(() => {
    try {
      return {
        mods: Object.entries(found).map(([path, value]) => validateManifest(value, path))
          .filter((m) => m.id !== "analog" && !isExperimental(m)).sort((a, b) => a.name.localeCompare(b.name)),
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
        <h2>{lang === "zh" ? (zhName[m.id] ?? m.name) : m.name}</h2>
        <p>{lang === "zh" ? (zhSummary[m.id] ?? m.summary) : m.summary}</p>
        {#if lang === "zh" && zhDesc[m.id]}
          <p class="small muted">{zhDesc[m.id]}</p>
        {:else if m.description}
          <p class="small muted">{m.description}</p>
        {/if}
        {#if lang === "zh" && zhCaps[m.id]}
          <p class="small">{t("功能：", "Does: ")}{zhCaps[m.id]}</p>
        {:else if m.capabilities?.length}
          <p class="small">{t("功能：", "Does: ")}{m.capabilities.join(" · ")}</p>
        {/if}
        <p class="small muted">{t("版本", "Version")} {m.version}{m.schema === 2 && m.firmware ? ` · ${t("已验证固件", "tested on firmware")} ${m.firmware.join(", ")}` : ""}</p>
        <div class="row small links">
          {#if m.links?.source}<a href={m.links.source} target="_blank" rel="noopener noreferrer">{t("查看源码", "Source")}</a>{/if}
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
