#!/usr/bin/env python3
# Render the UI fonts into compact glyph atlases (.tgf) with full ASCII + Chinese UI glyphs.
# Uses Atkinson Hyperlegible for Latin/ASCII and Microsoft YaHei (or Noto CJK) for Chinese glyphs.
import os
import struct
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[3]

FACES = {
    "regular": ("AtkinsonHyperlegible-Regular.ttf", None),
    "bold": ("AtkinsonHyperlegible-Bold.ttf", None),
    "mono": ("AtkinsonHyperlegibleMono.ttf", b"Regular"),
}
FONTS = {
    "body": ("regular", 34),
    "strong": ("bold", 34),
    "small": ("regular", 26),
    "title": ("bold", 52),
    "mono": ("mono", 26),
}

EXTRA = "·…–—‹›°×：，。！？、（）「」【】"
BASE_ZH = (
    "主页应用设置日志系统开关返回分类列表退出确定取消"
    "自定义背景电脑投屏按键音效字体重启停止启动状态"
    "暂无模组运行正常无错误未保存修改实时音量静音"
    "大疆原厂图片极简风铃气泡木鱼轻点系统内存存储"
    "无线热点画面推流头追手柄连接已开启关闭"
)

def collect_chars() -> list[str]:
    chars = set(chr(c) for c in range(32, 127))
    chars.update(EXTRA)
    chars.update(BASE_ZH)
    scan_paths = [
        REPO / "device" / "core" / "settings" / "settings.c",
        REPO / "device" / "lib" / "ui" / "draw.c",
        REPO / "mods" / "analog" / "channels.c",
        REPO / "mods" / "app_manager" / "app_manager.c",
        REPO / "mods" / "app_manager" / "demo_hud.c",
    ]
    for p in (REPO / "mods").glob("*/mod.json"):
        scan_paths.append(p)
    for path in scan_paths:
        if path.exists():
            txt = path.read_text("utf-8", errors="ignore")
            for ch in txt:
                if ord(ch) > 127 and ch not in "\r\n\t\ufeff":
                    chars.add(ch)
    return sorted(chars, key=ord)

def load_cjk_font(bold: bool, px: int):
    candidates = [
        r"C:\Windows\Fonts\msyhbd.ttc" if bold else r"C:\Windows\Fonts\msyh.ttc",
        r"C:\Windows\Fonts\msyh.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc" if bold else "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    ]
    for c in candidates:
        if os.path.exists(c):
            return ImageFont.truetype(c, px)
    return None

def build(face: str, px: int, chars: list[str]) -> bytes:
    file, instance = FACES[face]
    latin = ImageFont.truetype(str(HERE / file), px)
    if instance:
        latin.set_variation_by_name(instance)
    cjk = load_cjk_font(face == "bold", px) or latin
    ascent, descent = latin.getmetrics()
    table, data = [], bytearray()
    for ch in chars:
        f = cjk if ord(ch) > 255 else latin
        x0, y0, x1, y1 = f.getbbox(ch)
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        adv = round(f.getlength(ch))
        img = Image.new("L", (max(w, 1), max(h, 1)), 0)
        if w and h:
            ImageDraw.Draw(img).text((-x0, -y0), ch, font=f, fill=255)
        table.append((ord(ch), w, h, x0, y0, adv, len(data)))
        if w and h:
            data += img.tobytes()
    head = b"TGF1" + struct.pack("<HHHHI", px, ascent + descent + px // 6, ascent, len(table), 0)
    tab = b"".join(struct.pack("<IHHhhHHI", cp, w, h, xo, yo, adv, 0, off) for cp, w, h, xo, yo, adv, off in table)
    return head + tab + bytes(data)

def main() -> int:
    chars = collect_chars()
    print(f"Baking {len(chars)} glyphs (ASCII + Chinese)...")
    for name, (face, px) in FONTS.items():
        out = HERE / f"{name}.tgf"
        blob = build(face, px, chars)
        out.write_bytes(blob)
        print(f"  {out.name}: {len(blob)} bytes")
    return 0

if __name__ == "__main__":
    sys.exit(main())
