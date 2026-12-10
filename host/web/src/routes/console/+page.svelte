<script lang="ts">
  import ConsoleHub from "#web/components/ConsoleHub.svelte";
</script>

<svelte:head><title>tinkerglass — VR 操控与扩展中心</title></svelte:head>

<section class="wrap stack page">
  <div class="stack tight">
    <span class="eyebrow">G3 Console 扩展中心</span>
    <h1>穿越摇杆 3 · Via 浏览器 · 手机投屏</h1>
    <p class="muted">在 tinkerglass 稳健运行时的基础上，整合 200Hz 穿越摇杆 3 VR 体感手柄、内置极简 Via 浏览器与多端手机投屏。</p>
  </div>
  <ConsoleHub />
</section>

<style>
  .page { padding-block: 28px 44px; }
  .tight { gap: 8px; }
</style>
