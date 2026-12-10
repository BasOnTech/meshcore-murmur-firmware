#!/usr/bin/env python3
"""The site's link preview image (og:image), 1200x630, in the look of the site and basontech.com: the green hero,
the brown top bar with the Bas on Tech logo, the name in Montserrat capitals beside a grid of M9 screens as the
site's cards (a dark outline and a hard shadow).

tools/site/og_image.py [OUT]   (default: site/img/og.png)
The screens are site/img/m9-<name>-en.png (SHOTS), 640x480 from tools/site/site_shots.py.
Needs Pillow and the fonts Montserrat (Bold, ExtraBold) and Lato (Regular), looked up in ~/Library/Fonts,
/Library/Fonts and vendor-cache/fonts (Google Fonts, OFL). Run by hand, not in CI. Link previews are cached by
the sites that show them, so a new image can take a while to appear there.
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[2]
FONT_DIRS = [Path.home()/'Library/Fonts', Path('/Library/Fonts'), ROOT/'vendor-cache/fonts']
W, H = 1200, 630
BAR = 72  # the brown top bar
# site/index.html's colours (basontech.com's)
GREEN_TOP, GREEN_BOTTOM, SHADE = (156, 194, 102), (134, 173, 82), (40, 110, 40)
BROWN, YELLOW, SUBTLE, RULE = '#52423a', '#ffda09', '#b29a8d', '#656f73'
CARD_LINE = '#424645'  # the cards' outline and hard shadow
SHOTS = ['home', 'chat', 'map', 'radar', 'chess-italian', 'spectrum']


def font(name, size):
    for d in FONT_DIRS:
        for f in (d/name, *d.glob(f'**/{name}')):
            if f.is_file():
                return ImageFont.truetype(str(f), size)
    raise SystemExit(f'font {name} not found in ' + ', '.join(map(str, FONT_DIRS)))


def background():
    # The hero's green: lighter at the top, with two darker patches as the site's radial gradients.
    grad = Image.linear_gradient('L').resize((W, H), Image.BICUBIC)
    img = Image.composite(Image.new('RGB', (W, H), GREEN_BOTTOM), Image.new('RGB', (W, H), GREEN_TOP), grad)
    shade = Image.new('L', (W, H), 0)
    sd = ImageDraw.Draw(shade)
    sd.ellipse((-260, 40, 300, 600), fill=90)
    sd.ellipse((860, 380, 1400, 900), fill=80)
    return Image.composite(Image.new('RGB', (W, H), SHADE), img, shade.filter(ImageFilter.GaussianBlur(120)))


def shadowed_text(img, xy, text, f, fill):
    # The site's text-shadow: 0 2px 2px rgba(0, 0, 0, 0.18).
    layer = Image.new('L', img.size, 0)
    ImageDraw.Draw(layer).text((xy[0], xy[1] + 3), text, font=f, fill=60)
    img.paste((0, 0, 0), mask=layer.filter(ImageFilter.GaussianBlur(2)))
    ImageDraw.Draw(img).text(xy, text, font=f, fill=fill)


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT/'site/img/og.png'
    img = background()
    d = ImageDraw.Draw(img)

    # top bar: the Bas on Tech logo, a divider, the site's name and address
    d.rectangle((0, 0, W, BAR), fill=BROWN)
    logo = Image.open(ROOT/'site/img/basontech.png').convert('RGBA').resize((44, 44), Image.LANCZOS)
    img.paste(logo, (60, (BAR - 44) // 2), logo)
    d.line((124, 20, 124, BAR - 20), fill=(255, 255, 255), width=1)
    d.text((144, BAR // 2), 'Murmur', font=font('Montserrat-Bold.ttf', 28), fill='white', anchor='lm')
    d.text((W - 60, BAR // 2), 'MURMUR.BASONTECH.COM', font=font('Montserrat-Bold.ttf', 17), fill=SUBTLE, anchor='rm')
    d.rectangle((0, BAR, W, BAR + 4), fill=RULE)

    # the name, a bar below it as under the site's titles and the tagline, centred beside the screens
    x, y = 60, 52
    shadowed_text(img, (x, 128 + y), 'MURMUR', font('Montserrat-ExtraBold.ttf', 118), 'white')
    shadowed_text(img, (x + 4, 258 + y), 'MESHCORE FIRMWARE', font('Montserrat-ExtraBold.ttf', 44), YELLOW)
    d.rectangle((x + 4, 344 + y, x + 204, 348 + y), fill='white')
    lato = font('Lato-Regular.ttf', 32)
    d.text((x + 4, 376 + y), 'Talk without the internet', font=lato, fill='white')
    d.text((x + 4, 416 + y), 'or a cell network', font=lato, fill='white')

    # the screens: 2 columns of cards, right-aligned with the same margin as the text, centred below the bar
    cols, cw, ch, gap, line, drop = 2, 214, 161, 14, 3, 4
    gx = W - 60 - drop - cols * cw - (cols - 1) * gap
    rows = (len(SHOTS) + cols - 1) // cols
    gy = BAR + 4 + (H - BAR - 4 - rows * ch - (rows - 1) * gap) // 2
    for k, name in enumerate(SHOTS):
        x0 = gx + (k % cols) * (cw + gap)
        y0 = gy + (k // cols) * (ch + gap)
        d.rounded_rectangle((x0 + drop, y0 + drop, x0 + cw + drop, y0 + ch + drop), radius=6, fill=CARD_LINE)
        d.rounded_rectangle((x0, y0, x0 + cw, y0 + ch), radius=6, fill=CARD_LINE)
        shot = Image.open(ROOT/f'site/img/m9-{name}-en.png').convert('RGB')
        shot = shot.resize((cw - 2 * line, ch - 2 * line), Image.LANCZOS)
        img.paste(shot, (x0 + line, y0 + line))

    img.save(out, optimize=True)
    print(out, f'{W}x{H}')


if __name__ == '__main__':
    main()
