"""Original native type-2 animations for the H6076 light controller."""

from math import cos, pi

_SELECTORS = {
    "tidal_drift": 0x7101,
    "copper_glow": 0x7102,
    "rim_light": 0x7103,
    "colour_signal": 0x7104,
}


def _layer(
    palette: tuple[int, ...],
    *,
    envelope: tuple[int, int, int, int, int, int],
    brightness_type: int = 0,
    area: tuple[int, int] = (0, 10),
    band_ics: int = 0,
    distribution: int = 0,
    color_speed: int = 0,
    internal_motion: tuple[int, int, int] = (0, 0, 0),
    travel: tuple[int, int, int] = (0, 0, 0),
    priority: int = 1,
) -> bytes:
    start, width = area
    area_byte = ((width % 10) << 4) | start
    selection = (1, 0, band_ics) if band_ics else (0, 0, 1)
    colors = b"".join(color.to_bytes(3, "big") for color in palette)
    # Each layer has one brightness envelope: maximum, minimum, order, speed and two hold times.
    record = (
        bytes(
            (
                area_byte,
                *selection,
                brightness_type,
                1,
                *envelope,
                distribution,
                color_speed,
                0,
                len(palette),
            )
        )
        + colors
        + bytes((*internal_motion, *travel, priority))
    )
    return bytes((len(record),)) + record


def _tint(shadow: int, light: int, level: float) -> int:
    color = 0
    for shift in (16, 8, 0):
        low = (shadow >> shift) & 255
        high = (light >> shift) & 255
        color |= round(low + (high - low) * level) << shift
    return color


def _ease(value: float) -> float:
    x = max(0.0, min(1.0, value))
    return x * x * (3 - 2 * x)


def _pulse(index: int, peak: int, rise: float, fall: float) -> float:
    distance = (index - peak + rise) % 13 - rise
    width = rise if distance < 0 else fall
    return (1 + cos(pi * distance / width)) / 2 if abs(distance) < width else 0.0


def _field(
    palette: tuple[int, ...],
    area: tuple[int, int],
    order: int,
    maximum: int,
    minimum: int,
    speed: int,
) -> bytes:
    # The brightness gradient stays on the same LEDs while the controller interpolates the color of the field.
    return _layer(
        palette,
        area=area,
        brightness_type=2,
        envelope=(maximum, minimum, order, 0, 0, 0),
        distribution=0,
        color_speed=speed,
    )


def _tidal_drift() -> tuple[bytes, ...]:
    # The lower reach fills first and remains lit while the tide advances into the next reach.
    heights = tuple((1 - cos(2 * pi * index / 13)) / 2 for index in range(13))
    fields = []
    for area, order, threshold, shadow, lit, maximum in (
        ((0, 4), 0, 0.05, 0x174A55, 0x71B9AE, 164),
        ((1, 5), 3, 0.30, 0x19444F, 0x9CC3A7, 173),
        ((3, 4), 2, 0.55, 0x203D45, 0xDCB58C, 164),
    ):
        palette = tuple(
            _tint(shadow, lit, _ease((height - threshold) / 0.50)) for height in heights
        )
        fields.append(_field(palette, area, order, maximum, 43, 230))
    return tuple(fields)


def _copper_glow() -> tuple[bytes, ...]:
    fields = []
    for area, center, rise, decay, shade, hot, speed in (
        ((0, 4), 2, 3.8, 7.2, 0x79320E, 0xEC913B, 237),
        ((2, 4), 4, 3.1, 8.0, 0x6E2D0D, 0xF1A147, 243),
        ((4, 3), 6, 4.1, 7.3, 0x722A0B, 0xDB7D30, 239),
    ):
        palette = tuple(
            _tint(shade, hot, _pulse(index, center, rise, decay)) for index in range(13)
        )
        fields.append(_field(palette, area, 3, 189, 68, speed))
    return tuple(fields)


def _rim_light() -> tuple[bytes, ...]:
    # A full cosine cycle traverses the length and returns. Its speed falls to zero at either endpoint.
    position = tuple((1 - cos(2 * pi * index / 13)) / 2 for index in range(13))
    lower = tuple(_tint(0x12212A, 0xBDCCA1, (1 - x) ** 2) for x in position)
    middle = tuple(_tint(0x251C39, 0xC5D79D, 4 * x * (1 - x)) for x in position)
    upper = tuple(_tint(0x191F33, 0xBCCCAE, x**2) for x in position)
    return (
        _field(lower, (0, 4), 0, 181, 9, 241),
        _field(middle, (1, 5), 3, 175, 8, 241),
        _field(upper, (3, 4), 2, 181, 9, 241),
    )


def _colour_signal() -> tuple[bytes, ...]:
    layers = []
    for area, order, warm_at, echo_at, warm, echo, maximum in (
        ((0, 4), 0, 2, None, 0xEEA26D, 0x30232E, 178),
        ((1, 5), 3, 4, 11, 0xE9A584, 0x537B86, 175),
        ((4, 3), 2, 5, 9, 0xAA7D6E, 0x77AAB1, 166),
    ):
        colors = []
        for index in range(13):
            color = _tint(0x30232E, warm, _pulse(index, warm_at, 2.8, 4.0))
            if echo_at is not None:
                color = _tint(color, echo, _pulse(index, echo_at, 1.8, 2.8))
            colors.append(color)
        layers.append(_field(tuple(colors), area, order, maximum, 33, 243))
    return tuple(layers)


def animation_selector(profile_name: str) -> int:
    return _SELECTORS[profile_name]


def animation_parameter(profile_name: str) -> bytes:
    """Return the layer count and length-prefixed records for a native scene upload."""
    layers = {
        "tidal_drift": _tidal_drift,
        "copper_glow": _copper_glow,
        "rim_light": _rim_light,
        "colour_signal": _colour_signal,
    }[profile_name]()
    return bytes((len(layers),)) + b"".join(layers)
