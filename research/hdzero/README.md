# G3 原生 HDZero 首轮离线实验

2026-12-11。首个实机候选是 **540p60 搭配 20 MHz 接收设置**。理由是两种模式共用的解码器在相同的模拟限带条件下表现不同，540p60 仍给出完整测试图。这个优先级来自电脑实验。固件 `01.00.1600` 上的连续采样、解码、显示和延迟待实测。

## 信号与实验结果

用 Kepyur 上游的内存信号生成器模拟自有发射机，每次生成 0.2048 秒、8,192,000 对 I/Q 样本。每个模式使用固定彩条、固定随机种子 1、单天线、35 dB 模拟信噪比和零中心频偏。各条件使用相同输入。解码器接收 40 MS/s 的交织有符号 16 位 I、Q。720p60 在该解码器中输出 960 × 720 像素，540p60 输出 720 × 536 像素。

| 合成输入的处理条件 | 720p60 输出帧数 | 540p60 输出帧数 | 末帧与各自基准的比较 |
|---|---:|---:|---|
| 直接以 40 MS/s 输入 | 12 | 12 | 基准 |
| 经过 61.44 MS/s 再回到 40 | 12 | 12 | 两者的 RGBX 完全一致 |
| 经过 30.72 MS/s 再回到 40 | 12 | 12 | 两者的 RGBX 完全一致 |
| 30.72 MS/s，再模拟约 20 MHz 限带 | 10 | 12 | 720p60 的 RGB 平均绝对差为 26.50/255，540p60 逐字节一致 |
| 经过 15.36 MS/s 再回到 40 | 0 | 12 | 720p60 报告锁定但未出帧，540p60 逐字节一致 |
| 15.36 MS/s，再模拟约 10 MHz 限带 | 0 | 0 | 两者都报告锁定，均未出帧 |
| 全零输入 | 0 | 0 | 两者都未锁定 |

表中为 Windows 实测。限带一项用带抗混叠滤波的额外降采样及升采样近似，在 FFmpeg 中将 I、Q 作为两个独立声道处理，按相同比例缩放采样时钟。G3 实际滤波器的响应、无线噪声及天线表现需要另测。像素比较仅针对最后一帧，帧数来自解码回调；固定彩条不能用于测量运动拖影或端到端延迟。早期未发送模式状态包的 720p60 试验在 20 MHz 条件下输出 9 帧。上表统一使用包含模式状态包的版本。 [Windows 原始计数、像素摘要与计时](windows-results.json)

![从合成 720p60 信号解出的末帧](test-card.png)

Linux CI 独立复跑了表中两个模式的全部七种条件。14 组的出帧数和锁定状态都与 Windows 相同。约 20 MHz 限带时，540p60 在两边都得到 12 帧，末帧与基准逐字节一致。720p60 在两边都得到 10 帧，末帧像素摘要在两个平台间有差异，相对各自基准的 RGB 平均绝对差均约为 26.50/255。[Linux 复验记录](https://github.com/lingxin14520/tinkerglass/actions/runs/48725594330)

上图由上游测试卡生成器产生 I/Q 后经 Kepyur 解码得到。RGBX 原始像素的 SHA-256 为 `57496594fdb68eb0d51aeda5f303e131cd54a1c3ca3ce514953fa87f3909759d`。

## 硬件证据与待测接口

- DJI 公布的 G3 频段与 HDZero VRX 标称的 5.725–5.850 GHz 存在重合。现有 analog 模组的菜单程序读取得分和频道结果，通过文件发送换频指令。该接口要用于数字解码，仍缺能交给解码器的连续 I/Q 数据流。[DJI 规格](https://www.dji.com/goggles-3/specs) · [HDZero VRX 规格](https://www.hd-zero.com/product-page/hdzero-vrx) · [本项目 analog 菜单](../../mods/analog/channels.c)
- OpenDJI 报告了 G3 固件 `01.00.1400` 的采样和传输测量，并记录了 `01.00.1600` 模拟图传原型的缓冲区数据率。其文档列出滤波后的 15.36 和 30.72 MS/s，以及一个 61.44 MS/s 的采样点。固件版本、采样点、启用的通道数和测量位置各有区别。此次实验使用这些数值设置离线变量，尚缺 `01.00.1600` 应用进程可持续收到多少有效样本的记录。[OpenDJI 固定版本的接收测量](https://github.com/LAP87/OpenDJI/blob/abff20b7e24c0e219d2ee7fbb09680f2dbfe99cf/findings/sdr/rxdfe-and-iq-streaming.md)
- 按单天线 CS16 计算，每个复样本占 4 字节。15.36、30.72、40、61.44 MS/s 分别需要 61.44、122.88、160、245.76 MB/s；双天线再乘二。OpenDJI 报告的 G3 USB 读数约 27.47 MB/s，适用于其导出路径。这一数值不能代替眼镜内部从采样点到应用的吞吐测量。[OpenDJI 测量摘要](https://github.com/LAP87/OpenDJI/blob/abff20b7e24c0e219d2ee7fbb09680f2dbfe99cf/README.md)
- 首次实机记录应包含固件号、来源为自有发射机的模式、样本格式、实际采样率、滤波带宽、天线数、首末样本时间、可能的丢块和重排。优先取一段至少 1 秒的连续 540p60 移动测试图，同时记录参考画面。先离线对齐画面和统计出帧，再上机测持续帧率、峰值内存和端到端延迟。硬件输入条件不足时，保留该条件下的观测结果。

## 源码、构建和显示

| 参考项目 | 核对版本与授权说明 | 本轮实测 |
|---|---|---|
| Kepyur | [43406cd，项目声明 GPL-2.0](https://github.com/gilankpam/kepyur/tree/43406cd0b550ceedfdcd2fff69f796376791c98a)；项目说明 wifi-sdr 为 GPL-2.0-only | 上游合成信号用例，387 项检查通过 |
| fpvDROID | [b31d68b，项目第三方声明](https://github.com/Auburn/fpvDROID/blob/b31d68b2406f2c9a052073e949aae4739627be82/THIRD_PARTY_NOTICES.md)声明 GPL-2.0，另列第三方字体 | 上游合成信号用例，429 项检查通过 |
| OpenDJI | [abff20b，MIT](https://github.com/LAP87/OpenDJI/blob/abff20b7e24c0e219d2ee7fbb09680f2dbfe99cf/LICENSE) | 引用公开测量，未在本机运行其固件工具 |
| Tinkerglass | [研究基线 5f7d384，AGPL-3.0-or-later](https://github.com/lingxin14520/tinkerglass/tree/5f7d3843e3877c82450f4bcf6ae339aafa93c678) | 原有显示库的 Linux 主机后端及 Android API 28 构建 |

两个上游仓库在上述版本的 `native/dsp/hdz` 中共 20 个 C++ 源文件和头文件逐字节相同，两个测试数覆盖有重叠。二者实收路径针对受支持的 RTL8812BU USB 网卡。本实验只使用公开源码合成的素材，未使用上游独立保存的真实发射机录制。研究脚本引用单独签出的上游源码。[Kepyur 的测试说明及素材条件](https://github.com/gilankpam/kepyur/blob/43406cd0b550ceedfdcd2fff69f796376791c98a/native/CMakeLists.txt) · [fpvDROID 硬件说明](https://github.com/Auburn/fpvDROID/blob/b31d68b2406f2c9a052073e949aae4739627be82/README.md)

在 Windows x64、Core i5-12490F、GCC 16.2.0、FFmpeg `N-129746-g840e827cc0` 上，0.2048 秒的直接输入在 720p60 和 540p60 模式下各花约 90 ms 和 54 ms 运行解码调用及末帧复制。这组数字不含生成、重采样、读写和显示。每张 960 × 720 的 RGBX 帧占 2.64 MiB，G3 的 1920 × 1080 BGRA 画布占 7.91 MiB，两者合计 10.55 MiB，还需为解码状态和采集缓冲留空间。

Linux x86-64 的一次独立运行解出 12 帧，解码进程峰值常驻内存为 18,408 KiB，包含解码器、末帧副本和进程运行时。信号生成和显示在不同进程中。这个数可以用作上机测量的对照。[Linux 构建与测量](https://github.com/lingxin14520/tinkerglass/actions/runs/48725358189)

本机用 NDK r27-beta1 为 Android API 28 链接了两套测试程序和显示探针，并用 `llvm-readelf` 核验 AArch64 ELF64 和 Android 64 位解释器。Linux 主机后端在模拟 OK 后显示解码图，模拟 BACK 后调用 `tg_ui_close`。检查程序逐像素比较缩放后的画面及两侧各 240 像素的黑边。实机菜单、显示平面和返回原厂界面的行为仍待连接眼镜测量。[显示库接口](../../device/lib/ui/tg_ui.h) · [研究 CI](https://github.com/lingxin14520/tinkerglass/actions/runs/48725594330)

## 复现

下列命令在仓库根目录运行，使用 Python 3、支持 C++20 的 GCC/Clang、Git 和 FFmpeg。输入素材由程序在内存中生成。Windows 可通过 `--cxx` 和 `--ffmpeg` 指定工具的完整路径。交叉构建时向 `build_offline.py` 传入 NDK 的 `clang++` 和 `--android`。测试入口需要保留常规浮点语义，其用例使用 NaN 选择默认中心频偏。

```sh
work=$(mktemp -d)
git clone https://github.com/gilankpam/kepyur.git "$work/kepyur"
git -C "$work/kepyur" checkout --detach 43406cd0b550ceedfdcd2fff69f796376791c98a
git clone https://github.com/Auburn/fpvDROID.git "$work/fpvDROID"
git -C "$work/fpvDROID" checkout --detach b31d68b2406f2c9a052073e949aae4739627be82

python3 research/hdzero/build_offline.py kepyur "$work/kepyur" "$work/k-checks"
"$work/k-checks" -v
python3 research/hdzero/build_offline.py fpvDROID "$work/fpvDROID" "$work/f-checks"
"$work/f-checks" -v
python3 research/hdzero/build_offline.py kepyur "$work/kepyur" "$work/probe" --frame-probe
python3 research/hdzero/rate_trial.py "$work/probe" --mode 720p60
python3 research/hdzero/rate_trial.py "$work/probe" --mode 540p60
```
