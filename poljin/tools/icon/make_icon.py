#!/usr/bin/env python3
"""Draws Poljin's icon and the pictures of the installers: one painted pedal on the planks, in the colours of src/ui/Style.cpp and Look.h.
The letter is drawn here from a bar and a bow, so no typeface is in it.

Usage: python3 make_icon.py        (needs Pillow)

Writes beside itself; what it wrote is committed, and the build and the installers use that:
  icon-win.png 512, icon-mac.png 1024, icon-small.png 48     what JUCE makes the app's icon of (cmake/Plugin.cmake)
  Poljin.ico, Poljin.icns                                    for the installers
  wizard.png, wizard-small.png, mac-background.png           the pages of the installers
"""
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent
FINE = 4                                  # drawn so many times as large, and made smaller at the end
SMALL = 48                                # up to this size with fewer and larger things

GAP, PLANKS, GRAIN = '#3d2415', ('#8a5a36', '#96653e', '#8e5e39', '#9a6840', '#8a5a36', '#94633c'), '#7a4d2c'
COAT, SIDE, PRINT, WORDS, CAP = '#1d4a78', '#0f2a47', '#6fa3cf', '#fff3df', '#f2e9d8'   # Paine: deep water
DARK, LAMP, METAL, METAL_EDGE = '#1b1b1f', '#ff7a56', '#d9d4ca', '#8f897e'


class Sheet:
    """A picture in units of its own."""
    def __init__(self, width, height, unit, background=(0, 0, 0, 0)):
        self.size, self.k = (width, height), unit * FINE
        self.image = Image.new('RGBA', (width * FINE, height * FINE), background)
        self.x = self.y = 0.0

    def _box(self, x0, y0, x1, y1):
        return [(self.x + x0) * self.k, (self.y + y0) * self.k, (self.x + x1) * self.k, (self.y + y1) * self.k]

    def rect(self, x0, y0, x1, y1, colour, corner=0.0):
        ImageDraw.Draw(self.image).rounded_rectangle(self._box(x0, y0, x1, y1), corner * self.k, fill=colour)

    def disc(self, x, y, radius, colour):
        ImageDraw.Draw(self.image).ellipse(self._box(x - radius, y - radius, x + radius, y + radius), fill=colour)

    def line(self, points, width, colour):
        d = ImageDraw.Draw(self.image)
        at = [((self.x + x) * self.k, (self.y + y) * self.k) for x, y in points]
        d.line(at, fill=colour, width=max(1, round(width * self.k)), joint='curve')
        for x, y in (at[0], at[-1]):
            r = width * self.k / 2
            d.ellipse([x - r, y - r, x + r, y + r], fill=colour)

    def shadow(self, x0, y0, x1, y1, corner, soft, strength):
        dark = Image.new('RGBA', self.image.size, (0, 0, 0, 0))
        ImageDraw.Draw(dark).rounded_rectangle(self._box(x0, y0, x1, y1), corner * self.k, fill=(0, 0, 0, strength))
        self.image.alpha_composite(dark.filter(ImageFilter.GaussianBlur(soft * self.k)))

    def cut(self, x0, y0, x1, y1, corner):
        """Nothing is left outside."""
        mask = Image.new('L', self.image.size, 0)
        ImageDraw.Draw(mask).rounded_rectangle(self._box(x0, y0, x1, y1), corner * self.k, fill=255)
        self.image = Image.composite(self.image, Image.new('RGBA', self.image.size, (0, 0, 0, 0)), mask)

    def done(self):
        return self.image.resize(self.size, Image.LANCZOS)


def planks(s, width, height, tall, grain):
    s.rect(0, 0, width, height, GAP)
    gap = tall * 0.05
    for i in range(math.ceil(height / tall)):
        top = i * tall
        s.rect(0, top, width, top + tall - gap, PLANKS[i % len(PLANKS)])
        for j in range(3 if grain else 0):
            y0, bow, middle = top + tall * (0.2 + 0.27 * j), tall * (0.05 + 0.03 * ((i + 2 * j) % 3)), width * ((0.37 * i + 0.29 * j + 0.2) % 1)
            wave = [(x, y0 + bow * math.exp(-((x - middle) / (tall * 1.6)) ** 2)) for x in (width * n / 60 for n in range(61))]
            s.line(wave, tall * 0.018, GRAIN)


def letter(s, x, y, height, colour):
    """A P in a box of 0.68 x 1 of its height: a bar and a bow."""
    bar, bow = height * 0.24, height * 0.31
    ground = Image.new('L', s.image.size, 0)
    d = ImageDraw.Draw(ground)
    at = lambda x0, y0, x1, y1: [(s.x + x + x0) * s.k, (s.y + y + y0) * s.k, (s.x + x + x1) * s.k, (s.y + y + y1) * s.k]
    right = height * 0.70
    d.rounded_rectangle(at(0, 0, right, 2 * bow), bow * s.k, fill=255)
    d.rectangle(at(0, 0, right - bow, 2 * bow), fill=255)
    inner = bow - bar * 0.86
    d.rounded_rectangle(at(bar, bow - inner, right - bar, bow + inner), inner * s.k, fill=0)
    d.rectangle(at(bar, bow - inner, right - bar - inner, bow + inner), fill=0)
    d.rectangle(at(0, 0, bar, height), fill=255)
    s.image.paste(Image.new('RGBA', s.image.size, colour), (0, 0), ground)


def knob(s, x, y, radius, turn):
    s.disc(x, y + radius * 0.16, radius * 1.06, SIDE)
    s.disc(x, y, radius, CAP)
    a = math.radians(turn)
    s.line([(x + radius * 0.35 * math.sin(a), y - radius * 0.35 * math.cos(a)), (x + radius * 0.75 * math.sin(a), y - radius * 0.75 * math.cos(a))], radius * 0.2, DARK)


def pedal(s, small):
    """In a square of 100."""
    if small:
        s.rect(15, 5, 85, 97, SIDE, 9)
        s.rect(15, 5, 85, 91, COAT, 9)
        letter(s, 31, 17, 62, WORDS)
        s.disc(72, 78, 7.5, LAMP)
        return
    for x0, x1 in ((-20, 26), (74, 120)):
        s.line([(x0, 33), (x1, 33)], 5, '#17120f')
    for x0, x1 in ((17, 27), (73, 83)):
        s.rect(x0, 28.5, x1, 37.5, METAL, 1.5)
        s.rect(x0, 34.5, x1, 37.5, METAL_EDGE, 1.0)
    s.shadow(24, 12, 78, 97, 6, 2.6, 150)
    s.rect(24, 7, 76, 95, SIDE, 6)
    s.rect(24, 7, 76, 91.5, COAT, 6)
    for x, turn in ((35.5, -50), (64.5, 40)):
        knob(s, x, 19.5, 6.6, turn)
    s.disc(50, 19.5, 3.1, SIDE)
    s.disc(50, 19.5, 2.3, LAMP)
    s.rect(24, 31.5, 76, 32.7, PRINT)
    letter(s, 38.2, 38, 33, WORDS)
    s.disc(50, 82.6, 6.6, SIDE)
    s.disc(50, 81.8, 6.2, METAL_EDGE)
    s.disc(50, 81.2, 5.0, METAL)


def icon(size, mac=False):
    """On a Mac an icon leaves room round itself."""
    small = size <= SMALL
    inset, corner = (9.8, 18) if mac else (0, 13)
    if mac and small:
        inset = 5
    s = Sheet(size, size, size / 100)
    planks(s, 100, 100, 100 / (3 if small else 4), not small)
    inner = 100 - 2 * inset
    s.k *= inner / 100
    s.x = s.y = inset * 100 / inner
    pedal(s, small)
    s.x = s.y = 0
    s.k /= inner / 100
    s.cut(inset, inset, 100 - inset, 100 - inset, corner)
    return s.done()


def scene(width, height, unit, side, tall):
    """The pedal in the middle of a wall of planks, `side` units wide."""
    s = Sheet(width, height, unit)
    w, h = width / unit, height / unit
    planks(s, w, h, tall, True)
    k = side / 100
    s.k *= k
    s.x, s.y = (w - side) / 2 / k, (h - side) / 2 / k
    s.line([(-300, 33), (26, 33)], 5, '#17120f')
    s.line([(74, 33), (400, 33)], 5, '#17120f')
    pedal(s, False)
    return s.done()


def main():
    icon(512).save(HERE / 'icon-win.png', optimize=True)
    icon(1024, mac=True).save(HERE / 'icon-mac.png', optimize=True)
    icon(SMALL).save(HERE / 'icon-small.png', optimize=True)
    sizes = (16, 20, 24, 32, 40, 48, 64, 128, 256)
    pictures = [icon(n) for n in sizes]
    pictures[-1].save(HERE / 'Poljin.ico', sizes=[(n, n) for n in sizes], append_images=pictures[:-1])
    pictures = [icon(n, mac=True) for n in (16, 32, 64, 128, 256, 512, 1024)]
    pictures[-1].save(HERE / 'Poljin.icns', append_images=pictures[:-1])
    icon(232).save(HERE / 'wizard-small.png', optimize=True)
    scene(656, 1256, 6.56, 96, 14).convert('RGB').save(HERE / 'wizard.png', optimize=True)
    back = Image.new('RGBA', (620, 418), (0, 0, 0, 0))   # as large as the installer's window; it stands in the corner under the list of steps
    back.alpha_composite(icon(132), (22, 264))
    back.save(HERE / 'mac-background.png', optimize=True)


if __name__ == '__main__':
    main()
