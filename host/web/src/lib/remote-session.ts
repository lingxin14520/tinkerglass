// One temporary ADB connection per burst of screen operations. Holding it
// between live frames avoids closing and reopening the USB control link per frame.
type Job<D> = (dev: D) => Promise<void>;

export class RemoteSession<D> {
  private pending: Job<D>[] = [];
  private running = false;
  private stream: Job<D> | null = null;
  private wake?: () => void;
  private closed = false;

  constructor(
    private acquire: (work: Job<D>) => Promise<void>,
    private interval: () => number,
    private failed: (err: unknown) => void,
    private busy: (value: boolean) => void,
  ) {}

  run(work: Job<D>) {
    if (this.closed) return;
    this.pending.push(work);
    this.kick();
  }

  play(frame: Job<D>) {
    if (this.closed) return;
    this.stream = frame;
    this.kick();
  }

  pause() {
    this.stream = null;
    this.wake?.();
  }

  cancel() {
    this.pending.length = 0;
    this.pause();
  }

  close() {
    this.closed = true;
    this.cancel();
  }

  private kick() {
    this.wake?.();
    if (!this.running) void this.drain();
  }

  private async drain() {
    this.running = true;
    this.busy(true);
    try {
      await this.acquire(async dev => {
        while (!this.closed) {
          const job = this.pending.shift() ?? this.stream;
          if (!job) break;
          await job(dev);
          if (this.stream && this.pending.length === 0) {
            await new Promise<void>(resolve => {
              const timer = setTimeout(resolve, this.interval());
              this.wake = () => { clearTimeout(timer); resolve(); };
            });
            this.wake = undefined;
          }
        }
      });
    } catch (err) {
      this.cancel();
      if (!this.closed) this.failed(err);
    } finally {
      this.running = false;
      this.busy(false);
      // A new click can arrive while the previous connection is being released.
      if (!this.closed && (this.pending.length || this.stream)) this.kick();
    }
  }
}
