"""Original effects for the H6022 native scene engine.

Scene format reference: dvdavd/govee-lan-ha, govee_scene.py at
bc6a10252f46b6c6caf1536a05c9c2f9a9c096ab. Copyright (c) 2026 dvdavd, MIT.
"""

_DREAM_UP = (0x0E, 0x0D)
_FIRE = (0x0F, 0x00)
_RIGHT = 4
_ROWS = 11
_COLUMNS = 12

_SCENE_IDS = {
    "tidal_drift": 0x7101,
    "copper_glow": 0x7102,
    "rim_light": 0x7103,
    "colour_signal": 0x7104,
}

_SHORT_SCENES = {
    "tidal_drift": (
        _DREAM_UP,
        34,
        (
            (16, 46, 65),
            (18, 83, 91),
            (27, 119, 112),
            (44, 151, 129),
            (87, 181, 154),
            (39, 110, 108),
        ),
    ),
    "copper_glow": (
        _FIRE,
        25,
        (
            (114, 35, 18),
            (137, 44, 21),
            (159, 55, 26),
            (186, 69, 32),
            (211, 88, 40),
            (228, 111, 55),
        ),
    ),
}


def _carousel_helix(colors):
    groups = {}
    for row in range(1, _ROWS - 1):
        for column in range(_COLUMNS):
            color = colors[(column - (row - 1) // 3) % _COLUMNS]
            if row in (1, 2, 8, 9):
                color = tuple(channel * 3 // 5 for channel in color)
            groups.setdefault(color, []).append(row * _COLUMNS + column)
    return tuple(groups.items())


def _oscillating_band():
    groups = {}
    heights = (3, 3, 4, 5, 6, 7, 7, 7, 6, 5, 4, 3)
    for column, center in enumerate(heights):
        depth = center - 3
        color = (182 - depth * 31, 97 + depth * 4, 57 + depth * 26)
        for offset, brightness in ((-2, 20), (-1, 53), (0, 100), (1, 53), (2, 20)):
            shade = tuple(channel * brightness // 100 for channel in color)
            groups.setdefault(shade, []).append((center + offset) * _COLUMNS + column)
    return tuple(groups.items())


_MATRIX_SCENES = {
    "rim_light": (
        (24, 21, 44),
        33,
        (
            _RIGHT,
            79,
            94,
            _carousel_helix(
                (
                    (155, 67, 33),
                    (168, 79, 42),
                    (148, 88, 55),
                    (105, 102, 82),
                    (64, 110, 123),
                    (41, 101, 154),
                    (28, 79, 171),
                    (35, 67, 153),
                    (64, 65, 124),
                    (87, 66, 93),
                    (113, 64, 67),
                    (138, 63, 49),
                )
            ),
        ),
    ),
    "colour_signal": (
        (22, 16, 29),
        44,
        (_RIGHT, 77, 95, _oscillating_band()),
    ),
}


def animation_selector(profile_name: str) -> int:
    """Return the scene ID used to activate the animation."""
    return _SCENE_IDS[profile_name]


def animation_parameter(profile_name: str) -> bytes:
    """Encode the scene parameter for the lamp controller."""
    if profile_name in _SHORT_SCENES:
        renderer, speed, palette = _SHORT_SCENES[profile_name]
        colors = bytes(channel for color in palette for channel in color)
        return bytes((0x00, *renderer, speed, len(colors))) + colors

    background, opacity, *layers = _MATRIX_SCENES[profile_name]
    body = bytearray((0x41, *background, opacity, 0, len(layers)))
    for z_order, (mode, speed, level, groups) in enumerate(layers, start=1):
        pixels = bytearray()
        for color, indices in groups:
            pixels.extend((len(indices), *color, *indices))
        body.extend((len(pixels) + 15, 0, 3, len(pixels) + 1, 0, len(groups)))
        body.extend(pixels)
        body.extend((speed, level, mode, 0, z_order, 255, 255, 0, 0, 0, 0))
    return bytes(body)
