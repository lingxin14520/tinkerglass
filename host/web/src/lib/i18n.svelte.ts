import type { Manifest } from "#core/mod/manifest.ts";

// Reactive i18n store for tinkerglass (defaults to Simplified Chinese "zh").
// Shows the iOS language picker modal on first launch until the user confirms a language.

export function isAnalogChannelTool(manifest: Manifest): boolean {
  return manifest.id === "analog" && !!manifest.build?.bins?.channels && !manifest.build?.preload && !manifest.build?.bins?.analog_view;
}

export type Lang = "zh" | "en";

const KEY_LANG = "tg.lang";
const KEY_CHOSEN = "tg.lang.chosen";
const KEY_BRAND = "tg.brand.name";
const DEFAULT_BRAND = "tinkerglass";

function readBrandName(): string {
  try {
    const v = localStorage.getItem(KEY_BRAND)?.trim();
    return v ? v : DEFAULT_BRAND;
  } catch {
    return DEFAULT_BRAND;
  }
}

function readInitialLang(): Lang {
  if (typeof localStorage === "undefined") return "zh";
  try {
    return localStorage.getItem(KEY_LANG) === "en" ? "en" : "zh";
  } catch {
    return "zh";
  }
}

function readNeedsChoice(): boolean {
  if (typeof localStorage === "undefined") return false;
  try {
    return localStorage.getItem(KEY_CHOSEN) !== "1";
  } catch {
    return false;
  }
}

class I18nStore {
  lang = $state<Lang>(readInitialLang());
  pickerOpen = $state<boolean>(readNeedsChoice());
  brandName = $state<string>(readBrandName());

  setBrandName(next: string) {
    const cleaned = next.trim().slice(0, 32) || DEFAULT_BRAND;
    this.brandName = cleaned;
    try {
      localStorage.setItem(KEY_BRAND, cleaned);
    } catch { /* ignore private mode */ }
    if (typeof document !== "undefined") {
      document.title = `${cleaned} — G3 控制台`;
    }
  }

  resetBrandName() {
    this.setBrandName(DEFAULT_BRAND);
  }

  get isZh(): boolean {
    return this.lang === "zh";
  }

  /** Helper returning Chinese or English text based on active language. */
  t(zh: string, en: string): string {
    return this.lang === "zh" ? zh : en;
  }

  /** Localize built-in tinkerglass mod display names (fallback to manifest name). */
  modName(id: string, fallback: string): string {
    if (this.lang !== "zh") return fallback;
    const map: Record<string, string> = {
      app_manager: "ELF 应用管理器",
      analog: "模拟图传 (5.8G)",
      background: "自定义背景",
      osd_fonts: "OSD 字体",
      pcdisplay: "电脑投屏",
      sounds: "按键音效",
      screencast: "画面推流",
      hotspot: "无线热点",
      template: "模组模板",
    };
    return map[id] ?? fallback;
  }

  /** Localize built-in tinkerglass mod descriptions (fallback to manifest summary). */
  modSummary(manifest: Manifest): string {
    const { id, summary: fallback } = manifest;
    if (isAnalogChannelTool(manifest)) return this.t("频道工具，可查看已有频道结果。搜频与换频需要独立接收服务。", "Channel tool for saved scan results. Scanning and tuning require a separate receiver service.");
    if (this.lang !== "zh") return fallback;
    const map: Record<string, string> = {
      app_manager: "G3 原生 ARM64 ELF 应用管理器：在眼镜内启动/退出/卸载应用，在电脑端安装、更新与日志调试。",
      background: "替换眼镜主页背景，支持内置极简预设或上传自定义图片。",
      osd_fonts: "自定义 Betaflight / INAV 飞控 OSD 字体以及眼镜自带的状态读数字体。",
      pcdisplay: "通过 USB 将电脑画面硬件解码投屏到眼镜，支持实时头追。",
      sounds: "自定义眼镜按键导航蜂鸣器音效与音量：轻点、风铃、气泡、木鱼或静音。",
      screencast: "将眼镜实时画面推送到电脑或局域网设备。",
      hotspot: "在眼镜上开启无线热点以便局域网访问。",
    };
    return map[id] ?? fallback;
  }

  /** Localize progress step labels & operation titles. */
  stepLabel(key: string, fallback: string): string {
    if (this.lang !== "zh") return fallback;
    const map: Record<string, string> = {
      check: "检查眼镜状态与固件",
      prepare: "准备运行环境",
      upload: "上传模组文件到眼镜",
      install: "写入并配置模组",
      start: "启动模组并重载界面",
      verify: "确认模组稳定运行",
      restart: "重启眼镜界面",
      apply: "应用配置更改",
    };
    return map[key] ?? fallback;
  }

  opTitle(raw: string): string {
    if (this.lang !== "zh") return raw;
    if (/Trying/i.test(raw)) return "正在试跑模组";
    if (/Installing/i.test(raw)) return "正在安装模组";
    if (/Updating/i.test(raw)) return "正在更新模组";
    if (/Restarting/i.test(raw)) return "正在重启眼镜界面";
    if (/Applying|Saving/i.test(raw)) return "正在应用设置";
    if (/Removing|Uninstalling/i.test(raw)) return "正在卸载 tinkerglass";
    return raw;
  }

  /** Translate common raw WebUSB / ADB / browser errors into friendly Chinese when in zh mode. */
  err(raw: string): string {
    if (this.lang !== "zh") return raw;
    if (/No device selected/i.test(raw)) {
      return "未选择任何 USB 设备。请确认 DJI Goggles 3 已开机并插好数据线，再点「连接设备」并在弹窗中选择眼镜。";
    }
    if (/Unable to claim interface|Access denied|DeviceBusyError|ADB is in use/i.test(raw)) {
      return "无法占用眼镜 USB 接口：可能被其他程序（如 DJI Assistant、adb 或另一个窗口）占用，请关闭后重试。";
    }
    if (/no goggles in ADB mode/i.test(raw)) {
      return "未检测到处于 ADB 模式的飞行眼镜，请重新点击「连接设备」。";
    }
    if (/WebUSB is not available/i.test(raw)) {
      return "当前环境不支持 WebUSB，请使用桌面版或 Chrome / Edge 浏览器。";
    }
    if (/transferOut|transferIn|disconnected|NetworkError/i.test(raw)) {
      return "USB 通信中断，请检查数据线连接后重试。";
    }
    return raw;
  }

  cfgLabel(raw: string): string {
    if (this.lang !== "zh") return raw;
    const map: Record<string, string> = {
      Bandwidth: "接收带宽",
      "Click filter": "噪点脉冲抑制",
      "Temporal filter": "时域降噪",
      Background: "自定义背景",
      "Button sounds": "按键音效",
      Volume: "音量",
      "Overlay typeface": "飞控 OSD 字体",
      "Overlay symbols": "飞控 OSD 图标",
      "Goggles OSD typeface": "眼镜状态字体",
      Mode: "模式",
      "Status icons": "底部状态图标",
      "Joystick left opens Tinkerglass": "主页左推摇杆打开控制台",
      "5 GHz hotspot": "5 GHz 热点",
      "5 GHz channel": "5 GHz 信道",
      "2.4 GHz channel": "2.4 GHz 信道",
      "Join band": "接入频段",
    };
    return map[raw] ?? raw;
  }

  cfgOption(raw: string): string {
    if (this.lang !== "zh") return raw;
    const map: Record<string, string> = {
      auto: "自动（按飞控画布匹配）",
      dji: "大疆原厂",
      inav: "INAV 高清",
      betaflight: "Betaflight 默认",
      clarity: "Clarity 清晰体",
      default: "标准体",
      bold: "加粗体",
      digital: "数码管体",
      large: "大号体",
      vision: "Vision 视觉体",
      atkinson: "Atkinson 易读体",
      uploaded: "已上传自定义字体",
      Original: "大疆原厂音效",
      "Soft click": "轻柔滴答",
      Chime: "清脆风铃",
      Bubble: "水滴气泡",
      Wood: "木鱼敲击",
      Tick: "极简轻点",
      Off: "关闭按键音",
      Aurora: "极光",
      Stars: "星空",
      Contours: "等高线",
      "My picture": "我的图片",
      "DJI picture": "大疆原厂图",
      "Best one": "单天线（信号最强）",
      "Two combined": "双天线合成",
      "All four": "四天线合成",
      all: "全部显示",
      active: "仅显示运行中",
      off: "关闭",
    };
    return map[raw] ?? raw;
  }

  cfgHelp(raw: string): string {
    if (this.lang !== "zh") return raw;
    const map: Record<string, string> = {
      "20 MHz keeps more colour and less grain on a weak link, but a gain change can freeze the picture for about half a second. The picture starts again within a second.":
        "20 MHz 在弱信号下色彩更好、噪点更少，但增益切换时画面可能短暂定格约 0.5 秒后自动恢复。",
      "Replaces single-sample clicks of a weak signal (white and black dots). Applies at once.":
        "过滤弱信号产生的黑白雪花脉冲点，开启后立即生效。",
      "Mixes still parts of the picture with the frame before: less grain. Applies at once.":
        "对画面静止区域进行帧间平滑降噪，减少颗粒感，立即生效。",
      "Applies at once. Off silences the clicks only; warnings always sound.":
        "修改后立即生效。「关闭按键音」仅静音操作提示音，低电量等告警音不受影响。",
      "Loudness of the button sounds (100 % = as designed; Original at 100 % is exactly stock). Warnings keep the stock volume.":
        "按键音效响度（100% 为默认设计音量，原厂音效 100% 即大疆出厂音量），告警音保持原厂音量。",
      "auto = the canvas's own set (Betaflight's art on the BF canvas, INAV's on the INAV canvas).":
        "自动 = 按飞控自动匹配对应字体（Betaflight 用 BF 字体，INAV 用 INAV 字体）。",
      "auto = the canvas's own symbols; dji = DJI's own art with your typeface (nothing of it is stored).":
        "自动 = 使用对应飞控图标；大疆原厂 = 保留大疆原厂图标，仅替换文字字体。",
      "The goggles' own readouts (voltage, battery, timer, bitrate). dji = DJI's own typeface, nothing served. A change reloads the goggles' UI (about a second).":
        "眼镜自带的电压、电量、计时、码率等状态字体。选「大疆原厂」则恢复原厂字体。修改后眼镜界面会自动重载约 1 秒。",
    };
    return map[raw] ?? raw;
  }

  select(next: Lang, confirm = true) {
    this.lang = next;
    try {
      localStorage.setItem(KEY_LANG, next);
      if (confirm) localStorage.setItem(KEY_CHOSEN, "1");
    } catch {
      /* ignore private mode */
    }
    if (confirm) this.pickerOpen = false;
  }

  openPicker() {
    this.pickerOpen = true;
  }

  toggle() {
    this.select(this.lang === "zh" ? "en" : "zh", true);
  }
}

export const i18n = new I18nStore();
