<script lang="ts">
  // "Start automatically at power-on": the one switch that makes the mods persistent, with
  // when it turns itself off, the last boot and the failed-start counter. The text is
  // host/core's (the CLI prints the same). It sits inside the status card ("Mods are running").
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { bootStartNote, bootStartPause, lastBoot, stateUnreadable } from "#core/bootstart.ts";
  import Icon from "./Icon.svelte";

  const note = bootStartNote("here");
  const s = $derived(app.status);
  const bs = $derived(app.bootState);
  const pause = $derived(bootStartPause(s));
  const lb = $derived(lastBoot(s));
  const ram = $derived(!!s?.ram);
  const fmt = (d: Date) => d.toLocaleString(undefined, { dateStyle: "medium", timeStyle: "short" });
  let more = $state(false);
  // a try can't start at power-on (a restart ends it): offer what makes it possible instead
  const keep = () => app.install((s?.mods ?? []).filter((m) => m.kind !== "core").map((m) => m.id), { ram: false });
</script>

{#if ram}
<div class="boot">
  <div class="row between top">
    <div class="title">
      <span class="ico"><Icon name="power" size={22} /></span>
      <div class="stack tight">
        <h3>{i18n.t("当前为内存试跑模式", "This is a try")}</h3>
        <span class="small muted">{i18n.t("本次模组仅在重启前有效；点右侧「永久安装」即可保存并支持开机自启。", "It runs until the goggles restart. Install it to keep it; then it can also start at power-on.")}</span>
      </div>
    </div>
    <button class="primary" onclick={keep} disabled={!!app.busy}><Icon name="download" size={18} /> {i18n.t("永久安装以保留", "Install to keep it")}</button>
  </div>
</div>
{:else}
<div class="boot" class:on={bs === "on"}>
  <div class="row between top">
    <div class="title">
      <span class="ico"><Icon name="power" size={22} /></span>
      <div class="stack tight">
        <h3>{i18n.t("开机自动启动模组", "Start at power-on")}</h3>
        <span class="small muted">
          {#if bs === "unavailable"}{i18n.t(`固件 ${app.fw?.version ?? "未知"} 暂不支持开机自启，请每次开机后在本控制台启动。`, `Not possible on firmware ${app.fw?.version ?? "unknown"}.`)}
          {:else if bs === "on"}{i18n.t("已开启：眼镜开机后自动加载模组（长按 BACK 开机可临时跳过）。", `On: ${note.what}`)}
          {:else if bs === "unknown"}{i18n.t(`无法读取当前状态（${stateUnreadable(s)}）。`, `Unknown (${stateUnreadable(s)}).`)}
          {:else if bs === "paused"}{i18n.t("已自动暂停，请确认模组正常后再重新开启。", "Turned itself off. It stays off until you turn it on again.")}
          {:else}{i18n.t("已关闭：眼镜重启后默认进入原厂界面，需要时在本控制台手动启动。", "Off: after a power-off the goggles start as usual, without mods.")}{/if}
        </span>
      </div>
    </div>
    {#if bs !== "unavailable" && bs !== "unknown"}
      <label class="switch">
        <span class="sr">Start automatically at power-on</span>
        <input type="checkbox" role="switch" id="boot-start" checked={bs === "on"} disabled={!!app.busy && !(app.finalCheck && bs === "on")}
          onchange={(e) => app.bootStart(e.currentTarget.checked)} />
      </label>
    {/if}
  </div>

  {#if bs === "paused"}
    <div class="note warn">
      <Icon name="alert" />
      <strong>{i18n.t(`开机自启已自动关闭：${pause}`, `It turned itself off: ${pause}.`)}</strong>
      <span>{i18n.t("请在确认模组运行正常后重新开启。", "Turn it on again when you have checked that the mods run fine.")}</span>
      <div><button class="primary" onclick={() => app.bootStart(true)} disabled={!!app.busy}>{i18n.t("重新开启开机自启", "Turn on again")}</button></div>
    </div>
  {/if}

  {#if bs !== "unavailable" && bs !== "unknown"}
    {#if lb || (s?.armed && s.attempts > 0)}
      <div class="facts">
        {#if lb}
          <div><span class="k">{i18n.t("上次启动", "Last boot")}</span><span class="v"><span class="pill {lb.tone}">{lb.text}</span>{#if lb.at}<span class="small muted">{fmt(lb.at)}</span>{/if}</span></div>
        {/if}
        {#if s?.armed && s.attempts > 0}
          <div><span class="k">{i18n.t("失败次数", "Failed starts")}</span><span class="v"><strong>{s.attempts}</strong><span class="small muted">{i18n.t(`/ ${s.attempts_max} 次后自动暂停`, `of ${s.attempts_max} before it pauses`)}</span></span></div>
        {/if}
      </div>
    {/if}

    <button class="link small" onclick={() => (more = !more)} aria-expanded={more}>
      {more ? i18n.t("收起说明", "Hide the details") : i18n.t("什么情况下会自动跳过或关闭？", "When does it turn itself off?")}
    </button>
    {#if more}
      <div class="rules">
        <div>
          <h4>{i18n.t("仅本次开机临时跳过", note.oneBoot.title)}</h4>
          <ul>
            {#if i18n.lang === "zh"}
              <li>开机后前约 25 秒内连续按 BACK 返回键</li>
              <li>眼镜处于关机插 USB 充电模式</li>
              <li>大疆系统正在执行固件升级检测</li>
            {:else}
              {#each note.oneBoot.items as it (it)}<li>{it}</li>{/each}
            {/if}
          </ul>
        </div>
        <div>
          <h4>{i18n.t("自动关闭（需在此重新开启）", note.untilOn.title)}</h4>
          <ul>
            {#if i18n.lang === "zh"}
              <li>连续两次开机在 35 秒内未能稳定运行（崩溃、卡死或中途断电关机）</li>
              <li>大疆升级了飞行眼镜固件</li>
              <li>大疆清空了眼镜缓存分区</li>
            {:else}
              {#each note.untilOn.items as it (it)}<li>{it}</li>{/each}
            {/if}
          </ul>
        </div>
      </div>
    {/if}
  {/if}
</div>
{/if}

<style>
  .boot { display: grid; gap: 14px; padding-top: 18px; border-top: 1px solid var(--line); }
  .top { align-items: flex-start; flex-wrap: nowrap; }
  .title { display: flex; gap: 14px; align-items: flex-start; min-width: 0; }
  .tight { gap: 4px; }
  .ico { display: inline-grid; place-items: center; width: 36px; height: 36px; border-radius: 10px; background: var(--surface-2); color: var(--muted); flex: none; }
  .on .ico { background: var(--accent) var(--grad); color: var(--accent-ink); box-shadow: var(--glow); }
  .sr { position: absolute; width: 1px; height: 1px; overflow: hidden; clip-path: inset(50%); white-space: nowrap; }
  .facts { display: flex; flex-wrap: wrap; gap: 10px 32px; padding: 12px 14px; background: var(--surface-2); border-radius: var(--r-sm); }
  .facts > div { display: grid; gap: 4px; }
  .k { font-size: 12px; text-transform: uppercase; letter-spacing: 0.08em; color: var(--muted); font-weight: 650; }
  .v { display: flex; gap: 8px; align-items: baseline; flex-wrap: wrap; }
  .rules { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(260px, 100%), 1fr)); gap: 12px 24px; font-size: 14px; }
  h4 { margin: 0 0 4px; font-size: 13.5px; font-weight: 680; }
  ul { margin: 0; padding-left: 18px; display: grid; gap: 3px; color: var(--muted); }
  div > .link { justify-self: start; }
</style>
