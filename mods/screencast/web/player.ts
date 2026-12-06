// Decodes the video sources' H.264 or HEVC access units with WebCodecs and draws them on a canvas.
import type { AccessUnit } from "./h264.ts";

/** Can this browser decode H.264 at all (WebCodecs)? */
export const canDecodeH264 = () => typeof VideoDecoder !== "undefined" && typeof EncodedVideoChunk !== "undefined";

export const H264_UNSUPPORTED =
  "This browser has no WebCodecs video decoder, so it cannot show the H.264 liveview. Use another browser (Chrome, Edge), or tg screencast --source=liveview.";

const MAX_QUEUE = 6;        // decoded-but-unshown frames allowed before the player skips ahead to the next key frame

export interface PlayerEvents {
  /** a frame was drawn; its timestamp is the bridge's stamp (µs) */
  shown?: (ptsUs: number) => void;
  /** a frame was not decoded: no key frame yet, the decoder fell behind or is being set up */
  skipped?: () => void;
}

export class H264Player {
  private decoder: VideoDecoder | null = null;
  private codec = "";
  private description: Uint8Array | undefined;
  private waitKey = true;
  private pending = false;
  private config: VideoDecoderConfig | null = null;
  private closed = false;

  constructor(private canvas: HTMLCanvasElement, private fail: (why: string) => void, private events: PlayerEvents = {}) {}

  /** frames waiting in the decoder */
  get queue() { return this.decoder?.decodeQueueSize ?? 0; }

  private draw(frame: VideoFrame) {
    const c = this.canvas;
    if (c.width !== frame.displayWidth || c.height !== frame.displayHeight) { c.width = frame.displayWidth; c.height = frame.displayHeight; }
    c.getContext("2d")?.drawImage(frame, 0, 0);
    frame.close();
    this.events.shown?.(frame.timestamp);
  }

  private async configure(codec: string, description?: Uint8Array) {
    const config: VideoDecoderConfig = { codec, optimizeForLatency: true };
    if (description) config.description = description;
    if (!(await VideoDecoder.isConfigSupported(config)).supported) {
      this.fail(`This browser cannot decode ${codec}. Use another browser, or tg screencast.`);
      return;
    }
    if (this.closed) return;
    this.closeDecoder();
    const d = new VideoDecoder({
      output: (f) => this.draw(f),
      error: (e) => {
        if (this.decoder !== d) return;
        this.decoder = null;      // the browser has closed it
        this.codec = "";
        this.description = undefined;
        this.waitKey = true;
        this.fail(`the video decoder stopped: ${e.message}`);
      },
    });
    d.configure(config);
    this.decoder = d;
    this.config = config;
    this.codec = codec;
    this.description = description;
  }

  private closeDecoder() {
    if (this.decoder && this.decoder.state !== "closed") this.decoder.close();
    this.decoder = null;
  }

  /** One access unit, in order. Until a key frame with its SPS arrives nothing is decoded. */
  async push(data: Uint8Array, ptsUs: number, au: AccessUnit) {
    if (this.pending) { this.events.skipped?.(); return; }      // the decoder is being (re)configured: the next key frame starts it
    if (au.codec && (au.codec !== this.codec || !sameBytes(au.description, this.description))) {
      this.pending = true;
      try { await this.configure(au.codec, au.description); } finally { this.pending = false; }
      // frames that came during the setup were dropped: this key frame is no longer the next one,
      // so start over at the next
      this.waitKey = true;
      this.events.skipped?.();
      return;
    }
    const d = this.decoder;
    if (this.closed || !d || d.state !== "configured") { this.events.skipped?.(); return; }
    if (d.decodeQueueSize > MAX_QUEUE && this.config) {
      d.reset();                        // falling behind: drop the backlog, restart at a key frame
      d.configure(this.config);
      this.waitKey = true;
    }
    if (this.waitKey) {
      if (!au.key) { this.events.skipped?.(); return; }
      this.waitKey = false;
    }
    d.decode(new EncodedVideoChunk({ type: au.key ? "key" : "delta", timestamp: ptsUs, data: au.sample ?? data }));
  }

  close() {
    this.closed = true;
    this.closeDecoder();
  }
}

function sameBytes(a?: Uint8Array, b?: Uint8Array) {
  if (!a || !b) return a === b;
  return a.length === b.length && a.every((x, i) => x === b[i]);
}
