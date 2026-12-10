// Reactive i18n store for tinkerglass (defaults to Simplified Chinese "zh").
// Shows the iOS language picker modal on first launch until the user confirms a language.

export type Lang = "zh" | "en";

const KEY_LANG = "tg.lang";
const KEY_CHOSEN = "tg.lang.chosen";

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
  modSummary(id: string, fallback: string): string {
    if (this.lang !== "zh") return fallback;
    const map: Record<string, string> = {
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
