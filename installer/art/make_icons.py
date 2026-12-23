"""Turns the pictures from make_art.js into the files the build uses. Needs Pillow."""
from pathlib import Path
from PIL import Image

here = Path(__file__).parent
out = here / "out"

win = Image.open(out / "icon-win.png").convert("RGBA")
win.resize((256, 256), Image.LANCZOS).save(here / "AfAX.ico", sizes=[(s, s) for s in (16, 20, 24, 32, 40, 48, 64, 128, 256)])
win.resize((232, 232), Image.LANCZOS).save(here / "wizard-small.png")
win.resize((512, 512), Image.LANCZOS).save(here / "icon-win.png")
Image.open(out / "icon-mac.png").convert("RGBA").save(here / "icon-mac.png")
Image.open(out / "wizard.png").convert("RGB").save(here / "wizard.png")
Image.open(out / "mac-background.png").convert("RGBA").resize((620, 418), Image.LANCZOS).save(here / "mac-background.png")
