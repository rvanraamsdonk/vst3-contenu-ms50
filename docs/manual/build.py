#!/usr/bin/env python3
"""Builds the MS-50 owner's manual: screenshots from ui_snapshot, crops, then HTML -> PDF with Playwright.

usage: build.py [--snapshot path/to/ui_snapshot] [--no-shots]
Needs Pillow, Node with Playwright (Chromium), pdftotext, and xvfb-run for the snapshots (Linux).
Output: docs/MS-50-Manual.pdf, which cmake builds into the plugin (menu > Owner's manual).
"""
import json, os, re, subprocess, sys, shutil
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SHOTS = os.path.join(HERE, "shots")
OUT = os.path.join(os.path.dirname(HERE), "MS-50-Manual.pdf")
SCALE = 2

# scene name: arguments after the scale (the program number)
SCENES = {"default": ("default", 7), "keys": ("keys", 9), "settings": ("settings", 1), "sq10": ("default", 43)}

# name: (scene, left, top, right, bottom) in pixels of the snapshot at scale 2; None = to the edge
CROPS = {
    "full":     ("default", 0, 0, None, None),
    "bar":      ("default", 0, 0, None, 74),
    "left":     ("default", 0, 74, 1290, 664),
    "right":    ("default", 1290, 74, None, 1096),
    "jacks":    ("default", 0, 664, None, 1096),
    "keys":     ("keys", 0, 1080, None, None),
    "sheet":    ("settings", 1862, 90, 2457, 658),
    "sq10":     ("sq10", 0, 74, None, None),
}


def snapshots(tool):
    os.makedirs(SHOTS, exist_ok=True)
    for name, (scene, program) in SCENES.items():
        cmd = [tool, os.path.join(SHOTS, f"raw-{name}.png"), scene, str(SCALE), str(program)]
        if shutil.which("xvfb-run"):
            cmd = ["xvfb-run", "-a"] + cmd
        subprocess.run(cmd, check=True)


def crops():
    for name, (scene, l, t, r, b) in CROPS.items():
        im = Image.open(os.path.join(SHOTS, f"raw-{scene}.png")).convert("RGB")
        box = (l, t, im.width if r is None else r, im.height if b is None else b)
        im.crop(box).save(os.path.join(SHOTS, f"{name}.jpg"), quality=88)


def render(numbers):
    js = """
const { chromium } = require('playwright');
(async () => {
  const b = await chromium.launch();
  const p = await b.newPage();
  await p.goto('file://%s', { waitUntil: 'networkidle' });
  await p.evaluate(() => document.fonts.ready);
  await p.evaluate((n) => {
    for (const a of document.querySelectorAll('.toc-list a')) {
      const id = a.getAttribute('href').slice(1);
      const s = document.createElement('i'); s.className = 'pg'; s.textContent = n[id] || '';
      a.appendChild(s);
    }
  }, %s);
  await p.pdf({ path: '%s', format: 'A4', printBackground: true, preferCSSPageSize: true });
  await b.close();
})();
""" % (os.path.join(HERE, "manual.html"), json.dumps(numbers), OUT)
    subprocess.run(["node", "-e", js], check=True)


def page_numbers():
    """Which printed page each Contents entry starts on: find its h2 in the PDF text."""
    html = open(os.path.join(HERE, "manual.html"), encoding="utf-8").read()
    ids = re.findall(r'<section class="page(?: cont)?" id="([^"]+)">\s*<h2[^>]*>([^<]+)</h2>', html)
    text = subprocess.run(["pdftotext", "-layout", OUT, "-"], capture_output=True, text=True).stdout.split("\f")
    out, start = {}, 0
    for id_, title in ids:
        t = title.replace("&amp;", "&").upper()
        for i in range(start, len(text)):
            if any(line.strip() == t for line in text[i].splitlines()) and "CONTENTS" not in text[i]:
                out[id_] = str(i + 1)
                start = i
                break
    return out


if __name__ == "__main__":
    args = sys.argv[1:]
    if "--no-shots" not in args:
        snapshots(args[args.index("--snapshot") + 1] if "--snapshot" in args else "ui_snapshot")
    crops()
    render({})
    render(page_numbers())
    print("wrote", OUT)
