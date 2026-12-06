"""Built-in dense multi-theme tattoo preset packs for NBA 2K22 with UV and quantization checks."""

from __future__ import annotations

from copy import deepcopy
import math
from typing import Any

MAX_TATTOO_SLOTS = 100
MIN_SCALE = 0.1
MAX_SCALE = 5.0
TATTOO_MAX_ID = 1163

ZONE_NAMES: dict[int, str] = {
    0: "left_arm",
    1: "right_arm",
    2: "chest",
    3: "back",
    4: "left_leg",
    5: "right_leg",
    6: "head_neck",
}
ZONE_BY_NAME: dict[str, int] = {name: zid for zid, name in ZONE_NAMES.items()}
_ZONE_ALIASES: dict[str, int] = {
    **ZONE_BY_NAME,
    "leftarm": 0,
    "rightarm": 1,
    "leftleg": 4,
    "rightleg": 5,
    "neck": 6,
    "head": 6,
    "headneck": 6,
}

# Verified NBA 2K22 default zone transforms (NBA2K22.exe 0x1413a13dd..0x1413a1457)
ZONE_DEFAULTS: dict[int, tuple[float, float, float]] = {
    0: (0.21, -0.27, 0.40),
    1: (0.13, -0.27, 0.40),
    2: (0.00, 0.00, 0.25),
    3: (0.00, 0.00, 0.25),
    4: (-0.09, -0.16, 0.30),
    5: (-0.09, -0.16, 0.30),
    6: (-0.47, 0.31, 0.25),
}

# Verified NBA 2K22 native GPU compositor shader color-style modes
# (NBA2K22.exe 0x1424ab6c0..0x1424ab6f8, stored in TattooSlotRaw.rot_zone bits 28..31)
TATTOO_COLOR_STYLES: dict[int, tuple[str, str]] = {
    0: ("color", "Full Color"),
    1: ("bw", "Black & White"),
    2: ("grayscale", "Grayscale"),
    3: ("color_faded", "Color (Faded)"),
    4: ("bw_faded", "Black & White (Faded)"),
    5: ("tint_blue", "Blue Tint"),
    6: ("tint_red", "Red Tint"),
    7: ("tint_green", "Green Tint"),
}
_COLOR_STYLE_ALIASES: dict[str, int] = {
    "color": 0,
    "full_color": 0,
    "fullcolor": 0,
    "bw": 1,
    "b&w": 1,
    "black_white": 1,
    "blackwhite": 1,
    "black_&_white": 1,
    "grayscale": 2,
    "greyscale": 2,
    "gray": 2,
    "grey": 2,
    "blackwork": 2,
    "color_faded": 3,
    "faded_color": 3,
    "bw_faded": 4,
    "faded_bw": 4,
    "grayscale_faded": 4,
    "greyscale_faded": 4,
    "tint_blue": 5,
    "blue": 5,
    "tint_red": 6,
    "red": 6,
    "tint_green": 7,
    "green": 7,
}
_PRESET_STYLE_DEFAULT_COLOR_STYLE: dict[str, int] = {
    "color": 0,
    "greyscale": 2,
    "blackwork": 2,
}


def resolve_tattoo_color_style(value: int | str | None, *, default: int = 0) -> int:
    """Normalize a tattoo color-style ID or alias to NBA 2K22 shader index 0..7."""
    if isinstance(default, bool) or not isinstance(default, int) or not (0 <= default <= 7):
        raise ValueError(f"Invalid default tattoo color style: {default!r}")
    if isinstance(value, bool):
        raise ValueError(f"Invalid tattoo color style: {value!r}")
    if value is None:
        return default
    if isinstance(value, int):
        if 0 <= value <= 7:
            return value
        raise ValueError(f"Tattoo color style {value} out of range (expected 0..7)")

    token = str(value).strip().lower().lstrip("_").replace("-", "_").replace(" ", "_")
    if token in ("", "auto", "default"):
        return default
    if token in _COLOR_STYLE_ALIASES:
        return _COLOR_STYLE_ALIASES[token]
    try:
        idx = int(token, 10)
    except ValueError as exc:
        valid = ", ".join(k for k, _ in TATTOO_COLOR_STYLES.values())
        raise ValueError(f"Unknown tattoo color style {value!r}. Valid styles: {valid} (or 0..7)") from exc
    if 0 <= idx <= 7:
        return idx
    raise ValueError(f"Tattoo color style {idx} out of range (expected 0..7)")


def list_tattoo_color_styles() -> list[dict[str, Any]]:
    """Return ordered metadata for NBA 2K22's 8 native GPU shader tattoo color styles."""
    return [
        {"id": sid, "key": key, "label": label}
        for sid, (key, label) in TATTOO_COLOR_STYLES.items()
    ]

# Manifest-verified NBA 2K22 artwork tattoo IDs (NBA2K22.exe table 0x14377ff20 + NBA 2K22/manifest).
# Missing asset IDs such as 143 (reaper_BW) and 1133..1136 are intentionally excluded.
NBA2K22_ART_CATALOG: dict[int, tuple[str, str]] = {
    1: ("tattoo_americangraffiti_greyscale", "American Graffiti"),
    2: ("tattoo_cali_greyscale", "Cali Script"),
    3: ("tattoo_cobra_01_color", "Cobra 1 Color"),
    4: ("tattoo_dragon_01_color", "Dragon 1 Color"),
    5: ("tattoo_dragon_03_color", "Dragon 3 Color"),
    6: ("tattoo_dragon_sleeve_01_color", "Dragon Sleeve 1 Color"),
    7: ("tattoo_girl_01_color", "Girl 1 Color"),
    8: ("tattoo_girl_05_greyscale", "Girl 5"),
    9: ("tattoo_girl_06_greyscale", "Girl 6"),
    10: ("tattoo_girl_08_greyscale", "Girl 8"),
    11: ("tattoo_girl_reaper_greyscale", "Girl Reaper"),
    12: ("tattoo_girl_rose_bandana_greyscale", "Girl Rose Bandana"),
    13: ("tattoo_hands_greyscale", "Praying Hands"),
    14: ("tattoo_hannya_04_color", "Hannya 4 Color"),
    15: ("tattoo_icecreamcone_color", "Ice Cream Cone Color"),
    16: ("tattoo_japanese_demon_04_color", "Japanese Demon 4 Color"),
    17: ("tattoo_japanese_demon_05_color", "Japanese Demon 5 Color"),
    18: ("tattoo_larryobrientrophy_greyscale", "Championship Trophy"),
    19: ("tattoo_leaves_moon_greyscale", "Leaves & Moon"),
    20: ("tattoo_mandala_01_greyscale", "Mandala 1"),
    21: ("tattoo_masks_greyscale", "Drama Masks"),
    22: ("tattoo_mustacheguy_greyscale", "Mustache Portrait"),
    23: ("tattoo_peekaboo_greyscale", "Peekaboo Portrait"),
    24: ("tattoo_reaper_greyscale", "Grim Reaper"),
    25: ("tattoo_roses_01_color", "Roses 1 Color"),
    26: ("tattoo_rose_02_greyscale", "Rose 2"),
    27: ("tattoo_rose_04_color", "Rose 4 Color"),
    28: ("tattoo_sacred_geometry_01_greyscale", "Sacred Geometry 1"),
    29: ("tattoo_sacred_geometry_02_greyscale", "Sacred Geometry 2"),
    30: ("tattoo_sacred_geometry_03_greyscale", "Sacred Geometry 3"),
    31: ("tattoo_snake_skull_book_greyscale", "Snake, Skull & Book"),
    32: ("tattoo_spider_01_color", "Spider 1 Color"),
    33: ("tattoo_tiger_03_color", "Tiger 3 Color"),
    34: ("tattoo_tiger_04_greyscale", "Tiger 4"),
    35: ("tattoo_yamajijii_color", "Yamajijii Color"),
    37: ("anchor", "Anchor"),
    38: ("animal_bear", "Bear"),
    39: ("animal_crocodile", "Crocodile"),
    40: ("animal_crow", "Crow"),
    41: ("animal_pitbull", "Pitbull"),
    42: ("animal_shark", "Shark"),
    43: ("animal_stallion", "Stallion"),
    44: ("animal_tarantula", "Tarantula"),
    45: ("animal_wolf1", "Wolf 1"),
    46: ("animal_wolf2", "Wolf 2"),
    47: ("animal_dove", "Dove"),
    48: ("animal_lion01", "Lion 1"),
    49: ("animal_lion02", "Lion 2"),
    50: ("animal_trex", "T-Rex"),
    51: ("ankh", "Ankh"),
    52: ("arm_band1", "Arm Band 1"),
    53: ("arm_band3", "Arm Band 3"),
    54: ("arm_band_2", "Arm Band 2"),
    55: ("ball_boom", "Boom Basketball"),
    56: ("ball_cracked", "Cracked Basketball"),
    57: ("ball_eye", "All-Seeing Basketball"),
    58: ("ball_fire", "Flaming Basketball"),
    59: ("ball_hands", "Ball in Hands"),
    60: ("ball_lizard", "Lizard Basketball"),
    61: ("ball_moon", "Moon Basketball"),
    62: ("ball_music", "Music Basketball"),
    63: ("ball_night", "Night Basketball"),
    64: ("ball_skull", "Skull Ball"),
    65: ("ball_texas", "Texas Basketball"),
    66: ("ball_winged", "Winged Basketball"),
    67: ("barbed_wire", "Barbed Wire"),
    69: ("book", "Open Book"),
    74: ("celtic_knot", "Celtic Knot"),
    75: ("city_atlanta", "City Atlanta"),
    76: ("city_bay_area", "City Bay Area"),
    77: ("city_chicago", "City Chicago"),
    78: ("city_houstan", "City Houston"),
    79: ("city_la", "City Los Angeles"),
    80: ("city_ny", "City New York"),
    81: ("city_seattle", "City Seattle"),
    82: ("city_shanghai", "City Shanghai"),
    83: ("city_sydney", "City Sydney"),
    84: ("city_toronto", "City Toronto"),
    86: ("clouds", "Storm Clouds"),
    87: ("compass", "Compass"),
    88: ("compass1", "Compass 1"),
    89: ("compass2", "Compass 2"),
    90: ("crown", "Crown"),
    91: ("day_of_dead", "Day of the Dead"),
    92: ("double_wings", "Double Wings"),
    93: ("dragon2", "Dragon 2"),
    94: ("dragon3", "Dragon 3"),
    95: ("dream_catcher", "Dream Catcher"),
    97: ("enso_circle", "Enso Circle"),
    98: ("eye_of_horus", "Eye of Horus"),
    99: ("flames", "Flames"),
    100: ("geometric01", "Geometric Pattern"),
    104: ("hip_hop_girl", "Pinup Girl"),
    106: ("interstate_sign", "Interstate Shield"),
    108: ("kanji_crazy", "Kanji: Crazy"),
    109: ("kanji_destiny", "Kanji: Destiny"),
    110: ("kanji_faith", "Kanji: Faith"),
    111: ("kanji_fire", "Kanji: Fire"),
    112: ("kanji_force", "Kanji: Force"),
    113: ("kanji_heart", "Kanji: Heart"),
    114: ("kanji_honor", "Kanji: Honor"),
    115: ("kanji_life", "Kanji: Life"),
    116: ("kanji_peace", "Kanji: Peace"),
    117: ("kanji_power", "Kanji: Power"),
    121: ("lion_africa", "Lion Africa"),
    122: ("lion_crown", "Crowned Lion 1"),
    123: ("lion_crown2", "Crowned Lion 2"),
    124: ("lion_crown3", "Crowned Lion 3"),
    127: ("moon", "Crescent Moon"),
    130: ("octopus", "Octopus"),
    131: ("ourobos_yingyang", "Ouroboros Yin-Yang"),
    132: ("owl_extended", "Owl Extended"),
    133: ("owl_small", "Owl Small"),
    135: ("panther01", "Panther"),
    137: ("parchement", "Scroll Parchment"),
    138: ("pheonix", "Phoenix"),
    140: ("pitbull", "Pitbull Crest"),
    141: ("playing_cards", "Playing Cards"),
    144: ("reaper_color", "Reaper Color"),
    146: ("rose_dice_clock", "Rose, Dice & Clock"),
    147: ("rose_points", "Rose & Points"),
    148: ("scratches01", "Claw Scratches"),
    150: ("skull_stripe", "Skull Stripe"),
    151: ("skull_wings", "Skull Wings"),
    152: ("sleeve_armor", "Sleeve Armor"),
    153: ("sleeve_basketball", "Sleeve Basketball"),
    154: ("sleeve_big_cat", "Sleeve Big Cat"),
    155: ("sleeve_biomech", "Sleeve Biomech"),
    156: ("sleeve_dinosaur01", "Sleeve Dinosaur 1"),
    157: ("sleeve_dinosaur02", "Sleeve Dinosaur 2"),
    158: ("sleeve_dragon", "Sleeve Dragon"),
    159: ("sleeve_filler_color", "Sleeve Filler Color"),
    160: ("sleeve_flames", "Sleeve Flames"),
    161: ("sleeve_graphic_basketball", "Sleeve Graphic Basketball"),
    162: ("sleeve_greek_gods", "Sleeve Greek Gods"),
    163: ("sleeve_hawaiian", "Sleeve Hawaiian"),
    164: ("sleeve_labyrinth", "Sleeve Labyrinth"),
    165: ("sleeve_lightning", "Sleeve Lightning"),
    166: ("sleeve_lion01", "Sleeve Lion 1"),
    167: ("sleeve_lion02", "Sleeve Lion 2"),
    168: ("sleeve_mashup", "Sleeve Flash Mashup"),
    169: ("sleeve_mask", "Sleeve Masks"),
    170: ("sleeve_monster", "Sleeve Monster"),
    171: ("sleeve_numbers", "Sleeve Jersey Numbers"),
    172: ("sleeve_oceanic", "Sleeve Oceanic Waves"),
    173: ("sleeve_script01", "Sleeve Script 1"),
    174: ("sleeve_script02", "Sleeve Script 2"),
    175: ("sleeve_snake", "Sleeve Snake"),
    176: ("sleeve_strong_female01", "Sleeve Portrait 1"),
    177: ("sleeve_strong_female02", "Sleeve Portrait 2"),
    178: ("sleeve_tribal", "Sleeve Tribal"),
    179: ("sleeve_wing", "Sleeve Wing"),
    180: ("spider_web", "Spider Web"),
    183: ("star_hollow", "Star Hollow"),
    184: ("star_soft", "Star Soft"),
    185: ("star_solid", "Star Solid"),
    187: ("sun_and_moon", "Sun & Moon"),
    189: ("tiger", "Tiger"),
    192: ("tribal_1", "Tribal 1"),
    193: ("tribal_2", "Tribal 2"),
    194: ("tribal_3", "Tribal 3"),
    195: ("tribal_4", "Tribal 4"),
    196: ("tribal_5", "Tribal 5"),
    198: ("wings_angel", "Angel Wings"),
    199: ("wings_bat", "Bat Wings"),
    201: ("woman", "Pinup Silhouette"),
    202: ("word_beast", "Script: Beast"),
    203: ("word_believe", "Script: Believe"),
    204: ("word_blessed", "Script: Blessed"),
    205: ("word_blessed2", "Script: Blessed 2"),
    206: ("word_champion", "Script: Champion"),
    207: ("word_chosen", "Script: Chosen"),
    208: ("word_courage_grace", "Script: Courage & Grace"),
    209: ("word_faith", "Script: Faith"),
    210: ("word_family", "Script: Family"),
    211: ("word_king", "Script: King"),
    212: ("word_legend", "Script: Legend"),
    213: ("word_love", "Script: Love"),
    214: ("word_loyalty", "Script: Loyalty"),
    215: ("word_respect", "Script: Respect"),
    216: ("year_dog", "Zodiac Dog"),
    217: ("year_dragon", "Zodiac Dragon"),
    218: ("year_goat", "Zodiac Goat"),
    219: ("year_horse", "Zodiac Horse"),
    220: ("year_monkey", "Zodiac Monkey"),
    221: ("year_ox", "Zodiac Ox"),
    222: ("year_pig", "Zodiac Pig"),
    223: ("year_rabbit", "Zodiac Rabbit"),
    224: ("year_rat", "Zodiac Rat"),
    225: ("year_rooster", "Zodiac Rooster"),
    226: ("year_snake", "Zodiac Snake"),
    227: ("word_strength", "Script: Strength"),
    228: ("year_tiger", "Zodiac Tiger"),
    229: ("word_unstoppable", "Script: Unstoppable"),
}

# Verified tight UV alpha bounds for shared 2K-series textures; unlisted IDs default to (0.0, 1.0, 0.0, 1.0).
TATTOO_ALPHA_BBOXES: dict[int, tuple[float, float, float, float]] = {
    1: (0.04, 0.94, 0.01, 0.99),   # tattoo_americangraffiti_greyscale
    2: (0.07, 0.84, 0.01, 0.97),   # tattoo_cali_greyscale
    3: (0.18, 0.79, 0.04, 0.97),   # tattoo_cobra_01_color
    4: (0.01, 0.98, 0.02, 0.98),   # tattoo_dragon_01_color
    5: (0.22, 0.79, 0.04, 0.97),   # tattoo_dragon_03_color
    6: (0.21, 0.86, 0.01, 1.00),   # tattoo_dragon_sleeve_01_color
    7: (0.03, 0.97, 0.02, 0.99),   # tattoo_girl_01_color
    8: (0.02, 0.93, 0.01, 0.99),   # tattoo_girl_05_greyscale
    9: (0.02, 0.99, 0.00, 0.99),   # tattoo_girl_06_greyscale
    10: (0.21, 0.80, 0.01, 0.99),  # tattoo_girl_08_greyscale
    11: (0.19, 0.85, 0.02, 0.98),  # tattoo_girl_reaper_greyscale
    12: (0.21, 0.87, 0.02, 0.97),  # tattoo_girl_rose_bandana_greyscale
    13: (0.20, 0.83, 0.03, 0.97),  # tattoo_hands_greyscale
    14: (0.04, 0.94, 0.02, 0.98),  # tattoo_hannya_04_color
    16: (0.01, 0.97, 0.02, 1.00),  # tattoo_japanese_demon_04_color
    17: (0.03, 0.97, 0.02, 0.97),  # tattoo_japanese_demon_05_color
    19: (0.12, 0.90, 0.12, 0.92),  # tattoo_leaves_moon_greyscale
    20: (0.01, 0.99, 0.01, 0.98),  # tattoo_mandala_01_greyscale
    21: (0.05, 0.93, 0.05, 0.98),  # tattoo_masks_greyscale
    23: (0.15, 0.85, 0.02, 0.99),  # tattoo_peekaboo_greyscale
    24: (0.11, 0.82, 0.01, 1.00),  # tattoo_reaper_greyscale
    25: (0.07, 0.96, 0.07, 0.91),  # tattoo_roses_01_color
    26: (0.09, 0.88, 0.07, 0.91),  # tattoo_rose_02_greyscale
    27: (0.09, 0.99, 0.00, 0.99),  # tattoo_rose_04_color
    28: (0.25, 0.77, 0.01, 0.99),  # tattoo_sacred_geometry_01_greyscale
    30: (0.12, 0.87, 0.02, 0.99),  # tattoo_sacred_geometry_03_greyscale
    31: (0.14, 0.87, 0.05, 0.93),  # tattoo_snake_skull_book_greyscale
    33: (0.15, 0.86, 0.00, 1.00),  # tattoo_tiger_03_color
    34: (0.18, 0.80, 0.06, 0.99),  # tattoo_tiger_04_greyscale
    35: (0.07, 0.90, 0.03, 0.99),  # tattoo_yamajijii_color
    38: (0.02, 0.97, 0.15, 0.84),  # animal_bear
    40: (0.00, 1.00, 0.05, 0.97),  # animal_crow
    41: (0.03, 0.98, 0.17, 0.88),  # animal_pitbull
    44: (0.02, 0.99, 0.05, 0.93),  # animal_tarantula
    45: (0.03, 0.93, 0.04, 0.97),  # animal_wolf1
    46: (0.01, 0.93, 0.03, 0.96),  # animal_wolf2
    74: (0.04, 0.96, 0.04, 0.96),  # celtic_knot
    88: (0.15, 0.88, 0.04, 0.94),  # compass1
    91: (0.11, 0.95, 0.03, 0.97),  # day_of_dead
    97: (0.02, 0.97, 0.03, 0.99),  # enso_circle
    131: (0.10, 0.89, 0.09, 0.91), # ourobos_yingyang
    141: (0.11, 0.95, 0.02, 0.94), # playing_cards
    151: (0.09, 0.92, 0.06, 0.94), # skull_wings
    180: (0.01, 0.99, 0.02, 0.98), # spider_web
    196: (0.17, 0.97, 0.06, 0.96), # tribal_5
}

TATTOO_PRESET_SCOPES: dict[str, dict[str, Any]] = {
    "upper_body": {
        "id": "upper_body",
        "label": "Upper Body",
        "zones": ("chest", "back", "left_arm", "right_arm", "head_neck"),
        "default_clear_existing": True,
        "description": "Chest & stomach, full back, dual arm sleeves, and lower neck collar (65 slots).",
    },
    "full_body": {
        "id": "full_body",
        "label": "Full Body + Legs",
        "zones": ("chest", "back", "left_arm", "right_arm", "head_neck", "left_leg", "right_leg"),
        "default_clear_existing": True,
        "description": "Full upper-body bodysuit plus dual full leg sleeves (95 slots).",
    },
    "sleeves_only": {
        "id": "sleeves_only",
        "label": "Sleeves Only",
        "zones": ("left_arm", "right_arm"),
        "default_clear_existing": True,
        "description": "Dual full arm sleeves from deltoid to wrist (30 slots).",
    },
    "legs_addon": {
        "id": "legs_addon",
        "label": "+ Add Legs",
        "zones": ("left_leg", "right_leg"),
        "default_clear_existing": False,
        "description": "Dual full leg sleeves (thigh to ankle); appends without clearing upper-body tattoos (30 slots).",
    },
}

_SCOPE_ALIASES: dict[str, str] = {
    "": "upper_body",
    "upper_body": "upper_body",
    "upper": "upper_body",
    "default": "upper_body",
    "full_body": "full_body",
    "full": "full_body",
    "all": "full_body",
    "sleeves_only": "sleeves_only",
    "sleeves": "sleeves_only",
    "arms": "sleeves_only",
    "arms_only": "sleeves_only",
    "legs_addon": "legs_addon",
    "legs": "legs_addon",
    "legs_only": "legs_addon",
}

_WRAP_ZONES = frozenset({0, 1, 4, 5, 6})
_TORSO_ZONES = frozenset({2, 3})
_MIN_DENSE_CENTER_DIST = 0.45

_CHEST_POSITION_LABELS: tuple[str, ...] = (
    "Upper Left Chest",
    "Upper Right Chest",
    "Left Pectoral",
    "Right Pectoral",
    "Left Upper Ribs",
    "Right Upper Ribs",
    "Left Lower Oblique",
    "Right Lower Oblique",
    "Upper Left Bridge",
    "Upper Right Bridge",
    "Lower Left Bridge",
    "Lower Right Bridge",
    "Solar Plexus Seam",
    "Upper Center Chest",
    "Center Chest",
    "Center Stomach",
)

_BACK_POSITION_LABELS: tuple[str, ...] = (
    "Upper Left Back",
    "Upper Right Back",
    "Mid Left Back",
    "Mid Right Back",
    "Left Lower-Mid Back",
    "Right Lower-Mid Back",
    "Left Lower Back",
    "Right Lower Back",
    "Left Traps",
    "Right Traps",
    "Mid-Spine Bridge",
    "Upper Spine",
    "Center Backpiece",
    "Lower Center Back",
)

_LIMB_ARM_POSITIONS: tuple[str, ...] = (
    "Shoulder 1",
    "Shoulder 2",
    "Shoulder 3",
    "Upper Arm 1",
    "Upper Arm 2",
    "Upper Arm 3",
    "Mid Arm 1",
    "Mid Arm 2",
    "Mid Arm 3",
    "Upper Forearm 1",
    "Upper Forearm 2",
    "Upper Forearm 3",
    "Lower Forearm 1",
    "Lower Forearm 2",
    "Wrist Outer",
)

_LIMB_LEG_POSITIONS: tuple[str, ...] = (
    "Upper Thigh Front",
    "Upper Thigh Outer",
    "Upper Thigh Inner",
    "Mid Thigh Outer",
    "Mid Thigh Inner-Back",
    "Mid Thigh Front-Inner",
    "Knee Front",
    "Knee Outer",
    "Knee Inner",
    "Upper Calf Outer",
    "Upper Calf Back",
    "Upper Shin Inner",
    "Ankle Front",
    "Ankle Outer",
    "Ankle Inner",
)

_NECK_POSITION_LABELS: tuple[str, ...] = (
    "Left Back Neck",
    "Left Side Neck",
    "Front Throat Collar",
    "Right Side Neck",
    "Right Back Neck",
)


def _clamp(val: float, lo: float, hi: float) -> float:
    return max(lo, min(hi, float(val)))


def resolve_tattoo_zone(zone: int | str) -> int:
    """Normalize an integer or named body zone into NBA 2K22's zone index `0..6`."""
    if isinstance(zone, bool):
        raise ValueError(f"Invalid tattoo zone: {zone!r}")
    if isinstance(zone, int):
        if zone in ZONE_NAMES:
            return zone
        raise ValueError(f"Tattoo zone {zone} out of range (expected 0..6)")
    token = str(zone).strip().lower().replace("-", "_").replace(" ", "_")
    if token.isdigit():
        zid = int(token)
        if zid in ZONE_NAMES:
            return zid
    if token in _ZONE_ALIASES:
        return _ZONE_ALIASES[token]
    valid = ", ".join(ZONE_NAMES.values())
    raise ValueError(f"Unknown tattoo zone {zone!r}. Valid zones: {valid}")


def validate_tattoo_id(tattoo_id: int | str) -> int:
    """Validate that `tattoo_id` exists in the manifest-verified NBA 2K22 art catalog."""
    try:
        tid = int(tattoo_id)
    except (TypeError, ValueError) as exc:
        raise ValueError(f"Invalid tattoo ID: {tattoo_id!r}") from exc
    if tid not in NBA2K22_ART_CATALOG:
        raise ValueError(f"Tattoo ID {tid} is not in NBA2K22_ART_CATALOG (manifest-verified art IDs only)")
    return tid


def resolve_tattoo_preset_scope(scope: str | None) -> str:
    """Normalize a preset scope alias to a canonical key in `TATTOO_PRESET_SCOPES`."""
    if scope is None:
        return "upper_body"
    normalized = str(scope).strip().lower().replace("-", "_").replace(" ", "_")
    if normalized in _SCOPE_ALIASES:
        return _SCOPE_ALIASES[normalized]
    valid = ", ".join(TATTOO_PRESET_SCOPES)
    raise ValueError(f"Unknown tattoo preset scope {scope!r}. Valid scopes: {valid}")


def quantize_coord(value: float) -> float:
    """Replicate NBA2K22.exe uint8 position quantization (0x140ec3f40 / 0x140ec3e10)."""
    q = round((float(value) + 1.0) * 127.5)
    q = max(0, min(255, q))
    return q / 255.0 * 2.0 - 1.0


def quantize_scale(value: float) -> float:
    """Replicate NBA2K22.exe uint8 scale quantization in [0.1, 5.0] (0x140ec40d0 / 0x140ec3ef0)."""
    q = round((float(value) - MIN_SCALE) * (255.0 / (MAX_SCALE - MIN_SCALE)))
    q = max(0, min(255, q))
    return q * ((MAX_SCALE - MIN_SCALE) / 255.0) + MIN_SCALE


def quantize_rotation(deg: float) -> float:
    """Replicate NBA2K22.exe rotation quantization in [0, 360) (0x140ec4040 / 0x140ec3ea0)."""
    wrapped = float(deg) % 360.0
    u16 = int(round(wrapped * (65536.0 / 360.0))) & 0xFFFF
    q = math.floor(u16 * (255.0 / 65536.0))
    q = max(0, min(255, q))
    u16_back = int(q * (65536.0 / 255.0) + 0.5)
    return u16_back * (360.0 / 65536.0)


def _zone_y_multiplier(zone_id: int) -> float:
    """Return vertical UV scale multiplier for torso vs limb vs head/neck compositors."""
    if zone_id in (0, 1, 4, 5):
        return 0.5
    if zone_id == 6:
        return 2.0
    return 4.0


def _limb_scale(tid: int, base_scale: float, *, max_scale: float) -> float:
    """Compensate arm/leg scale for narrow sleeve textures without distorting wide tiles."""
    u0, u1, _, _ = TATTOO_ALPHA_BBOXES.get(tid, (0.0, 1.0, 0.0, 1.0))
    width = u1 - u0
    if width < 0.72:
        return round(min(max_scale, base_scale * 0.90 / max(width, 0.45)), 2)
    return base_scale


def _art_label(tid: int) -> str:
    entry = NBA2K22_ART_CATALOG.get(tid)
    if entry is not None:
        return entry[1]
    return f"Tattoo {tid}"


def _build_bodysuit_tattoos(
    *,
    chest_ids: tuple[int, ...],
    back_ids: tuple[int, ...],
    left_arm_ids: tuple[int, ...],
    right_arm_ids: tuple[int, ...],
    neck_ids: tuple[int, ...],
    left_leg_ids: tuple[int, ...],
    right_leg_ids: tuple[int, ...],
    arm_scale: float = 0.56,
    leg_scale: float = 0.62,
    neck_scale: float = 0.26,
    flank_scale: float = 0.19,
) -> tuple[dict[str, Any], ...]:
    """Assemble a 95-slot dense full-body layout (chest 16, back 14, arms 30, neck 5, legs 30)."""
    flank_x = 0.30
    chest_geom = (
        (-flank_x, -0.78, flank_scale, 0.0, "base"),
        (flank_x, -0.78, flank_scale, 0.0, "base"),
        (-flank_x, -0.26, flank_scale, 0.0, "base"),
        (flank_x, -0.26, flank_scale, 0.0, "base"),
        (-flank_x, 0.24, flank_scale, 0.0, "base"),
        (flank_x, 0.24, flank_scale, 0.0, "base"),
        (-flank_x, 0.72, round(flank_scale - 0.01, 2), 0.0, "base"),
        (flank_x, 0.72, round(flank_scale - 0.01, 2), 0.0, "base"),
        (-0.14, -0.56, 0.15, 15.0, "base"),
        (0.14, -0.56, 0.15, 345.0, "base"),
        (-0.14, 0.24, 0.16, 345.0, "base"),
        (0.14, 0.24, 0.16, 15.0, "base"),
        (0.00, 0.22, 0.14, 0.0, "base"),
        (0.00, -0.98, 0.20, 0.0, "hero"),
        (0.00, -0.18, 0.20, 0.0, "hero"),
        (0.00, 0.62, 0.20, 0.0, "hero"),
    )
    back_geom = (
        (-flank_x, -0.76, flank_scale, 0.0, "base"),
        (flank_x, -0.76, flank_scale, 0.0, "base"),
        (-flank_x, -0.24, flank_scale, 0.0, "base"),
        (flank_x, -0.24, flank_scale, 0.0, "base"),
        (-flank_x, 0.26, flank_scale, 0.0, "base"),
        (flank_x, 0.26, flank_scale, 0.0, "base"),
        (-flank_x, 0.72, round(flank_scale - 0.01, 2), 0.0, "base"),
        (flank_x, 0.72, round(flank_scale - 0.01, 2), 0.0, "base"),
        (-0.14, -0.76, 0.15, 0.0, "base"),
        (0.14, -0.76, 0.15, 0.0, "base"),
        (0.00, 0.12, 0.16, 0.0, "base"),
        (0.00, -0.98, 0.12, 0.0, "hero"),
        (0.00, -0.24, 0.24, 0.0, "hero"),
        (0.00, 0.66, 0.19, 0.0, "hero"),
    )
    left_arm_xy = (
        (0.21, -0.78), (0.88, -0.78), (-0.46, -0.78),
        (0.54, -0.57), (-0.79, -0.57), (-0.13, -0.57),
        (0.21, -0.36), (0.88, -0.36), (-0.46, -0.36),
        (0.54, -0.15), (-0.79, -0.15), (-0.13, -0.15),
        (0.21, 0.06), (0.88, 0.06), (-0.46, 0.06),
    )
    right_arm_xy = (
        (0.13, -0.78), (0.80, -0.78), (-0.54, -0.78),
        (0.46, -0.57), (-0.87, -0.57), (-0.21, -0.57),
        (0.13, -0.36), (0.80, -0.36), (-0.54, -0.36),
        (0.46, -0.15), (-0.87, -0.15), (-0.21, -0.15),
        (0.13, 0.06), (0.80, 0.06), (-0.54, 0.06),
    )
    neck_geom = (
        (-0.80, 0.42, neck_scale),
        (-0.40, 0.40, round(neck_scale - 0.01, 2)),
        (0.00, 0.44, round(neck_scale - 0.03, 2)),
        (0.40, 0.40, round(neck_scale - 0.01, 2)),
        (0.80, 0.42, neck_scale),
    )
    leg_xy = (
        (0.00, -0.46), (0.67, -0.46), (-0.67, -0.46),
        (0.33, -0.19), (-1.00, -0.19), (-0.33, -0.19),
        (0.00, 0.08), (0.67, 0.08), (-0.67, 0.08),
        (0.33, 0.35), (-1.00, 0.35), (-0.33, 0.35),
        (0.00, 0.62), (0.67, 0.62), (-0.67, 0.62),
    )

    slots: list[dict[str, Any]] = []
    for tid, (x, y, s, rot, role), pos_lbl in zip(chest_ids, chest_geom, _CHEST_POSITION_LABELS):
        slots.append({
            "zone": "chest",
            "tattoo_id": tid,
            "x": x,
            "y": y,
            "scale": s,
            "rotation": rot,
            "role": role,
            "label": f"{_art_label(tid)} ({pos_lbl})",
        })
    for tid, (x, y, s, rot, role), pos_lbl in zip(back_ids, back_geom, _BACK_POSITION_LABELS):
        slots.append({
            "zone": "back",
            "tattoo_id": tid,
            "x": x,
            "y": y,
            "scale": s,
            "rotation": rot,
            "role": role,
            "label": f"{_art_label(tid)} ({pos_lbl})",
        })
    for zone_name, side_lbl, xy_list, id_list in (
        ("left_arm", "Left", left_arm_xy, left_arm_ids),
        ("right_arm", "Right", right_arm_xy, right_arm_ids),
    ):
        for tid, (x, y), pos_lbl in zip(id_list, xy_list, _LIMB_ARM_POSITIONS):
            s = _limb_scale(tid, arm_scale, max_scale=0.68)
            slots.append({
                "zone": zone_name,
                "tattoo_id": tid,
                "x": x,
                "y": y,
                "scale": s,
                "rotation": 0.0,
                "role": "base",
                "label": f"{_art_label(tid)} ({side_lbl} {pos_lbl})",
            })
    for tid, (x, y, s), pos_lbl in zip(neck_ids, neck_geom, _NECK_POSITION_LABELS):
        slots.append({
            "zone": "head_neck",
            "tattoo_id": tid,
            "x": x,
            "y": y,
            "scale": s,
            "rotation": 0.0,
            "role": "base",
            "label": f"{_art_label(tid)} ({pos_lbl})",
        })
    for zone_name, side_lbl, id_list in (
        ("left_leg", "Left", left_leg_ids),
        ("right_leg", "Right", right_leg_ids),
    ):
        for tid, (x, y), pos_lbl in zip(id_list, leg_xy, _LIMB_LEG_POSITIONS):
            s = _limb_scale(tid, leg_scale, max_scale=0.76)
            slots.append({
                "zone": zone_name,
                "tattoo_id": tid,
                "x": x,
                "y": y,
                "scale": s,
                "rotation": 0.0,
                "role": "base",
                "label": f"{_art_label(tid)} ({side_lbl} {pos_lbl})",
            })
    return tuple(slots)


TATTOO_PRESETS: tuple[dict[str, Any], ...] = (
    {
        "id": "japanese_irezumi_greyscale",
        "name": "Japanese Irezumi (Greyscale)",
        "subtitle": "Sumi-e Black & Grey Bodysuit • Dragons, Tiger 4, Phoenix & Kanji",
        "accent": "#64748b",
        "style": "greyscale",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Dragon 2, Enso Circle & Phoenix heroes over storm clouds and oceanic flow",
            "Full Back (14): Giant Dragon 3 & Tiger 4 centerpiece framed by Octopus & Kanji crests",
            "Dual Arm Sleeves (30): 5x3 staggered seamless black & grey irezumi sleeve wrap",
            "Neck Collar (5): Kanji Honor/Power & Enso throat collar cleanly below jawline",
            "Leg Sleeves Scope (30): Mid-thigh to ankle dragon, phoenix & oceanic leg wrap",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(86, 172, 93, 94, 19, 130, 131, 34, 86, 86, 172, 172, 109, 97, 93, 138),
            back_ids=(86, 172, 34, 130, 21, 19, 131, 217, 114, 117, 86, 97, 94, 34),
            left_arm_ids=(93, 86, 172, 94, 34, 138, 86, 130, 131, 172, 19, 21, 97, 114, 217),
            right_arm_ids=(94, 172, 86, 93, 138, 34, 130, 86, 19, 131, 172, 21, 97, 117, 228),
            neck_ids=(114, 86, 97, 172, 117),
            left_leg_ids=(93, 86, 172, 94, 34, 138, 86, 130, 131, 172, 19, 21, 97, 217, 228),
            right_leg_ids=(94, 172, 86, 93, 138, 34, 130, 86, 19, 131, 172, 21, 97, 226, 217),
            arm_scale=0.55,
            leg_scale=0.61,
            neck_scale=0.25,
            flank_scale=0.19,
        ),
    },
    {
        "id": "japanese_irezumi_color",
        "name": "Japanese Irezumi (Full Color)",
        "subtitle": "Vivid Yakuza Full Color • Hannya, Japanese Demons, Dragons & Tiger 3",
        "accent": "#ef4444",
        "style": "color",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Hannya 4 & Japanese Demon 4/5 Color heroes over full-color dragon panels",
            "Full Back (14): Oversized Dragon 3 & Tiger 3 Color backpiece with Yamajijii & Roses",
            "Dual Arm Sleeves (30): Seamless full-color Sleeve Dragon, Snake, Mask & Monster wrap",
            "Neck Collar (5): Kanji Fire, Hannya & Rose 4 Color throat band above collar",
            "Leg Sleeves Scope (30): Matching full-color Japanese demon, dragon & oceanic leg sleeves",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(159, 6, 4, 5, 158, 175, 3, 35, 159, 159, 172, 172, 111, 14, 16, 33),
            back_ids=(159, 6, 33, 3, 35, 169, 170, 25, 117, 114, 159, 27, 5, 17),
            left_arm_ids=(158, 159, 6, 14, 16, 17, 4, 33, 175, 3, 35, 169, 170, 25, 111),
            right_arm_ids=(175, 6, 159, 158, 17, 14, 5, 33, 16, 4, 169, 35, 170, 27, 117),
            neck_ids=(111, 14, 27, 16, 117),
            left_leg_ids=(158, 159, 6, 14, 16, 17, 4, 33, 175, 3, 35, 169, 170, 25, 27),
            right_leg_ids=(175, 6, 159, 158, 17, 14, 5, 33, 16, 4, 169, 35, 170, 27, 25),
            arm_scale=0.55,
            leg_scale=0.61,
            neck_scale=0.25,
            flank_scale=0.19,
        ),
    },
    {
        "id": "tribal_geometry_blackwork",
        "name": "Tribal & Sacred Geometry Blackwork",
        "subtitle": "Dense Polynesian & Mandala Blackwork • Tribal 1-5, Celtic Knot & Sacred Geometry",
        "accent": "#0f766e",
        "style": "blackwork",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Mandala 1, Sacred Geometry 1-3 & Eye of Horus over tribal flank armor",
            "Full Back (14): Giant Mandala & Sun & Moon centerpiece anchored by Celtic Knot & Tribal 5",
            "Dual Arm Sleeves (30): Seamless Sleeve Tribal, Hawaiian, Greek Gods & Labyrinth sleeves",
            "Neck Collar (5): Bold Mandala & Arm Band geometric throat collar",
            "Leg Sleeves Scope (30): Full Polynesian tribal & geometric leg armor from thigh to ankle",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(178, 163, 192, 193, 194, 195, 196, 100, 52, 53, 74, 51, 98, 20, 28, 187),
            back_ids=(178, 163, 29, 30, 74, 196, 192, 100, 52, 53, 28, 97, 20, 187),
            left_arm_ids=(178, 163, 20, 28, 74, 162, 164, 192, 194, 196, 29, 30, 52, 98, 51),
            right_arm_ids=(163, 178, 28, 20, 164, 74, 162, 193, 195, 196, 30, 29, 53, 51, 98),
            neck_ids=(196, 28, 20, 29, 192),
            left_leg_ids=(178, 163, 20, 28, 74, 162, 164, 192, 194, 196, 29, 30, 52, 98, 187),
            right_leg_ids=(163, 178, 28, 20, 164, 74, 162, 193, 195, 196, 30, 29, 53, 187, 97),
            arm_scale=0.62,
            leg_scale=0.68,
            neck_scale=0.28,
            flank_scale=0.19,
        ),
    },
    {
        "id": "chicano_street_greyscale",
        "name": "Chicano / West Coast Street (Black & Grey)",
        "subtitle": "LA Fine-Line Streetwear Ink • Graffiti, Bandana Girl, Praying Hands & Roses",
        "accent": "#94a3b8",
        "style": "greyscale",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Drama Masks, Praying Hands & Day of the Dead over LA script panels",
            "Full Back (14): Giant American Graffiti & Bandana Girl backpiece with Rose, Dice & Clock",
            "Dual Arm Sleeves (30): Seamless West Coast sleeves mixing portraits, roses, scripts & cards",
            "Neck Collar (5): Crown, Script & Drama Masks throat band below the jawline",
            "Leg Sleeves Scope (30): Full black & grey street collage from thigh to ankle",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(86, 173, 1, 2, 8, 9, 10, 22, 26, 26, 174, 174, 146, 21, 13, 91),
            back_ids=(86, 173, 12, 11, 23, 146, 141, 26, 204, 214, 147, 90, 1, 12),
            left_arm_ids=(1, 173, 12, 21, 13, 26, 86, 146, 8, 176, 141, 91, 174, 79, 204),
            right_arm_ids=(2, 174, 11, 13, 21, 26, 86, 141, 9, 177, 146, 23, 173, 214, 215),
            neck_ids=(215, 21, 90, 26, 204),
            left_leg_ids=(1, 173, 12, 21, 13, 26, 86, 146, 8, 176, 141, 91, 174, 210, 209),
            right_leg_ids=(2, 174, 11, 13, 21, 26, 86, 141, 9, 177, 146, 23, 173, 211, 212),
            arm_scale=0.56,
            leg_scale=0.62,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "predator_beast_greyscale",
        "name": "Predator / Wild Beast (Greyscale)",
        "subtitle": "Apex Black & Grey Fauna • Crowned Lions, Tiger 4, Panther & Timberwolves",
        "accent": "#475569",
        "style": "greyscale",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Crowned Lion, Panther & Tiger 4 heroes over wolf & bear flanks",
            "Full Back (14): Oversized Lion Crown backpiece flanked by Wolf 1/2, Pitbull & Shark",
            "Dual Arm Sleeves (30): Seamless Sleeve Lion, Big Cat, Scratches, Bear & Owl wrap",
            "Neck Collar (5): High-contrast predator crest (Panther, Scratches, Lion Crown, Beast)",
            "Leg Sleeves Scope (30): Dense black & grey apex predator collage on both legs",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(86, 148, 45, 46, 38, 42, 41, 39, 132, 133, 48, 49, 202, 122, 135, 34),
            back_ids=(86, 148, 34, 48, 45, 46, 38, 42, 202, 227, 49, 124, 123, 135),
            left_arm_ids=(166, 154, 135, 34, 45, 38, 148, 48, 122, 41, 42, 132, 40, 202, 227),
            right_arm_ids=(167, 154, 123, 46, 135, 39, 148, 49, 34, 42, 140, 132, 121, 229, 202),
            neck_ids=(202, 135, 122, 148, 227),
            left_leg_ids=(166, 154, 135, 34, 45, 38, 148, 48, 122, 41, 42, 132, 40, 50, 202),
            right_leg_ids=(167, 154, 123, 46, 135, 39, 148, 49, 34, 42, 140, 133, 121, 50, 229),
            arm_scale=0.57,
            leg_scale=0.64,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "predator_beast_color",
        "name": "Predator / Wild Beast (Full Color)",
        "subtitle": "Vibrant Full-Color Apex Fauna • Colored Tiger, Cobra, Dragons, Phoenix & Lightning",
        "accent": "#d97706",
        "style": "color",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Tiger 3 Color, Phoenix & Cobra 1 heroes over flames & lightning backdrop",
            "Full Back (14): Giant Dragon 3 & Tiger 3 Color centerpiece with Octopus & Spider 1 Color",
            "Dual Arm Sleeves (30): High-visibility court sleeves mixing Big Cat, Snake, Dragon & Flames",
            "Neck Collar (5): Saturated flame & beast collar cleanly framed above jersey neckline",
            "Leg Sleeves Scope (30): Full-color predator sleeves wrapping thigh, knee & calf",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(160, 165, 189, 130, 154, 166, 32, 45, 99, 99, 148, 148, 25, 138, 33, 3),
            back_ids=(160, 165, 138, 33, 189, 130, 32, 49, 99, 27, 166, 4, 5, 3),
            left_arm_ids=(154, 160, 33, 3, 4, 138, 165, 175, 166, 130, 32, 189, 99, 25, 45),
            right_arm_ids=(166, 165, 158, 33, 138, 3, 160, 5, 154, 32, 130, 175, 189, 27, 42),
            neck_ids=(99, 3, 138, 33, 160),
            left_leg_ids=(154, 160, 33, 3, 4, 138, 165, 175, 166, 130, 32, 189, 156, 25, 45),
            right_leg_ids=(166, 165, 158, 33, 138, 3, 160, 5, 154, 32, 130, 175, 189, 157, 27),
            arm_scale=0.57,
            leg_scale=0.64,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "dark_gothic_greyscale",
        "name": "Dark Gothic / Skull & Reaper (Black & Grey)",
        "subtitle": "Heavy Dark Ink Tapestry • Grim Reaper, Skull Wings, Bats & Spider Webs",
        "accent": "#7c3aed",
        "style": "greyscale",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Skull Wings, Grim Reaper & Snake Skull Book heroes over spider-web panels",
            "Full Back (14): Oversized Bat/Angel Wings & Girl Reaper backpiece with Barbed Wire traps",
            "Dual Arm Sleeves (30): Seamless gothic sleeves with Sleeve Armor, Biomech, Skulls & Cobwebs",
            "Neck Collar (5): Bat Wings, Skull & Spider Web throat collar cleanly below the jawline",
            "Leg Sleeves Scope (30): Heavy black-ink skull, reaper & arachnid full-leg collage",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(180, 67, 150, 64, 44, 40, 19, 86, 148, 148, 26, 26, 127, 151, 24, 31),
            back_ids=(180, 67, 24, 31, 150, 44, 40, 19, 92, 199, 151, 198, 199, 11),
            left_arm_ids=(152, 180, 24, 151, 31, 11, 155, 179, 170, 199, 44, 40, 67, 64, 150),
            right_arm_ids=(155, 180, 11, 24, 151, 31, 152, 179, 198, 170, 40, 44, 67, 150, 64),
            neck_ids=(180, 199, 151, 67, 24),
            left_leg_ids=(152, 180, 24, 151, 31, 11, 155, 179, 170, 199, 44, 40, 67, 64, 150),
            right_leg_ids=(155, 180, 11, 24, 151, 31, 152, 179, 198, 170, 40, 44, 67, 150, 19),
            arm_scale=0.58,
            leg_scale=0.64,
            neck_scale=0.27,
            flank_scale=0.19,
        ),
    },
    {
        "id": "american_traditional_color",
        "name": "American Traditional / Old School (Color)",
        "subtitle": "Vibrant Vintage Flash Patchwork • Anchor, Compasses, Roses, Reaper Color & Cards",
        "accent": "#2563eb",
        "style": "color",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Anchor, Compass & Day of the Dead Color centerpieces over old-school flash",
            "Full Back (14): Giant Reaper Color & Dream Catcher backpiece framed by Roses, Cards & Flames",
            "Dual Arm Sleeves (30): Dense vintage flash mashup with Roses, Pinups, Stars & Dice",
            "Neck Collar (5): Roses, Stars & Anchor Color throat collar above jersey neckline",
            "Leg Sleeves Scope (30): Full vintage color flash collage wrapping thigh, knee & ankle",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(159, 160, 25, 27, 141, 146, 99, 137, 185, 183, 147, 90, 88, 37, 87, 91),
            back_ids=(159, 160, 33, 3, 25, 27, 141, 146, 185, 95, 89, 7, 144, 95),
            left_arm_ids=(168, 159, 37, 87, 25, 146, 91, 141, 7, 144, 99, 90, 185, 32, 201),
            right_arm_ids=(160, 168, 27, 88, 144, 25, 141, 146, 104, 37, 95, 183, 184, 147, 137),
            neck_ids=(25, 185, 37, 27, 90),
            left_leg_ids=(168, 159, 37, 87, 25, 146, 91, 141, 7, 144, 99, 90, 185, 32, 201),
            right_leg_ids=(160, 168, 27, 88, 144, 25, 141, 146, 104, 37, 95, 183, 184, 15, 137),
            arm_scale=0.56,
            leg_scale=0.62,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "hoop_royalty_greyscale",
        "name": "Hoop Royalty / Basketball Legacy (Black & Grey)",
        "subtitle": "Black & Grey Court Icons • Championship Trophy, Winged & Cracked Basketballs & Scripts",
        "accent": "#f59e0b",
        "style": "greyscale",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Winged Basketball, Championship Trophy & Flaming Ball over court scripts",
            "Full Back (14): Giant Boom/Cracked Basketball, Trophy & Crowned Lion backpiece",
            "Dual Arm Sleeves (30): Seamless Sleeve Basketball, Graphic Basketball & Jersey Numbers wrap",
            "Neck Collar (5): Champion Script, Winged Ball & Crown throat collar below jawline",
            "Leg Sleeves Scope (30): Black & grey basketball heritage collage from thigh to ankle",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(86, 171, 56, 57, 59, 61, 62, 63, 206, 212, 211, 229, 90, 66, 18, 58),
            back_ids=(86, 171, 55, 56, 61, 63, 59, 62, 198, 206, 122, 90, 66, 18),
            left_arm_ids=(153, 161, 18, 66, 58, 56, 86, 57, 55, 171, 59, 61, 90, 206, 212),
            right_arm_ids=(161, 153, 66, 18, 55, 57, 86, 58, 63, 171, 62, 64, 90, 211, 229),
            neck_ids=(206, 66, 90, 56, 212),
            left_leg_ids=(153, 161, 18, 66, 58, 56, 86, 57, 55, 171, 59, 61, 64, 206, 212),
            right_leg_ids=(161, 153, 66, 18, 55, 57, 86, 58, 63, 171, 62, 60, 90, 211, 229),
            arm_scale=0.56,
            leg_scale=0.62,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "hoop_royalty_color",
        "name": "Hoop Royalty / Basketball Legacy (Full Color)",
        "subtitle": "High-Saturation Baller Ink • Flaming, Winged & Boom Basketballs with Trophy & Flames",
        "accent": "#f97316",
        "style": "color",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Winged Basketball, Flaming Ball & Championship Trophy heroes over flames",
            "Full Back (14): Giant Boom & Winged Basketball centerpiece framed by Trophy, Lightning & Crown",
            "Dual Arm Sleeves (30): Vivid Sleeve Basketball, Graphic Basketball & All-Seeing Ball wraps",
            "Neck Collar (5): Flames, Flaming Basketball & Crown throat band above jersey neckline",
            "Leg Sleeves Scope (30): Full-color basketball motif sleeves wrapping thigh, knee & calf",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(160, 165, 58, 55, 60, 62, 57, 63, 99, 99, 185, 185, 90, 66, 58, 18),
            back_ids=(160, 165, 55, 60, 58, 62, 63, 57, 99, 90, 161, 66, 58, 18),
            left_arm_ids=(153, 160, 58, 66, 55, 165, 161, 57, 60, 18, 99, 62, 90, 185, 206),
            right_arm_ids=(161, 165, 55, 58, 66, 160, 153, 63, 56, 18, 99, 61, 90, 185, 212),
            neck_ids=(99, 58, 90, 66, 185),
            left_leg_ids=(153, 160, 58, 66, 55, 165, 161, 57, 60, 18, 99, 62, 90, 171, 206),
            right_leg_ids=(161, 165, 55, 58, 66, 160, 153, 63, 56, 18, 99, 61, 90, 171, 212),
            arm_scale=0.56,
            leg_scale=0.62,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "olympian_mythology_greyscale",
        "name": "Olympian & Egyptian Mythology (Black & Grey)",
        "subtitle": "Classical Myth & Sacred Relics • Greek Gods, Eye of Horus, Ankh, Phoenix & Owls",
        "accent": "#ca8a04",
        "style": "greyscale",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Sun & Moon, Phoenix & Eye of Horus heroes over Ankh & Sacred Geometry",
            "Full Back (14): Giant Angel Wings & Phoenix centerpiece framed by Owls, Sun & Moon & Labyrinth",
            "Dual Arm Sleeves (30): Seamless Sleeve Greek Gods, Labyrinth, Wing & Armor mythic wraps",
            "Neck Collar (5): Ankh, Eye of Horus & Sun & Moon collar cleanly framed below jawline",
            "Leg Sleeves Scope (30): Classical Greco-Egyptian mythology collage from thigh to ankle",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(86, 164, 98, 51, 132, 131, 28, 29, 127, 127, 19, 19, 207, 187, 138, 98),
            back_ids=(86, 164, 138, 132, 98, 51, 29, 30, 92, 198, 187, 90, 198, 138),
            left_arm_ids=(162, 164, 179, 138, 98, 51, 86, 152, 187, 132, 131, 28, 198, 207, 209),
            right_arm_ids=(164, 162, 152, 179, 51, 98, 86, 138, 131, 187, 133, 30, 92, 208, 227),
            neck_ids=(51, 98, 187, 127, 207),
            left_leg_ids=(162, 164, 179, 138, 98, 51, 86, 152, 187, 132, 131, 28, 198, 207, 209),
            right_leg_ids=(164, 162, 152, 179, 51, 98, 86, 138, 131, 187, 133, 30, 92, 208, 227),
            arm_scale=0.56,
            leg_scale=0.62,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "celestial_angelic_greyscale",
        "name": "Angelic & Celestial Faith (Black & Grey)",
        "subtitle": "Fine-Line Heaven & Devotion • Angel Wings, Dove, Praying Hands & Blessings Scripts",
        "accent": "#38bdf8",
        "style": "greyscale",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Double Wings, Praying Hands & Sun & Moon heroes over clouds & roses",
            "Full Back (14): Monumental Angel Wings, Double Wings & Dove backpiece with Faith/Blessed scripts",
            "Dual Arm Sleeves (30): Seamless Sleeve Wing, Dove, Dream Catcher & Script wraps",
            "Neck Collar (5): Blessed Script, Dove, Praying Hands & Faith throat collar",
            "Leg Sleeves Scope (30): Black & grey celestial wings, moon phases & devotional script sleeves",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(86, 86, 47, 127, 19, 95, 26, 184, 183, 183, 204, 209, 203, 92, 13, 187),
            back_ids=(86, 86, 47, 13, 95, 19, 127, 26, 204, 210, 187, 92, 198, 47),
            left_arm_ids=(179, 86, 198, 13, 47, 187, 173, 95, 26, 19, 127, 184, 204, 209, 203),
            right_arm_ids=(179, 174, 92, 47, 13, 127, 86, 187, 26, 95, 19, 183, 205, 210, 213),
            neck_ids=(204, 47, 13, 184, 209),
            left_leg_ids=(179, 86, 198, 13, 47, 187, 173, 95, 26, 19, 127, 184, 204, 209, 208),
            right_leg_ids=(179, 174, 92, 47, 13, 127, 86, 187, 26, 95, 19, 183, 205, 210, 213),
            arm_scale=0.56,
            leg_scale=0.62,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "cyber_biomech_blackwork",
        "name": "Cyber Armor & Biomech (Blackwork)",
        "subtitle": "Industrial Exoskeleton Ink • Biomech, Armor Plates, Lightning & Cracked Geometry",
        "accent": "#14b8a6",
        "style": "blackwork",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): Sacred Geometry 3, Skull Wings & Cracked/Eye Ball chestplate armor",
            "Full Back (14): Heavy Biomech, Sleeve Armor & Lightning backpiece with Scratches & Barbed Wire",
            "Dual Arm Sleeves (30): Seamless mechanical Biomech, Armor, Labyrinth & Arm Band gauntlet wraps",
            "Neck Collar (5): Barbed Wire, Geometric Pattern & Arm Band mechanical throat collar",
            "Leg Sleeves Scope (30): Full cyber-biomech plate armor wrapping both legs",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(152, 155, 100, 67, 180, 148, 28, 29, 52, 53, 54, 52, 56, 30, 151, 57),
            back_ids=(152, 155, 165, 164, 100, 67, 180, 148, 52, 53, 28, 151, 152, 30),
            left_arm_ids=(155, 152, 165, 164, 100, 28, 180, 67, 52, 151, 56, 29, 148, 54, 170),
            right_arm_ids=(152, 155, 164, 165, 29, 100, 180, 67, 53, 57, 150, 30, 148, 52, 170),
            neck_ids=(67, 100, 56, 52, 180),
            left_leg_ids=(155, 152, 165, 164, 100, 28, 180, 67, 52, 151, 56, 29, 148, 54, 170),
            right_leg_ids=(152, 155, 164, 165, 29, 100, 180, 67, 53, 57, 150, 30, 148, 52, 170),
            arm_scale=0.58,
            leg_scale=0.64,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
    {
        "id": "global_street_color",
        "name": "World Tour & Graffiti Pop (Full Color)",
        "subtitle": "Vibrant Streetwear & Skylines • LA, NY, Tokyo/Shanghai, Toronto, Graffiti & Flash",
        "accent": "#ec4899",
        "style": "color",
        "layout": "dense",
        "highlights": [
            "Chest & Stomach (16): American Graffiti, Crown & Compass heroes framed by world city skylines",
            "Full Back (14): Giant Roses 1 Color, American Graffiti & Cali Script over Seattle/Shanghai/Sydney",
            "Dual Arm Sleeves (30): Colorful world tour sleeves combining Flash Mashup, Hawaiian & city crests",
            "Neck Collar (5): Star Solid, Roses Color, Crown & Interstate Shield vibrant collar",
            "Leg Sleeves Scope (30): Global skyline, graffiti & colorful street-art collage on both legs",
        ],
        "tattoos": _build_bodysuit_tattoos(
            chest_ids=(159, 163, 79, 80, 77, 75, 84, 76, 106, 185, 25, 27, 87, 1, 90, 88),
            back_ids=(159, 163, 81, 82, 83, 78, 79, 80, 185, 106, 87, 25, 1, 2),
            left_arm_ids=(168, 163, 79, 76, 81, 77, 159, 172, 1, 25, 87, 15, 106, 185, 2),
            right_arm_ids=(163, 168, 80, 75, 84, 78, 159, 172, 82, 83, 27, 88, 106, 185, 90),
            neck_ids=(185, 25, 90, 27, 106),
            left_leg_ids=(168, 163, 79, 76, 81, 77, 159, 172, 1, 25, 87, 15, 106, 185, 2),
            right_leg_ids=(163, 168, 80, 75, 84, 78, 159, 172, 82, 83, 27, 88, 106, 185, 90),
            arm_scale=0.56,
            leg_scale=0.62,
            neck_scale=0.26,
            flank_scale=0.19,
        ),
    },
)


def _enrich_preset(
    raw: dict[str, Any],
    *,
    scope: str = "upper_body",
    color_style: int | str | None = None,
) -> dict[str, Any]:
    """Return a deep copy of a preset filtered to `scope` and enriched with scope & shader style metadata."""
    resolved_scope = resolve_tattoo_preset_scope(scope)
    allowed_zones = set(TATTOO_PRESET_SCOPES[resolved_scope]["zones"])
    copy = deepcopy(raw)
    all_tattoos = list(copy.get("tattoos", ()))
    scopes = {
        scope_key: sum(
            1
            for entry in all_tattoos
            if ZONE_NAMES[resolve_tattoo_zone(entry["zone"])] in scope_def["zones"]
        )
        for scope_key, scope_def in TATTOO_PRESET_SCOPES.items()
    }
    default_cs = _PRESET_STYLE_DEFAULT_COLOR_STYLE.get(str(copy.get("style", "color")).strip().lower(), 0)
    explicit_cs = color_style is not None and (
        isinstance(color_style, int)
        or str(color_style).strip().lower() not in ("", "auto", "default")
    )
    effective_cs = resolve_tattoo_color_style(color_style, default=default_cs)

    tattoos = [
        entry
        for entry in all_tattoos
        if ZONE_NAMES[resolve_tattoo_zone(entry["zone"])] in allowed_zones
    ]
    for entry in tattoos:
        if explicit_cs:
            entry["style"] = effective_cs
        else:
            entry["style"] = resolve_tattoo_color_style(entry.get("style"), default=effective_cs)

    copy["tattoos"] = tattoos
    copy["slot_count"] = len(tattoos)
    copy["zones"] = list(dict.fromkeys(ZONE_NAMES[resolve_tattoo_zone(t["zone"])] for t in tattoos))
    copy["scope"] = resolved_scope
    copy["scope_label"] = TATTOO_PRESET_SCOPES[resolved_scope]["label"]
    copy["default_replace"] = bool(TATTOO_PRESET_SCOPES[resolved_scope]["default_clear_existing"])
    copy["scopes"] = scopes
    copy["color_style"] = effective_cs
    copy["color_style_key"] = TATTOO_COLOR_STYLES[effective_cs][0]
    copy["color_style_label"] = TATTOO_COLOR_STYLES[effective_cs][1]
    return copy


def _compute_quantized_aabb(entry: dict[str, Any], zone_id: int, tid: int) -> tuple[float, float, float, float]:
    """Compute post-quantization UV bounding box (x0, x1, y0, y1) for a tattoo placement."""
    qx = quantize_coord(float(entry["x"]))
    qy = quantize_coord(float(entry["y"]))
    qs = quantize_scale(float(entry["scale"]))
    u0, u1, v0, v1 = TATTOO_ALPHA_BBOXES.get(tid, (0.0, 1.0, 0.0, 1.0))
    y_mult = _zone_y_multiplier(zone_id)
    return (
        qx + 2.0 * qs * (u0 - 0.5),
        qx + 2.0 * qs * (u1 - 0.5),
        qy + y_mult * qs * (v0 - 0.5),
        qy + y_mult * qs * (v1 - 0.5),
    )


def _validate_zone_overlaps(
    preset_id: str,
    zone_id: int,
    items: list[tuple[int, dict[str, Any], tuple[float, float, float, float]]],
    *,
    layout: str = "spaced",
) -> None:
    """Validate torso wrap guards, hero non-overlap, and base tile spacing within one body zone."""
    wrap_x = zone_id in _WRAP_ZONES
    shifts = (-2.0, 0.0, 2.0) if wrap_x else (0.0,)
    for i, (slot_a, item_a, (ax0, ax1, ay0, ay1)) in enumerate(items):
        if zone_id in _TORSO_ZONES and (ax0 < -0.50 or ax1 > 0.50):
            raise ValueError(
                f"Preset {preset_id!r} slot {slot_a} ({ZONE_NAMES[zone_id]} id={item_a['tattoo_id']}) "
                f"exceeds torso wrap bound [-0.50, 0.50]: [{ax0:.3f}, {ax1:.3f}]"
            )
        role_a = str(item_a.get("role", "base")).strip().lower()
        ax = quantize_coord(float(item_a["x"]))
        ay = quantize_coord(float(item_a["y"]))
        ahw = 0.5 * (ax1 - ax0)
        ahh = 0.5 * (ay1 - ay0)
        for slot_b, item_b, (bx0, bx1, by0, by1) in items[i + 1 :]:
            role_b = str(item_b.get("role", "base")).strip().lower()
            if layout == "dense":
                if role_a == "hero" and role_b == "hero":
                    if min(ay1, by1) > max(ay0, by0) and any(
                        min(ax1, bx1 + shift) > max(ax0, bx0 + shift) for shift in shifts
                    ):
                        raise ValueError(
                            f"Preset {preset_id!r} hero overlap in {ZONE_NAMES[zone_id]} between "
                            f"slot {slot_a} (id={item_a['tattoo_id']}) and slot {slot_b} (id={item_b['tattoo_id']})"
                        )
                elif role_a == "base" and role_b == "base":
                    bx = quantize_coord(float(item_b["x"]))
                    by = quantize_coord(float(item_b["y"]))
                    bhw = 0.5 * (bx1 - bx0)
                    bhh = 0.5 * (by1 - by0)
                    dx = abs(ax - bx)
                    if wrap_x:
                        dx = min(dx, 2.0 - dx)
                    dy = abs(ay - by)
                    norm_dist = math.hypot(dx / max(ahw + bhw, 1e-6), dy / max(ahh + bhh, 1e-6))
                    if norm_dist < _MIN_DENSE_CENTER_DIST:
                        raise ValueError(
                            f"Preset {preset_id!r} base pileup in {ZONE_NAMES[zone_id]} between "
                            f"slot {slot_a} and slot {slot_b} (norm_dist={norm_dist:.3f} < {_MIN_DENSE_CENTER_DIST})"
                        )
                continue

            if min(ay1, by1) <= max(ay0, by0):
                continue
            for shift in shifts:
                if min(ax1, bx1 + shift) > max(ax0, bx0 + shift):
                    raise ValueError(
                        f"Preset {preset_id!r} overlap in {ZONE_NAMES[zone_id]} between "
                        f"slot {slot_a} (id={item_a['tattoo_id']}) and slot {slot_b} (id={item_b['tattoo_id']})"
                    )


def validate_tattoo_preset(preset: dict[str, Any]) -> None:
    """Validate slot bounds, numeric ranges, torso wrap guards, and post-quantization non-overlap."""
    preset_id = str(preset.get("id", "<unnamed>"))
    layout = str(preset.get("layout", "spaced")).strip().lower()
    tattoos = preset.get("tattoos")
    if not isinstance(tattoos, (list, tuple)) or not (1 <= len(tattoos) <= MAX_TATTOO_SLOTS):
        raise ValueError(f"Preset {preset_id!r} must contain 1..{MAX_TATTOO_SLOTS} tattoos")

    by_zone: dict[int, list[tuple[int, dict[str, Any], tuple[float, float, float, float]]]] = {}
    for idx, entry in enumerate(tattoos):
        if not isinstance(entry, dict):
            raise ValueError(f"Preset {preset_id!r} slot {idx} must be a mapping")
        zone_id = resolve_tattoo_zone(entry["zone"])
        tid = validate_tattoo_id(entry["tattoo_id"])
        for coord in ("x", "y"):
            val = float(entry[coord])
            if not math.isfinite(val) or val < -1.0 or val > 1.0:
                raise ValueError(f"Preset {preset_id!r} slot {idx} invalid {coord}={val!r} (expected [-1.0, 1.0])")
        scale = float(entry["scale"])
        if not math.isfinite(scale) or scale < MIN_SCALE or scale > MAX_SCALE:
            raise ValueError(
                f"Preset {preset_id!r} slot {idx} invalid scale={scale!r} (expected [{MIN_SCALE}, {MAX_SCALE}])"
            )
        rot = float(entry["rotation"])
        if not math.isfinite(rot):
            raise ValueError(f"Preset {preset_id!r} slot {idx} invalid rotation={rot!r}")

        aabb = _compute_quantized_aabb(entry, zone_id, tid)
        by_zone.setdefault(zone_id, []).append((idx, entry, aabb))

    for zone_id, items in by_zone.items():
        _validate_zone_overlaps(preset_id, zone_id, items, layout=layout)


def validate_preset_layout(preset_id: str, scope: str = "upper_body") -> None:
    """Validate a single preset and scope combination."""
    preset = get_tattoo_preset(preset_id, scope=scope)
    validate_tattoo_preset(preset)


def validate_all_presets() -> None:
    """Validate every built-in tattoo preset across all body scopes."""
    for raw in TATTOO_PRESETS:
        validate_tattoo_preset(raw)
        for scope_key in TATTOO_PRESET_SCOPES:
            validate_tattoo_preset(_enrich_preset(raw, scope=scope_key))


def list_tattoo_presets(*, scope: str = "upper_body", style: str | None = None) -> list[dict[str, Any]]:
    """Return deep copies of all built-in tattoo presets for `scope`, optionally filtered by `style`."""
    resolved_scope = resolve_tattoo_preset_scope(scope)
    style_tok = str(style or "").strip().lower()
    results = [_enrich_preset(p, scope=resolved_scope) for p in TATTOO_PRESETS]
    if style_tok:
        results = [p for p in results if str(p.get("style", "")).lower() == style_tok]
    return results


def get_tattoo_preset(
    preset_id: str,
    *,
    scope: str = "upper_body",
    color_style: int | str | None = None,
) -> dict[str, Any]:
    """Look up a built-in tattoo preset by ID and `scope`, or raise ValueError."""
    resolved_scope = resolve_tattoo_preset_scope(scope)
    token = str(preset_id or "").strip().lower()
    if not token:
        raise ValueError("Missing required tattoo preset ID")
    for preset in TATTOO_PRESETS:
        if preset["id"].lower() == token:
            return _enrich_preset(preset, scope=resolved_scope, color_style=color_style)
    valid = ", ".join(p["id"] for p in TATTOO_PRESETS)
    raise ValueError(f"Unknown tattoo preset {preset_id!r}. Valid presets: {valid}")


def format_tattoo_pack_file(
    tattoos: list[dict[str, Any]],
    preset_id: str,
    scope: str = "upper_body",
    *,
    replace: bool = True,
    default_style: int | str = 0,
) -> str:
    """Serialize tattoo slots to the Companion Bridge 8-column batch line format."""
    fallback_style = resolve_tattoo_color_style(default_style, default=0)
    lines = [
        f"# preset={preset_id or 'custom'}",
        f"# scope={scope or 'custom'}",
        f"# replace={1 if replace else 0}",
    ]
    for entry in tattoos:
        zid = resolve_tattoo_zone(entry["zone"])
        tid = int(entry["tattoo_id"])
        if tid < 1 or tid > TATTOO_MAX_ID:
            raise ValueError(f"Tattoo ID {tid} out of range (expected 1..{TATTOO_MAX_ID})")
        x = _clamp(float(entry["x"]), -1.0, 1.0)
        y = _clamp(float(entry["y"]), -1.0, 1.0)
        sx = _clamp(float(entry.get("sx", entry.get("scale", 0.25))), MIN_SCALE, MAX_SCALE)
        sy = _clamp(float(entry.get("sy", entry.get("scale", sx))), MIN_SCALE, MAX_SCALE)
        rot = float(entry.get("rot", entry.get("rotation", 0.0))) % 360.0
        st = resolve_tattoo_color_style(entry.get("style"), default=fallback_style)
        lines.append(f"{zid} {tid} {x:.6f} {y:.6f} {sx:.6f} {sy:.6f} {rot:.3f} {st}")
    return "\n".join(lines) + "\n"


def list_art_catalog() -> list[dict[str, Any]]:
    """Return sorted verified NBA 2K22 artwork tattoo entries for UI dropdowns."""
    return [
        {"id": tid, "name": name, "label": label}
        for tid, (name, label) in sorted(NBA2K22_ART_CATALOG.items())
    ]
