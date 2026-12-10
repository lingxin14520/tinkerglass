// Sonner-style iOS toast store for tinkerglass (Svelte 5 runes).

export type ToastTone = "info" | "success" | "error";

export interface ToastItem {
  id: number;
  message: string;
  tone: ToastTone;
  leaving?: boolean;
}

class ToastStore {
  items = $state<ToastItem[]>([]);
  private nextId = 1;

  show(message: string, tone: ToastTone = "info", durationMs = 3200) {
    const id = this.nextId++;
    this.items = [...this.items.slice(-2), { id, message, tone }];
    setTimeout(() => {
      this.items = this.items.map((t) => (t.id === id ? { ...t, leaving: true } : t));
      setTimeout(() => {
        this.items = this.items.filter((t) => t.id !== id);
      }, 400);
    }, durationMs);
  }
}

export const toasts = new ToastStore();
