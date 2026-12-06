import http from "node:http";
import fs from "node:fs";
import { spawn } from "node:child_process";

const W = 1920, H = 1080, STRIP_H = 64, CELL = 32, BITS = 56;

export function stampStrip(buf, us) {
  let v = BigInt(us);
  for (let b = 0; b < BITS; b++) {
    const on = (v >> BigInt(BITS - 1 - b)) & 1n;
    const y = on ? 235 : 16;
    for (let r = 0; r < STRIP_H; r++) buf.fill(y, r * W + b * CELL, r * W + (b + 1) * CELL);
  }
}

export function startServer(opts) {
  const o = { port: 47802, page: null, fps: 50, bitrate: "20M", gopCache: false, log: null, ...opts };
  const page = o.page ? fs.readFileSync(o.page) : null;
  const logStream = o.log ? fs.createWriteStream(o.log) : null;
  const clients = new Set();
  const gop = [];
  const ySize = W * H, frameSize = ySize * 3 / 2;
  const ring = [];
  let seed = 12345;
  const rnd = () => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return seed >>> 0; };
  const tex = Buffer.alloc(ySize);
  for (let i = 0; i < ySize; i++) tex[i] = 90 + (rnd() & 31) + ((i % W) >> 4 & 1) * 20;
  for (let i = 0; i < 4; i++) {
    const f = Buffer.alloc(frameSize, 128);
    tex.copy(f, 0, 0, ySize);
    ring.push(f);
  }

  const gen = [];
  let frameNo = 0, auNo = 0, pending = Buffer.alloc(0), t0 = null;
  const args = ["-hide_banner", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", `${W}x${H}`, "-r", String(o.fps), "-i", "-",
    "-c:v", "libx264", "-profile:v", "high", "-level", "5.2", "-preset", "veryfast", "-tune", "zerolatency", "-bf", "0", "-g", "30", "-keyint_min", "30",
    "-sc_threshold", "0", "-b:v", o.bitrate, "-minrate", o.bitrate, "-maxrate", o.bitrate, "-bufsize", String(Math.round(parseFloat(o.bitrate) * 1e6 / o.fps * 4)),
    "-x264-params", "repeat-headers=1:aud=1:nal-hrd=cbr:slices=4:force-cfr=1", "-pix_fmt", "yuv420p", "-f", "h264", "-"];
  const ff = spawn("ffmpeg", args, { stdio: ["pipe", "pipe", "inherit"] });
  ff.stdin.on("error", () => {});

  function nowUs() { return Math.round((performance.timeOrigin + performance.now()) * 1000); }

  function record(au, key, pts) {
    const r = Buffer.allocUnsafe(9 + au.length);
    r.writeUInt32BE(au.length, 0);
    r[4] = key ? 1 : 0;
    r.writeUInt32BE(pts >>> 0, 5);
    au.copy(r, 9);
    return r;
  }

  function onAu(au) {
    const g = gen[auNo] ?? { us: nowUs(), n: auNo };
    const idx = auNo++;
    let start = 0;
    if (au[4] === 0x09) start = 4 + 2;
    const body = au.subarray(start);
    let key = false;
    for (let i = 0; i + 4 < body.length && i < 4000; i++) if (body[i] === 0 && body[i + 1] === 0 && body[i + 2] === 1 && ((body[i + 3] & 31) === 5 || (body[i + 3] & 31) === 1)) { key = (body[i + 3] & 31) === 5; break; }
    const pts = Math.round(idx * 1000 / o.fps);
    const rec = record(body, key, pts);
    if (key) gop.length = 0;
    gop.push(rec);
    if (gop.length > 31) gop.shift();
    const sendUs = nowUs();
    let sent = 0;
    for (const c of clients) {
      if (c.writableLength > 4 << 20) { c.skipToKey = true; }
      if (c.skipToKey && !key) continue;
      if (c.skipToKey && key) c.skipToKey = false;
      if (c.needKey && !key) continue;
      c.needKey = false;
      c.write(rec);
      sent++;
    }
    if (logStream) logStream.write(JSON.stringify({ n: idx, gen_us: g.us, send_us: sendUs, bytes: rec.length, key: key ? 1 : 0, clients: sent }) + "\n");
  }

  const AUD = Buffer.from([0, 0, 0, 1, 9]);
  ff.stdout.on("data", (d) => {
    pending = pending.length ? Buffer.concat([pending, d]) : d;
    let from = 0;
    for (;;) {
      let next = -1;
      for (let i = from + 5; i + 4 < pending.length; i++) {
        if (pending[i] === 0 && pending[i + 1] === 0 && pending[i + 2] === 0 && pending[i + 3] === 1 && (pending[i + 4] & 31) === 9) { next = i; break; }
      }
      if (next < 0) break;
      onAu(pending.subarray(from, next));
      from = next;
    }
    pending = pending.subarray(from);
  });

  const period = 1000 / o.fps;
  let tick = null, stopped = false;
  function pump() {
    if (stopped) return;
    t0 ??= performance.now();
    const due = Math.floor((performance.now() - t0) / period) + 1;
    while (frameNo < due && !stopped) {
      const buf = ring[frameNo % ring.length];
      const us = nowUs();
      const x = (frameNo * 24) % (W - 128);
      for (let r = STRIP_H; r < H; r++) buf.fill(235 - (r & 31), r * W + x, r * W + x + 128);
      if (frameNo >= ring.length) {
        const px = ((frameNo - ring.length) * 24) % (W - 128);
        for (let r = STRIP_H; r < H; r++) tex.copy(buf, r * W + px, r * W + px, r * W + px + 128);
      }
      stampStrip(buf, us);
      gen[frameNo] = { us, n: frameNo };
      if (frameNo > 4000) delete gen[frameNo - 4000];
      frameNo++;
      if (!ff.stdin.write(buf)) { ff.stdin.once("drain", pump); return; }
    }
    tick = setTimeout(pump, 2);
  }
  pump();

  const server = http.createServer((req, res) => {
    const p = req.url.split("?")[0];
    if (page && (p === "/" || p === "/index.html")) {
      res.writeHead(200, { "Content-Type": "text/html", "Cache-Control": "no-store", Connection: "close" });
      res.end(page);
    } else if (p === "/stream") {
      res.writeHead(200, { "Content-Type": "application/octet-stream", "Cache-Control": "no-store", Connection: "close" });
      res.socket.setNoDelay(true);
      const c = res;
      c.needKey = true;
      c.skipToKey = false;
      if (o.gopCache) {
        for (const r of gop) c.write(r);
        if (gop.length) c.needKey = false;
      }
      clients.add(c);
      const done = () => clients.delete(c);
      res.on("close", done);
      res.on("error", done);
    } else {
      res.writeHead(404, { Connection: "close" });
      res.end("not found");
    }
  });
  server.listen(o.port, "0.0.0.0");

  return {
    server,
    stop() {
      stopped = true;
      clearTimeout(tick);
      for (const c of clients) c.destroy();
      server.close();
      ff.kill("SIGKILL");
      logStream?.end();
    },
  };
}

if (import.meta.url === `file://${process.argv[1]}`) {
  const a = process.argv.slice(2);
  const opts = {};
  for (let i = 0; i < a.length; i++) {
    if (a[i] === "--port") opts.port = +a[++i];
    else if (a[i] === "--page") opts.page = a[++i];
    else if (a[i] === "--fps") opts.fps = +a[++i];
    else if (a[i] === "--bitrate") opts.bitrate = a[++i];
    else if (a[i] === "--log") opts.log = a[++i];
    else if (a[i] === "--gop-cache") opts.gopCache = true;
    else { console.error("usage: fake-goggles.mjs [--port N] [--page FILE] [--fps N] [--bitrate 20M] [--log FILE] [--gop-cache]"); process.exit(2); }
  }
  const s = startServer(opts);
  for (const sig of ["SIGINT", "SIGTERM"]) process.on(sig, () => { s.stop(); process.exit(0); });
  console.error(`fake goggles on :${opts.port ?? 47802}`);
}
