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
