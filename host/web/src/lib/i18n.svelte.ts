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
