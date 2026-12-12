// Fixed-length device artwork. See device/lib/ui/appearance.h.
export const ICON = 104 * 104 * 4, PORTRAIT = 316 * 730 * 3;
export const FILE = "appearance.bin";
export const defaults = () => ({
  name: "Tinkerglass", subtitle: "G3 Control Center", reduced: false,
  icon: null as Uint8Array | null, portrait: null as Uint8Array | null,
});
export type Appearance = ReturnType<typeof defaults>;
export function validText(value: string, limit: number) {
  return value.length > 0 && value.length <= limit && !!value.trim() && /^[ -~]+$/.test(value);
}

export function encodeArt(a: Appearance) {
  if (!validText(a.name, 19) || !validText(a.subtitle, 35) ||
      (a.icon && a.icon.length !== ICON) || (a.portrait && a.portrait.length !== PORTRAIT))
    throw new Error("Invalid appearance");
  const data = new Uint8Array(64 + (a.icon ? ICON : 0) + (a.portrait ? PORTRAIT : 0));
  const enc = new TextEncoder();
  data.set(enc.encode("TGA1"));
  data[4] = (a.icon ? 1 : 0) | (a.portrait ? 2 : 0) | (a.reduced ? 4 : 0);
  data.set(enc.encode(a.name.trim()), 8);
  data.set(enc.encode(a.subtitle.trim()), 28);
  if (a.icon) data.set(a.icon, 64);
  if (a.portrait) data.set(a.portrait, data.length - PORTRAIT);
  return data;
}

export function decodeArt(data: Uint8Array | null): Appearance {
  if (!data) return defaults();
  const flags = data[4], end = 64 + (flags & 1 ? ICON : 0);
  const dec = new TextDecoder();
  if (dec.decode(data.subarray(0, 4)) !== "TGA1" || flags > 7 ||
      data.length !== end + (flags & 2 ? PORTRAIT : 0)) throw new Error("Invalid appearance file");
  const field = (start: number, length: number) => {
    const s = dec.decode(data.subarray(start, start + length)).split("\0")[0];
    if (!validText(s, length - 1) || s.startsWith(" ")) throw new Error("Invalid title");
    return s;
  };
  return { name: field(8, 20), subtitle: field(28, 36), reduced: !!(flags & 4),
    icon: flags & 1 ? data.slice(64, end) : null, portrait: flags & 2 ? data.slice(end) : null };
}

function canvas(icon: boolean) {
  const c = document.createElement("canvas");
  c.width = icon ? 104 : 316;
  c.height = icon ? 104 : 730;
  return c.getContext("2d")!;
}

export async function artwork(source: File | string, icon: boolean) {
  const image = new Image();
  image.src = typeof source === "string" ? source : URL.createObjectURL(source);
  try {
    await image.decode();
    const w = image.naturalWidth, h = image.naturalHeight;
    if (!w || !h || w * h > 40000000) throw new Error("Invalid dimensions");
    const ctx = canvas(icon), {width, height} = ctx.canvas;
    const scale = Math.max(width / w, height / h);
    if (!icon) { ctx.fillStyle = "#152540"; ctx.fillRect(0, 0, width, height); }
    ctx.imageSmoothingQuality = "high";
    ctx.drawImage(image, (width - w * scale) / 2, (height - h * scale) / 2, w * scale, h * scale);
    const src = ctx.getImageData(0, 0, width, height).data;
    const dst = new Uint8Array(icon ? ICON : PORTRAIT);
    let visible = false;
    for (let i = 0, j = 0; i < src.length; i += 4) {
      const alpha = src[i + 3];
      if (alpha) visible = true;
      for (let k = 0; k < 3; k++) dst[j++] = Math.round(src[i + k] * alpha / 255);
      if (icon) dst[j++] = alpha;
    }
    if (!visible) throw new Error("Empty image");
    return dst;
  } finally { if (typeof source !== "string") URL.revokeObjectURL(image.src); }
}

export function preview(data: Uint8Array, icon: boolean) {
  const ctx = canvas(icon);
  const img = ctx.createImageData(ctx.canvas.width, ctx.canvas.height);
  for (let i = 0, j = 0; i < img.data.length; i += 4) {
    const alpha = icon ? data[j + 3] : 255;
    for (let k = 0; k < 3; k++) img.data[i + k] = data[j++] * 255 / (alpha || 1);
    img.data[i + 3] = alpha;
    if (icon) j++;
  }
  ctx.putImageData(img, 0, 0);
  return ctx.canvas.toDataURL();
}
