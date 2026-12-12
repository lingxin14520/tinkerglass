<div align="center">

<a href="https://tinkerglass.org">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/logo-dark.svg">
    <img alt="tinkerglass" src="docs/images/logo-light.svg" width="400">
  </picture>
</a>

### Mods for the DJI Goggles 3, installed from the browser

## 0.4.19 眼镜菜单外观

原厂「更多」默认显示 Tinkerglass 和青色圆环图标。更新眼镜端后，在网页「更多设置 → 眼镜菜单外观」可修改名称、副标题、图标和控制中心左侧插画，或选用 deepsek 白鲸。原厂文字接口使用可打印 ASCII 字符。图片在本机居中裁切，图标为 104×104，插画为 316×730。点击「保存到眼镜」后重新打开菜单。如原厂菜单仍显示旧图标，请重启模组。恢复默认也需要保存。标签切换和二级设置默认滑动过渡，可勾选「减少动效」关闭。

## 0.4.17 日志与截图

眼镜日志页默认显示本次启动的运行记录，选择「全部日志」可查看历史。崩溃自动恢复保留本轮错误。网页「日志 → 导出错误日志」可下载带北京时间、原始 UTC 时间和相邻记录的 TXT。弹窗重绘时截图会短暂重试。请同步更新眼镜端。

## 0.4.16 界面重载与模拟图传启动

G3 启动或重载时，模拟图传等原厂界面绘制并度过 15 秒启动期，再由界面线程注册 ANALOG 和启用状态读取。已有接收服务运行时在首帧后接续。刚开机时若已打开机型列表，稍后退出再进入。网页通过 USB 控制通道重启时会核对新界面进程和健康检查。请同步更新眼镜安装包。此改动用于隔离启动阶段的并发访问，系统库崩溃仍需真机复测。

## 0.4.15 菜单画面与启动稳定性

眼镜端会在截图缺少 Tinkerglass 菜单时合成弹窗，适用于预览和高清 PNG。请同步更新眼镜安装包。模拟图传只在连接后读取飞行器电机状态，保留断连保护。启动时系统库崩溃的根因仍需真机调用栈验证。

## 0.4.14 眼镜画面与截图

打开「眼镜画面 · 截图」时，控制台可为当前已连接的眼镜按需使用 ADB。实时投屏、按键和高清截图共用连接。停止投屏或离开页面后，临时连接会被释放。默认刷新频率为「标准流畅」。页面抓取眼镜菜单和模组界面，不包含图传视频层。

## 0.4.13 G3 模拟接收与遥控菜单

遥控器在光标静止时仍按光标位置确认。使用滚轮或方向键后，确认键跟随菜单焦点。弹窗关闭后继续拦截同一触点的重复上报。标题栏显示实时状态，右上角的关闭键可以点选。开发构建通过 CI 序号判断先后，无法排序的同版本开发包不会互相提示升级。

固件 01.00.1600 的原厂「状态 → 切换 → ANALOG」入口已经由用户确认可见。0.4.3 将上游的接收程序、按需启动管理、射频 RAM 程序构建和机型图片接回安装包，解决仅有入口却提示接收未运行的问题。

遥控菜单点击改为按实际显示位置选择，并处理完整触摸帧、坐标范围、重复确认和弹窗关闭后的松开事件。弹窗单独绘制光标，原厂悬停坐标继续传递；菜单不抢占遥控触摸设备。

模拟接收仍为 Beta，本版画面、图标和遥控恢复需要眼镜实机验收。保留固件检查、飞行状态限制、切回数字和服务退出恢复；应用管理器继续暂停发布，N3 适配暂缓。

[下载 Windows 桌面版和 Android 安装包](https://github.com/lingxin14520/tinkerglass/releases/latest)。Windows 版请解压整个便携 ZIP，再运行目录内的 EXE。局域网投屏需使用新版桌面端与 Android 1.1 客户端。在桌面开启接收，将完整配对链接私下复制到手机应用。链接包含临时密钥，停止接收后作废。旧版浏览器发送页和未配对 JPEG 已停用。USB 抓取仍可用。

本版沿用提交 88aef61 的安全策略。在支持的固件上，连接或开机启动可能自动降低 SELinux 的限制，影响整台设备，详情见[安全说明](docs/safety.md)。应用管理器因目录权限兼容问题暂停发布。恢复前仍需完成安装、更新、卸载和启动等实机验证。

[![Latest release](https://img.shields.io/github/v/release/tinkerglass-org/tinkerglass?color=0a7266&label=release)](https://github.com/tinkerglass-org/tinkerglass/releases/latest)
[![CI](https://img.shields.io/github/actions/workflow/status/tinkerglass-org/tinkerglass/ci.yml?branch=main&label=CI)](https://github.com/tinkerglass-org/tinkerglass/actions/workflows/ci.yml)
[![Firmware](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fraw.githubusercontent.com%2Ftinkerglass-org%2Ftinkerglass%2Fmain%2Fcontract%2Ffirmware.json&query=%24.latest&color=0b64a0&label=Goggles%203%20firmware)](contract/firmware.json)
[![License: AGPL-3.0-or-later](https://img.shields.io/badge/license-AGPL--3.0--or--later-informational)](LICENSE)
[![Discord](https://img.shields.io/badge/Discord-join%20us-5865F2?logo=discord&logoColor=white)](https://discord.gg/AVrSBjYd9y)

**[Website](https://tinkerglass.org)** &nbsp;·&nbsp;
**[Open the app](https://tinkerglass.org/app/)** &nbsp;·&nbsp;
**[Discord](https://discord.gg/AVrSBjYd9y)** &nbsp;·&nbsp;
**[Write a mod](docs/mods.md)**

</div>

---

tinkerglass installs, configures and runs mods on the DJI Goggles 3 over USB. Open the web
app in Chrome or Edge (desktop or Android), click **Install**, and the mods show up in the
goggles' own menu. There is nothing to download and no account, the stock system partitions
are never modified, and one click puts the goggles back the way they were.

> [!WARNING]
> **Experimental software.** tinkerglass is in early development and is not affiliated with, authorized, or endorsed by DJI. Validated on firmware `01.00.1600`; use at your own risk. See [docs/safety.md](docs/safety.md) for hardware validation status.

<p align="center">
  <img src="docs/images/settings-on-goggles.png" alt="The tinkerglass settings on the goggles, over the stock home screen with the Aurora background" width="720">
  <br>
  <sub><i>More → tinkerglass: mod settings rendered over the stock menu (captured with <code>./tg dev snap</code>).</i></sub>
</p>

## Highlights

- **Non-destructive on-device runtime:** A 50 KB launcher/supervisor (`tgd`), preload loader, and isolated mod directories. `/system` is never written and stock files remain untouched. On any startup or health-check failure, tinkerglass rolls back to the previous version or falls back cleanly to the stock menu.
- **Zero-install web app:** Connect via WebUSB, install in one click, and manage mods from an overview. Advanced tools (terminal, remote screen, raw status) live behind Developer mode. Works offline as an installable PWA.
- **Scriptable CLI (`./tg`):** Build, push RAM-only tries, stream unified logs, inspect status, and test pull requests from the terminal. Every command supports `--json`.

## Included mods

| Mod | Description |
|---|---|
| [PC Display](mods/pcdisplay) | Stream a PC monitor to the goggles over USB with hardware decoding and head tracking (pairs with [eyepiece-pc](https://github.com/tinkerglass-org/eyepiece-pc)). |
| [Background](mods/background) | Replace the home screen background with bundled presets (`tinkerglass`, `Aurora`, `Stars`, `Contours`) or a custom image. |
| [OSD fonts](mods/osd_fonts) | Choose the typeface and the symbols of a Betaflight or INAV OSD overlay, and the typeface of the goggles' own readouts (voltage, battery, timer, bitrate; spacing and icons stay DJI's): INAV's and Betaflight's own sets, Atkinson Hyperlegible, or your own font converted in the app. |
| [Button sounds](mods/sounds) | Customize navigation buzzer sounds (soft clicks, chimes, bubbles, wood, tick, or off) and volume while keeping stock warnings intact *(experimental)*. |
| [template](mods/template) | Minimal starter template for authoring new mods. |
| Core ([display](device/core/display), [menu](device/core/menu)) | Always installed: *More* menu integration, UI-hide lease, and health monitoring. |

## Quick start

1. Power on the goggles (firmware `01.00.1600`) and connect them over USB.
2. Open the [web app](https://tinkerglass.org/app/) (or run `./tg web` locally).
3. Click **Connect**, then **Install** (or **Try** for a RAM-only session that resets on reboot).

On Windows, the goggles' *BULK Interface (Interface 4)* needs the WinUSB driver once ([Zadig](https://zadig.akeo.ie)).
iPhone and iPad can't connect: iOS has no WebUSB.

## Community and support

- **[Discord](https://discord.gg/AVrSBjYd9y):** questions, ideas for mods, and showing what you built.
- **[Issues](https://github.com/tinkerglass-org/tinkerglass/issues):** bugs and feature requests. `./tg logs` output and your firmware version help a lot.
- **[Discussions](https://github.com/tinkerglass-org/tinkerglass/discussions):** longer-form questions and proposals.

## Development

```sh
pnpm install          # Requires Node.js >= 24
./tg doctor           # Check local tools (adb, Android NDK, gh); Windows: .\tg or pnpm tg
./tg web              # Build mods and start the dev app at http://localhost:5173/app/
./tg dev push         # Build and push the working tree to RAM on the goggles
./tg logs -f          # Follow unified device, bridge, and kernel logs
./tg dev test         # Run host test suite (tgd safety, install flow, planner, DUML)
```

Documentation: [Development & releases](docs/dev.md) · [Writing a mod](docs/mods.md) · [Architecture](docs/architecture.md) · [Safety & hardware status](docs/safety.md) · [Agent instructions](AGENTS.md)

Pull requests are welcome. Every PR is built by CI, and `./tg dev push --pr=<n>` tries its
bundle on your goggles without installing anything.

<details>
<summary><b>Repository layout</b></summary>

```text
contract/        Single source of truth for device paths, labels, limits, and firmware matrix
device/sdk/      Mod SDK (tg.h) and shared hardware hub interface (tg_hub.h)
device/runtime/  tgd (launcher, supervisor, installer), preload loader, init .rc
device/core/     core.display, core.menu, core.settings, core.hub
mods/<id>/       Mod manifest (mod.json), C sources, assets, and optional web/Panel.svelte
host/core/       Shared TypeScript core used by both the web app and CLI
host/cli/        ./tg CLI
host/web/        SvelteKit static web app
```

</details>

## License

AGPL-3.0-or-later. Based on [toolya](https://toolya.dev) and [natartos](https://github.com/grom-labs/natartos) by grom-labs; see [NOTICE](NOTICE). Not affiliated with, authorized, or endorsed by DJI.
