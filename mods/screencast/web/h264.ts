// H.264 and HEVC Annex-B access units of the video sources (bridge/bridge.h, pixfmt H264 and HEVC): what the PC
// needs from them to start a decoder. Pure functions; the WebCodecs player is player.ts.

export interface Nal { type: number; /** payload start, after the start code */ start: number; end: number }

/** The NAL units of an Annex-B buffer (3- or 4-byte start codes). */
export function splitAnnexB(data: Uint8Array, hevc = false): Nal[] {
  const out: Nal[] = [];
  let prev = -1;
  for (let i = 0; i + 2 < data.length; ) {
    if (data[i + 2] > 1) { i += 3; continue; }
    if (data[i] === 0 && data[i + 1] === 0 && data[i + 2] === 1) {
      if (prev >= 0) out[out.length - 1].end = i;
      prev = i + 3;
      if (prev < data.length) out.push({ type: hevc ? data[prev] >> 1 & 63 : data[prev] & 31, start: prev, end: data.length });
      i += 3;
    } else i++;
  }
  // a 4-byte start code leaves a zero byte at the end of the NAL before it
  for (const n of out) while (n.end > n.start + 1 && data[n.end - 1] === 0 && n.end < data.length) n.end--;
  return out;
}

export interface AccessUnit {
  /** holds an IDR slice: a decoder can start here if it has the SPS and PPS */
  key: boolean;
  sps?: Uint8Array;
  pps?: Uint8Array;
  /** the WebCodecs codec string of the SPS, "avc1.PPCCLL" or "hvc1.…" */
  codec?: string;
  /** HEVC: the hvcC record the decoder is configured with (key frames that carry VPS, SPS and PPS) */
  description?: Uint8Array;
  /** HEVC: the picture NAL units, length-prefixed, which is what an hvcC-configured decoder takes */
  sample?: Uint8Array;
}

export function codecOf(sps: Uint8Array): string {
  // sps[0] is the NAL header; profile_idc, constraint flags, level_idc follow
  const h = (b: number) => b.toString(16).padStart(2, "0");
  return `avc1.${h(sps[1])}${h(sps[2])}${h(sps[3])}`;
}

export function accessUnit(data: Uint8Array, hevc = false): AccessUnit {
  if (hevc) return hevcUnit(data);
  const au: AccessUnit = { key: false };
  for (const n of splitAnnexB(data)) {
    if (n.type === 5) au.key = true;
    else if (n.type === 7 && n.end - n.start >= 4 && !au.sps) {
      au.sps = data.subarray(n.start, n.end);
      au.codec = codecOf(au.sps);
    } else if (n.type === 8 && !au.pps) au.pps = data.subarray(n.start, n.end);
  }
  return au;
}

interface HevcProfile { head: number; raw: number; compat: number; constraints: number[]; level: number }

function hevcProfile(sps: Uint8Array): HevcProfile {
  const b: number[] = [];
  for (let i = 2, z = 0; i < sps.length && b.length < 15; i++) {
    if (z >= 2 && sps[i] === 3) { z = 0; continue; }
    b.push(sps[i]);
    z = sps[i] === 0 ? z + 1 : 0;
  }
  let compat = 0;
  for (let i = 0; i < 32; i++) if ((b[2 + (i >> 3)] >> (7 - (i & 7))) & 1) compat |= 1 << i;
  const raw = ((b[2] << 24) | (b[3] << 16) | (b[4] << 8) | b[5]) >>> 0;
  return { head: b[1], raw, compat: compat >>> 0, constraints: b.slice(6, 12), level: b[12] };
}

/** The WebCodecs / MSE codec string of an HEVC SPS, "hvc1.1.6.L150.b0". */
export function hevcCodecOf(sps: Uint8Array): string {
  const p = hevcProfile(sps);
  const c = p.constraints.slice();
  while (c.length > 1 && c[c.length - 1] === 0) c.pop();
  const hex = c.some((x) => x) ? c.map((x) => x.toString(16)).join(".") : "b0";
  return `hvc1.${["", "A", "B", "C"][p.head >> 6]}${p.head & 31}.${p.compat.toString(16)}.${p.head >> 5 & 1 ? "H" : "L"}${p.level}.${hex}`;
}

/** The HEVCDecoderConfigurationRecord of 8-bit 4:2:0 video with 4-byte NAL lengths. */
export function hvcC(vps: Uint8Array, sps: Uint8Array, pps: Uint8Array): Uint8Array {
  const p = hevcProfile(sps);
  const out: number[] = [1, p.head, p.raw >>> 24, p.raw >>> 16 & 255, p.raw >>> 8 & 255, p.raw & 255, ...p.constraints, p.level,
    0xf0, 0, 0xfc, 0xfd, 0xf8, 0xf8, 0, 0, 0x0f, 3];
  for (const [type, n] of [[32, vps], [33, sps], [34, pps]] as const) out.push(0x80 | type, 0, 1, n.length >> 8, n.length & 255, ...n);
  return Uint8Array.from(out);
}

function hevcUnit(data: Uint8Array): AccessUnit {
  const au: AccessUnit = { key: false };
  let vps: Uint8Array | undefined;
  const picture: Uint8Array[] = [];
  for (const n of splitAnnexB(data, true)) {
    const nal = data.subarray(n.start, n.end);
    if (n.type === 32) vps = nal;
    else if (n.type === 33 && !au.sps) au.sps = nal;
    else if (n.type === 34 && !au.pps) au.pps = nal;
    else if (n.type < 10 || (n.type >= 16 && n.type <= 21)) {
      if (n.type >= 16) au.key = true;
      picture.push(Uint8Array.of(nal.length >>> 24, nal.length >>> 16 & 255, nal.length >>> 8 & 255, nal.length & 255), nal);
    }
  }
  if (vps && au.sps && au.pps) { au.codec = hevcCodecOf(au.sps); au.description = hvcC(vps, au.sps, au.pps); }
  let total = 0;
  for (const p of picture) total += p.length;
  const sample = new Uint8Array(total);
  let o = 0;
  for (const p of picture) { sample.set(p, o); o += p.length; }
  au.sample = sample;
  return au;
}
