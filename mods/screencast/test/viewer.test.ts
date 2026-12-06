import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { after, test } from "node:test";
import vm from "node:vm";
import { embed, sources } from "../tools/embed_viewer.ts";

const html = readFileSync(sources.html, "utf8");
const TMP = mkdtempSync(join(tmpdir(), "screencast-viewer-"));
after(() => rmSync(TMP, { recursive: true, force: true }));

// the page's own functions, without a browser around them
const script = html.match(/<script type="module">([\s\S]*)<\/script>/)![1];
const page: any = vm.createContext({ TextEncoder });
vm.runInContext(script, page);

const have = (cmd: string) => spawnSync(cmd, ["-version"], { stdio: "ignore" }).status === 0;
const HAVE_FFMPEG = have("ffmpeg") && have("ffprobe");

const START = Buffer.from([0, 0, 0, 1]);

/** Access units of an Annex-B stream, split at its access unit delimiters. */
function units(stream: Buffer): Buffer[] {
  const at: number[] = [];
  for (let i = 0; i + 4 < stream.length; i++) {
    if (stream[i] === 0 && stream[i + 1] === 0 && stream[i + 2] === 1 && (stream[i + 3] & 31) === 9) at.push(i > 0 && stream[i - 1] === 0 ? i - 1 : i);
  }
  return at.map((s, k) => stream.subarray(s, at[k + 1] ?? stream.length));
}

/** The records the bridge sends: u32 length, u8 key, u32 pts_ms, the unit. */
function record(au: Buffer, key: number, ptsMs: number): Buffer {
  const head = Buffer.alloc(9);
  head.writeUInt32BE(au.length, 0);
  head[4] = key;
  head.writeUInt32BE(ptsMs >>> 0, 5);
  return Buffer.concat([head, au]);
}

test("viewer.c and trust.c are the pages as tools/embed_viewer.ts builds them", () => {
  assert.equal(readFileSync(sources.c, "utf8"), embed(html), "run: node mods/screencast/tools/embed_viewer.ts");
  assert.equal(readFileSync(sources.trust.c, "utf8"), embed(readFileSync(sources.trust.html, "utf8"), "trust"), "run: node mods/screencast/tools/embed_viewer.ts");
});

test("records are cut out of a stream that arrives in arbitrary pieces", () => {
  const a = Buffer.from("first"), b = Buffer.from("second unit");
  const stream = Buffer.concat([record(a, 1, 10), record(b, 0, 0xffffffff)]);
  const got: [number, string][] = [];
  let pending = new Uint8Array(0);
  for (let i = 0; i < stream.length; i += 7) {
    const piece = new Uint8Array(stream.subarray(i, i + 7));
    const all = new Uint8Array(pending.length + piece.length);
    all.set(pending);
    all.set(piece, pending.length);
    pending = page.records(all, (pts: number, au: Uint8Array) => got.push([pts, Buffer.from(au).toString()]));
  }
  assert.deepEqual(got, [[10, "first"], [0xffffffff, "second unit"]]);
  assert.equal(pending.length, 0);
  const huge = Buffer.alloc(9);
  huge.writeUInt32BE(0x7fffffff, 0);
  assert.throws(() => page.records(new Uint8Array(huge), () => {}), /bad record/);
});

test("an access unit becomes parameter sets and a length-prefixed sample", () => {
  const au = Buffer.concat([START, Buffer.from([0x09, 0xf0]), START, Buffer.from([0x67, 1, 2, 3, 4]), Buffer.from([0, 0, 1, 0x68, 5, 6]),
    START, Buffer.from([0x06, 9]), START, Buffer.from([0x65, 7, 8, 9])]);
  const u = page.parseUnit(new Uint8Array(au));
  assert.deepEqual([...u.sps], [0x67, 1, 2, 3, 4]);
  assert.deepEqual([...u.pps], [0x68, 5, 6]);
  assert.equal(u.key, true);
  assert.deepEqual([...u.sample], [0, 0, 0, 4, 0x65, 7, 8, 9]);
  const p = page.parseUnit(new Uint8Array(Buffer.concat([START, Buffer.from([0x41, 1, 2])])));
  assert.deepEqual([p.key, p.sps, p.pps, [...p.sample]], [false, null, null, [0, 0, 0, 3, 0x41, 1, 2]]);
});

test("samples fill the time since the one before, across the 32-bit wrap of the stamp", () => {
  const next = page.clock();
  const t = [0xfffffff0, 0xfffffff0 + 33, 0xfffffff0 + 66].map((p) => {
    const s = next(p >>> 0);
    s.advance();
    return [s.decodeTime, s.duration];
  });
  assert.deepEqual(t, [[0, 1800], [1800, 33 * 90], [1800 + 33 * 90, 33 * 90]]);
});

test("a playhead behind the live edge speeds up smoothly, then seeks", () => {
  assert.deepEqual({ ...page.catchUp(0.03) }, { rate: 1, seek: false });
  assert.deepEqual({ ...page.catchUp(0.1) }, { rate: 1.18, seek: false });
  assert.equal(page.catchUp(0.19).rate <= 1.25, true);
  assert.deepEqual({ ...page.catchUp(0.21) }, { rate: 1, seek: true });
});

test("the remuxed stream is what ffmpeg decodes: every frame, with the stream's codec and size", { skip: !HAVE_FFMPEG && "needs ffmpeg and ffprobe" }, () => {
  const src = join(TMP, "src.h264");
  const made = spawnSync("ffmpeg", ["-loglevel", "error", "-y", "-f", "lavfi", "-i", "testsrc=size=320x240:rate=30", "-t", "2",
    "-pix_fmt", "yuv420p", "-c:v", "libx264", "-profile:v", "high", "-g", "30", "-bf", "0", "-x264-params", "aud=1:repeat-headers=1",
    "-f", "h264", src]);
  assert.equal(made.status, 0, String(made.stderr));
  const aus = units(readFileSync(src));
  assert.equal(aus.length, 60);

  const chunks: Uint8Array[] = [];
  const next = page.clock();
  let seq = 0, inited = false;
  aus.forEach((au, i) => {
    const u = page.parseUnit(new Uint8Array(au));
    assert.equal(u.key, i % 30 === 0);
    if (u.key && !inited) {
      chunks.push(page.initSegment(u.sps, u.pps, 320, 240));
      assert.equal(page.codecOf(u.sps), "avc1.64000d");
      inited = true;
    }
    const t = next(i * 33);
    t.advance();
    chunks.push(page.fragment(++seq, t.decodeTime, t.duration, u.key, u.sample));
  });
  const mp4 = join(TMP, "out.mp4");
  writeFileSync(mp4, Buffer.concat(chunks.map((c) => Buffer.from(c))));

  const probe = spawnSync("ffprobe", ["-loglevel", "error", "-count_frames", "-select_streams", "v:0", "-show_entries",
    "stream=codec_name,profile,width,height,nb_read_frames", "-of", "default=nw=1", mp4]).stdout.toString();
  assert.match(probe, /codec_name=h264/);
  assert.match(probe, /profile=High/);
  assert.match(probe, /width=320/);
  assert.match(probe, /nb_read_frames=60/);
  const decode = spawnSync("ffmpeg", ["-loglevel", "error", "-i", mp4, "-f", "null", "-"]);
  assert.equal(decode.status, 0);
  assert.equal(decode.stderr.toString(), "");
});

test("the remuxed HEVC stream is what ffmpeg decodes: hvc1 with the stream's own profile, level and size", { skip: !HAVE_FFMPEG && "needs ffmpeg and ffprobe" }, () => {
  const src = join(TMP, "src.h265");
  const made = spawnSync("ffmpeg", ["-loglevel", "error", "-y", "-f", "lavfi", "-i", "testsrc=size=320x240:rate=30", "-t", "2",
    "-pix_fmt", "yuv420p", "-c:v", "libx265", "-g", "30", "-bf", "0", "-x265-params", "aud=1:repeat-headers=1:log-level=none", "-f", "hevc", src]);
  if (made.status !== 0) return;
  const stream = readFileSync(src);
  const at: number[] = [];
  for (let i = 0; i + 4 < stream.length; i++) {
    if (stream[i] === 0 && stream[i + 1] === 0 && stream[i + 2] === 1 && (stream[i + 3] >> 1 & 63) === 35) at.push(i > 0 && stream[i - 1] === 0 ? i - 1 : i);
  }
  const aus = at.map((s, k) => stream.subarray(s, at[k + 1] ?? stream.length));
  assert.equal(aus.length, 60);
  const chunks: Uint8Array[] = [];
  const next = page.clock();
  let seq = 0, inited = false;
  aus.forEach((au, i) => {
    const u = page.parseUnit(new Uint8Array(au), true);
    assert.equal(u.key, i % 30 === 0);
    if (u.key && !inited) {
      assert.ok(u.vps && u.sps && u.pps);
      chunks.push(page.initSegment(u.sps, u.pps, 320, 240, u.vps));
      assert.match(page.codecOf(u.sps, true), /^hvc1\.1\.6\.L\d+\.[0-9a-f.]+$/);
      inited = true;
    }
    const t = next(i * 33);
    t.advance();
    chunks.push(page.fragment(++seq, t.decodeTime, t.duration, u.key, u.sample));
  });
  const mp4 = join(TMP, "out265.mp4");
  writeFileSync(mp4, Buffer.concat(chunks.map((c) => Buffer.from(c))));
  const probe = spawnSync("ffprobe", ["-loglevel", "error", "-count_frames", "-select_streams", "v:0", "-show_entries",
    "stream=codec_name,profile,width,height,nb_read_frames", "-of", "default=nw=1", mp4]).stdout.toString();
  assert.match(probe, /codec_name=hevc/);
  assert.match(probe, /profile=Main/);
  assert.match(probe, /width=320/);
  assert.match(probe, /nb_read_frames=60/);
  assert.equal(spawnSync("ffmpeg", ["-loglevel", "error", "-i", mp4, "-f", "null", "-"]).stderr.toString(), "");
});

test("the HEVC flag of a record reaches the player, which feeds WebCodecs an hvcC description and length-prefixed samples", async () => {
  const hvc = Buffer.concat([START, Buffer.from([0x40, 1, 0xc, 1]), START, Buffer.from([0x42, 1, 1, 0x01, 0x60, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x96, 0xa0, 3]),
    START, Buffer.from([0x44, 1, 0xc0, 0x73]), START, Buffer.from([0x28, 1, 7, 8])]);
  const u = page.parseUnit(new Uint8Array(hvc), true);
  assert.deepEqual([u.key, [...u.sample]], [true, [0, 0, 0, 4, 0x28, 1, 7, 8]]);
  assert.equal(page.codecOf(u.sps, true), "hvc1.1.6.L150.b0");
  const c = page.hvcC(u.vps, u.sps, u.pps);
  assert.deepEqual([c[0], c[1], c[12]], [1, 0x01, 0x96]);
  const t = boot({ decoder: true, protocol: "https:" });
  await settle();
  t.feed(new Uint8Array(record(hvc, 3, 5)));
  await settle();
  assert.equal(t.decoders.length, 1);
  assert.equal(t.decoders[0].config.codec, "hvc1.1.6.L150.b0");
  assert.ok(t.decoders[0].config.description.length > 20);
});

function fakeEl(id: string) {
  const cls = new Set<string>();
  const el: any = {
    id, hidden: id === "h" || id === "c", disabled: false, title: "", className: "", textContent: "", href: "", width: 300, height: 150,
    style: {}, dataset: {}, children: [] as any[],
    classList: { add: (c: string) => cls.add(c), remove: (c: string) => cls.delete(c), contains: (c: string) => cls.has(c), toggle() {} },
    addEventListener() {}, setAttribute() {}, appendChild(c: any) { el.children.push(c); }, append(...c: any[]) { el.children.push(...c); }, replaceChildren() { el.children = []; },
    focus() {}, click() {}, contains: () => false, closest: () => null, removeAttribute() {},
    getContext: () => ({ drawImage() {}, clearRect() {}, beginPath() {}, moveTo() {}, lineTo() {}, stroke() {} }),
  };
  return el;
}

function boot(env: { decoder: boolean; protocol: string; tls?: { https: number }; visible?: boolean; status?: any }) {
  const els: Record<string, any> = {};
  const el = (id: string) => (els[id] ??= fakeEl(id));
  const fetched: string[] = [];
  const pings: number[] = [];
  const decoders: any[] = [];
  const timers = new Map<number, { fn: () => void; ms: number }>();
  let timerId = 1;
  let feed: (b: Uint8Array) => void = () => {};
  let end: () => void = () => {};
  const reader = { read: () => new Promise((resolve) => { feed = (value) => resolve({ done: false, value }); end = () => resolve({ done: true }); }) };
  const status = env.status ?? { schema: 1, version: "t", source: "liveview", sources: ["liveview", "hevc"], codec: "h264", busy: false, clients: 0, wifi: null, https: 0 };
  const doc: any = { getElementById: el, addEventListener() {}, createElement: fakeEl, visibilityState: env.visible === false ? "hidden" : "visible" };
  const g: any = {
    TextEncoder, URL, console, AbortController, performance: { now: () => 1000 }, requestAnimationFrame: () => 0, Date,
    setInterval: (fn: () => void, ms: number) => { timers.set(timerId, { fn, ms }); return timerId++; },
    clearInterval: (id: number) => { timers.delete(id); },
    setTimeout: () => 0, clearTimeout() {},
    document: doc,
    navigator: {},
    location: { protocol: env.protocol, hostname: "192.168.68.70" },
    fetch: (u: string) => {
      if (u === "/ping") pings.push(1);
      else if (u !== "/status") fetched.push(u);
      return Promise.resolve(u === "/ping" ? { json: async () => ({ us: 1_000_000 }) } : u === "/status" ? { json: async () => status } : u === "/tls.json" ? { json: async () => env.tls } : { ok: true, body: { getReader: () => reader } });
    },
    MediaSource: class { static isTypeSupported = () => true; addEventListener() {} },
  };
  g.window = g;
  if (env.decoder) {
    g.VideoDecoder = class {
      init: any;
      config: any;
      state = "unconfigured";
      decodeQueueSize = 0;
      constructor(init: any) { this.init = init; decoders.push(this); }
      configure(config: any) { this.config = config; this.state = "configured"; }
      decode() {}
      close() { this.state = "closed"; }
    };
    g.EncodedVideoChunk = class {};
  }
  const ctx = vm.createContext(g);
  vm.runInContext(script, ctx);
  return { els, fetched, pings, decoders, timers, doc, page: g, feed: (b: Uint8Array) => feed(b), end: () => end() };
}

const settle = async () => { for (let i = 0; i < 300; i++) await Promise.resolve(); };
const KEY_UNIT = Buffer.concat([START, Buffer.from([0x67, 1, 2, 3, 4]), START, Buffer.from([0x68, 5, 6]), START, Buffer.from([0x65, 7, 8, 9])]);

test("the page uses WebCodecs wherever the browser has them, plain HTTP included, and offers HTTPS only where it has none", async () => {
  const codecs = boot({ decoder: true, protocol: "http:", tls: { https: 47803 } });
  await settle();
  codecs.feed(new Uint8Array(record(KEY_UNIT, 1, 5)));
  await settle();
  assert.equal(codecs.decoders.length, 1);
  assert.deepEqual([codecs.els.c.hidden, codecs.els.v.hidden], [false, true]);
  assert.deepEqual(codecs.fetched, ["/stream"]);

  const none = boot({ decoder: false, protocol: "http:", tls: { https: 47803 } });
  await settle();
  assert.deepEqual([...none.fetched].sort(), ["/stream", "/tls.json"]);
  assert.equal(none.els.h.hidden, false);
  assert.equal(none.els.hs.href, "https://192.168.68.70:47803/");
  assert.equal(none.decoders.length, 0);

  const off = boot({ decoder: false, protocol: "http:", tls: { https: 0 } });
  await settle();
  assert.equal(off.els.h.hidden, true);

  const secure = boot({ decoder: false, protocol: "https:" });
  await settle();
  assert.deepEqual(secure.fetched, ["/stream"]);
});

test("a WebCodecs decoder that fails before its first picture hands over to Media Source, one that fails later does not", async () => {
  const early = boot({ decoder: true, protocol: "https:" });
  await settle();
  early.feed(new Uint8Array(record(KEY_UNIT, 1, 5)));
  await settle();
  early.decoders[0].init.error(new Error("unsupported configuration"));
  assert.deepEqual([early.els.c.hidden, early.els.v.hidden], [true, false]);
  assert.match(early.els.s.textContent, /unsupported configuration/);

  const late = boot({ decoder: true, protocol: "https:" });
  await settle();
  late.feed(new Uint8Array(record(KEY_UNIT, 1, 5)));
  await settle();
  late.decoders[0].init.output({ displayWidth: 1920, displayHeight: 1080, close() {} });
  late.decoders[0].init.error(new Error("decode failed"));
  assert.deepEqual([late.els.c.hidden, late.els.v.hidden], [false, true]);
});

test("the page's latency estimate: stamp against /ping, the shortest round trip wins, the 32-bit millisecond stamp unwraps", async () => {
  const ctx = vm.createContext({
    TextEncoder, performance: { now: () => 1000 }, setInterval: () => 1, clearInterval() {},
    fetch: async () => ({ json: async () => ({ us: 1_000_000 }) }),
  });
  vm.runInContext(script, ctx);
  const lat = ctx.latency();
  lat.setActive(true);
  await settle();
  const wrap = 4294967296;
  lat.shown(1000, 1000);
  assert.equal(lat.samples.length, 1);
  assert.ok(Math.abs(lat.samples[0]) < 1e6);
  lat.shown((1000 + wrap) % wrap, 1000 + 40);
  assert.ok(Math.abs(lat.samples[1] - lat.samples[0] - 40) < 1e-6);
});

test("formatting: bitrate, latency, percentiles of known arrays, jitter", () => {
  assert.equal(page.formatBitrate(999_000), "999 kbit/s");
  assert.equal(page.formatBitrate(1_000_000), "1.0 Mbit/s");
  assert.equal(page.formatBitrate(8_120_000), "8.1 Mbit/s");
  assert.equal(page.formatBitrate(NaN), "-");
  assert.equal(page.formatLatency(74.4, 96.2, false), "p50 74  p95 96 ms");
  assert.equal(page.formatLatency(74, 96, true), "~p50 74  p95 96 ms");
  assert.equal(page.formatLatency(null, null, false), "-");
  assert.deepEqual([...page.percentiles([], [50, 95])], [null, null]);
  assert.deepEqual([...page.percentiles([7], [50, 95])], [7, 7]);
  const many = Array.from({ length: 600 }, (_, i) => 600 - i);
  assert.deepEqual([...page.percentiles(many, [50, 95])], [301, 571]);
  assert.equal(page.jitter([10]), 0);
  assert.equal(page.jitter([10, 12, 9, 9]), 5 / 3);
});

test("signal bars at their boundaries, and the weak warning has hysteresis", () => {
  const b = [-55, -56, -62, -63, -70, -71, -80, -81].map((d) => page.bars(d));
  assert.deepEqual(b, [4, 3, 3, 2, 2, 1, 1, 0]);
  assert.equal(page.bars(null), null);
  let level = "unknown";
  const seen: string[] = [];
  for (const d of [-60, -71, -69, -68, -67, -66, -81, -75, -66]) {
    level = page.signalLevel(level, d);
    seen.push(level);
  }
  assert.deepEqual(seen, ["ok", "weak", "weak", "weak", "weak", "ok", "very weak", "weak", "ok"]);
  assert.equal(page.signalLevel("ok", null), "unknown");
  assert.equal(page.qualityFromPing([10, 12, 11], 0).unstable, false);
  assert.equal(page.qualityFromPing([10, 90], 0).unstable, true);
  assert.equal(page.qualityFromPing([10, 11], 2).unstable, true);
  assert.equal(page.qualityFromPing([], 0).level, null);
});

test("the stream state machine uses the PC panel's words and retries a busy goggles slowly", () => {
  const n = page.nextState;
  assert.equal(n("connecting", "open"), "waiting");
  assert.equal(n("waiting", "unit"), "live");
  assert.equal(n("live", "quiet"), "stalled");
  assert.equal(n("waiting", "quiet"), "waiting");
  assert.equal(n("stalled", "unit"), "live");
  assert.equal(n("live", "end"), "ended");
  assert.equal(n("connecting", "busy"), "busy");
  assert.equal(n("busy", "end"), "busy");
  assert.equal(n("busy", "connect"), "connecting");
  assert.equal(n("live", "unsupported"), "unsupported");
  assert.equal(page.retryDelay("busy"), 3000);
  assert.equal(page.retryDelay("ended"), 1000);
});

test("full screen plan per environment", () => {
  const plan = (e: object) => ({ ...page.fullscreenPlan({ fullscreenEnabled: false, iphone: false, standalone: false, path: "mse", webkitSupportsFullscreen: false, ...e }) });
  assert.equal(plan({ fullscreenEnabled: true }).kind, "element");
  assert.equal(plan({ fullscreenEnabled: true, path: "codecs" }).kind, "element");
  assert.equal(plan({ iphone: true, path: "mse", webkitSupportsFullscreen: true }).kind, "native");
  assert.equal(plan({ iphone: true, path: "codecs" }).kind, "homescreen");
  assert.equal(plan({ iphone: true, path: "codecs" }).label, "Add to Home Screen");
  assert.deepEqual([plan({ iphone: true, path: "codecs", standalone: true }).kind, plan({ iphone: true, path: "codecs", standalone: true }).reason], ["none", "already"]);
  const none = plan({});
  assert.equal(none.kind, "disabled");
  assert.ok(none.reason.length > 5);
});

const stubs = (o: { wc?: string[]; ms?: string[]; hw?: Record<string, boolean | null> }) => ({
  wcOk: async (c: string) => (o.wc ?? []).includes(c),
  mseOk: (c: string) => (o.ms ?? []).includes(c),
  mcOk: async (c: string) => (o.hw && c in o.hw && o.hw[c] !== null ? { supported: true, smooth: true, powerEfficient: o.hw[c] } : null),
});
const H264 = "avc1.640028", HEVC = "hvc1.1.6.L93.B0";
const plan = async (o: Parameters<typeof stubs>[0], stored: any = null, configured: string | null = null) => {
  const p = await page.capabilityPlan(stubs(o), stored, configured);
  return JSON.parse(JSON.stringify({ options: p.options, choice: p.choice, query: p.query, notice: p.notice }));
};

test("capability table: what each client offers, the auto choice, and a stale stored choice is dropped", async () => {
  const iphone = await plan({ ms: [H264, HEVC], hw: { [H264]: true, [HEVC]: true } }, null, "hevc");
  assert.deepEqual(iphone.options.map((o: any) => [o.id, o.ok, o.note]), [
    ["liveview", true, "plays in hardware here"], ["hevc", true, "plays in hardware here"]]);
  assert.equal(iphone.query, null);

  const ipad = await plan({ ms: [H264], hw: { [H264]: true } }, null, "hevc");
  assert.deepEqual(ipad.options.map((o: any) => o.ok), [true, false]);
  assert.equal(ipad.options[1].note, "not supported here");
  assert.equal(ipad.query, "liveview");
  assert.equal(ipad.notice, "Switched to H.264: this device cannot play HEVC");

  const chrome = await plan({ wc: [H264, HEVC], ms: [H264, HEVC], hw: { [H264]: true, [HEVC]: true } }, null, "liveview");
  assert.deepEqual(chrome.options.map((o: any) => o.ok), [true, true]);
  assert.equal(chrome.query, null);

  const desktop = await plan({ wc: [H264], ms: [H264], hw: { [H264]: false } }, null, "liveview");
  assert.equal(desktop.options[0].note, "plays in software, may stutter");
  assert.equal(desktop.options[1].ok, false);

  const soft = await plan({ wc: [H264, HEVC], ms: [H264, HEVC], hw: { [H264]: true, [HEVC]: false } }, null, null);
  assert.equal(soft.options[1].note, "plays in software, may stutter");
  assert.equal(soft.query, null);
  const softHevcConfigured = await plan({ wc: [H264, HEVC], ms: [H264, HEVC], hw: { [H264]: true, [HEVC]: false } }, null, "hevc");
  assert.equal(softHevcConfigured.query, null);

  const firefox = await plan({ ms: [H264] }, { source: "hevc", path: null });
  assert.equal(firefox.choice, null);
  assert.match(firefox.notice, /not playable/);
  const kept = await plan({ ms: [H264, HEVC] }, { source: "hevc", path: null }, "liveview");
  assert.deepEqual([kept.choice, kept.query, kept.notice], ["hevc", "hevc", null]);
  const none = await plan({}, null, "hevc");
  assert.deepEqual([none.query, none.options.some((o: any) => o.ok)], [null, false]);
});

test("a source that cannot play falls back to the other codec", async () => {
  const p = await page.capabilityPlan(stubs({ ms: [H264, HEVC] }), null, null);
  assert.equal(page.fallbackSource(p.options, true), "liveview");
  assert.equal(page.fallbackSource(p.options, false), "hevc");
  const q = await page.capabilityPlan(stubs({ ms: [H264] }), null, null);
  assert.equal(page.fallbackSource(q.options, true), "liveview");
  assert.equal(page.fallbackSource(q.options, false), null);
  assert.deepEqual({ ...page.storedChoice('{"source":"hevc","path":"mse"}') }, { source: "hevc", path: "mse" });
  assert.equal(page.storedChoice('{"source":"nope"}'), null);
  assert.equal(page.storedChoice("{"), null);
  assert.equal(page.storedChoice(null), null);
});

test("parseStatus ignores unknown keys, refuses a newer schema with a note, treats a missing wifi as unknown", () => {
  const ok = page.parseStatus({ schema: 1, version: "v", source: "hevc", sources: ["liveview", "hevc"], codec: "hevc", kbit_s: 8000, busy: true, extra: 1, wifi: { rssi_dbm: -52, band: "5", channel: 36, mode: "ap", signal_error: null } });
  assert.deepEqual([ok.source, ok.kbitS, ok.wifi.rssi, ok.wifi.band], ["hevc", 8000, -52, "5"]);
  assert.equal(page.parseStatus({ schema: 1 }).wifi, null);
  assert.match(page.parseStatus({ schema: 2 }).note, /Update the bridge/);
  assert.equal(page.parseStatus(null), null);
  assert.equal(page.parseStatus({ codec: "hevc" }), null);
  const nulls = page.parseStatus({ schema: 1, fps: null, kbit_s: NaN, wifi: { rssi_dbm: null, signal_error: "no signal reading" } });
  assert.deepEqual([nulls.fps, nulls.kbitS, nulls.wifi.rssi, nulls.wifi.error], [null, null, null, "no signal reading"]);
});

test("the page keeps its own tables bounded: the timestamp map never passes its limit", () => {
  const m = new Map();
  for (let i = 0; i < 1000; i++) page.boundedSet(m, i, i, 240);
  assert.equal(m.size, 240);
  assert.equal(m.has(999) && !m.has(0), true);
});

test("the page is self-contained: one inline module script, no import, no external URL", () => {
  assert.equal((html.match(/<script/g) ?? []).length, 1);
  assert.equal(/^\s*import\s|\bimport\(/m.test(script), false);
  assert.equal(/(src|href)="https?:/.test(html), false);
});

test("the /ping loop runs only while a stream is open and the page is visible, at most once a second, and stops when the stream ends", async () => {
  const hidden = boot({ decoder: false, protocol: "https:", visible: false });
  await settle();
  assert.equal(hidden.pings.length, 0);
  assert.deepEqual([...hidden.timers.values()].filter((t) => t.ms === 1000).length, 2);

  const t = boot({ decoder: false, protocol: "https:" });
  await settle();
  assert.equal(t.pings.length, 1);
  const pingTimers = () => [...t.timers.values()].filter((x) => x.ms === 1000);
  assert.ok(pingTimers().length >= 3);
  assert.ok([...t.timers.values()].every((x) => x.ms !== 250));
  const before = t.timers.size;
  t.end();
  await settle();
  assert.equal(t.timers.size, before - 2);
  const calls = t.pings.length;
  assert.equal(calls, 1);
});

test("a stream is asked for with ?source= only when the user chose one", async () => {
  const t = boot({ decoder: false, protocol: "https:" });
  await settle();
  assert.deepEqual(t.fetched, ["/stream"]);
});
