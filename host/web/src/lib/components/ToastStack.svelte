<script lang="ts">
  import { toasts } from "#web/toast.svelte.ts";
</script>

{#if toasts.items.length}
  <div class="toast-stack" aria-live="polite" aria-atomic="false">
    {#each toasts.items as item (item.id)}
      <div class="toast-item" data-tone={item.tone} data-leaving={item.leaving ? "true" : "false"}>
        <span class="toast-dot" aria-hidden="true"></span>
        <span>{item.message}</span>
      </div>
    {/each}
  </div>
{/if}

<style>
  .toast-stack {
    position: fixed;
    right: 20px;
    bottom: 20px;
    z-index: 100;
    display: flex;
    flex-direction: column;
    gap: 8px;
    pointer-events: none;
    max-width: min(360px, calc(100vw - 32px));
  }
  .toast-item {
    pointer-events: auto;
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 12px 16px;
    border-radius: 16px;
    background: rgba(255, 255, 255, 0.92);
    backdrop-filter: saturate(180%) blur(18px);
    -webkit-backdrop-filter: saturate(180%) blur(18px);
    border: 1px solid var(--line);
    box-shadow: 0 4px 16px rgba(0, 0, 0, 0.08), 0 14px 36px rgba(0, 0, 0, 0.08);
    color: var(--ink);
    font-size: 13.5px;
    font-weight: 560;
    opacity: 1;
    transform: translateY(0) scale(1);
    transition: opacity 280ms ease, transform 360ms var(--ease-spring);
  }
  @starting-style {
    .toast-item {
      opacity: 0;
      transform: translateY(18px) scale(0.92);
    }
  }
  .toast-item[data-leaving="true"] {
    opacity: 0;
    transform: translateY(10px) scale(0.96);
  }
  .toast-dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: var(--accent-2);
    flex-shrink: 0;
  }
  .toast-item[data-tone="success"] .toast-dot { background: #34c759; }
  .toast-item[data-tone="error"] .toast-dot { background: var(--bad); }
</style>
