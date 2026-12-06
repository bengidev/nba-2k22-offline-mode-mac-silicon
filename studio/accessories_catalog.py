"""NBA 2K22 MyPLAYER accessories, gear, socks, and shoe bitfield schema and presets."""

from __future__ import annotations

from pathlib import Path
from typing import Any

PLAYERDATA_ACCESSORY_MIN_SIZE = 0x380

FREQUENCY_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "Always"),
    (1, "Often"),
    (2, "Sometimes"),
    (3, "Rarely"),
    (4, "Never"),
)

ACCESSORIES_COLOR_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "White"),
    (1, "Black"),
    (2, "Team Color 1"),
    (3, "Team Color 2"),
    (4, "Team Color 3"),
    (5, "Team Arm Sleeve Color"),
    (6, "Team Leg Sleeve Color"),
)

ACCESSORIES_COLOR_PLUS_OPTIONS: tuple[tuple[int, str], ...] = ACCESSORIES_COLOR_OPTIONS + (
    (7, "Navy"),
    (8, "Blue"),
    (9, "Green"),
    (10, "Yellow"),
    (11, "Red"),
    (12, "Gray"),
    (13, "Purple"),
    (14, "Orange"),
    (15, "Tan"),
)

SOCK_LENGTH_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "No Socks"),
    (1, "Quarter"),
    (2, "Crew"),
    (3, "Crew Scrunch"),
    (4, "Tall"),
    (5, "Tall Scrunch"),
    (6, "Striped Long"),
    (7, "Tall Squash"),
)

SOCK_COLOR_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "Primary"),
    (1, "Secondary"),
    (2, "Tertiary"),
    (3, "Quaternary"),
    (4, "Quintary"),
)

SHOE_VENDOR_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Nike"),
    (2, "Adidas"),
    (3, "Jordan"),
    (4, "Converse"),
    (5, "Reebok"),
    (6, "Under Armour"),
    (7, "Spalding"),
    (8, "Peak"),
    (9, "Anta"),
    (10, "Li-Ning"),
    (11, "And1"),
    (12, "Brandblack"),
    (13, "K1X"),
    (14, "BBB"),
    (15, "Puma"),
    (16, "Q4 Sports"),
    (17, "New Balance"),
    (18, "FILA"),
    (19, "Special Colorway"),
)

HEADBAND_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Uniform Headband"),
    (2, "Headband Tie"),
    (3, "Custom Color"),
    (4, "Uniform (Alt)"),
)

HEADBAND_LOGO_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Front"),
    (2, "Front Right"),
    (3, "Right"),
    (4, "Back"),
    (5, "Left"),
    (6, "Front Left"),
)

UNDERSHIRT_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Short-Sleeve Shirt"),
    (2, "Long-Sleeve Shirt"),
)

SHORTS_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Compression Shorts"),
    (2, "Compression Pants"),
)

SHORTS_PREF_LEN_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "Short"),
    (1, "Long"),
)

SHORTS_LENGTH_OPTIONS: tuple[tuple[int, str], ...] = tuple(
    (idx, f"{10 - idx}" + (" (Longest)" if idx == 0 else (" (Shortest)" if idx == 10 else "")))
    for idx in range(11)
)

PREGAME_OUTFIT_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "Warmups"),
    (1, "Hoodie Up"),
    (2, "Headphones"),
    (3, "Hoodie Up + Headphones"),
)

ARM_ACCESSORIES_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Sleeve"),
    (2, "Padded Sleeve"),
    (3, "Forearm Sleeve"),
    (4, "Short Shoulder"),
    (5, "Long Shoulder"),
    (6, "Thick Sleeve"),
    (7, "Angular Sleeve"),
    (8, "Nike Sleeve (Black)"),
    (9, "Nike Sleeve (White)"),
    (10, "Jordan Sleeve (White)"),
    (11, "Nike Forearm (Black)"),
    (12, "Nike Forearm (White)"),
    (13, "Jordan Forearm (Black)"),
    (14, "Jordan Forearm (White)"),
    (15, "Nike Angular Pad (Black)"),
    (16, "Nike Angular Pad (White)"),
    (17, "Jordan Angular Pad (Black)"),
    (18, "Jordan Angular Pad (White)"),
    (19, "Nike Oval Pad (Black)"),
    (20, "Nike Oval Pad (White)"),
    (21, "Jordan Oval Pad (Black)"),
    (22, "Jordan Oval Pad (White)"),
)

ELBOW_ACCESSORIES_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Pad"),
    (2, "Sleeve"),
    (3, "Small Band"),
    (4, "Medium Band"),
    (5, "High Band"),
    (6, "Forearm Band"),
)

WRIST_ACCESSORIES_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Forearm Band"),
    (2, "Short Wristband"),
    (3, "Long Wristband"),
    (4, "Cloth"),
    (5, "Rubberband"),
    (6, "Double Rubber Wristband"),
    (7, "Rubber Wristband"),
    (8, "Wrist Tape"),
    (9, "Low Band"),
    (10, "Handwrap"),
)

FINGERS_ACCESSORIES_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Index"),
    (2, "Middle"),
    (3, "Ring"),
    (4, "Pinky"),
    (5, "Handwrap"),
    (6, "Index + Middle"),
    (7, "Middle + Ring"),
    (8, "Ring + Pinky"),
    (9, "Index + Ring"),
)

LEG_ACCESSORIES_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Leg Sleeve"),
    (2, "Calf Sleeve"),
    (3, "Padded Calf Sleeve"),
    (4, "Half Calf Sleeve"),
    (5, "Jordan Calf Sleeve"),
    (6, "Tape"),
    (7, "Strap"),
    (8, "Calf Band"),
    (9, "Retro Pad Calf Sleeve"),
)

KNEE_ACCESSORIES_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Knee Pad"),
    (2, "Knee Hex Pad"),
    (3, "Knee Brace"),
    (4, "Knee Sleeve"),
    (5, "Strap"),
    (6, "Knee Short Sleeve"),
    (7, "Tape"),
    (8, "Knee Angular Pad"),
    (9, "Knee Pad Retro"),
)

ANKLE_ACCESSORIES_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "None"),
    (1, "Ankle Brace"),
    (2, "Tape"),
    (3, "Curry Ankle Brace"),
)

YES_NO_OPTIONS: tuple[tuple[int, str], ...] = (
    (0, "No"),
    (1, "Yes"),
)


def _field(
    key: str,
    label: str,
    group: str,
    offset: int,
    startbit: int,
    size: int,
    options: tuple[tuple[int, str], ...] | None,
    *,
    min_val: int = 0,
    max_val: int | None = None,
    freq_key: str | None = None,
    color_home_key: str | None = None,
    color_away_key: str | None = None,
    clearable: bool = False,
) -> dict[str, Any]:
    if max_val is None:
        max_val = max(opt[0] for opt in options) if options else ((1 << size) - 1)
    return {
        "key": key,
        "label": label,
        "group": group,
        "offset": offset,
        "startbit": startbit,
        "size": size,
        "min_val": min_val,
        "max_val": max_val,
        "options": [{"value": v, "label": lbl} for v, lbl in options] if options else [],
        "freq_key": freq_key,
        "color_home_key": color_home_key,
        "color_away_key": color_away_key,
        "clearable": clearable,
    }


ACCESSORY_GROUPS: tuple[dict[str, str], ...] = (
    {"id": "head_upper", "title": "Headband, Undershirt & Pregame"},
    {"id": "left_arm", "title": "Left Arm, Elbow, Wrist & Fingers"},
    {"id": "right_arm", "title": "Right Arm, Elbow, Wrist & Fingers"},
    {"id": "lower_body", "title": "Compression Shorts/Tights, Legs, Knees & Ankles"},
    {"id": "socks_shoes", "title": "Socks & Shoes"},
)

ACCESSORY_FIELDS: tuple[dict[str, Any], ...] = (
    # Group: head_upper (8 fields)
    _field("HEADBAND", "Headband Style", "head_upper", 0x2F3, 4, 3, HEADBAND_OPTIONS, freq_key="HEADBAND_FREQUENCY", clearable=True),
    _field("HEADBAND_LOGO_POSITION", "Headband Logo Position", "head_upper", 0x344, 0, 3, HEADBAND_LOGO_OPTIONS),
    _field("HEADBAND_FREQUENCY", "Headband Frequency", "head_upper", 0x34C, 0, 3, FREQUENCY_OPTIONS),
    _field("UNDERSHIRT", "Compression Undershirt", "head_upper", 0x31B, 2, 2, UNDERSHIRT_OPTIONS, freq_key="SHIRTS_ITEM_FREQUENCY", color_home_key="UNDERSHIRT_COLOR_HOME", color_away_key="UNDERSHIRT_COLOR_AWAY", clearable=True),
    _field("UNDERSHIRT_COLOR_HOME", "Undershirt Home Color", "head_upper", 0x1A0, 4, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("UNDERSHIRT_COLOR_AWAY", "Undershirt Away Color", "head_upper", 0x31D, 3, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("SHIRTS_ITEM_FREQUENCY", "Undershirt Frequency", "head_upper", 0x34C, 3, 3, FREQUENCY_OPTIONS),
    _field("PREGAME_OUTFIT", "Pregame Tunnel Outfit", "head_upper", 0x369, 3, 2, PREGAME_OUTFIT_OPTIONS),

    # Group: left_arm (16 fields)
    _field("LEFT_ARM", "Left Arm Sleeve", "left_arm", 0x155, 2, 5, ARM_ACCESSORIES_OPTIONS, freq_key="LEFT_ARM_FREQUENCY", color_home_key="LEFT_ARM_HOME_COLOR", color_away_key="LEFT_ARM_AWAY_COLOR", clearable=True),
    _field("LEFT_ARM_HOME_COLOR", "Left Arm Home Color", "left_arm", 0x155, 7, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_ARM_AWAY_COLOR", "Left Arm Away Color", "left_arm", 0x156, 2, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_ARM_FREQUENCY", "Left Arm Frequency", "left_arm", 0x34E, 5, 3, FREQUENCY_OPTIONS),
    _field("LEFT_ELBOW", "Left Elbow", "left_arm", 0x158, 0, 3, ELBOW_ACCESSORIES_OPTIONS, freq_key="LEFT_ELBOW_FREQUENCY", color_home_key="LEFT_ELBOW_HOME_COLOR", color_away_key="LEFT_ELBOW_AWAY_COLOR", clearable=True),
    _field("LEFT_ELBOW_HOME_COLOR", "Left Elbow Home Color", "left_arm", 0x158, 4, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_ELBOW_AWAY_COLOR", "Left Elbow Away Color", "left_arm", 0x158, 7, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_ELBOW_FREQUENCY", "Left Elbow Frequency", "left_arm", 0x34D, 7, 3, FREQUENCY_OPTIONS),
    _field("LEFT_WRIST", "Left Wrist", "left_arm", 0x15A, 4, 4, WRIST_ACCESSORIES_OPTIONS, freq_key="LEFT_WRIST_FREQUENCY", color_home_key="LEFT_WRIST_HOME_COLOR", color_away_key="LEFT_WRIST_AWAY_COLOR", clearable=True),
    _field("LEFT_WRIST_HOME_COLOR", "Left Wrist Home Color", "left_arm", 0x15B, 0, 4, ACCESSORIES_COLOR_PLUS_OPTIONS),
    _field("LEFT_WRIST_AWAY_COLOR", "Left Wrist Away Color", "left_arm", 0x15B, 4, 4, ACCESSORIES_COLOR_PLUS_OPTIONS),
    _field("LEFT_WRIST_FREQUENCY", "Left Wrist Frequency", "left_arm", 0x34D, 1, 3, FREQUENCY_OPTIONS),
    _field("LEFT_FINGERS", "Left Fingers", "left_arm", 0x355, 1, 4, FINGERS_ACCESSORIES_OPTIONS, freq_key="LEFT_FINGERS_FREQUENCY", color_home_key="LEFT_FINGERS_HOME_COLOR", color_away_key="LEFT_FINGERS_AWAY_COLOR", clearable=True),
    _field("LEFT_FINGERS_HOME_COLOR", "Left Fingers Home Color", "left_arm", 0x160, 0, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_FINGERS_AWAY_COLOR", "Left Fingers Away Color", "left_arm", 0x160, 3, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_FINGERS_FREQUENCY", "Left Fingers Frequency", "left_arm", 0x352, 4, 3, FREQUENCY_OPTIONS),

    # Group: right_arm (16 fields)
    _field("RIGHT_ARM", "Right Arm Sleeve", "right_arm", 0x156, 5, 5, ARM_ACCESSORIES_OPTIONS, freq_key="RIGHT_ARM_FREQUENCY", color_home_key="RIGHT_ARM_HOME_COLOR", color_away_key="RIGHT_ARM_AWAY_COLOR", clearable=True),
    _field("RIGHT_ARM_HOME_COLOR", "Right Arm Home Color", "right_arm", 0x157, 2, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_ARM_AWAY_COLOR", "Right Arm Away Color", "right_arm", 0x157, 5, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_ARM_FREQUENCY", "Right Arm Frequency", "right_arm", 0x34F, 1, 3, FREQUENCY_OPTIONS),
    _field("RIGHT_ELBOW", "Right Elbow", "right_arm", 0x159, 2, 3, ELBOW_ACCESSORIES_OPTIONS, freq_key="RIGHT_ELBOW_FREQUENCY", color_home_key="RIGHT_ELBOW_HOME_COLOR", color_away_key="RIGHT_ELBOW_AWAY_COLOR", clearable=True),
    _field("RIGHT_ELBOW_HOME_COLOR", "Right Elbow Home Color", "right_arm", 0x159, 6, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_ELBOW_AWAY_COLOR", "Right Elbow Away Color", "right_arm", 0x15A, 1, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_ELBOW_FREQUENCY", "Right Elbow Frequency", "right_arm", 0x34E, 2, 3, FREQUENCY_OPTIONS),
    _field("RIGHT_WRIST", "Right Wrist", "right_arm", 0x235, 7, 4, WRIST_ACCESSORIES_OPTIONS, freq_key="RIGHT_WRIST_FREQUENCY", color_home_key="RIGHT_WRIST_HOME_COLOR", color_away_key="RIGHT_WRIST_AWAY_COLOR", clearable=True),
    _field("RIGHT_WRIST_HOME_COLOR", "Right Wrist Home Color", "right_arm", 0x15C, 0, 4, ACCESSORIES_COLOR_PLUS_OPTIONS),
    _field("RIGHT_WRIST_AWAY_COLOR", "Right Wrist Away Color", "right_arm", 0x15C, 4, 4, ACCESSORIES_COLOR_PLUS_OPTIONS),
    _field("RIGHT_WRIST_FREQUENCY", "Right Wrist Frequency", "right_arm", 0x34D, 4, 3, FREQUENCY_OPTIONS),
    _field("RIGHT_FINGERS", "Right Fingers", "right_arm", 0x355, 5, 4, FINGERS_ACCESSORIES_OPTIONS, freq_key="RIGHT_FINGERS_FREQUENCY", color_home_key="RIGHT_FINGERS_HOME_COLOR", color_away_key="RIGHT_FINGERS_AWAY_COLOR", clearable=True),
    _field("RIGHT_FINGERS_HOME_COLOR", "Right Fingers Home Color", "right_arm", 0x160, 6, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_FINGERS_AWAY_COLOR", "Right Fingers Away Color", "right_arm", 0x161, 1, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_FINGERS_FREQUENCY", "Right Fingers Frequency", "right_arm", 0x352, 7, 3, FREQUENCY_OPTIONS),

    # Group: lower_body (32 fields)
    _field("SHORTS", "Compression Tights / Shorts", "lower_body", 0x167, 6, 2, SHORTS_OPTIONS, freq_key="SHORTS_FREQUENCY", color_home_key="SHORTS_HOME_COLOR", color_away_key="SHORTS_AWAY_COLOR", clearable=True),
    _field("SHORTS_HOME_COLOR", "Compression Home Color", "lower_body", 0x154, 4, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("SHORTS_AWAY_COLOR", "Compression Away Color", "lower_body", 0x154, 7, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("SHORTS_FREQUENCY", "Compression Frequency", "lower_body", 0x34C, 6, 3, FREQUENCY_OPTIONS),
    _field("SHORTS_PREFERRED_LENGTH", "Preferred Shorts Style", "lower_body", 0x1BB, 7, 1, SHORTS_PREF_LEN_OPTIONS),
    _field("SHORTS_LENGTH", "Shorts Length (10=Long, 0=Short)", "lower_body", 0x369, 6, 4, SHORTS_LENGTH_OPTIONS),
    _field("LEFT_LEG", "Left Leg / Calf Sleeve", "lower_body", 0x161, 4, 4, LEG_ACCESSORIES_OPTIONS, freq_key="LEFT_LEG_FREQUENCY", color_home_key="LEFT_LEG_HOME_COLOR", color_away_key="LEFT_LEG_AWAY_COLOR", clearable=True),
    _field("LEFT_LEG_HOME_COLOR", "Left Leg Home Color", "lower_body", 0x162, 0, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_LEG_AWAY_COLOR", "Left Leg Away Color", "lower_body", 0x162, 3, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_LEG_FREQUENCY", "Left Leg Frequency", "lower_body", 0x34F, 4, 3, FREQUENCY_OPTIONS),
    _field("RIGHT_LEG", "Right Leg / Calf Sleeve", "lower_body", 0x162, 6, 4, LEG_ACCESSORIES_OPTIONS, freq_key="RIGHT_LEG_FREQUENCY", color_home_key="RIGHT_LEG_HOME_COLOR", color_away_key="RIGHT_LEG_AWAY_COLOR", clearable=True),
    _field("RIGHT_LEG_HOME_COLOR", "Right Leg Home Color", "lower_body", 0x163, 2, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_LEG_AWAY_COLOR", "Right Leg Away Color", "lower_body", 0x163, 5, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_LEG_FREQUENCY", "Right Leg Frequency", "lower_body", 0x351, 0, 3, FREQUENCY_OPTIONS),
    _field("LEG_FREQUENCY_PAIRED", "Pair Leg Sleeves (L/R)", "lower_body", 0x34F, 7, 1, YES_NO_OPTIONS),
    _field("LEFT_KNEE", "Left Knee Pad / Brace", "lower_body", 0x31C, 7, 4, KNEE_ACCESSORIES_OPTIONS, freq_key="LEFT_KNEE_FREQUENCY", color_home_key="LEFT_KNEE_HOME_COLOR", color_away_key="LEFT_KNEE_AWAY_COLOR", clearable=True),
    _field("LEFT_KNEE_HOME_COLOR", "Left Knee Home Color", "lower_body", 0x164, 0, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_KNEE_AWAY_COLOR", "Left Knee Away Color", "lower_body", 0x164, 3, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_KNEE_FREQUENCY", "Left Knee Frequency", "lower_body", 0x132, 7, 3, FREQUENCY_OPTIONS),
    _field("RIGHT_KNEE", "Right Knee Pad / Brace", "lower_body", 0x1A0, 0, 4, KNEE_ACCESSORIES_OPTIONS, freq_key="RIGHT_KNEE_FREQUENCY", color_home_key="RIGHT_KNEE_HOME_COLOR", color_away_key="RIGHT_KNEE_AWAY_COLOR", clearable=True),
    _field("RIGHT_KNEE_HOME_COLOR", "Right Knee Home Color", "lower_body", 0x164, 6, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_KNEE_AWAY_COLOR", "Right Knee Away Color", "lower_body", 0x165, 1, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_KNEE_FREQUENCY", "Right Knee Frequency", "lower_body", 0x351, 3, 3, FREQUENCY_OPTIONS),
    _field("KNEE_FREQUENCY_PAIRED", "Pair Knee Gear (L/R)", "lower_body", 0x1B7, 7, 1, YES_NO_OPTIONS),
    _field("LEFT_ANKLE", "Left Ankle Brace / Tape", "lower_body", 0x165, 4, 2, ANKLE_ACCESSORIES_OPTIONS, freq_key="LEFT_ANKLE_FREQUENCY", color_home_key="LEFT_ANKLE_HOME_COLOR", color_away_key="LEFT_ANKLE_AWAY_COLOR", clearable=True),
    _field("LEFT_ANKLE_HOME_COLOR", "Left Ankle Home Color", "lower_body", 0x165, 7, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_ANKLE_AWAY_COLOR", "Left Ankle Away Color", "lower_body", 0x166, 2, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("LEFT_ANKLE_FREQUENCY", "Left Ankle Frequency", "lower_body", 0x351, 6, 3, FREQUENCY_OPTIONS),
    _field("RIGHT_ANKLE", "Right Ankle Brace / Tape", "lower_body", 0x166, 5, 2, ANKLE_ACCESSORIES_OPTIONS, freq_key="RIGHT_ANKLE_FREQUENCY", color_home_key="RIGHT_ANKLE_HOME_COLOR", color_away_key="RIGHT_ANKLE_AWAY_COLOR", clearable=True),
    _field("RIGHT_ANKLE_HOME_COLOR", "Right Ankle Home Color", "lower_body", 0x167, 0, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_ANKLE_AWAY_COLOR", "Right Ankle Away Color", "lower_body", 0x167, 3, 3, ACCESSORIES_COLOR_OPTIONS),
    _field("RIGHT_ANKLE_FREQUENCY", "Right Ankle Frequency", "lower_body", 0x352, 1, 3, FREQUENCY_OPTIONS),

    # Group: socks_shoes (7 fields)
    _field("SOCK_LENGTH_HOME", "Home Sock Length", "socks_shoes", 0x131, 3, 3, SOCK_LENGTH_OPTIONS),
    _field("SOCK_LENGTH_AWAY", "Away Sock Length", "socks_shoes", 0x131, 6, 3, SOCK_LENGTH_OPTIONS),
    _field("SOCK_COLOR_HOME", "Home Sock Color Slot", "socks_shoes", 0x132, 1, 3, SOCK_COLOR_OPTIONS),
    _field("SOCK_COLOR_AWAY", "Away Sock Color Slot", "socks_shoes", 0x132, 4, 3, SOCK_COLOR_OPTIONS),
    _field("SHOE_LOCKED_VENDOR", "Shoe Endorsement Brand", "socks_shoes", 0x147, 2, 5, SHOE_VENDOR_OPTIONS),
    _field("SHOE_HOME", "Home Shoe ID (0..8191)", "socks_shoes", 0x144, 0, 13, None, min_val=0, max_val=8191),
    _field("SHOE_AWAY", "Away Shoe ID (0..8191)", "socks_shoes", 0x145, 5, 13, None, min_val=0, max_val=8191),
)

FIELD_BY_KEY: dict[str, dict[str, Any]] = {f["key"]: f for f in ACCESSORY_FIELDS}
CLEARABLE_ACCESSORY_KEYS: tuple[str, ...] = tuple(f["key"] for f in ACCESSORY_FIELDS if f["clearable"])


def _zero_clearable_base() -> dict[str, int]:
    return {k: 0 for k in CLEARABLE_ACCESSORY_KEYS}


ACCESSORY_PRESETS: tuple[dict[str, Any], ...] = (
    {
        "id": "pro_shooter",
        "name": "Pro Shooter Sleeve + Tights",
        "subtitle": "Clean shooting-arm Nike sleeve, rubberband wrist, compression pants, and crew socks",
        "accent": "#38bdf8",
        "highlights": (
            "Right Arm: Nike Sleeve (Black) Always",
            "Left Wrist: Rubberband Always",
            "Lower Body: 3/4 Compression Pants Always",
            "Socks: Crew Socks (Home & Away)",
        ),
        "values": {
            **_zero_clearable_base(),
            "RIGHT_ARM": 8,
            "RIGHT_ARM_HOME_COLOR": 0,
            "RIGHT_ARM_AWAY_COLOR": 1,
            "RIGHT_ARM_FREQUENCY": 0,
            "LEFT_WRIST": 5,
            "LEFT_WRIST_HOME_COLOR": 0,
            "LEFT_WRIST_AWAY_COLOR": 1,
            "LEFT_WRIST_FREQUENCY": 0,
            "SHORTS": 2,
            "SHORTS_HOME_COLOR": 1,
            "SHORTS_AWAY_COLOR": 1,
            "SHORTS_FREQUENCY": 0,
            "SOCK_LENGTH_HOME": 2,
            "SOCK_LENGTH_AWAY": 2,
        },
    },
    {
        "id": "slasher_headband",
        "name": "Slasher Headband + Padded",
        "subtitle": "Uniform headband, padded arm sleeve, double wristband, shorts, calf sleeve & knee hex pad",
        "accent": "#f97316",
        "highlights": (
            "Headband: Uniform Style (Logo Front)",
            "Left Arm: Nike Padded Oval Sleeve Always",
            "Right Wrist: Double Rubber Wristband",
            "Lower: Compression Shorts, Right Calf Sleeve, Left Knee Hex Pad",
        ),
        "values": {
            **_zero_clearable_base(),
            "HEADBAND": 1,
            "HEADBAND_LOGO_POSITION": 1,
            "HEADBAND_FREQUENCY": 0,
            "LEFT_ARM": 19,
            "LEFT_ARM_HOME_COLOR": 0,
            "LEFT_ARM_AWAY_COLOR": 1,
            "LEFT_ARM_FREQUENCY": 0,
            "RIGHT_WRIST": 6,
            "RIGHT_WRIST_HOME_COLOR": 0,
            "RIGHT_WRIST_AWAY_COLOR": 1,
            "RIGHT_WRIST_FREQUENCY": 0,
            "SHORTS": 1,
            "SHORTS_HOME_COLOR": 1,
            "SHORTS_AWAY_COLOR": 1,
            "SHORTS_FREQUENCY": 0,
            "RIGHT_LEG": 2,
            "RIGHT_LEG_HOME_COLOR": 0,
            "RIGHT_LEG_AWAY_COLOR": 1,
            "RIGHT_LEG_FREQUENCY": 0,
            "LEFT_KNEE": 2,
            "LEFT_KNEE_HOME_COLOR": 0,
            "LEFT_KNEE_AWAY_COLOR": 1,
            "LEFT_KNEE_FREQUENCY": 0,
            "SOCK_LENGTH_HOME": 4,
            "SOCK_LENGTH_AWAY": 4,
        },
    },
    {
        "id": "ninja_tie_full",
        "name": "Tie Headband + Jordan Full Gear",
        "subtitle": "Headband tie look with dual Jordan padded sleeves, hex knee pads, and scrunch socks",
        "accent": "#a855f7",
        "highlights": (
            "Headband: Headband Tie Always (Logo Front)",
            "Both Arms: Jordan Padded Angular Sleeves",
            "Lower: Compression Pants + Dual Hex Knee Pads",
            "Pregame: Hoodie Up + Headphones",
        ),
        "values": {
            **_zero_clearable_base(),
            "HEADBAND": 2,
            "HEADBAND_LOGO_POSITION": 1,
            "HEADBAND_FREQUENCY": 0,
            "PREGAME_OUTFIT": 3,
            "LEFT_ARM": 17,
            "LEFT_ARM_HOME_COLOR": 0,
            "LEFT_ARM_AWAY_COLOR": 1,
            "LEFT_ARM_FREQUENCY": 0,
            "RIGHT_ARM": 18,
            "RIGHT_ARM_HOME_COLOR": 0,
            "RIGHT_ARM_AWAY_COLOR": 1,
            "RIGHT_ARM_FREQUENCY": 0,
            "SHORTS": 2,
            "SHORTS_HOME_COLOR": 1,
            "SHORTS_AWAY_COLOR": 1,
            "SHORTS_FREQUENCY": 0,
            "LEFT_KNEE": 2,
            "LEFT_KNEE_HOME_COLOR": 1,
            "LEFT_KNEE_AWAY_COLOR": 1,
            "LEFT_KNEE_FREQUENCY": 0,
            "RIGHT_KNEE": 2,
            "RIGHT_KNEE_HOME_COLOR": 1,
            "RIGHT_KNEE_AWAY_COLOR": 1,
            "RIGHT_KNEE_FREQUENCY": 0,
            "KNEE_FREQUENCY_PAIRED": 1,
            "SOCK_LENGTH_HOME": 3,
            "SOCK_LENGTH_AWAY": 3,
        },
    },
    {
        "id": "double_sleeve_hex",
        "name": "Dual Nike Sleeves + Ankle Braces",
        "subtitle": "Symmetrical Nike arm sleeves, angular knee pads, ankle braces, and tall scrunch socks",
        "accent": "#22c55e",
        "highlights": (
            "Both Arms: Nike Sleeves Always",
            "Both Knees: Angular Knee Pads Always",
            "Both Ankles: Ankle Braces Always",
            "Lower: Compression Shorts + Tall Scrunch Socks",
        ),
        "values": {
            **_zero_clearable_base(),
            "LEFT_ARM": 8,
            "LEFT_ARM_HOME_COLOR": 0,
            "LEFT_ARM_AWAY_COLOR": 1,
            "LEFT_ARM_FREQUENCY": 0,
            "RIGHT_ARM": 8,
            "RIGHT_ARM_HOME_COLOR": 0,
            "RIGHT_ARM_AWAY_COLOR": 1,
            "RIGHT_ARM_FREQUENCY": 0,
            "SHORTS": 1,
            "SHORTS_HOME_COLOR": 0,
            "SHORTS_AWAY_COLOR": 1,
            "SHORTS_FREQUENCY": 0,
            "LEFT_KNEE": 8,
            "LEFT_KNEE_HOME_COLOR": 0,
            "LEFT_KNEE_AWAY_COLOR": 1,
            "LEFT_KNEE_FREQUENCY": 0,
            "RIGHT_KNEE": 8,
            "RIGHT_KNEE_HOME_COLOR": 0,
            "RIGHT_KNEE_AWAY_COLOR": 1,
            "RIGHT_KNEE_FREQUENCY": 0,
            "KNEE_FREQUENCY_PAIRED": 1,
            "LEFT_ANKLE": 1,
            "LEFT_ANKLE_HOME_COLOR": 1,
            "LEFT_ANKLE_AWAY_COLOR": 1,
            "LEFT_ANKLE_FREQUENCY": 0,
            "RIGHT_ANKLE": 1,
            "RIGHT_ANKLE_HOME_COLOR": 1,
            "RIGHT_ANKLE_AWAY_COLOR": 1,
            "RIGHT_ANKLE_FREQUENCY": 0,
            "SOCK_LENGTH_HOME": 5,
            "SOCK_LENGTH_AWAY": 5,
        },
    },
    {
        "id": "clean_minimal",
        "name": "Clean Minimal (No Accessories)",
        "subtitle": "Removes all on-court body accessories while keeping standard crew socks",
        "accent": "#94a3b8",
        "highlights": (
            "Clears headband, sleeves, bands, tights, knee & ankle gear",
            "Preserves your equipped shoes & colorways",
            "Socks: Crew Socks (Home & Away)",
        ),
        "values": {
            **_zero_clearable_base(),
            "SOCK_LENGTH_HOME": 2,
            "SOCK_LENGTH_AWAY": 2,
        },
    },
)

PRESET_BY_ID: dict[str, dict[str, Any]] = {p["id"]: p for p in ACCESSORY_PRESETS}


def validate_accessory_values(raw: Any) -> dict[str, int]:
    if not isinstance(raw, dict):
        raise ValueError("Accessory values must be an object")
    clean: dict[str, int] = {}
    for k, v in raw.items():
        if k not in FIELD_BY_KEY:
            raise ValueError(f"Unknown accessory field: {k}")
        if isinstance(v, bool) or not isinstance(v, (int, float)):
            try:
                ival = int(str(v), 0)
            except (TypeError, ValueError) as exc:
                raise ValueError(f"Invalid integer for {k}: {v!r}") from exc
        else:
            ival = int(v)
        meta = FIELD_BY_KEY[k]
        if ival < int(meta["min_val"]) or ival > int(meta["max_val"]):
            raise ValueError(
                f"{k} out of range ({ival}; allowed {meta['min_val']}..{meta['max_val']})"
            )
        clean[k] = ival
    return clean


def get_preset_values(preset_id: str) -> dict[str, int]:
    preset = PRESET_BY_ID.get(str(preset_id).strip())
    if not preset:
        raise ValueError(f"Unknown accessory preset: {preset_id!r}")
    return dict(preset["values"])


def format_accessories_file(
    values: dict[str, int],
    preset: str = "",
    auto_apply: bool = True,
) -> str:
    clean = validate_accessory_values(values)
    lines = [
        f"# preset={str(preset or '').strip()}",
        f"# auto_apply={1 if auto_apply else 0}",
    ]
    for f in ACCESSORY_FIELDS:
        k = f["key"]
        if k in clean:
            lines.append(f"{k}={clean[k]}")
    return "\n".join(lines) + "\n"


def parse_accessories_file(path: Path) -> tuple[str, bool, dict[str, int]]:
    if not path.exists():
        return "", True, {}
    preset = ""
    auto_apply = True
    raw_vals: dict[str, Any] = {}
    for raw_line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        line = raw_line.strip()
        if not line:
            continue
        if line.startswith("#"):
            body = line[1:].strip()
            if body.startswith("preset="):
                preset = body[7:].strip()
            elif body.startswith("auto_apply="):
                auto_apply = body[11:].strip() != "0"
            continue
        if "=" not in line:
            continue
        k, v = line.split("=", 1)
        k = k.strip()
        v = v.strip()
        if k in FIELD_BY_KEY:
            raw_vals[k] = v
    return preset, auto_apply, validate_accessory_values(raw_vals)


def get_schema_payload() -> dict[str, Any]:
    return {
        "ok": True,
        "groups": list(ACCESSORY_GROUPS),
        "fields": list(ACCESSORY_FIELDS),
        "clearable_keys": list(CLEARABLE_ACCESSORY_KEYS),
        "presets": [
            {
                "id": p["id"],
                "name": p["name"],
                "subtitle": p["subtitle"],
                "accent": p["accent"],
                "highlights": list(p["highlights"]),
                "values": dict(p["values"]),
            }
            for p in ACCESSORY_PRESETS
        ],
    }


CLOSET_LABELS: dict[int, str] = {
    -1: "NBA Home + Away",
    0: "NBA Home (0)",
    1: "NBA Away (1)",
    2: "Pro-Am Home (2)",
    3: "Pro-Am Away (3)",
    4: "Neighborhood / Street (4)",
    5: "Street Alt (5)",
    6: "Street Pad (6)",
    7: "Cutscene (7)",
}

VALID_CLOSETS: frozenset[int] = frozenset(range(-1, 8))


def parse_hex_u32(val: Any, *, field_name: str = "crc") -> int:
    if isinstance(val, bool):
        raise ValueError(f"Invalid {field_name}: boolean not allowed")
    if isinstance(val, (int, float)):
        iv = int(val)
    elif isinstance(val, str):
        s = val.strip()
        if not s:
            raise ValueError(f"Empty {field_name}")
        try:
            iv = int(s, 0)
        except ValueError as exc:
            raise ValueError(f"Invalid {field_name}: {val!r}") from exc
    else:
        raise ValueError(f"Invalid {field_name}: {val!r}")
    if iv <= 0 or iv > 0xFFFFFFFF:
        raise ValueError(f"{field_name} out of uint32 nonzero range: {iv:#x}")
    return iv


def validate_closet_index(val: Any) -> int:
    if isinstance(val, bool):
        raise ValueError("Invalid closet index: boolean")
    try:
        iv = int(val)
    except (TypeError, ValueError) as exc:
        raise ValueError(f"Invalid closet index: {val!r}") from exc
    if iv not in VALID_CLOSETS:
        raise ValueError(f"Closet index out of range ({iv}; allowed -1..7)")
    return iv


def format_wardrobe_cmd_file(
    *,
    crc: int | None = None,
    slot_crc: int | None = None,
    closet: int = -1,
) -> str:
    c = validate_closet_index(closet)
    lines: list[str] = [f"closet={c}"]
    if crc is not None:
        lines.append(f"crc=0x{parse_hex_u32(crc, field_name='crc'):08X}")
    if slot_crc is not None:
        lines.append(f"slot_crc=0x{parse_hex_u32(slot_crc, field_name='slot_crc'):08X}")
    return "\n".join(lines) + "\n"


def _is_raw_iff_path(val: str) -> bool:
    low = val.strip().lower()
    if not low:
        return True
    return (
        low.startswith("store/thumbnails/")
        or low.startswith("shoes/win64/")
        or low.endswith(".iff")
    )


def humanize_wardrobe_name(name: str, asset: str = "") -> str:
    raw_name = str(name or "").strip()
    raw_asset = str(asset or "").strip()
    if raw_name and not _is_raw_iff_path(raw_name):
        return raw_name

    src = raw_asset or raw_name
    if not src:
        return ""
    base = src.replace("\\", "/").rsplit("/", 1)[-1]
    if "." in base:
        base = base.split(".", 1)[0]
    if base.lower().startswith("acc_"):
        base = base[4:]
    words = [w for w in base.replace("_", " ").split() if w]
    return " ".join(w[0].upper() + w[1:] if len(w) > 1 else w.upper() for w in words)


def filter_wardrobe_items(
    items: list[dict[str, Any]],
    query: str = "",
    slot: str = "all",
    offset: int = 0,
    limit: int = 120,
) -> dict[str, Any]:
    if not isinstance(items, list):
        items = []
    q = str(query or "").strip().lower()
    slot_str = str(slot or "all").strip().lower() or "all"
    off = max(0, int(offset or 0))
    lim = max(1, min(300, int(limit or 120)))

    slot_counts: dict[str, int] = {"all": len(items), "shoes": 0}
    for it in items:
        if not isinstance(it, dict):
            continue
        if it.get("shoe"):
            slot_counts["shoes"] = slot_counts.get("shoes", 0) + 1
        s_num = it.get("slot")
        if s_num is not None:
            k = str(int(s_num))
            slot_counts[k] = slot_counts.get(k, 0) + 1

    target_slot_num: int | None = None
    want_shoes = False
    if slot_str == "shoes":
        want_shoes = True
    elif slot_str != "all":
        try:
            target_slot_num = int(slot_str)
        except ValueError:
            target_slot_num = None

    matched: list[dict[str, Any]] = []
    for it in items:
        if not isinstance(it, dict):
            continue
        if want_shoes and not it.get("shoe"):
            continue
        if target_slot_num is not None and int(it.get("slot", -1)) != target_slot_num:
            continue
        raw_name = str(it.get("name", ""))
        raw_asset = str(it.get("asset", ""))
        disp = humanize_wardrobe_name(raw_name, raw_asset)
        if q:
            hay = " ".join(
                (
                    disp,
                    raw_name,
                    raw_asset,
                    str(it.get("cat", "")),
                    str(it.get("crc", "")),
                )
            ).lower()
            if not all(tok in hay for tok in q.split()):
                continue
        entry = dict(it)
        if disp:
            entry["display_name"] = disp
            if _is_raw_iff_path(raw_name):
                entry["name"] = disp
        matched.append(entry)

    return {
        "total": len(items),
        "filtered": len(matched),
        "offset": off,
        "limit": lim,
        "items": matched[off : off + lim],
        "slot_counts": slot_counts,
    }
