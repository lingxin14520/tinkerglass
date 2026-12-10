<script lang="ts">
  import { onDestroy } from "svelte";
  import { app } from "#web/app.svelte.ts";
  import { i18n } from "#web/i18n.svelte.ts";
  import { INTERACTIVE_SHELL } from "#core/contract.ts";
  import Icon from "./Icon.svelte";
  import Remote from "./Remote.svelte";

  let termEl: HTMLDivElement | undefined = $state();
  let remoteOpen = $state(false);
  let term = $state<{ dispose(): void } | null>(null);
  let ended = $state(false);
  let rootOk = $state(false);
  let path = $state("/data/tinkerglass/state/last_crash");
  let confirm = $state<"reboot" | "off" | null>(null);
  let scan = $state((() => { try { return localStorage.getItem("tg.scan") === "1"; } catch { return false; } })());

  async function openTerminal() {
    if (!app.dev || (term && !ended) || !termEl) return;
    term?.dispose();
    term = null;
    ended = false;
    const [{ Terminal }, { FitAddon }] = await Promise.all([import("@xterm/xterm"), import("@xterm/addon-fit")]);
    await import("@xterm/xterm/css/xterm.css");
    const t = new Terminal({ fontSize: 13, cursorBlink: true, convertEol: true });
    const fit = new FitAddon();
    t.loadAddon(fit);
    t.open(termEl);
    fit.fit();
    term = t;
    const sp = app.dev.adb.subprocess.shellProtocol;
    if (!sp) { t.writeln(i18n.t("当前设备不支持 shell v2 协议", "this device has no shell protocol (v2)")); return; }
    const pty = await sp.pty({ command: INTERACTIVE_SHELL, terminalType: "xterm-256color" });
    const w = pty.input.getWriter();
    t.onData((d) => void w.write(new TextEncoder().encode(d)));
    t.onResize(({ rows, cols }) => void pty.resize(rows, cols));
    await pty.resize(t.rows, t.cols);
    void (async () => {
      const r = pty.output.getReader();
      for (;;) {
        const { done, value } = await r.read();
        if (done) break;
        t.write(value);
      }
    })().catch(() => {});
    void pty.exited.then((code) => `exit ${code}`, (e) => (e instanceof Error ? e.message : String(e))).then((why) => {
      t.writeln(`\r\n[终端已退出: ${why}]`);
      if (term === t) ended = true;
    });
  }
  onDestroy(() => term?.dispose());

  async function pull() {
    if (!app.dev) return;
    try {
      const data = await app.dev.pull(path);
      const a = document.createElement("a");
      a.href = URL.createObjectURL(new Blob([data as BlobPart]));
      a.download = path.split("/").pop() || "file";
      a.click();
    } catch (e) { app.error = `${i18n.t("下载失败 ", "pull ")}${path}: ${e instanceof Error ? e.message : e}`; }
  }
  function setScan(on: boolean) { scan = on; try { localStorage.setItem("tg.scan", on ? "1" : "0"); } catch { /* ignore */ } }
</script>

<div class="card dev">
  <div class="row between">
    <h3><Icon name="terminal" size={18} /> {i18n.t("开发者工具", "Developer")}</h3>
    <span class="small muted mono">tgd {app.status?.tgd} · {app.dev?.label}{app.status?.ram ? i18n.t(" · 内存试跑", " · RAM try") : ""}</span>
  </div>
  <p class="small muted">
    {i18n.t(
      "模组安装目录为 /vendor/tinkerglass（试跑模式挂载为内存覆盖层），设置与数据保存在 /data/tinkerglass。会话运行在原厂界面 SELinux 宽容域下。",
      "Installs go to /vendor/tinkerglass (a try: a RAM overlay over it), settings and data to /data/tinkerglass.",
    )}
  </p>

  <label class="check small">
    <input type="checkbox" id="dev-scan" checked={scan} onchange={(e) => setScan(e.currentTarget.checked)} />
    {i18n.t("开启 ADB 时尝试探测未知 DJI 指令 ID（仅用于未测试固件，常规用户请勿勾选）", "When enabling ADB, also try unknown DJI command ids (only for untested firmware)")}
  </label>

  {#if app.link}
    <div class="power">
      <div class="row between">
        <div class="stack tight">
          <strong class="small">{i18n.t("眼镜电源控制", "Goggles power")}</strong>
          <span class="small muted">{i18n.t("与机身电源键等效，关机/重启前会自动安全停止模组。", "As with the power button: the mods stop on the way.")}</span>
        </div>
        <div class="row">
          <button onclick={() => (confirm = "reboot")} disabled={!!app.busy}><Icon name="reboot" size={18} /> {i18n.t("重启眼镜", "Reboot")}</button>
          <button onclick={() => (confirm = "off")} disabled={!!app.busy}><Icon name="power" size={18} /> {i18n.t("关闭眼镜", "Power off")}</button>
        </div>
      </div>
      {#if confirm}
        <div class="note warn">
          <Icon name={confirm === "off" ? "power" : "reboot"} />
          <strong>{confirm === "off" ? i18n.t("确定关闭飞行眼镜电源？", "Switch the goggles off?") : i18n.t("确定重启飞行眼镜？", "Reboot the goggles?")}</strong>
          <span>{confirm === "off"
            ? i18n.t("将立即关闭眼镜并断开 USB 连接，之后可按机身电源键重新开机。", "They switch off as with the power button. The connection drops.")
            : i18n.t("眼镜将重启（约需 1 分钟），期间连接短暂中断，重启后本页会自动重连。", "They restart with the mods as they are now (about a minute).")}</span>
          <div class="row">
            <button class="primary" disabled={!!app.busy}
              onclick={() => { const c = confirm; confirm = null; if (c === "off") app.powerOff(); else app.reboot(); }}>
              {confirm === "off" ? i18n.t("立即关机", "Switch off now") : i18n.t("立即重启", "Reboot now")}</button>
            <button class="ghost" onclick={() => (confirm = null)}>{i18n.t("取消", "Cancel")}</button>
          </div>
        </div>
      {/if}
    </div>
  {/if}

  <details bind:open={remoteOpen}>
    <summary>{i18n.t("远程画面与虚拟按键", "Remote (screen + buttons)")}</summary>
    {#if remoteOpen}<Remote />{/if}
  </details>

  <details>
    <summary>{i18n.t("Root 终端（高危）", "Root terminal")}</summary>
    {#if !rootOk}
      <div class="note bad root-warn" role="alert">
        <Icon name="alert" />
        <strong>{i18n.t("高危警告：Root 终端误操作可能导致眼镜永久变砖！", "A root shell can brick the goggles for good.")}</strong>
        <span>{i18n.t("所有命令均以最高 root 权限直接执行，无法撤销。请务必遵守以下红线：", "Every command runs as root with no undo:")}</span>
        <ul>
          <li><strong>{i18n.t("严禁向 /system 写入任何内容", "Never write to /system")}</strong>{i18n.t("（不可重新挂载或增删文件），否则完整性校验会导致无限重启。", " — integrity check will bootloop the goggles.")}</li>
          <li>{i18n.t("不要对 /dev/block 执行 dd，不要手动格式化或删除 /data、/cache、/vendor 分区。", "Don't dd /dev/block or modify /vendor, /data, /cache.")}</li>
          <li>{i18n.t("不要运行大疆工厂测试脚本（test_fan*.sh、*production_check*、*temperature*.sh）。", "Don't run DJI factory test scripts.")}</li>
          <li>{i18n.t("仅查看信息（ls、cat、ps）是安全的；修改 /sys、/proc、setprop 请格外谨慎。", "Read-only commands (ls, cat, ps) are safe.")}</li>
        </ul>
        <div><button class="danger" onclick={() => (rootOk = true)}>{i18n.t("我已了解风险，继续打开", "I understand the risk")}</button></div>
      </div>
    {:else}
      <p class="small muted">{i18n.t("已进入眼镜 ADB Root 终端，输入 exit 可退出。", "Runs as root in the ADB shell. Type exit to end.")}</p>
      <div class="term" bind:this={termEl}></div>
      {#if !term || ended}<div><button class="danger" onclick={openTerminal}><Icon name="terminal" size={18} /> {ended ? i18n.t("重新打开 Root 终端", "Open a new root terminal") : i18n.t("打开 Root 终端", "Open root terminal")}</button></div>{/if}
    {/if}
  </details>

  <details>
    <summary>{i18n.t("从眼镜下载文件", "Download a file")}</summary>
    <div class="row"><input type="text" id="dev-path" bind:value={path} size="44" /><button onclick={pull}>{i18n.t("下载", "Download")}</button></div>
  </details>

  <details>
    <summary>{i18n.t("原始状态 JSON", "Raw status")}</summary>
    <pre class="log">{JSON.stringify(app.status, null, 2)}</pre>
  </details>
</div>

<style>
  .dev h3 { display: inline-flex; gap: 8px; align-items: center; }
  .power .tight { gap: 2px; }
  .power { display: grid; gap: 8px; padding: 10px 0; border-top: 1px solid var(--line); border-bottom: 1px solid var(--line); }
  .term { min-height: 320px; margin-top: 8px; }
  .term:empty { min-height: 0; }
  .root-warn { margin-top: 8px; }
  .root-warn ul { margin: 4px 0; padding-left: 20px; display: grid; gap: 4px; }
  #dev-path { flex: 1 1 16em; width: 100%; min-width: 0; }
</style>
