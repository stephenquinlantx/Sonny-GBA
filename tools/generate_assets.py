import os
import json
import wave
import struct
import math
import random
from PIL import Image, ImageDraw

os.makedirs("graphics", exist_ok=True)
os.makedirs("audio", exist_ok=True)


def pad_palette(colors):
    """Pad a list of up to 16 (r,g,b) tuples to 256-entry PIL palette."""
    assert len(colors) <= 16, f"GBA 4bpp palette max is 16 colors, got {len(colors)}"
    flat = []
    for r, g, b in colors:
        flat.extend([r, g, b])
    flat.extend([0] * (256 * 3 - len(flat)))
    return flat


def make_indexed(w, h, colors):
    img = Image.new("P", (w, h), 0)
    img.putpalette(pad_palette(colors))
    return img


def add_outline(img, outline_idx=1, skip_indices=(0,)):
    """Adds a crisp 1px pixel-art outline around non-transparent pixels."""
    w, h = img.size
    src = img.load()
    to_outline = []
    for y in range(h):
        for x in range(w):
            if src[x, y] == 0:
                # Check 4-neighbors
                for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < w and 0 <= ny < h:
                        v = src[nx, ny]
                        if v not in skip_indices and v != outline_idx:
                            to_outline.append((x, y))
                            break
    for x, y in to_outline:
        src[x, y] = outline_idx
    return img


def save_sprite(name, img, height=None):
    img.save(f"graphics/{name}.bmp")
    meta = {"type": "sprite"}
    if height is not None:
        meta["height"] = height
    with open(f"graphics/{name}.json", "w") as f:
        json.dump(meta, f, indent=2)


def save_bg(name, img):
    img.save(f"graphics/{name}.bmp")
    with open(f"graphics/{name}.json", "w") as f:
        json.dump({"type": "regular_bg"}, f, indent=2)


def draw_bevel_box(d, x0, y0, x1, y1, fill, border_outer, border_hi, border_lo, rivet=None):
    """Draws a crisp 16-bit beveled metallic RPG UI frame."""
    d.rectangle([x0, y0, x1, y1], fill=border_outer)
    d.rectangle([x0 + 1, y0 + 1, x1 - 1, y1 - 1], fill=fill)
    # Top & Left highlight
    d.line([(x0 + 1, y0 + 1), (x1 - 2, y0 + 1)], fill=border_hi)
    d.line([(x0 + 1, y0 + 1), (x0 + 1, y1 - 2)], fill=border_hi)
    # Bottom & Right shadow
    d.line([(x0 + 2, y1 - 1), (x1 - 1, y1 - 1)], fill=border_lo)
    d.line([(x1 - 1, y0 + 2), (x1 - 1, y1 - 1)], fill=border_lo)
    # Inner subtle rim
    d.rectangle([x0 + 3, y0 + 3, x1 - 3, y1 - 3], outline=border_lo)
    if rivet is not None:
        for rx, ry in [(x0 + 3, y0 + 3), (x1 - 3, y0 + 3), (x0 + 3, y1 - 3), (x1 - 3, y1 - 3)]:
            d.point((rx, ry), fill=rivet)


# =====================================================================
# DEDICATED 16-COLOR PALETTES FOR RICH 16-BIT GBA PIXEL ART
# =====================================================================

PAL_SONNY = [
    (255, 0, 255),    # 0: Transparent
    (12, 15, 22),     # 1: Outline
    (34, 42, 56),     # 2: Armor Dark
    (60, 74, 96),     # 3: Armor Mid
    (96, 114, 140),   # 4: Armor Light
    (155, 178, 204),  # 5: Armor Specular
    (74, 102, 76),    # 6: Zombie Skin Shadow
    (118, 154, 112),  # 7: Zombie Skin Mid
    (162, 198, 150),  # 8: Zombie Skin Highlight
    (36, 170, 175),   # 9: Cyan Visor / Core Dark
    (105, 240, 245),  # 10: Cyan Glow Bright
    (48, 165, 65),    # 11: Venom Blade Mid
    (138, 245, 95),   # 12: Venom Blade Edge
    (72, 50, 36),     # 13: Leather / Wrap
    (195, 160, 68),   # 14: Gold Buckle
    (242, 248, 252),  # 15: Pure White
]

PAL_LOUIS = [
    (255, 0, 255),    # 0: Transparent
    (14, 14, 20),     # 1: Outline
    (38, 42, 52),     # 2: Pants / Gear Dark
    (66, 74, 88),     # 3: Gear Mid
    (108, 118, 134),  # 4: Gun Metal Light
    (120, 28, 30),    # 5: Coat Shadow
    (176, 46, 42),    # 6: Coat Mid Red
    (220, 82, 66),    # 7: Coat Highlight
    (76, 48, 32),     # 8: Hair / Boots Dark
    (122, 80, 48),    # 9: Hair / Boots Light
    (168, 126, 98),   # 10: Skin Shadow
    (216, 176, 140),  # 11: Skin Mid
    (242, 210, 178),  # 12: Skin Highlight
    (82, 96, 68),     # 13: Tactical Vest Olive
    (214, 178, 72),   # 14: Gold Trim
    (242, 246, 250),  # 15: White Shine
]

PAL_VERADUX = [
    (255, 0, 255),    # 0: Transparent
    (14, 18, 26),     # 1: Outline
    (44, 62, 94),     # 2: Under-suit Dark Blue
    (70, 102, 148),   # 3: Under-suit Mid Blue
    (148, 164, 186),  # 4: White Armor Shadow
    (198, 212, 228),  # 5: White Armor Mid
    (242, 248, 255),  # 6: White Armor Bright
    (30, 165, 195),   # 7: Bio-Cyan Mid
    (112, 242, 255),  # 8: Bio-Cyan Glow
    (86, 54, 34),     # 9: Hair Dark
    (138, 92, 56),    # 10: Hair Light
    (172, 132, 104),  # 11: Skin Shadow
    (220, 182, 148),  # 12: Skin Mid
    (245, 216, 186),  # 13: Skin Highlight
    (196, 164, 66),   # 14: Gold Staff Band
    (120, 235, 140),  # 15: Bio-Heal Spark
]

PAL_ZPCI = [
    (255, 0, 255),    # 0: Transparent
    (12, 16, 24),     # 1: Outline
    (24, 42, 74),     # 2: Armor Deep Blue
    (42, 78, 136),    # 3: Armor Mid Blue
    (74, 126, 198),   # 4: Armor Light Blue
    (132, 182, 236),  # 5: Armor Specular
    (36, 42, 52),     # 6: Undersuit Dark
    (68, 78, 94),     # 7: Rifle Mid
    (114, 126, 146),  # 8: Rifle Light
    (38, 178, 210),   # 9: Visor / Plasma Mid
    (128, 246, 255),  # 10: Visor / Plasma Glow
    (175, 42, 42),    # 11: Red Stripe
    (232, 86, 66),    # 12: Red Glow
    (198, 164, 62),   # 13: Gold Insignia
    (24, 28, 36),     # 14: Boot Shadow
    (242, 248, 255),  # 15: Pure White
]

PAL_MUTANT = [
    (255, 0, 255),    # 0: Transparent
    (14, 16, 14),     # 1: Outline
    (42, 68, 38),     # 2: Hide Shadow Green
    (72, 114, 56),    # 3: Hide Mid Green
    (112, 162, 76),   # 4: Hide Light Green
    (158, 206, 102),  # 5: Hide Highlight
    (68, 52, 34),     # 6: Chitin Dark Brown
    (114, 84, 52),    # 7: Chitin Mid Brown
    (158, 122, 76),   # 8: Chitin Light
    (136, 30, 34),    # 9: Maw / Muscle Dark
    (212, 56, 48),    # 10: Eye / Flesh Bright
    (168, 236, 78),   # 11: Toxic Spine Glow
    (224, 248, 140),  # 12: Acid Bright
    (194, 184, 152),  # 13: Claws / Fangs
    (242, 242, 228),  # 14: Fang Specular
    (28, 34, 26),     # 15: Ground Shadow
]

PAL_BOSS = [
    (255, 0, 255),    # 0: Transparent
    (12, 14, 20),     # 1: Outline
    (30, 36, 48),     # 2: Heavy Steel Dark
    (56, 68, 88),     # 3: Heavy Steel Mid
    (96, 114, 142),   # 4: Heavy Steel Light
    (156, 178, 206),  # 5: Steel Specular
    (118, 24, 30),    # 6: Crimson Dark
    (184, 42, 42),    # 7: Crimson Mid
    (236, 86, 62),    # 8: Crimson Glow
    (36, 98, 168),    # 9: ZPCI Blue
    (96, 172, 236),   # 10: Energy Blue
    (46, 158, 68),    # 11: Bio Green
    (142, 242, 98),   # 12: Toxic Glow
    (186, 148, 48),   # 13: Gold Dark
    (238, 204, 86),   # 14: Gold Bright
    (245, 248, 252),  # 15: Pure White
]


# =====================================================================
# 1. 64x64 DETAILED CHARACTER & ENEMY SPRITES
# =====================================================================

def draw_sonny():
    img = make_indexed(64, 64, PAL_SONNY)
    d = ImageDraw.Draw(img)
    # Ground shadow (excluded from outline pass by drawing after, or using color 2)
    # Back Leg (left)
    d.polygon([(20, 38), (26, 38), (23, 52), (17, 52)], fill=2)
    d.polygon([(21, 39), (24, 39), (22, 49), (19, 49)], fill=3)
    d.rectangle([15, 51, 24, 56], fill=2)
    d.rectangle([16, 52, 22, 54], fill=3)
    # Front Leg (right, dynamic stance)
    d.polygon([(31, 38), (37, 38), (41, 52), (35, 52)], fill=2)
    d.polygon([(32, 39), (36, 39), (39, 50), (35, 50)], fill=4)
    d.rectangle([34, 51, 44, 56], fill=2)
    d.rectangle([36, 52, 42, 54], fill=4)
    # Back Arm (left, clawed zombie hand ready)
    d.polygon([(14, 24), (21, 22), (18, 33), (12, 32)], fill=3)
    d.rectangle([10, 31, 16, 36], fill=7)
    d.point((11, 35), fill=8)
    d.point((14, 36), fill=6)
    # Torso & Exo-Armor
    d.polygon([(19, 21), (38, 21), (36, 39), (21, 39)], fill=2)
    d.polygon([(21, 22), (36, 22), (34, 36), (23, 36)], fill=3)
    d.polygon([(23, 23), (34, 23), (32, 31), (25, 31)], fill=4)
    d.line([(24, 23), (33, 23)], fill=5)
    # Glowing Chest Core
    d.rectangle([27, 26, 31, 29], fill=9)
    d.rectangle([28, 27, 30, 28], fill=10)
    # Belt & Gold Buckle
    d.rectangle([21, 36, 36, 39], fill=13)
    d.rectangle([27, 36, 31, 39], fill=14)
    # Shoulder Pauldrons
    d.ellipse([15, 19, 24, 26], fill=3)
    d.arc([16, 20, 23, 25], 180, 340, fill=5)
    d.ellipse([33, 19, 42, 26], fill=4)
    d.arc([34, 20, 41, 25], 180, 350, fill=5)
    # Head (Pale Zombie + Cyber Visor)
    d.rectangle([24, 9, 34, 20], fill=6)
    d.rectangle([25, 10, 33, 19], fill=7)
    d.rectangle([26, 10, 32, 13], fill=8)  # Forehead highlight
    # Cyber Visor & Glowing Eye
    d.rectangle([28, 13, 34, 15], fill=9)
    d.rectangle([29, 13, 33, 14], fill=10)
    d.point((32, 13), fill=15)
    # Jaw / Teeth detail
    d.line([(29, 17), (33, 17)], fill=1)
    d.point((30, 17), fill=15)
    d.point((32, 17), fill=15)
    # Front Arm holding Bio-Edge Blade
    d.polygon([(36, 23), (42, 25), (46, 33), (40, 34)], fill=3)
    d.rectangle([42, 31, 47, 35], fill=7)  # Hand
    d.rectangle([45, 30, 49, 35], fill=13) # Hilt
    # Bio-Edge Venom Cleaver (angled forward)
    d.polygon([(48, 32), (59, 18), (61, 20), (54, 34)], fill=4)
    d.polygon([(49, 31), (59, 18), (61, 20), (53, 32)], fill=11)
    d.line([(50, 30), (60, 19)], fill=12, width=2)
    d.line([(52, 27), (60, 19)], fill=15)
    add_outline(img, outline_idx=1)
    # Subtle ground shadow under boots
    d.ellipse([13, 55, 46, 59], fill=1)
    save_sprite("spr_sonny", img)


def draw_louis():
    img = make_indexed(64, 64, PAL_LOUIS)
    d = ImageDraw.Draw(img)
    # Kneeling / Tactical Stance Legs
    d.polygon([(18, 39), (26, 39), (22, 52), (16, 52)], fill=2)
    d.polygon([(19, 40), (24, 40), (21, 50), (17, 50)], fill=3)
    d.rectangle([14, 51, 23, 56], fill=8)
    d.rectangle([15, 52, 21, 54], fill=9)
    d.polygon([(29, 39), (36, 39), (40, 52), (33, 52)], fill=2)
    d.polygon([(30, 40), (35, 40), (38, 50), (34, 50)], fill=3)
    d.rectangle([33, 51, 43, 56], fill=8)
    d.rectangle([35, 52, 41, 54], fill=9)
    # Red Tactical Jacket & Olive Vest
    d.polygon([(18, 21), (37, 21), (36, 40), (19, 40)], fill=5)
    d.polygon([(19, 22), (35, 22), (34, 38), (20, 38)], fill=6)
    d.line([(20, 22), (24, 36)], fill=7)
    d.rectangle([23, 23, 33, 36], fill=13) # Tactical vest
    d.rectangle([25, 25, 31, 31], fill=3)  # Chest plate
    d.rectangle([20, 37, 35, 40], fill=8)  # Belt
    d.rectangle([27, 37, 30, 39], fill=14) # Gold buckle
    # Head & Hair
    d.rectangle([23, 10, 33, 20], fill=10)
    d.rectangle([24, 11, 32, 19], fill=11)
    d.rectangle([25, 11, 31, 14], fill=12)
    # Brown swept hair
    d.polygon([(22, 13), (23, 8), (33, 8), (34, 12), (26, 12)], fill=8)
    d.line([(24, 9), (32, 9)], fill=9)
    d.point((30, 14), fill=1) # Eye
    # Arms aiming Assault Rifle
    d.polygon([(20, 24), (36, 26), (36, 31), (20, 29)], fill=6)
    d.line([(21, 25), (34, 27)], fill=7)
    d.rectangle([35, 26, 39, 30], fill=11) # Front hand
    # Assault Rifle (detailed)
    d.rectangle([28, 25, 56, 29], fill=2)  # Body
    d.rectangle([32, 24, 48, 27], fill=3)  # Receiver
    d.line([(33, 24), (47, 24)], fill=4)   # Top rail
    d.rectangle([41, 29, 44, 34], fill=2)  # Magazine
    d.rectangle([52, 26, 59, 28], fill=4)  # Barrel
    d.point((58, 26), fill=15)             # Muzzle shine
    d.rectangle([36, 22, 41, 24], fill=14) # Optic scope
    add_outline(img, outline_idx=1)
    d.ellipse([13, 55, 45, 59], fill=1)
    save_sprite("spr_louis", img)


def draw_veradux():
    img = make_indexed(64, 64, PAL_VERADUX)
    d = ImageDraw.Draw(img)
    # Legs (White/Blue Medic Armor)
    d.polygon([(21, 39), (27, 39), (25, 52), (19, 52)], fill=2)
    d.polygon([(22, 40), (26, 40), (24, 50), (20, 50)], fill=5)
    d.rectangle([17, 51, 26, 56], fill=4)
    d.rectangle([18, 52, 24, 54], fill=6)
    d.polygon([(30, 39), (36, 39), (39, 52), (33, 52)], fill=2)
    d.polygon([(31, 40), (35, 40), (37, 50), (33, 50)], fill=5)
    d.rectangle([32, 51, 41, 56], fill=4)
    d.rectangle([34, 52, 40, 54], fill=6)
    # Torso (White Plate over Blue Bio-Suit)
    d.polygon([(20, 21), (37, 21), (35, 39), (22, 39)], fill=2)
    d.polygon([(21, 22), (36, 22), (34, 37), (23, 37)], fill=4)
    d.polygon([(23, 23), (34, 23), (32, 34), (25, 34)], fill=5)
    d.line([(24, 23), (33, 23)], fill=6)
    # Glowing Bio-Core on chest
    d.rectangle([27, 26, 30, 30], fill=7)
    d.rectangle([28, 27, 29, 29], fill=8)
    # Shoulder pads
    d.ellipse([16, 20, 23, 26], fill=5)
    d.ellipse([34, 20, 41, 26], fill=5)
    # Head
    d.rectangle([24, 10, 33, 20], fill=11)
    d.rectangle([25, 11, 32, 19], fill=12)
    d.rectangle([26, 11, 31, 14], fill=13)
    d.polygon([(22, 15), (23, 8), (33, 8), (34, 13), (26, 13)], fill=9)
    d.line([(24, 9), (32, 9)], fill=10)
    d.point((30, 14), fill=1)
    # Left Arm (casting glow)
    d.polygon([(14, 24), (20, 24), (18, 34), (13, 33)], fill=4)
    d.rectangle([12, 33, 16, 36], fill=8)
    # Right Arm holding Bio-Staff
    d.polygon([(36, 24), (44, 27), (44, 32), (35, 30)], fill=5)
    d.rectangle([43, 28, 47, 32], fill=12)
    # Bio-Medic Staff
    d.rectangle([45, 14, 47, 55], fill=3)
    d.line([(46, 14), (46, 54)], fill=6)
    d.rectangle([44, 22, 48, 24], fill=14)
    d.rectangle([44, 38, 48, 40], fill=14)
    # Glowing Staff Head
    d.polygon([(46, 6), (52, 11), (46, 17), (40, 11)], fill=7)
    d.polygon([(46, 8), (50, 11), (46, 15), (42, 11)], fill=8)
    d.rectangle([45, 10, 47, 12], fill=6)
    # Healing sparkles
    d.point((40, 7), fill=15)
    d.point((53, 15), fill=15)
    add_outline(img, outline_idx=1)
    d.ellipse([15, 55, 44, 59], fill=1)
    save_sprite("spr_veradux", img)


def draw_zpci():
    img = make_indexed(64, 64, PAL_ZPCI)
    d = ImageDraw.Draw(img)
    # Facing LEFT toward party
    # Legs
    d.polygon([(25, 38), (32, 38), (28, 52), (21, 52)], fill=2)
    d.polygon([(26, 39), (31, 39), (27, 50), (22, 50)], fill=3)
    d.rectangle([18, 51, 28, 56], fill=14)
    d.rectangle([20, 52, 26, 54], fill=3)
    d.polygon([(36, 38), (43, 38), (46, 52), (39, 52)], fill=2)
    d.polygon([(37, 39), (42, 39), (45, 50), (40, 50)], fill=4)
    d.rectangle([38, 51, 48, 56], fill=14)
    d.rectangle([40, 52, 46, 54], fill=4)
    # Heavy Blue ZPCI Armor Torso
    d.polygon([(25, 20), (44, 20), (43, 39), (26, 39)], fill=2)
    d.polygon([(27, 21), (42, 21), (41, 37), (28, 37)], fill=3)
    d.polygon([(28, 22), (39, 22), (38, 32), (29, 32)], fill=4)
    d.line([(29, 22), (38, 22)], fill=5)
    d.rectangle([31, 25, 36, 27], fill=13) # Gold ZPCI badge
    d.rectangle([26, 36, 42, 39], fill=6)  # Belt
    # Heavy Shoulder Pauldron
    d.ellipse([38, 18, 48, 27], fill=4)
    d.arc([39, 19, 47, 26], 180, 350, fill=5)
    # Tactical Helmet
    d.rectangle([28, 8, 40, 20], fill=2)
    d.rectangle([29, 9, 39, 19], fill=3)
    d.line([(30, 9), (38, 9)], fill=5)
    d.rectangle([28, 12, 35, 15], fill=9)  # Cyan Visor
    d.rectangle([28, 13, 34, 14], fill=10)
    d.point((30, 13), fill=15)
    d.line([(36, 11), (39, 11)], fill=11)  # Red helmet stripe
    # Arms & Plasma Rifle (pointing LEFT)
    d.polygon([(24, 25), (42, 25), (42, 31), (24, 30)], fill=3)
    d.rectangle([6, 25, 34, 31], fill=6)   # Rifle body
    d.rectangle([10, 24, 28, 28], fill=7)  # Upper receiver
    d.line([(12, 24), (27, 24)], fill=8)   # Specular
    d.rectangle([6, 26, 11, 29], fill=9)   # Plasma muzzle
    d.rectangle([7, 27, 10, 28], fill=10)
    d.rectangle([18, 27, 24, 29], fill=9)  # Energy coils
    d.point((20, 28), fill=10)
    d.point((23, 28), fill=10)
    add_outline(img, outline_idx=1)
    d.ellipse([17, 55, 50, 59], fill=1)
    save_sprite("spr_zpci", img)


def draw_mutant():
    img = make_indexed(64, 64, PAL_MUTANT)
    d = ImageDraw.Draw(img)
    # Facing LEFT: Hunched Bio-Mutant Beast
    # Tail
    d.polygon([(46, 38), (58, 34), (60, 39), (48, 44)], fill=2)
    d.line([(48, 38), (57, 35)], fill=4)
    # Back Legs
    d.polygon([(36, 36), (48, 36), (52, 52), (42, 52)], fill=2)
    d.polygon([(38, 38), (46, 38), (49, 50), (43, 50)], fill=3)
    d.rectangle([40, 51, 52, 56], fill=6)
    d.point((41, 55), fill=13)
    # Front Muscular Leg
    d.polygon([(22, 38), (32, 38), (28, 52), (19, 52)], fill=2)
    d.polygon([(23, 39), (30, 39), (27, 50), (21, 50)], fill=4)
    d.rectangle([16, 51, 28, 56], fill=6)
    d.point((17, 55), fill=13)
    # Hunched Muscular Torso
    d.ellipse([20, 18, 50, 44], fill=2)
    d.ellipse([22, 20, 47, 41], fill=3)
    d.ellipse([25, 22, 43, 36], fill=4)
    d.ellipse([28, 24, 39, 32], fill=5)
    # Brown Chitin Armor Plates
    d.polygon([(30, 20), (46, 24), (44, 34), (32, 30)], fill=6)
    d.polygon([(32, 21), (44, 25), (42, 31), (34, 28)], fill=7)
    d.line([(33, 22), (43, 25)], fill=8)
    # Dorsal Toxic Spines
    for sx, sy in [(26, 17), (32, 13), (39, 12), (46, 15), (51, 20)]:
        d.polygon([(sx, sy - 6), (sx - 3, sy + 4), (sx + 3, sy + 4)], fill=11)
        d.line([(sx, sy - 5), (sx, sy + 2)], fill=12)
    # Head & Roaring Maw (facing LEFT)
    d.ellipse([10, 16, 28, 32], fill=2)
    d.ellipse([12, 18, 26, 29], fill=3)
    d.ellipse([14, 18, 24, 24], fill=4)
    # Glowing Red Eye
    d.rectangle([15, 20, 18, 22], fill=10)
    d.point((16, 20), fill=14)
    # Open Jaw with Fangs
    d.polygon([(9, 25), (21, 24), (21, 31), (11, 30)], fill=9)
    for fx in (11, 14, 17):
        d.point((fx, 25), fill=13)
        d.point((fx + 1, 29), fill=14)
    # Slashing Front Claw Arm
    d.polygon([(18, 32), (28, 30), (22, 43), (12, 40)], fill=3)
    d.polygon([(14, 38), (8, 43), (12, 45), (17, 41)], fill=13)
    d.line([(12, 40), (8, 43)], fill=14)
    add_outline(img, outline_idx=1)
    d.ellipse([13, 55, 55, 59], fill=1)
    save_sprite("spr_mutant", img)


# =====================================================================
# 2. 64x64 STORY & OPTIONAL BOUNTY BOSSES
# =====================================================================

def draw_boss(name, primary_dk, primary_md, primary_lt, accent_md, accent_hi, spiked=False):
    img = make_indexed(64, 64, PAL_BOSS)
    d = ImageDraw.Draw(img)
    # Massive Legs
    d.rectangle([16, 42, 27, 58], fill=primary_dk)
    d.rectangle([18, 43, 25, 56], fill=primary_md)
    d.rectangle([37, 42, 48, 58], fill=primary_dk)
    d.rectangle([39, 43, 46, 56], fill=primary_md)
    d.rectangle([13, 54, 28, 59], fill=2)
    d.rectangle([36, 54, 51, 59], fill=2)
    # Hulking Armored Torso
    d.polygon([(12, 16), (52, 16), (48, 45), (16, 45)], fill=primary_dk)
    d.polygon([(15, 18), (49, 18), (45, 42), (19, 42)], fill=primary_md)
    d.polygon([(19, 20), (45, 20), (42, 34), (22, 34)], fill=primary_lt)
    d.line([(20, 20), (44, 20)], fill=15)
    # Massive Shoulder Pauldrons
    d.ellipse([4, 12, 22, 30], fill=primary_md)
    d.arc([6, 14, 20, 28], 180, 350, fill=primary_lt)
    d.ellipse([42, 12, 60, 30], fill=primary_md)
    d.arc([44, 14, 58, 28], 180, 350, fill=primary_lt)
    if spiked:
        d.polygon([(8, 14), (2, 4), (16, 12)], fill=accent_hi)
        d.polygon([(56, 14), (62, 4), (48, 12)], fill=accent_hi)
    # Reactor Core
    d.ellipse([25, 25, 39, 37], fill=1)
    d.ellipse([27, 27, 37, 35], fill=accent_md)
    d.ellipse([29, 29, 35, 33], fill=accent_hi)
    d.point((31, 30), fill=15)
    # Armored Head & Glowing Visor
    d.rectangle([22, 5, 42, 19], fill=primary_dk)
    d.rectangle([24, 7, 40, 17], fill=primary_md)
    d.rectangle([24, 10, 36, 14], fill=accent_md)
    d.rectangle([25, 11, 35, 13], fill=accent_hi)
    d.point((27, 11), fill=15)
    # Heavy Weapon Arm (pointing left)
    d.rectangle([2, 28, 18, 40], fill=2)
    d.rectangle([4, 30, 16, 38], fill=3)
    d.rectangle([2, 31, 8, 37], fill=accent_md)
    d.rectangle([3, 32, 7, 36], fill=accent_hi)
    add_outline(img, outline_idx=1)
    d.ellipse([10, 57, 54, 61], fill=1)
    save_sprite(name, img)


draw_sonny()
draw_louis()
draw_veradux()
draw_zpci()
draw_mutant()

draw_boss("spr_boss_warden",    primary_dk=2, primary_md=9,  primary_lt=10, accent_md=7,  accent_hi=8,  spiked=False)
draw_boss("spr_boss_abom",      primary_dk=2, primary_md=11, primary_lt=12, accent_md=7,  accent_hi=12, spiked=True)
draw_boss("spr_boss_commander", primary_dk=6, primary_md=7,  primary_lt=8,  accent_md=13, accent_hi=14, spiked=False)
draw_boss("spr_boss_bounty",    primary_dk=2, primary_md=3,  primary_lt=4,  accent_md=13, accent_hi=14, spiked=True)


# =====================================================================
# 3. CRISP UI SPRITES (CURSOR, HP/FOC BARS, STATUS ICONS)
# =====================================================================

PAL_UI = [
    (255, 0, 255),    # 0: Transparent
    (12, 16, 24),     # 1: Outline / Dark
    (34, 42, 56),     # 2: Bar Empty BG
    (46, 168, 72),    # 3: HP Green Mid
    (112, 232, 118),  # 4: HP Green Hi
    (186, 42, 42),    # 5: HP Low Red Mid
    (242, 92, 76),    # 6: HP Low Red Hi
    (38, 148, 212),   # 7: Focus Cyan Mid
    (118, 234, 252),  # 8: Focus Cyan Hi
    (198, 154, 44),   # 9: Gold Dark
    (248, 218, 92),   # 10: Gold Bright
    (132, 236, 86),   # 11: Poison Glow
    (48, 146, 72),    # 12: Poison Dark
    (96, 168, 236),   # 13: Shield Blue
    (242, 248, 255),  # 14: Pure White
    (232, 72, 54),    # 15: Enrage Red
]

# Cursor (16x16 gold/white tactical arrow)
cur = make_indexed(16, 16, PAL_UI)
cd = ImageDraw.Draw(cur)
cd.polygon([(2, 2), (13, 8), (2, 14), (5, 8)], fill=9)
cd.polygon([(3, 4), (11, 8), (3, 12), (5, 8)], fill=10)
cd.line([(4, 5), (9, 8)], fill=14)
add_outline(cur, outline_idx=1)
save_sprite("spr_cursor", cur)

# Segmented HP & Focus Bars (32x8 per frame, 9 frames: 0..8)
def make_bar_sheet(name, mid_col, hi_col, low_mid=None, low_hi=None):
    img = make_indexed(32, 8 * 9, PAL_UI)
    d = ImageDraw.Draw(img)
    for f in range(9):
        y0 = f * 8
        d.rectangle([0, y0 + 1, 31, y0 + 6], fill=1)
        d.rectangle([1, y0 + 2, 30, y0 + 5], fill=2)
        if f > 0:
            mc = low_mid if (low_mid is not None and f <= 2) else mid_col
            hc = low_hi  if (low_hi  is not None and f <= 2) else hi_col
            w = int((f / 8.0) * 29)
            d.rectangle([1, y0 + 2, 1 + w, y0 + 5], fill=mc)
            d.line([(1, y0 + 2), (1 + w, y0 + 2)], fill=hc)
            for sx in range(5, 30, 4):
                d.line([(sx, y0 + 2), (sx, y0 + 5)], fill=1)
    save_sprite(name, img, height=8)

make_bar_sheet("spr_bar_hp",  mid_col=3, hi_col=4, low_mid=5, low_hi=6)
make_bar_sheet("spr_bar_foc", mid_col=7, hi_col=8)

# Status Icons (8x8 per frame, 4 frames: 0=Poison, 1=Stun, 2=Shield, 3=Enrage)
icons = make_indexed(8, 32, PAL_UI)
idraw = ImageDraw.Draw(icons)
# 0: Poison drop
idraw.polygon([(4, 1), (1, 5), (4, 7), (6, 5)], fill=12, outline=1)
idraw.point((3, 4), fill=11)
# 1: Stun bolt
idraw.line([(5, 9), (2, 12), (5, 12), (2, 15)], fill=10)
idraw.point((4, 10), fill=14)
# 2: Shield
idraw.polygon([(1, 17), (6, 17), (6, 21), (3, 23), (1, 21)], fill=13, outline=1)
idraw.line([(2, 18), (5, 18)], fill=14)
# 3: Enrage flame
idraw.polygon([(4, 24), (1, 30), (6, 30)], fill=15, outline=1)
idraw.point((4, 28), fill=10)
save_sprite("spr_status_icons", icons, height=8)


# =====================================================================
# 4. DETAILED 256x256 ZONE BACKGROUNDS + CYBERNETIC HUD FRAMES
# =====================================================================

def draw_battle_hud_frames(d, outer=1, fill=2, lo=3, hi=4, rivet=5):
    """Draws beveled top status bar (y=0..23) and split bottom command box (y=112..159)."""
    # Top Status Bar
    draw_bevel_box(d, 0, 0, 239, 23, fill=fill, border_outer=outer, border_hi=hi, border_lo=lo, rivet=rivet)
    # Bottom Split Command Box: Left (Actor Info) + Right (Skills/Items Grid)
    draw_bevel_box(d, 0, 112, 86, 159, fill=fill, border_outer=outer, border_hi=hi, border_lo=lo, rivet=rivet)
    draw_bevel_box(d, 88, 112, 239, 159, fill=fill, border_outer=outer, border_hi=hi, border_lo=lo, rivet=rivet)


# --- ZONE 0: THE WHITE NOVEMBER (Stormy Ship Deck) ---
PAL_BG_DECK = [
    (255, 0, 255),    # 0: Unused
    (12, 16, 24),     # 1: Deep Shadow / Outline
    (22, 30, 44),     # 2: HUD Fill / Night Sky
    (36, 48, 68),     # 3: Sky Mid / HUD Lo
    (64, 82, 108),    # 4: Steel Mid / HUD Hi
    (112, 134, 162),  # 5: Steel Light / Rivet
    (168, 188, 212),  # 6: Mist / Moon Highlight
    (20, 44, 72),     # 7: Ocean Dark
    (34, 68, 104),    # 8: Ocean Wave
    (52, 60, 74),     # 9: Deck Plate A
    (68, 78, 94),     # 10: Deck Plate B
    (120, 46, 38),    # 11: Rust / Hull Red
    (184, 74, 52),    # 12: Warning Light Red
    (218, 178, 74),   # 13: Mast Beacon Gold
    (42, 168, 178),   # 14: Cabin Window Cyan
    (238, 244, 252),  # 15: White Foam / Star
]
bg0 = make_indexed(256, 256, PAL_BG_DECK)
d0 = ImageDraw.Draw(bg0)
# Stormy Sky Gradient
d0.rectangle([0, 24, 239, 64], fill=2)
d0.rectangle([0, 40, 239, 64], fill=3)
# Distant clouds & moon glow
d0.ellipse([180, 28, 216, 48], fill=4)
d0.ellipse([190, 31, 206, 45], fill=6)
for cx, cy, cw in [(18, 34, 50), (88, 30, 64), (140, 42, 48)]:
    d0.rectangle([cx, cy, cx + cw, cy + 5], fill=4)
# Distant Ship Superstructure (left)
d0.rectangle([8, 28, 72, 74], fill=1)
d0.rectangle([10, 30, 70, 72], fill=4)
d0.rectangle([16, 38, 28, 46], fill=14)
d0.rectangle([34, 38, 46, 46], fill=14)
d0.rectangle([52, 38, 64, 46], fill=14)
d0.line([(12, 34), (68, 34)], fill=5)
d0.rectangle([38, 24, 42, 30], fill=12) # Red beacon
# Ocean Horizon
d0.rectangle([0, 62, 239, 78], fill=7)
for wy in range(64, 78, 3):
    for wx in range((wy * 7) % 16, 239, 24):
        d0.line([(wx, wy), (wx + 10, wy)], fill=8)
# Ship Railing
d0.rectangle([0, 74, 239, 86], fill=2)
d0.line([(0, 74), (239, 74)], fill=5)
d0.line([(0, 80), (239, 80)], fill=4)
for rx in range(0, 240, 16):
    d0.line([(rx, 74), (rx, 86)], fill=5)
# Steel Ship Deck Floor with perspective lines & rust
d0.rectangle([0, 86, 239, 112], fill=9)
for y in range(88, 112, 6):
    d0.line([(0, y), (239, y)], fill=10)
for x in range(0, 240, 24):
    d0.line([(x, 86), (x - 8, 112)], fill=3)
d0.rectangle([196, 86, 224, 104], fill=11, outline=1) # Cargo crate
d0.line([(198, 88), (222, 102)], fill=12)
draw_battle_hud_frames(d0)
save_bg("bg_deck", bg0)


# --- ZONE 1: QUARANTINE DOCKS (Harbor, Bio-Vats, Crates, Cargo Ship) ---
PAL_BG_DOCKS = [
    (255, 0, 255),    # 0: Unused
    (12, 16, 22),     # 1: Outline / Deep Shadow
    (24, 32, 42),     # 2: HUD Fill / Steel Dark
    (44, 56, 70),     # 3: HUD Lo / Harbor Sky
    (74, 92, 110),    # 4: HUD Hi / Concrete Mid
    (118, 138, 156),  # 5: Concrete Light / Rivet
    (48, 72, 92),     # 6: Harbor Water
    (34, 52, 68),     # 7: Distant Ship / Crane
    (82, 54, 34),     # 8: Crate Dark Wood
    (128, 86, 52),    # 9: Crate Mid Wood
    (168, 122, 74),   # 10: Crate Highlight
    (36, 146, 72),    # 11: Bio-Vat Green Mid
    (118, 236, 106),  # 12: Bio-Vat Neon Glow
    (112, 44, 36),    # 13: Rust / Warehouse Red
    (168, 68, 48),    # 14: Rust Highlight
    (220, 234, 242),  # 15: Specular
]
bg1 = make_indexed(256, 256, PAL_BG_DOCKS)
d1 = ImageDraw.Draw(bg1)
# Overcast Harbor Sky & Water
d1.rectangle([0, 24, 239, 64], fill=3)
d1.rectangle([0, 44, 239, 64], fill=4)
d1.rectangle([0, 62, 239, 82], fill=6)
# Distant Cargo Ship (center-right)
d1.polygon([(136, 62), (194, 62), (190, 52), (140, 52)], fill=7)
d1.rectangle([156, 38, 182, 52], fill=2)
d1.line([(164, 28), (164, 38)], fill=7)
d1.line([(148, 34), (164, 46)], fill=7)
# Left Warehouse & Glowing Bio-Vats
d1.rectangle([0, 26, 98, 84], fill=2)
d1.rectangle([2, 28, 96, 82], fill=3)
for vx in (24, 56):
    d1.rectangle([vx, 42, vx + 22, 80], fill=1)
    d1.rectangle([vx + 2, 46, vx + 20, 76], fill=11)
    d1.rectangle([vx + 5, 48, vx + 13, 74], fill=12)
    d1.line([(vx + 7, 50), (vx + 7, 72)], fill=15)
# Right Warehouse Wall
d1.rectangle([196, 26, 239, 84], fill=13, outline=1)
for wy in range(32, 80, 8):
    d1.line([(198, wy), (238, wy)], fill=14)
# Concrete Dock Floor with Slab Seams
d1.rectangle([0, 82, 239, 112], fill=4)
d1.line([(0, 82), (239, 82)], fill=5)
for y in range(88, 112, 8):
    d1.line([(0, y), (239, y)], fill=3)
for x in range(16, 240, 32):
    d1.line([(x, 82), (x - 6, 112)], fill=3)
# Wooden Shipping Crates on edges
for cx, cy in [(4, 70), (208, 72), (222, 86)]:
    d1.rectangle([cx, cy, cx + 18, cy + 16], fill=8, outline=1)
    d1.rectangle([cx + 2, cy + 2, cx + 16, cy + 14], fill=9)
    d1.line([(cx + 2, cy + 2), (cx + 16, cy + 14)], fill=8)
    d1.line([(cx + 2, cy + 2), (cx + 16, cy + 2)], fill=10)
draw_battle_hud_frames(d1)
save_bg("bg_docks", bg1)


# --- ZONE 2: UNDERGROUND LAB (Bio-Chambers & Grated Floor) ---
PAL_BG_LAB = [
    (255, 0, 255),    # 0: Unused
    (10, 16, 20),     # 1: Outline / Deep Shadow
    (20, 32, 38),     # 2: HUD Fill / Lab Wall Dark
    (34, 54, 62),     # 3: HUD Lo / Lab Wall Mid
    (62, 92, 102),    # 4: HUD Hi / Steel Trim
    (112, 148, 158),  # 5: Rivet / Steel Bright
    (26, 112, 68),    # 6: Bio-Tank Dark
    (48, 178, 92),    # 7: Bio-Tank Mid
    (128, 242, 126),  # 8: Bio-Tank Glow
    (198, 252, 184),  # 9: Bio-Tank Bubble
    (36, 156, 196),   # 10: Monitor Cyan
    (118, 232, 252),  # 11: Monitor Glow
    (44, 56, 64),     # 12: Floor Grate Dark
    (74, 92, 102),    # 13: Floor Grate Light
    (204, 158, 48),   # 14: Hazard Stripe Gold
    (240, 248, 252),  # 15: White Specular
]
bg2 = make_indexed(256, 256, PAL_BG_LAB)
d2 = ImageDraw.Draw(bg2)
d2.rectangle([0, 24, 239, 86], fill=2)
# Lab Wall Ribbing
for x in range(0, 240, 20):
    d2.line([(x, 24), (x, 86)], fill=3)
# 3 Tall Bio-Containment Tanks
for vx in (24, 100, 176):
    d2.rectangle([vx, 28, vx + 40, 84], fill=1)
    d2.rectangle([vx + 2, 30, vx + 38, 36], fill=4) # Cap
    d2.rectangle([vx + 2, 78, vx + 38, 84], fill=4) # Base
    d2.rectangle([vx + 4, 36, vx + 36, 78], fill=6)
    d2.rectangle([vx + 8, 38, vx + 30, 76], fill=7)
    d2.rectangle([vx + 12, 40, vx + 22, 74], fill=8)
    d2.ellipse([vx + 14, 46, vx + 18, 50], fill=9)
    d2.ellipse([vx + 22, 60, vx + 25, 63], fill=9)
# Hazard Stripe & Metal Grated Floor
d2.rectangle([0, 84, 239, 88], fill=14)
for hx in range(0, 240, 12):
    d2.polygon([(hx, 84), (hx + 6, 84), (hx + 3, 88), (hx - 3, 88)], fill=1)
d2.rectangle([0, 88, 239, 112], fill=12)
for y in range(90, 112, 4):
    d2.line([(0, y), (239, y)], fill=13)
for x in range(0, 240, 16):
    d2.line([(x, 88), (x, 112)], fill=1)
draw_battle_hud_frames(d2)
save_bg("bg_lab", bg2)


# --- ZONE 3: ZPCI COMMAND (Tactical Holo-Screens & Obsidian Deck) ---
PAL_BG_CMD = [
    (255, 0, 255),    # 0: Unused
    (12, 12, 18),     # 1: Outline / Obsidian
    (24, 26, 36),     # 2: HUD Fill / Wall Dark
    (44, 48, 64),     # 3: HUD Lo / Wall Mid
    (78, 86, 108),    # 4: HUD Hi / Steel
    (134, 146, 172),  # 5: Rivet / Specular
    (96, 20, 28),     # 6: Red Screen Dark
    (168, 36, 42),    # 7: Red Screen Mid
    (238, 84, 68),    # 8: Red Holo Line
    (30, 96, 158),    # 9: Blue Console
    (96, 188, 248),   # 10: Blue Glow
    (188, 146, 46),   # 11: Gold Trim
    (242, 208, 86),   # 12: Gold Bright
    (36, 38, 48),     # 13: Floor Dark
    (58, 62, 76),     # 14: Floor Tile
    (244, 246, 252),  # 15: White
]
bg3 = make_indexed(256, 256, PAL_BG_CMD)
d3 = ImageDraw.Draw(bg3)
d3.rectangle([0, 24, 239, 86], fill=2)
# 3 Tactical Crimson Holo-Monitors
for mx in (14, 90, 166):
    d3.rectangle([mx, 30, mx + 60, 72], fill=1, outline=4)
    d3.rectangle([mx + 3, 33, mx + 57, 69], fill=6)
    for gy in range(37, 69, 8):
        d3.line([(mx + 4, gy), (mx + 56, gy)], fill=7)
    d3.line([(mx + 8, 52), (mx + 22, 44), (mx + 38, 58), (mx + 52, 42)], fill=8)
    d3.rectangle([mx + 24, 72, mx + 36, 82], fill=3)
# Red Laser Trim & Obsidian Command Floor
d3.line([(0, 84), (239, 84)], fill=8)
d3.rectangle([0, 85, 239, 112], fill=13)
for y in range(89, 112, 6):
    d3.line([(0, y), (239, y)], fill=14)
for x in range(0, 240, 24):
    d3.line([(x, 85), (x - 10, 112)], fill=1)
draw_battle_hud_frames(d3)
save_bg("bg_command", bg3)


# --- DEDICATED CYBERNETIC PARTY MENU BACKGROUND ---
PAL_BG_MENU = [
    (255, 0, 255),    # 0: Unused
    (12, 16, 24),     # 1: Outer Border / Deep Shadow
    (22, 30, 44),     # 2: Panel Fill Dark
    (36, 48, 68),     # 3: Panel Shadow / Grid
    (68, 86, 112),    # 4: Panel Highlight
    (118, 142, 174),  # 5: Rivet / Bright Steel
    (34, 152, 184),   # 6: Cyan Accent
    (102, 232, 248),  # 7: Cyan Glow
    (194, 154, 48),   # 8: Gold Accent
    (242, 210, 92),   # 9: Gold Bright
    (28, 38, 54),     # 10: Subtle Scanline
    (18, 24, 36),     # 11: Inner Frame
    (44, 58, 82),     # 12: Divider
    (242, 248, 252),  # 13: White
    (48, 168, 78),    # 14: Green
    (188, 52, 48),    # 15: Red
]
bgm = make_indexed(256, 256, PAL_BG_MENU)
dm = ImageDraw.Draw(bgm)
dm.rectangle([0, 0, 255, 255], fill=1)
# Top Tab Bar
draw_bevel_box(dm, 1, 1, 238, 23, fill=2, border_outer=1, border_hi=4, border_lo=3, rivet=5)
# Main Body Frame
draw_bevel_box(dm, 1, 25, 238, 121, fill=2, border_outer=1, border_hi=4, border_lo=3, rivet=5)
# Subtle horizontal tech scanlines inside main body
for y in range(29, 118, 4):
    dm.line([(5, y), (234, y)], fill=10)
# Bottom Info / Control Bar
draw_bevel_box(dm, 1, 123, 238, 158, fill=2, border_outer=1, border_hi=4, border_lo=3, rivet=5)
# Cyan accent lines
dm.line([(6, 23), (233, 23)], fill=6)
dm.line([(6, 123), (233, 123)], fill=6)
save_bg("bg_menu", bgm)


# =====================================================================
# 5. PROCEDURAL GBA DIRECTSOUND WAV SFX & PROTRACKER .MOD BGM
# =====================================================================

def save_wav(name, samples, rate=16000):
    with wave.open(f"audio/{name}.wav", "w") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        frames = bytearray()
        for s in samples:
            v = max(-32767, min(32767, int(s * 24000)))
            frames += struct.pack("<h", v)
        wf.writeframes(frames)

save_wav("sfx_move",   [math.sin(2 * math.pi * 660 * i / 16000) * (1 - i / 800) for i in range(800)])
save_wav("sfx_select", [math.sin(2 * math.pi * (880 if i < 600 else 1320) * i / 16000) * (1 - i / 1400) for i in range(1400)])
save_wav("sfx_hit",    [((1 if (i // 35) % 2 == 0 else -1) * 0.5 + random.uniform(-0.5, 0.5)) * (1 - i / 2800) for i in range(2800)])
save_wav("sfx_heavy",  [((1 if (i // (20 + i // 90)) % 2 == 0 else -1) * 0.6 + random.uniform(-0.4, 0.4)) * (1 - i / 5000) for i in range(5000)])
save_wav("sfx_heal",   [math.sin(2 * math.pi * (440 + i * 0.12) * i / 16000) * (1 - i / 4000) for i in range(4000)])


def generate_battle_mod(path="audio/bgm_battle.mod"):
    P = {
        "A2": 508, "C3": 428, "D3": 381, "E3": 339, "F3": 320, "G3": 285,
        "A3": 254, "C4": 214, "D4": 190, "E4": 170, "F4": 160, "G4": 143, None: 0
    }
    sq_wave  = bytes([64] * 16 + [192] * 16)
    saw_wave = bytes([((i * 8) - 128) & 0xFF for i in range(32)])
    noise    = bytes([random.randint(-90, 90) & 0xFF for _ in range(512)])
    samples  = [
        (b"square_lead", sq_wave,  60, 0, 16),
        (b"saw_bass",    saw_wave, 52, 0, 16),
        (b"perc_noise",  noise,    42, 0, 1),
    ]

    header = bytearray(b"Sonny GBA Battle".ljust(20, b"\x00"))
    for i in range(31):
        if i < len(samples):
            name, data, vol, rep_off, rep_len = samples[i]
            header += name.ljust(22, b"\x00")
            header += struct.pack(">HBBHH", len(data) // 2, 0, vol, rep_off, rep_len)
        else:
            header += b"\x00" * 22 + struct.pack(">HBBHH", 0, 0, 0, 0, 1)

    header += struct.pack("BB", 1, 127)
    header += bytes([0] + [0] * 127)
    header += b"M.K."

    lead_seq = ["A3", None, "C4", None, "E4", None, "D4", "C4",
                "A3", None, "G3", None, "E3", None, None, None] * 4
    bass_seq = ["A2", None, "A2", None, "F3", None, "F3", None,
                "G3", None, "G3", None, "E3", None, "E3", None] * 4

    def pack_cell(sample_idx, period, eff=0, param=0):
        return bytes([
            (sample_idx & 0xF0) | ((period >> 8) & 0x0F),
            period & 0xFF,
            ((sample_idx & 0x0F) << 4) | (eff & 0x0F),
            param & 0xFF
        ])

    pattern = bytearray()
    for row in range(64):
        l_note = lead_seq[row]
        b_note = bass_seq[row]
        pattern += pack_cell(1 if l_note else 0, P[l_note])
        pattern += pack_cell(2 if b_note else 0, P[b_note])
        pattern += pack_cell(3 if (row % 4 == 2) else 0, 214 if (row % 4 == 2) else 0)
        pattern += pack_cell(0, 0, 0xF, 7) if row == 0 else pack_cell(0, 0)

    with open(path, "wb") as f:
        f.write(header + pattern + sq_wave + saw_wave + noise)

generate_battle_mod()
print("All v4 16-bit GBA sprites, zone backgrounds, SFX, and BGM generated successfully!")
