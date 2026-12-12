// Rebuild the stock More menu icon with Node and Playwright Chromium.
// NC01 uses little-endian dimensions and premultiplied RGBA (see menu.c).
const fs = require("node:fs");
const path = require("node:path");
const { chromium } = require("playwright");

async function build() {
  const svg = fs.readFileSync(path.join(__dirname, "settings-icon.svg"), "base64");
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM_PATH });
  try {
    const page = await browser.newPage();
    const pixels = await page.evaluate(async (svg) => {
      const image = new Image();
      image.src = "data:image/svg+xml;base64," + svg;
      await image.decode();
      const canvas = document.createElement("canvas");
      const size = 104, scale = 4, pitch = size * scale;
      canvas.width = canvas.height = pitch;
      const ctx = canvas.getContext("2d");
      ctx.drawImage(image, 0, 0, pitch, pitch);
      const raw = ctx.getImageData(0, 0, pitch, pitch).data;
      const out = [];
      for (let y = 0; y < pitch; y += scale) for (let x = 0; x < pitch; x += scale) {
        const sum = [0, 0, 0, 0];
        for (let j = 0; j < scale; j++) for (let i = 0; i < scale; i++) {
          const p = ((y + j) * pitch + x + i) * 4;
          for (let c = 0; c < 3; c++) sum[c] += raw[p + c] * raw[p + 3] / 255;
          sum[3] += raw[p + 3];
        }
        out.push(...sum.map(v => Math.round(v / (scale * scale))));
      }
      return out;
    }, svg);
    const header = Buffer.alloc(12);
    header.write("NC01");
    header.writeUInt32LE(104, 4);
    header.writeUInt32LE(104, 8);
    fs.writeFileSync(path.join(__dirname, "settings-icon.rgba"), Buffer.concat([header, Buffer.from(pixels)]));
  } finally { await browser.close(); }
}
build().catch(e => { console.error(e); process.exitCode = 1; });
