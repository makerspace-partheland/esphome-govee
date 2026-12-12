from base64 import b64decode
from functools import reduce
from operator import xor
from pathlib import Path

from esphome import automation
import esphome.codegen as cg
from esphome.components import (
    binary_sensor,
    button,
    light,
    number,
    select,
    sensor,
    switch,
    text_sensor,
    time,
    uart,
    udp,
)
from esphome.components.light.effects import register_rgb_effect
from esphome.components.light.types import LightEffect
from esphome.components.noise import validate_encryption_key
import esphome.config_validation as cv
from esphome.const import (
    CONF_API,
    CONF_BACKGROUND_COLOR,
    CONF_BLUE,
    CONF_BOARD,
    CONF_BRIGHTNESS,
    CONF_COLOR,
    CONF_DEFAULT_TRANSITION_LENGTH,
    CONF_DISABLED_BY_DEFAULT,
    CONF_EFFECTS,
    CONF_ENCRYPTION,
    CONF_ESPHOME,
    CONF_GAMMA_CORRECT,
    CONF_GREEN,
    CONF_ID,
    CONF_INITIAL_STATE,
    CONF_INITIAL_VALUE,
    CONF_KEY,
    CONF_LIGHT,
    CONF_LIGHT_ID,
    CONF_MINUTES,
    CONF_MODE,
    CONF_MODEL,
    CONF_NAME,
    CONF_NUMBER,
    CONF_OUTPUT_ID,
    CONF_PLATFORM,
    CONF_PROJECT,
    CONF_RED,
    CONF_RESTORE_MODE,
    CONF_RESTORE_STATE,
    CONF_RX_PIN,
    CONF_SEGMENTS,
    CONF_STATE,
    CONF_TIME_ID,
    CONF_TX_PIN,
    CONF_TYPE_ID,
    CONF_UART_ID,
    DEVICE_CLASS_CONNECTIVITY,
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_PROBLEM,
    ENTITY_CATEGORY_CONFIG,
    ENTITY_CATEGORY_DIAGNOSTIC,
    UNIT_MINUTE,
    UNIT_PERCENT,
)
from esphome.core import CORE, ID
import esphome.final_validate as fv
from esphome.helpers import copy_file_if_changed

from . import DOMAIN, VERSION, h6022_animations, h6076_animations
from .external_scenes import SOURCES, load_external_scenes
from .h6022_scenes import H6022_SCENE_NAMES

DREAMVIEW_MUSIC_EFFECTS = [
    "Rhythmus",
    "Sprießen",
    "Glänzend",
    "Beat",
    "In Wellen",
    "Spektrum",
    "Rollen",
    "Sternenlicht",
    "Klaviertasten",
    "Springend",
    "Leuchtend",
    "Hüpfen",
    "Brillant",
    "Pulsieren",
    "Blenden",
    "Faszination",
    "Aufstrebend",
    "Kadenz",
    "Ausgelassen",
    "Fluktuieren",
    "Lustig",
    "Schimmern",
]

CONF_BACKGROUND_BRIGHTNESS = "background_brightness"
CONF_BAR_SWITCHES = "bar_switches"
CONF_TABLE_SEGMENTS = "table_segments"
CONF_BAR_SEGMENTS = "bar_segments"
CONF_CALM = "calm"
CONF_COLOR_INDEX = "color_index"
CONF_CUSTOM_ACTION_TYPE = "custom_action_type"
CONF_CUSTOM_BRIGHTNESS_MIN = "custom_brightness_min"
CONF_CUSTOM_BRIGHTNESS_MAX = "custom_brightness_max"
CONF_CUSTOM_BRIGHTNESS_SHAPE = "custom_brightness_shape"
CONF_CUSTOM_COLOR_CHANGE = "custom_color_change"
CONF_CUSTOM_COLOR_DISTRIBUTION = "custom_color_distribution"
CONF_CUSTOM_COLOR_ORDER = "custom_color_order"
CONF_CUSTOM_DECAY_SPEED = "custom_decay_speed"
CONF_CUSTOM_DIRECTION = "custom_direction"
CONF_CUSTOM_IDLE_BRIGHTNESS = "custom_idle_brightness"
CONF_CUSTOM_SPOT_LENGTH = "custom_spot_length"
CONF_EFFECT_ID = "effect_id"
CONF_EXTERNAL_SCENES = "external_scenes"
CONF_FIXED_COLOR = "fixed_color"
CONF_GOVEE_H6076_ID = "govee_h6076_id"
CONF_GOVEE_H6076_MUSIC = "govee_h6076_music"
CONF_GOVEE_H6076_SCENE = "govee_h6076_scene"
CONF_GOVEE_H6076_SEGMENTS = "govee_h6076_segments"
CONF_GRADIENT = "gradient"
CONF_LOCAL_MUSIC = "local_music"
CONF_MUSIC_PALETTE = "music_palette"
CONF_MUSIC_COLORS = "music_colors"
MUSIC_COLOR_COUNT = 8
DEFAULT_MUSIC_PALETTE = [
    0xFF0000,
    0xFF7F00,
    0xFFFF00,
    0x00FF00,
    0x0000FF,
    0x00FFFF,
    0x8B00FF,
    0xFFFFFF,
]
CONF_MUSIC_SENSITIVITY = "music_sensitivity"
CONF_DREAMVIEW = "dreamview"
CONF_DREAMVIEW_STATUS = "dreamview_status"

CONF_PARTICIPANT = "participant"
CONF_RUNNING = "running"
CONF_FR_ADDRESS = "fr_address"
CONF_MUSIC_EFFECT = "music_effect"
CONF_MUSIC_VARIANT = "music_variant"
CONF_MEMBERS = "members"
CONF_MANAGE_GROUP = "manage_group"
CONF_MEMBER_BRIGHTNESS = "member_brightness"
CONF_SAME_BRIGHTNESS = "same_brightness"
CONF_SYNCHRONIZATION = "synchronization"
CONF_CREATE_GROUP = "create_group"
CONF_REMOVE_GROUP = "remove_group"
CONF_STATUS = "status"
CONF_CONNECTION = "connection"
CONF_PROBLEM = "problem"
CONF_RHYTHM_CALM = "rhythm_calm"
CONF_DEVICE_MUSIC_SENSITIVITY = "device_music_sensitivity"
CONF_TOUCH_SUMMARY = "touch_summary"
CONF_WAKE_SUMMARY = "wake_summary"
CONF_PROGRAM_STATUS = "program_status"
CONF_NATIVE_PROGRAM = "native_program"
CONF_ANIMATIONS = "animations"
CONF_GOVEE_ANIMATION = "govee_animation"
CONF_PROFILE = "profile"
CONF_RENDER_LOCALLY = "render_locally"
CONF_SCENE_PRESETS = "scene_presets"
CONF_SLOTS = "slots"
CONF_REFRESH = "refresh"
H6022_DIRECT_SCENES = (0x2A, 0x2C, 0x2B, 0x28, 0x2E, 0x29, 0x63, 0x23, 0x26, 0x2D, 0x2F)
# Bits 16..23 identify the AA 05 status record subtype; low bits are the device's program ID.
H6022_PROGRAMS = {
    "Statische Farbe": 0x0D0000,
    **{H6022_SCENE_NAMES[code]: 0x040000 | code for code in H6022_DIRECT_SCENES},
    "Energie": 0x130039,
    "Rhythmus": 0x130038,
    "Spektrum": 0x130054,
    "Lichtwellen": 0x130063,
    "Farbmalerei": 0x130055,
    "Hüpfen": 0x130033,
    "Löwenzahn": 0x130064,
    "Meteorregen": 0x130065,
}
ANIMATION_NAMES = {
    "tidal_drift": "Tidal Drift",
    "copper_glow": "Copper Glow",
    "rim_light": "Carousel",
    "colour_signal": "Echo Wave",
}
ANIMATION_PROFILE_SCHEMA = cv.one_of(*ANIMATION_NAMES, lower=True)
H6076_LOCAL_RENDERERS = {
    "tidal_drift": "render_tidal_drift",
    "copper_glow": "render_copper_glow",
    "rim_light": "render_running_light",
    "colour_signal": "render_colour_signal",
}


def h6022_animation_options(config):
    profiles = config.get(CONF_NATIVE_PROGRAM, {}).get(CONF_ANIMATIONS, [])
    return {
        h6022_animations.animation_selector(profile): profile for profile in profiles
    }


def h6022_scene_upload(raw):
    # The short preset uses opcode 04, while a matrix begins with 58 5A.
    scene = {0: b"\x04", 0x41: b"\x58\x5a"}[raw[0]] + raw[1:]
    count = (len(scene) + 2 + 16) // 17
    body = bytes((1, count)) + scene
    payload = bytearray()
    for index in range(count):
        chunk = body[17 * index : 17 * (index + 1)]
        record = bytes((0xA3, 0xFF if index == count - 1 else index)) + chunk.ljust(
            17, b"\x00"
        )
        payload.extend(record)
        payload.append(reduce(xor, record))
    packet = b"\x55\x01" + len(payload).to_bytes(4, "little") + b"\x83" + payload
    return packet + bytes((sum(packet) & 0xFF,))


CONF_NATIVE_SLEEP = "native_sleep"
CONF_NATIVE_TIMER_COUNT = "native_timer_count"
CONF_NATIVE_TIMER_SUMMARY = "native_timer_summary"
CONF_NATIVE_WAKE_STATUS = "native_wake_status"
CONF_PIANO_BARS = "piano_bars"
CONF_SCENE = "scene"
CONF_SEGMENT = "segment"
CONF_SHAPE = "shape"
CONF_SLEEP_REMAINING = "sleep_remaining"
CONF_SLEEP_STATUS = "sleep_status"
CONF_SLEEP_TIMER = "sleep_timer"

DEPENDENCIES = ["uart"]
H6022_BOARD = "generic-rtl8720cm-4mb-1712k"
ns = cg.esphome_ns.namespace(DOMAIN)
GoveeLight = ns.class_("GoveeLight", light.LightOutput, cg.Component, uart.UARTDevice)
H6022CalmSwitch = ns.class_("H6022CalmSwitch", switch.Switch)
H6022SensitivityNumber = ns.class_("H6022SensitivityNumber", number.Number)
H6022ProgramSelect = ns.class_("H6022ProgramSelect", select.Select)
H6022ScenePresetSelect = ns.class_("H6022ScenePresetSelect", select.Select)
H6022ScenePresetRefresh = ns.class_("H6022ScenePresetRefresh", button.Button)
GoveeMusicEffect = ns.class_("GoveeMusicEffect", LightEffect)
GoveeMusicSensitivityNumber = ns.class_(
    "GoveeMusicSensitivityNumber", number.Number, cg.Component
)
GoveeSleepNumber = ns.class_("GoveeSleepNumber", number.Number)

SLEEP_SENSORS = {
    CONF_SLEEP_REMAINING: sensor.sensor_schema(
        unit_of_measurement=UNIT_MINUTE,
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_DURATION,
    ),
    CONF_NATIVE_TIMER_COUNT: sensor.sensor_schema(
        accuracy_decimals=0, entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
    CONF_NATIVE_WAKE_STATUS: sensor.sensor_schema(
        accuracy_decimals=0, entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
}
SLEEP_TEXT_SENSORS = {
    CONF_SLEEP_STATUS: text_sensor.text_sensor_schema(),
    CONF_NATIVE_TIMER_SUMMARY: text_sensor.text_sensor_schema(
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
}


CUSTOM_MUSIC_FIELDS = {
    CONF_CUSTOM_BRIGHTNESS_SHAPE: cv.enum(
        {
            "uniform_min": 0,
            "peak": 1,
            "valley": 2,
            "rising": 3,
            "falling": 4,
            "uniform_max": 5,
        },
        lower=True,
    ),
    CONF_CUSTOM_SPOT_LENGTH: cv.int_range(min=1, max=14),
    CONF_CUSTOM_ACTION_TYPE: cv.int_range(min=1, max=6),
    CONF_CUSTOM_DIRECTION: cv.enum({"forward": 5, "reverse": 4}, lower=True),
    CONF_CUSTOM_IDLE_BRIGHTNESS: cv.int_range(min=0, max=100),
    CONF_CUSTOM_DECAY_SPEED: cv.int_range(min=1, max=5),
    CONF_CUSTOM_COLOR_DISTRIBUTION: cv.enum(
        {"uniform": 0, "blocks": 2, "gradient": 3}, lower=True
    ),
    CONF_CUSTOM_COLOR_CHANGE: cv.enum({"hold": 0, "timed": 1}, lower=True),
    CONF_CUSTOM_COLOR_ORDER: cv.enum({"sequential": 0, "random": 1}, lower=True),
}


def validate_music_settings(config):
    for key in CUSTOM_MUSIC_FIELDS:
        legacy = key.replace("custom_", "ab_", 1)
        if legacy in config:
            if key in config and config[key] != config[legacy]:
                raise cv.Invalid(f"{key} and {legacy} must not conflict")
            config[key] = config.pop(legacy)
    mode = str(config.get(CONF_MODE, "energetic"))
    if mode == "experimental_ab":
        mode = "custom"
    for key in (CONF_CUSTOM_BRIGHTNESS_MIN, CONF_CUSTOM_BRIGHTNESS_MAX):
        if key in config and mode != "custom":
            raise cv.Invalid(f"{key} requires mode: custom")
    if config.get(CONF_CUSTOM_BRIGHTNESS_MIN, 20) > config.get(
        CONF_CUSTOM_BRIGHTNESS_MAX, 100
    ):
        raise cv.Invalid(
            "custom_brightness_min must be less than or equal to custom_brightness_max"
        )
    for key in (
        CONF_CUSTOM_BRIGHTNESS_SHAPE,
        CONF_CUSTOM_SPOT_LENGTH,
        CONF_CUSTOM_ACTION_TYPE,
    ):
        if key in config and mode != "custom":
            raise cv.Invalid(f"{key} requires mode: custom")
    if (mode != "custom" or config.get(CONF_CUSTOM_ACTION_TYPE, 1) != 1) and any(
        key in config
        for key in (
            CONF_CUSTOM_DIRECTION,
            CONF_CUSTOM_IDLE_BRIGHTNESS,
            CONF_CUSTOM_DECAY_SPEED,
            CONF_CUSTOM_COLOR_ORDER,
            CONF_CUSTOM_COLOR_CHANGE,
            CONF_CUSTOM_COLOR_DISTRIBUTION,
        )
    ):
        raise cv.Invalid(
            "custom_direction, custom_idle_brightness, custom_decay_speed, custom_color_order, "
            "custom_color_change and custom_color_distribution require mode: custom and "
            "custom_action_type: 1"
        )
    if CONF_FIXED_COLOR in config and mode not in {
        "rhythm",
        "bounce",
        "hopping",
        "beat",
        "spray",
    }:
        raise cv.Invalid(
            "fixed_color is only supported by rhythm, bounce, hopping, beat and spray"
        )
    if CONF_CALM in config and mode != "rhythm":
        raise cv.Invalid("calm is only supported by rhythm")
    if CONF_PIANO_BARS in config and mode != "piano":
        raise cv.Invalid("piano_bars requires piano")
    if CONF_GRADIENT in config and mode not in {"separation", "piano", "day_and_night"}:
        raise cv.Invalid(
            "gradient is only supported by separation, piano and day_and_night"
        )
    if CONF_BACKGROUND_COLOR in config and mode not in {"starlight", "dynamism"}:
        raise cv.Invalid("background_color is only supported by starlight and dynamism")
    if CONF_BACKGROUND_BRIGHTNESS in config and mode != "dynamism":
        raise cv.Invalid("background_brightness is only supported by dynamism")
    return config


@register_rgb_effect(
    CONF_GOVEE_H6076_MUSIC,
    GoveeMusicEffect,
    "Music",
    {
        **{
            cv.Optional(key): validator
            for key, validator in CUSTOM_MUSIC_FIELDS.items()
        },
        **{
            cv.Optional(key.replace("custom_", "ab_", 1)): validator
            for key, validator in CUSTOM_MUSIC_FIELDS.items()
        },
        cv.Optional(CONF_CUSTOM_BRIGHTNESS_MIN): cv.int_range(min=0, max=100),
        cv.Optional(CONF_CUSTOM_BRIGHTNESS_MAX): cv.int_range(min=0, max=100),
        cv.Optional(CONF_PIANO_BARS): cv.int_range(min=1, max=14),
        cv.Optional(CONF_GRADIENT): cv.boolean,
        cv.Optional(CONF_BACKGROUND_COLOR): cv.int_range(min=0, max=0xFFFFFF),
        cv.Optional(CONF_BACKGROUND_BRIGHTNESS): cv.int_range(min=0, max=50),
        cv.Optional(CONF_FIXED_COLOR): cv.int_range(min=0, max=0xFFFFFF),
        cv.Optional(CONF_CALM): cv.boolean,
        cv.Required(CONF_GOVEE_H6076_ID): cv.use_id(GoveeLight),
        cv.Optional(CONF_MODE, default="energetic"): cv.enum(
            {
                "custom": 0xFF,
                "experimental_ab": 0xFF,
                "energy_legacy": 0x05,
                "spectrum": 0x90,
                "scroll": 0x91,
                "double_separate": 0x5D,
                "tiaodong": 0x4A,
                "piano": 0x34,
                "fountain": 0x35,
                "dynamism": 0x33,
                "flow": 0x59,
                "starlight": 0x98,
                "bloom": 0x30,
                "bright": 0x31,
                "day_and_night": 0x37,
                "rhythm": 0x04,
                "beat": 0x06,
                "energetic": 0x00,
                "bounce": 0x08,
                "hopping": 0x02,
                "spray": 0x07,
                "skittles": 0x4D,
                "torch": 0x50,
                "candy_crush": 0x4E,
                "fusion": 0x4F,
                "shiny": 0x51,
                "separation": 0x32,
                "starry_sky": 0x16,
                "music_blink": 0x8F,
                "across": 0x8E,
                "double_scroll": 0x5A,
                "new_scroll": 0x71,
            },
            lower=True,
        ),
    },
    validate_music_settings,
)
async def govee_music_to_code(config, effect_id):
    var = cg.new_Pvariable(effect_id, config[CONF_NAME])
    parent = await cg.get_variable(config[CONF_GOVEE_H6076_ID])
    cg.add(var.set_parent(parent))
    cg.add(var.set_mode(config[CONF_MODE]))
    for key in (
        *CUSTOM_MUSIC_FIELDS,
        CONF_CUSTOM_BRIGHTNESS_MIN,
        CONF_CUSTOM_BRIGHTNESS_MAX,
        CONF_PIANO_BARS,
        CONF_GRADIENT,
        CONF_BACKGROUND_COLOR,
        CONF_BACKGROUND_BRIGHTNESS,
    ):
        if key in config:
            cg.add(getattr(var, f"set_{key}")(config[key]))
    if CONF_FIXED_COLOR in config:
        cg.add(var.set_color(config[CONF_FIXED_COLOR]))
    if CONF_CALM in config:
        cg.add(var.set_calm(config[CONF_CALM]))
    return var


GoveeSceneEffect = ns.class_("GoveeSceneEffect", LightEffect)
SCENES = {
    "night_light": 2,
    "fireworks": 41,
    "white_light": 99,
    "stacking": 36,
    "bouncing_ball": 38,
    "bubble": 40,
    "rainbow": 22,
    "meteor": 50,
    "ripple": 35,
}


def validate_scene(value):
    value = cv.string_strict(value).lower()
    if value in SCENES:
        return value
    if (
        value.startswith("scene_")
        and 1 <= len(value[6:]) <= 5
        and value[6:].isascii()
        and value[6:].isdigit()
    ):
        code = int(value[6:])
        if 0 < code <= 0xFFFF and value == f"scene_{code}":
            return value
    raise cv.Invalid(
        "Expected a direct scene name or a catalogue ID such as scene_2143"
    )


@register_rgb_effect(
    CONF_GOVEE_H6076_SCENE,
    GoveeSceneEffect,
    "Scene",
    {
        cv.Required(CONF_GOVEE_H6076_ID): cv.use_id(GoveeLight),
        cv.Required(CONF_SCENE): validate_scene,
    },
)
async def govee_scene_to_code(config, effect_id):
    var = cg.new_Pvariable(effect_id, config[CONF_NAME])
    parent = await cg.get_variable(config[CONF_GOVEE_H6076_ID])
    cg.add(var.set_parent(parent))
    scene = config[CONF_SCENE]
    if scene in SCENES:
        cg.add(var.set_scene(SCENES[scene]))
    else:
        lamp = next(
            item
            for item in CORE.config[CONF_LIGHT]
            if item.get(CONF_OUTPUT_ID) == config[CONF_GOVEE_H6076_ID]
        )
        code = int(scene[6:])
        body = catalogue_scene(lamp, code).body
        cg.add(var.set_scene(code))
        if not body:
            return var
        await set_scene_body(
            var, f"govee_{lamp[CONF_MODEL].lower()}_scene_{code}", body
        )
    return var


async def set_scene_body(effect, array_name, body):
    array_id = ID(array_name, is_declaration=True, type=cg.uint8)
    if CORE.has_id(array_id):
        data = await cg.get_variable(array_id)
    else:
        data = cg.progmem_array(array_id, cg.ArrayInitializer(*body))
    cg.add(effect.set_body(data, len(body)))


@register_rgb_effect(
    CONF_GOVEE_ANIMATION,
    GoveeSceneEffect,
    "Animation",
    {
        cv.Required(CONF_GOVEE_H6076_ID): cv.use_id(GoveeLight),
        cv.Required(CONF_PROFILE): ANIMATION_PROFILE_SCHEMA,
        cv.Optional(CONF_RENDER_LOCALLY, default=False): cv.boolean,
    },
)
async def govee_animation_to_code(config, effect_id):
    effect = cg.new_Pvariable(effect_id, config[CONF_NAME])
    parent = await cg.get_variable(config[CONF_GOVEE_H6076_ID])
    profile = config[CONF_PROFILE]
    cg.add(effect.set_parent(parent))
    if config[CONF_RENDER_LOCALLY]:
        cg.add_define("USE_GOVEE_H6076_RUNNING_LIGHT")
        renderer = cg.RawExpression(
            f"::esphome::govee_h6076::{H6076_LOCAL_RENDERERS[profile]}"
        )
        cg.add(effect.set_running_light(renderer))
        return effect
    code = h6076_animations.animation_selector(profile)
    cg.add(effect.set_scene(code))
    await set_scene_body(
        effect,
        f"govee_h6076_animation_{profile}",
        h6076_animations.animation_parameter(profile),
    )
    return effect


GoveeSegmentsEffect = ns.class_("GoveeSegmentsEffect", LightEffect)
GoveeSegmentLight = ns.class_("GoveeSegmentLight", light.LightOutput)

SEGMENT_LIGHT_SCHEMA = light.light_schema(
    GoveeSegmentLight, light.LightType.RGB
).extend(
    {
        cv.Optional(CONF_GAMMA_CORRECT, default=1.0): cv.positive_float,
        cv.Optional(
            CONF_DEFAULT_TRANSITION_LENGTH, default="0s"
        ): cv.positive_time_period_milliseconds,
    }
)


@register_rgb_effect(
    CONF_GOVEE_H6076_SEGMENTS,
    GoveeSegmentsEffect,
    "Segments",
    {
        cv.Optional(CONF_EFFECT_ID): cv.declare_id(GoveeSegmentsEffect),
        cv.Required(CONF_GOVEE_H6076_ID): cv.use_id(GoveeLight),
        cv.Required(CONF_SEGMENTS): cv.All(
            cv.ensure_list(
                cv.Schema(
                    {
                        cv.Required(CONF_COLOR): cv.int_range(min=0, max=0xFFFFFF),
                        cv.Optional(CONF_BRIGHTNESS, default=100): cv.int_range(
                            min=0, max=100
                        ),
                        cv.Optional(CONF_LIGHT): SEGMENT_LIGHT_SCHEMA,
                    }
                )
            ),
            cv.Length(min=7, max=7),
        ),
    },
)
async def govee_segments_to_code(config, effect_id):
    var = cg.new_Pvariable(config.get(CONF_EFFECT_ID, effect_id), config[CONF_NAME])
    parent = await cg.get_variable(config[CONF_GOVEE_H6076_ID])
    cg.add(var.set_parent(parent))
    for index, segment in enumerate(config[CONF_SEGMENTS]):
        cg.add(var.set_segment(index, segment[CONF_COLOR], segment[CONF_BRIGHTNESS]))
        if CONF_LIGHT in segment:
            cg.add_define("USE_GOVEE_SEGMENT_LIGHTS")
            output = await light.new_light(segment[CONF_LIGHT])
            cg.add(output.set_parent(var))
            cg.add(output.set_segment_index(index))
            cg.add(var.set_segment_light(index, output))
    return var


GoveeMusicColorLight = ns.class_("GoveeMusicColorLight", light.LightOutput)


def validate_music_color(config):
    if CONF_RESTORE_MODE not in config and CONF_RESTORE_STATE not in config:
        config[CONF_RESTORE_STATE] = light.RESTORE_STATE_SCHEMA("all")
    return config


MUSIC_COLOR_SCHEMA = cv.All(
    light.light_schema(
        GoveeMusicColorLight,
        light.LightType.RGB,
        entity_category=ENTITY_CATEGORY_CONFIG,
        icon="mdi:palette",
    ).extend(
        {
            cv.Optional(CONF_GAMMA_CORRECT, default=1.0): cv.positive_float,
            cv.Optional(
                CONF_DEFAULT_TRANSITION_LENGTH, default="0s"
            ): cv.positive_time_period_milliseconds,
        }
    ),
    validate_music_color,
)

GoveeDreamViewSwitch = ns.class_("GoveeDreamViewSwitch", switch.Switch)
GoveeDreamViewButton = ns.class_("GoveeDreamViewButton", button.Button)
GoveeDreamViewSelect = ns.class_("GoveeDreamViewSelect", select.Select)
GoveeDreamViewBrightnessSwitch = ns.class_(
    "GoveeDreamViewBrightnessSwitch", GoveeDreamViewSwitch
)
GoveeDreamViewNumber = ns.class_("GoveeDreamViewNumber", number.Number)
GoveeDreamViewSensitivityNumber = ns.class_(
    "GoveeDreamViewSensitivityNumber", number.Number
)


def validate_dreamview_members(value):
    members = cv.All(cv.ensure_list(cv.mac_address), cv.Length(min=0, max=5))(value)
    addresses = {str(member) for member in members}
    if len(addresses) != len(members):
        raise cv.Invalid("DreamView members must have distinct Bluetooth MAC addresses")
    if addresses & {"00:00:00:00:00:00", "FF:FF:FF:FF:FF:FF"}:
        raise cv.Invalid("DreamView requires individual Bluetooth MAC addresses")
    return members


def validate_dreamview_config(config):
    if config[CONF_MANAGE_GROUP]:
        if CONF_REMOVE_GROUP not in config:
            raise cv.Invalid(
                "remove_group is required when ESPHome manages DreamView",
                path=[CONF_REMOVE_GROUP],
            )
    else:
        if CONF_REMOVE_GROUP in config:
            raise cv.Invalid(
                "Remove the remove_group button for an app-managed DreamView group",
                path=[CONF_REMOVE_GROUP],
            )
        if not config[CONF_MEMBERS]:
            raise cv.Invalid(
                "List the app-managed DreamView members in their app order",
                path=[CONF_MEMBERS],
            )
    if CONF_MEMBER_BRIGHTNESS in config and len(config[CONF_MEMBER_BRIGHTNESS]) != len(
        config[CONF_MEMBERS]
    ):
        raise cv.Invalid(
            "member_brightness must contain exactly one number for each DreamView member, in members order",
            path=[CONF_MEMBER_BRIGHTNESS],
        )
    return config


DREAMVIEW_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Required(CONF_MEMBERS): validate_dreamview_members,
            cv.Optional(CONF_MANAGE_GROUP, default=True): cv.boolean,
            cv.Optional(CONF_SAME_BRIGHTNESS): cv.All(
                switch.switch_schema(
                    GoveeDreamViewBrightnessSwitch, default_restore_mode="DISABLED"
                ),
                cv.requires_component("switch"),
            ),
            cv.Optional(CONF_MEMBER_BRIGHTNESS): cv.All(
                cv.ensure_list(
                    number.number_schema(
                        GoveeDreamViewNumber,
                        unit_of_measurement=UNIT_PERCENT,
                        icon="mdi:brightness-percent",
                    ).extend(
                        {
                            cv.Optional(CONF_MODE, default="SLIDER"): cv.enum(
                                number.NUMBER_MODES, upper=True
                            )
                        }
                    )
                ),
                cv.requires_component("number"),
            ),
            cv.Optional(CONF_MUSIC_SENSITIVITY): cv.All(
                number.number_schema(
                    GoveeDreamViewSensitivityNumber,
                    unit_of_measurement=UNIT_PERCENT,
                    icon="mdi:microphone",
                ).extend(
                    {
                        cv.Optional(CONF_MODE, default="SLIDER"): cv.enum(
                            number.NUMBER_MODES, upper=True
                        )
                    }
                ),
                cv.requires_component("number"),
            ),
            cv.Optional(CONF_MUSIC_EFFECT): cv.All(
                select.select_schema(GoveeDreamViewSelect),
                cv.requires_component("select"),
            ),
            cv.Optional(CONF_MUSIC_VARIANT): cv.All(
                select.select_schema(GoveeDreamViewSelect),
                cv.requires_component("select"),
            ),
            cv.Required(CONF_SYNCHRONIZATION): cv.All(
                switch.switch_schema(
                    GoveeDreamViewSwitch, default_restore_mode="DISABLED"
                ),
                cv.requires_component("switch"),
            ),
            cv.Optional(CONF_CREATE_GROUP): cv.invalid(
                "DreamView groups are configured automatically; remove create_group"
            ),
            cv.Optional(CONF_REMOVE_GROUP): cv.All(
                button.button_schema(
                    GoveeDreamViewButton, entity_category=ENTITY_CATEGORY_CONFIG
                ),
                cv.requires_component("button"),
            ),
            cv.Required(CONF_CONNECTION): cv.All(
                binary_sensor.binary_sensor_schema(
                    device_class=DEVICE_CLASS_CONNECTIVITY,
                    entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                ),
                cv.requires_component("binary_sensor"),
            ),
            cv.Required(CONF_PROBLEM): cv.All(
                binary_sensor.binary_sensor_schema(
                    device_class=DEVICE_CLASS_PROBLEM,
                    entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                ),
                cv.requires_component("binary_sensor"),
            ),
            cv.Optional(CONF_STATUS): cv.All(
                text_sensor.text_sensor_schema(
                    entity_category=ENTITY_CATEGORY_DIAGNOSTIC
                ).extend(
                    {
                        cv.Optional(CONF_DISABLED_BY_DEFAULT, default=True): cv.boolean,
                    }
                ),
                cv.requires_component("text_sensor"),
            ),
        }
    ),
    validate_dreamview_config,
)


BarSwitch = ns.class_("BarSwitch", switch.Switch)
BarSegment = ns.class_("BarSegment", light.LightOutput)
BAR_SEGMENT_SCHEMA = light.light_schema(BarSegment, light.LightType.RGB).extend(
    {
        cv.Optional(CONF_GAMMA_CORRECT, default=1.0): cv.positive_float,
        cv.Optional(
            CONF_DEFAULT_TRANSITION_LENGTH, default="0s"
        ): cv.positive_time_period_milliseconds,
    }
)

CONFIG_SCHEMA = (
    light.RGB_LIGHT_SCHEMA.extend(
        {
            cv.Optional(CONF_GAMMA_CORRECT, default=1.0): cv.positive_float,
            cv.Optional(
                CONF_DEFAULT_TRANSITION_LENGTH, default="0s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_RHYTHM_CALM): cv.All(
                switch.switch_schema(H6022CalmSwitch), cv.requires_component("switch")
            ),
            cv.Optional(CONF_DEVICE_MUSIC_SENSITIVITY): cv.All(
                number.number_schema(H6022SensitivityNumber),
                cv.requires_component("number"),
            ),
            cv.Optional(CONF_TOUCH_SUMMARY): cv.All(
                text_sensor.text_sensor_schema(), cv.requires_component("text_sensor")
            ),
            cv.Optional(CONF_WAKE_SUMMARY): cv.All(
                text_sensor.text_sensor_schema(), cv.requires_component("text_sensor")
            ),
            cv.Optional(CONF_PROGRAM_STATUS): cv.All(
                text_sensor.text_sensor_schema(), cv.requires_component("text_sensor")
            ),
            cv.Optional(CONF_NATIVE_PROGRAM): cv.All(
                select.select_schema(H6022ProgramSelect).extend(
                    {
                        cv.Optional(CONF_ANIMATIONS): cv.ensure_list(
                            ANIMATION_PROFILE_SCHEMA
                        ),
                    }
                ),
                cv.requires_component("select"),
            ),
            cv.Optional(CONF_SCENE_PRESETS): cv.Schema(
                {
                    cv.Required(CONF_SLOTS): cv.All(
                        cv.ensure_list(select.select_schema(H6022ScenePresetSelect)),
                        cv.Length(min=6, max=6),
                        cv.requires_component("select"),
                    ),
                    cv.Required(CONF_REFRESH): cv.All(
                        button.button_schema(H6022ScenePresetRefresh),
                        cv.requires_component("button"),
                    ),
                    cv.Required(CONF_STATUS): cv.All(
                        text_sensor.text_sensor_schema(),
                        cv.requires_component("text_sensor"),
                    ),
                }
            ),
            cv.Optional(CONF_EXTERNAL_SCENES, default=False): cv.boolean,
            cv.Optional(CONF_MODEL): cv.one_of("H6076", "H6056", "H6022", upper=True),
            cv.Optional(CONF_BAR_SWITCHES): cv.All(
                cv.ensure_list(switch.switch_schema(BarSwitch)),
                cv.Length(min=2, max=2),
                cv.requires_component("switch"),
            ),
            cv.Optional(CONF_TABLE_SEGMENTS): cv.All(
                cv.ensure_list(BAR_SEGMENT_SCHEMA), cv.Length(min=1, max=15)
            ),
            cv.Optional(CONF_BAR_SEGMENTS): cv.All(
                cv.ensure_list(BAR_SEGMENT_SCHEMA),
                cv.Length(min=12, max=12),
            ),
            cv.Optional(CONF_LOCAL_MUSIC): cv.All(
                binary_sensor.binary_sensor_schema(
                    entity_category=ENTITY_CATEGORY_DIAGNOSTIC
                ),
                cv.requires_component("binary_sensor"),
            ),
            cv.Optional(CONF_DREAMVIEW): DREAMVIEW_SCHEMA,
            cv.Optional(CONF_DREAMVIEW_STATUS): cv.All(
                cv.Schema(
                    {
                        cv.Required(CONF_KEY): cv.sensitive(validate_encryption_key),
                        cv.Required(udp.CONF_UDP_ID): cv.use_id(udp.UDPComponent),
                        cv.Optional(CONF_PARTICIPANT): cv.All(
                            binary_sensor.binary_sensor_schema(
                                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                            ),
                            cv.requires_component("binary_sensor"),
                        ),
                        cv.Optional(CONF_RUNNING): cv.All(
                            binary_sensor.binary_sensor_schema(
                                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                            ),
                            cv.requires_component("binary_sensor"),
                        ),
                        cv.Optional(CONF_FR_ADDRESS): cv.All(
                            text_sensor.text_sensor_schema(
                                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                            ),
                            cv.requires_component("text_sensor"),
                        ),
                    }
                ),
                cv.requires_component("udp"),
            ),
            cv.Optional(CONF_NATIVE_SLEEP, default=False): cv.boolean,
            cv.Optional(CONF_SLEEP_TIMER): cv.All(
                number.number_schema(
                    GoveeSleepNumber,
                    unit_of_measurement=UNIT_MINUTE,
                    device_class=DEVICE_CLASS_DURATION,
                    icon="mdi:timer-outline",
                ).extend(
                    {
                        cv.Optional(CONF_MODE, default="SLIDER"): cv.enum(
                            number.NUMBER_MODES, upper=True
                        )
                    }
                ),
                cv.requires_component("number"),
            ),
            **{
                cv.Optional(key): cv.All(schema, cv.requires_component("sensor"))
                for key, schema in SLEEP_SENSORS.items()
            },
            **{
                cv.Optional(key): cv.All(schema, cv.requires_component("text_sensor"))
                for key, schema in SLEEP_TEXT_SENSORS.items()
            },
            cv.Optional(CONF_TIME_ID): cv.use_id(time.RealTimeClock),
            cv.Optional(CONF_MUSIC_PALETTE): cv.All(
                cv.ensure_list(cv.int_range(min=0, max=0xFFFFFF)),
                cv.Length(min=7, max=MUSIC_COLOR_COUNT),
            ),
            cv.Optional(CONF_MUSIC_COLORS): cv.All(
                cv.ensure_list(MUSIC_COLOR_SCHEMA),
                cv.Length(min=7, max=MUSIC_COLOR_COUNT),
            ),
            cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(GoveeLight),
            cv.Optional(CONF_MUSIC_SENSITIVITY): cv.All(
                number.number_schema(
                    GoveeMusicSensitivityNumber,
                    icon="mdi:microphone",
                    entity_category=ENTITY_CATEGORY_CONFIG,
                )
                .extend(
                    {
                        cv.Optional(CONF_INITIAL_VALUE, default=99): cv.int_range(
                            min=0, max=99
                        )
                    }
                )
                .extend(cv.COMPONENT_SCHEMA),
                cv.requires_component("number"),
            ),
        }
    )
    .extend(uart.UART_DEVICE_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)

validate_uart = uart.final_validate_device_schema(
    DOMAIN,
    baud_rate=115200,
    require_tx=True,
    require_rx=True,
    data_bits=8,
    parity="NONE",
    stop_bits=1,
)


def FINAL_VALIDATE_SCHEMA(config):
    validate_uart(config)
    for effect in config.get(CONF_EFFECTS, []):
        scene = effect.get(CONF_GOVEE_H6076_SCENE)
        if scene and scene[CONF_SCENE] not in SCENES:
            code = int(scene[CONF_SCENE][6:])
            if CONF_GOVEE_H6076_ID in scene:
                fv.id_declaration_match_schema(
                    lambda target, code=code: catalogue_scene(target, code)
                )(scene[CONF_GOVEE_H6076_ID])
            else:
                scene[CONF_GOVEE_H6076_ID] = config[CONF_OUTPUT_ID]
    if config.get(CONF_MODEL) != "H6022":
        return config

    platform = fv.full_config.get().get_config_for_path(["rtl87xx"])
    if platform[CONF_BOARD] != H6022_BOARD:
        raise cv.Invalid(f"model: H6022 requires rtl87xx board: {H6022_BOARD}")

    if CONF_DREAMVIEW_STATUS in config:
        if CONF_TIME_ID not in config:
            raise cv.Invalid("H6022 dreamview_status requires a Home Assistant time_id")

        def validate_status_clock(clock):
            if clock[CONF_PLATFORM] != "homeassistant":
                raise cv.Invalid(
                    "H6022 dreamview_status requires a Home Assistant time source"
                )
            return clock

        fv.id_declaration_match_schema(validate_status_clock)(config[CONF_TIME_ID])
        api_config = fv.full_config.get().get(CONF_API, {})
        if CONF_KEY not in api_config.get(CONF_ENCRYPTION, {}):
            raise cv.Invalid(
                "H6022 dreamview_status requires api.encryption.key for authenticated time"
            )

    def validate_pins(bus):
        if (bus[CONF_TX_PIN][CONF_NUMBER], bus[CONF_RX_PIN][CONF_NUMBER]) != (14, 13):
            raise cv.Invalid(
                "model: H6022 requires UART0 with tx_pin: PA14 and rx_pin: PA13"
            )
        return bus

    fv.id_declaration_match_schema(validate_pins)(config[CONF_UART_ID])
    return config


def validate_native_sleep(config):
    if config[CONF_NATIVE_SLEEP] and CONF_TIME_ID not in config:
        raise cv.Invalid("native_sleep requires time_id for the FR clock")
    sleep_entities = (CONF_SLEEP_TIMER, *SLEEP_SENSORS, *SLEEP_TEXT_SENSORS)
    if config.get(CONF_MODEL) == "H6022":
        sleep_entities = (CONF_SLEEP_TIMER, CONF_SLEEP_REMAINING, CONF_SLEEP_STATUS)
    if any(key in config for key in sleep_entities) and not config[CONF_NATIVE_SLEEP]:
        raise cv.Invalid("sleep entities require native_sleep: true")
    return config


def validate_model(config):
    has_bar_controls = CONF_BAR_SWITCHES in config or CONF_BAR_SEGMENTS in config
    model = config.setdefault(CONF_MODEL, "H6056" if has_bar_controls else "H6076")
    for entry in config.get(CONF_EFFECTS, []):
        if animation := entry.get(CONF_GOVEE_ANIMATION):
            if model != "H6076":
                raise cv.Invalid(
                    "govee_animation requires model: H6076", path=[CONF_EFFECTS]
                )
            if animation[CONF_GOVEE_H6076_ID].id != config[CONF_OUTPUT_ID].id:
                raise cv.Invalid(
                    "govee_animation must use this light's output_id",
                    path=[CONF_EFFECTS],
                )
            profile = animation[CONF_PROFILE]
            if animation[CONF_RENDER_LOCALLY]:
                if profile not in H6076_LOCAL_RENDERERS:
                    raise cv.Invalid(
                        f"render_locally is not supported for profile {profile}",
                        path=[CONF_EFFECTS],
                    )
                continue
            code = h6076_animations.animation_selector(profile)
            if code in SCENES.values():
                raise cv.Invalid(
                    f"Animation profile {profile} uses a reserved scene ID {code}",
                    path=[CONF_EFFECTS],
                )
    if model == "H6022":
        if CORE.target_platform != "rtl87xx":
            raise cv.Invalid(f"model: H6022 requires rtl87xx board: {H6022_BOARD}")
        unsupported = (
            CONF_DREAMVIEW,
            CONF_MUSIC_SENSITIVITY,
        )
        if (
            CONF_MUSIC_PALETTE in config or CONF_MUSIC_COLORS in config
        ) and CONF_NATIVE_PROGRAM not in config:
            raise cv.Invalid("H6022 rhythm palette controls require native_program")
        for key in unsupported:
            if key in config:
                raise cv.Invalid(f"{key} is not supported by model: H6022", path=[key])
        for effect in config.get(CONF_EFFECTS, []):
            if {
                CONF_GOVEE_H6076_MUSIC,
                CONF_GOVEE_H6076_SCENE,
                CONF_GOVEE_H6076_SEGMENTS,
            } & effect.keys():
                raise cv.Invalid(
                    "native effects are not supported by model: H6022",
                    path=[CONF_EFFECTS],
                )
        profiles = config.get(CONF_NATIVE_PROGRAM, {}).get(CONF_ANIMATIONS, [])
        options = h6022_animation_options(config)
        if len(options) != len(profiles) or options.keys() & H6022_SCENE_NAMES.keys():
            raise cv.Invalid(
                "H6022 animation profiles must have unique, unused scene IDs",
                path=[CONF_NATIVE_PROGRAM, CONF_ANIMATIONS],
            )
        animation_names = {ANIMATION_NAMES[profile].casefold() for profile in profiles}
        reserved_names = {
            name.casefold()
            for name in set(H6022_PROGRAMS) | set(H6022_SCENE_NAMES.values())
        }
        if len(animation_names) != len(profiles) or animation_names & reserved_names:
            raise cv.Invalid(
                "H6022 animations must have unique, unused program names",
                path=[CONF_NATIVE_PROGRAM, CONF_ANIMATIONS],
            )
    elif CORE.target_platform != "esp32":
        raise cv.Invalid(f"model: {model} requires esp32")
    if CONF_TOUCH_SUMMARY in config and model != "H6022":
        raise cv.Invalid("touch_summary requires model: H6022")
    if CONF_WAKE_SUMMARY in config and model != "H6022":
        raise cv.Invalid("wake_summary requires model: H6022")
    if CONF_PROGRAM_STATUS in config and CONF_NATIVE_PROGRAM not in config:
        raise cv.Invalid("program_status requires native_program")
    if CONF_SCENE_PRESETS in config and (
        model != "H6022" or CONF_NATIVE_PROGRAM not in config
    ):
        raise cv.Invalid("scene_presets requires model: H6022 and native_program")
    if CONF_RHYTHM_CALM in config and CONF_NATIVE_PROGRAM not in config:
        raise cv.Invalid("rhythm_calm requires native_program")
    if CONF_DEVICE_MUSIC_SENSITIVITY in config and CONF_NATIVE_PROGRAM not in config:
        raise cv.Invalid("device_music_sensitivity requires native_program")
    if model != "H6022" and CONF_TABLE_SEGMENTS in config:
        raise cv.Invalid("table_segments requires model: H6022")
    if model != "H6022" and CONF_NATIVE_PROGRAM in config:
        raise cv.Invalid("native_program requires model: H6022")
    if model != "H6056" and has_bar_controls:
        raise cv.Invalid("bar_switches and bar_segments require model: H6056")
    if model != "H6056" and CONF_LOCAL_MUSIC in config:
        raise cv.Invalid("local_music requires model: H6056")
    if model == "H6056":
        for effect in config.get(CONF_EFFECTS, []):
            if CONF_GOVEE_H6076_SEGMENTS in effect:
                raise cv.Invalid("the H6076 segment effect requires model: H6076")
            if scene := effect.get(CONF_GOVEE_H6076_SCENE):
                if not config[CONF_EXTERNAL_SCENES] or not scene[CONF_SCENE].startswith(
                    "scene_"
                ):
                    raise cv.Invalid(
                        "H6056 scene effects require a confirmed external scene"
                    )
                if scene[CONF_GOVEE_H6076_ID].id != config[CONF_OUTPUT_ID].id:
                    raise cv.Invalid(
                        "H6056 scene effects must use this light's output_id"
                    )
    return config


def catalogue_scene(config, code):
    if not config.get(CONF_EXTERNAL_SCENES):
        raise cv.Invalid(
            f"scene_{code} requires external_scenes: true on the target light"
        )
    model = config[CONF_MODEL]
    if model == "H6022" or code not in (scenes := load_external_scenes(model)):
        raise cv.Invalid(f"scene_{code} is not a light effect in the {model} catalogue")
    return scenes[code]


def configure_external_scenes(config):
    if not config[CONF_EXTERNAL_SCENES]:
        return config
    model = config[CONF_MODEL]
    if model not in SOURCES:
        raise cv.Invalid(
            f"external_scenes is not supported for {model}", path=[CONF_EXTERNAL_SCENES]
        )
    if model == "H6022":
        if CONF_NATIVE_PROGRAM not in config:
            raise cv.Invalid(
                "H6022 external scenes require a native_program select",
                path=[CONF_EXTERNAL_SCENES],
            )
        load_external_scenes(model)
        return config

    effects = config.setdefault(CONF_EFFECTS, [])
    names = {
        settings[CONF_NAME].casefold()
        for entry in effects
        for kind, settings in entry.items()
        if kind != CONF_TYPE_ID
    }
    configured = {
        scene[CONF_SCENE]
        for entry in effects
        if (scene := entry.get(CONF_GOVEE_H6076_SCENE))
        and scene[CONF_GOVEE_H6076_ID] == config[CONF_OUTPUT_ID]
    }
    scenes = load_external_scenes(model)
    for entry in effects:
        if (animation := entry.get(CONF_GOVEE_ANIMATION)) and not animation[
            CONF_RENDER_LOCALLY
        ]:
            code = h6076_animations.animation_selector(animation[CONF_PROFILE])
            if code in scenes and not scenes[code].body:
                raise cv.Invalid(
                    f"Animation scene ID {code} conflicts with a direct catalogue scene",
                    path=[CONF_EFFECTS],
                )
    for code, scene in scenes.items():
        key = f"scene_{code}"
        if key in configured:
            continue
        name = scene.name
        if name.casefold() in names or name.casefold() == "none":
            name = f"{scene.name} ({code})"
            suffix = 2
            while name.casefold() in names:
                name = f"{scene.name} ({code}, {suffix})"
                suffix += 1
        names.add(name.casefold())
        effects.append(
            {
                CONF_GOVEE_H6076_SCENE: {CONF_NAME: name, CONF_SCENE: key},
                CONF_TYPE_ID: ID(None, is_declaration=True, type=GoveeSceneEffect),
            }
        )
    return config


CONFIG_SCHEMA = cv.All(
    CONFIG_SCHEMA, validate_native_sleep, validate_model, configure_external_scenes
)


async def to_code(config):
    cg.add_define("GOVEE_H6076_VERSION", VERSION)
    if CONF_PROJECT not in CORE.config[CONF_ESPHOME]:
        # HA derives the device manufacturer/model from native project information.
        cg.add_define("ESPHOME_PROJECT_NAME", f"Govee.{config[CONF_MODEL]}")
        cg.add_define("ESPHOME_PROJECT_VERSION", VERSION)
        cg.add_define("ESPHOME_PROJECT_VERSION_30", VERSION[:29])
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await cg.register_component(var, config)
    await light.register_light(var, config)
    await uart.register_uart_device(var, config)
    if config[CONF_MODEL] == "H6022":
        cg.add_define("USE_GOVEE_H6022")
        cg.add(var.set_h6022())
        if CONF_TOUCH_SUMMARY in config:
            cg.add(
                var.set_touch_summary_text_sensor(
                    await text_sensor.new_text_sensor(config[CONF_TOUCH_SUMMARY])
                )
            )
        if CONF_WAKE_SUMMARY in config:
            cg.add(
                var.set_wake_summary_text_sensor(
                    await text_sensor.new_text_sensor(config[CONF_WAKE_SUMMARY])
                )
            )
        if CONF_TABLE_SEGMENTS in config:
            cg.add_define("USE_H6022_SEGMENTS")
            for index, item in enumerate(config[CONF_TABLE_SEGMENTS]):
                segment = await light.new_light(item)
                cg.add(var.bind_table_segment(index, segment))
        if CONF_NATIVE_PROGRAM in config:
            cg.add_define("USE_H6022_PROGRAM_SELECT")
            scenes = (
                load_external_scenes("H6022") if config[CONF_EXTERNAL_SCENES] else {}
            )
            animations = h6022_animation_options(config)
            programs = {
                **H6022_PROGRAMS,
                **{H6022_SCENE_NAMES[code]: 0x040000 | code for code in sorted(scenes)},
                **{
                    ANIMATION_NAMES[profile]: 0x040000 | code
                    for code, profile in animations.items()
                },
            }
            entity = await select.new_select(
                config[CONF_NATIVE_PROGRAM], options=list(programs)
            )
            cg.add(entity.set_codes(list(programs.values())))
            preset_codes = list(H6022_DIRECT_SCENES)
            uploads = {code: scenes[code].body for code in sorted(scenes)}
            uploads.update(
                {
                    code: h6022_animations.animation_parameter(profile)
                    for code, profile in animations.items()
                }
            )
            for code, raw in uploads.items():
                packet = h6022_scene_upload(raw)
                matrix_size = len(raw) - 1 if raw[0] == 0x41 else 0
                if matrix_size and code in scenes:
                    preset_codes.append(code)
                packet_id = ID(
                    f"h6022_scene_upload_{code:04x}", is_declaration=True, type=cg.uint8
                )
                if CORE.has_id(packet_id):
                    data = await cg.get_variable(packet_id)
                else:
                    data = cg.progmem_array(packet_id, cg.ArrayInitializer(*packet))
                cg.add(entity.add_scene_upload(code, data, len(packet), matrix_size))
            cg.add(var.set_program_select(entity))
            if CONF_SCENE_PRESETS in config:
                cg.add_define("USE_H6022_SCENE_PRESETS")
                presets = config[CONF_SCENE_PRESETS]
                cg.add(var.set_scene_preset_codes(preset_codes))
                options = [H6022_SCENE_NAMES[code] for code in preset_codes] + [
                    "Nicht belegt",
                    "Unbekannte Szene",
                ]
                for index, slot in enumerate(presets[CONF_SLOTS]):
                    cg.add(
                        var.bind_scene_preset_slot(
                            index, await select.new_select(slot, options=options)
                        )
                    )
                cg.add(
                    var.bind_scene_preset_refresh(
                        await button.new_button(presets[CONF_REFRESH])
                    )
                )
                cg.add(
                    var.set_scene_preset_status(
                        await text_sensor.new_text_sensor(presets[CONF_STATUS])
                    )
                )
            if CONF_PROGRAM_STATUS in config:
                cg.add_define("USE_H6022_PROGRAM_STATUS")
                status = await text_sensor.new_text_sensor(config[CONF_PROGRAM_STATUS])
                cg.add(entity.set_status_sensor(status))
                for code, name in H6022_SCENE_NAMES.items():
                    if (0x040000 | code) not in programs.values():
                        cg.add(entity.add_scene_name(code, name))
            if CONF_RHYTHM_CALM in config:
                cg.add_define("USE_H6022_MUSIC_VARIANT")
                calm = await switch.new_switch(config[CONF_RHYTHM_CALM])
                cg.add(calm.set_parent(entity))
                cg.add(entity.set_calm_switch(calm))
            if CONF_DEVICE_MUSIC_SENSITIVITY in config:
                cg.add_define("USE_H6022_SENSITIVITY")
                sensitivity = await number.new_number(
                    config[CONF_DEVICE_MUSIC_SENSITIVITY],
                    min_value=0,
                    max_value=99,
                    step=1,
                )
                cg.add(sensitivity.set_parent(entity))
                cg.add(entity.set_sensitivity_entity(sensitivity))
        cg.add_build_flag("-DPIN_SERIAL0_TX=PIN_SERIAL0_TX_1")
        cg.add_build_flag("-DPIN_SERIAL0_RX=PIN_SERIAL0_RX_1")
        script = "h6022_build.py"
        copy_file_if_changed(
            Path(__file__).with_name(f"{script}.script"),
            CORE.relative_build_path(script),
        )
        cg.add_platformio_option("extra_scripts", [f"pre:{script}"])
    if config[CONF_MODEL] == "H6056":
        cg.add_define("USE_GOVEE_H6056")
        if config[CONF_EXTERNAL_SCENES]:
            direct = [
                str(code)
                for code, scene in load_external_scenes("H6056").items()
                if not scene.body
            ]
            if direct:
                cg.add_define(
                    "GOVEE_H6056_DIRECT_SCENES",
                    cg.RawExpression("{" + ", ".join(direct) + "}"),
                )
        cg.add(var.set_h6056())
        for index, item in enumerate(config.get(CONF_BAR_SWITCHES, [])):
            child = await switch.new_switch(item)
            cg.add(var.bind_bar_switch(index, child))
        for index, item in enumerate(config.get(CONF_BAR_SEGMENTS, [])):
            child = await light.new_light(item)
            cg.add(var.bind_bar_segment(index, child))
        if CONF_LOCAL_MUSIC in config:
            entity = await binary_sensor.new_binary_sensor(config[CONF_LOCAL_MUSIC])
            cg.add(var.set_local_music_sensor(entity))
    cg.add(var.set_native_sleep(config[CONF_NATIVE_SLEEP]))
    if CONF_DREAMVIEW_STATUS in config:
        cg.add_define("USE_GOVEE_DREAMVIEW_STATUS")
        conf = config[CONF_DREAMVIEW_STATUS]
        transport = await cg.get_variable(conf[udp.CONF_UDP_ID])
        cg.add(transport.set_should_listen())
        cg.add(transport.set_should_broadcast())
        cg.add(var.set_status_transport(transport))
        cg.add(var.set_status_key(cg.ArrayInitializer(*b64decode(conf[CONF_KEY]))))
        for key in (CONF_PARTICIPANT, CONF_RUNNING):
            if key in conf:
                entity = await binary_sensor.new_binary_sensor(conf[key])
                cg.add(getattr(var, f"set_participant_{key}")(entity))
        if CONF_FR_ADDRESS in conf:
            entity = await text_sensor.new_text_sensor(conf[CONF_FR_ADDRESS])
            cg.add(var.set_fr_address_sensor(entity))

    if CONF_DREAMVIEW in config:
        cg.add_define("USE_GOVEE_DREAMVIEW")
        cg.add(var.set_dreamview_enabled(True))
        conf = config[CONF_DREAMVIEW]
        if not conf[CONF_MANAGE_GROUP]:
            cg.add(var.set_dreamview_manage_group(False))
        if CONF_SAME_BRIGHTNESS in conf:
            cg.add_define("USE_GOVEE_DREAMVIEW_BRIGHTNESS")
            entity = await switch.new_switch(conf[CONF_SAME_BRIGHTNESS])
            cg.add(entity.set_parent(var))
            cg.add(var.set_dreamview_same_brightness(entity))
        if CONF_MEMBER_BRIGHTNESS in conf:
            cg.add_define("USE_GOVEE_DREAMVIEW_BRIGHTNESS")
            for index, member_config in enumerate(
                conf[CONF_MEMBER_BRIGHTNESS], start=1
            ):
                entity = await number.new_number(
                    member_config, min_value=1, max_value=100, step=1
                )
                cg.add(entity.set_parent(var))
                cg.add(entity.set_member_index(index))
                cg.add(var.set_dreamview_member_brightness(index, entity))
        if CONF_MUSIC_SENSITIVITY in conf:
            cg.add_define("USE_GOVEE_DREAMVIEW_MUSIC")
            entity = await number.new_number(
                conf[CONF_MUSIC_SENSITIVITY], min_value=0, max_value=100, step=1
            )
            cg.add(entity.set_parent(var))
            cg.add(var.set_dreamview_music_sensitivity(entity))
        if CONF_MUSIC_EFFECT in conf:
            cg.add_define("USE_GOVEE_DREAMVIEW_MUSIC")
            entity = await select.new_select(
                conf[CONF_MUSIC_EFFECT], options=DREAMVIEW_MUSIC_EFFECTS
            )
            cg.add(entity.set_parent(var))
            cg.add(var.set_dreamview_music_effect(entity))
        if CONF_MUSIC_VARIANT in conf:
            cg.add_define("USE_GOVEE_DREAMVIEW_MUSIC")
            entity = await select.new_select(
                conf[CONF_MUSIC_VARIANT], options=["Dynamisch", "Ruhig"]
            )
            cg.add(entity.set_parent(var))
            cg.add(entity.set_variant_control())
            cg.add(var.set_dreamview_music_variant(entity))
        for member in conf[CONF_MEMBERS]:
            cg.add(var.add_dreamview_member(member.as_hex))
        entity = await switch.new_switch(conf[CONF_SYNCHRONIZATION])
        cg.add(entity.set_parent(var))
        cg.add(var.set_dreamview_switch(entity))
        if CONF_REMOVE_GROUP in conf:
            entity = await button.new_button(conf[CONF_REMOVE_GROUP])
            cg.add(entity.set_parent(var))
        entity = await binary_sensor.new_binary_sensor(conf[CONF_CONNECTION])
        cg.add(var.set_dreamview_connection(entity))
        entity = await binary_sensor.new_binary_sensor(conf[CONF_PROBLEM])
        cg.add(var.set_dreamview_problem(entity))
        if CONF_STATUS in conf:
            entity = await text_sensor.new_text_sensor(conf[CONF_STATUS])
            cg.add(var.set_dreamview_status(entity))
    if CONF_TIME_ID in config:
        source = await cg.get_variable(config[CONF_TIME_ID])
        cg.add(var.set_time_source(source))
    for index, color in enumerate(config.get(CONF_MUSIC_PALETTE, [])):
        cg.add(var.set_music_color(index, color))
    if CONF_MUSIC_COLORS in config:
        cg.add_define("USE_GOVEE_MUSIC_COLORS")
        palette = list(config.get(CONF_MUSIC_PALETTE, DEFAULT_MUSIC_PALETTE))
        if len(palette) < MUSIC_COLOR_COUNT:
            palette.append(DEFAULT_MUSIC_PALETTE[-1])
        for index, color_config in enumerate(config[CONF_MUSIC_COLORS]):
            color = palette[index]
            conf = dict(color_config)
            conf[CONF_INITIAL_STATE] = light.LIGHT_STATE_SCHEMA(
                {
                    CONF_STATE: True,
                    CONF_BRIGHTNESS: 1.0,
                    CONF_RED: ((color >> 16) & 0xFF) / 255.0,
                    CONF_GREEN: ((color >> 8) & 0xFF) / 255.0,
                    CONF_BLUE: (color & 0xFF) / 255.0,
                    **conf.get(CONF_INITIAL_STATE, {}),
                }
            )
            output = await light.new_light(conf)
            cg.add(output.set_parent(var))
            cg.add(output.set_color_index(index))
            cg.add(var.set_music_color_light(index, output))
    if CONF_MUSIC_SENSITIVITY in config:
        conf = config[CONF_MUSIC_SENSITIVITY]
        sensitivity = cg.new_Pvariable(conf[CONF_ID])
        await cg.register_component(sensitivity, conf)
        await number.register_number(
            sensitivity, conf, min_value=0, max_value=99, step=1
        )
        cg.add(sensitivity.set_parent(var))
        cg.add(sensitivity.set_initial_value(conf[CONF_INITIAL_VALUE]))

    if CONF_SLEEP_TIMER in config:
        entity = await number.new_number(
            config[CONF_SLEEP_TIMER], min_value=0, max_value=240, step=1
        )
        cg.add(entity.set_parent(var))
        cg.add(var.set_sleep_timer(entity))
    for key in SLEEP_SENSORS:
        if key in config:
            entity = await sensor.new_sensor(config[key])
            cg.add(getattr(var, f"set_{key}_sensor")(entity))
    for key in SLEEP_TEXT_SENSORS:
        if key in config:
            entity = await text_sensor.new_text_sensor(config[key])
            cg.add(getattr(var, f"set_{key}_text_sensor")(entity))


RGB_ACTION_FIELDS = {
    CONF_RED: cv.int_range(min=0, max=255),
    CONF_GREEN: cv.int_range(min=0, max=255),
    CONF_BLUE: cv.int_range(min=0, max=255),
}
ACTION_FIELDS = {
    "start_sleep": (
        "StartSleepAction",
        {
            CONF_MINUTES: cv.int_range(min=10, max=240),
        },
    ),
    "cancel_sleep": ("CancelSleepAction", {}),
    "set_music_color": (
        "SetMusicColorAction",
        {
            CONF_COLOR_INDEX: cv.int_range(min=1, max=MUSIC_COLOR_COUNT),
            **RGB_ACTION_FIELDS,
        },
    ),
    "set_music_background": (
        "SetMusicBackgroundAction",
        {
            **RGB_ACTION_FIELDS,
            CONF_BRIGHTNESS: cv.int_range(min=0, max=50),
        },
    ),
    "set_music_gradient": ("SetMusicGradientAction", {CONF_GRADIENT: cv.boolean}),
    "set_custom_brightness_shape": (
        "SetCustomBrightnessShapeAction",
        {CONF_SHAPE: cv.int_range(min=0, max=5)},
    ),
    "set_ab_brightness_shape": (
        "SetCustomBrightnessShapeAction",
        {CONF_SHAPE: cv.int_range(min=0, max=5)},
    ),
    "set_segment": (
        "SetSegmentAction",
        {
            CONF_SEGMENT: cv.int_range(min=1, max=7),
            **RGB_ACTION_FIELDS,
            CONF_BRIGHTNESS: cv.int_range(min=0, max=100),
        },
    ),
}


def register_govee_action(name, class_name, fields):
    action_class = ns.class_(class_name, automation.Action)
    schema = {
        cv.Required(CONF_ID): cv.use_id(
            GoveeSegmentsEffect if name == "set_segment" else GoveeLight
        )
    }
    schema.update(
        {
            cv.Required(key): cv.templatable(validator)
            for key, validator in fields.items()
        }
    )
    if name == "set_segment":
        schema[cv.Required(CONF_LIGHT_ID)] = cv.use_id(light.LightState)

    @automation.register_action(
        f"{DOMAIN}.{name}", action_class, cv.Schema(schema), synchronous=True
    )
    async def action_to_code(config, action_id, template_arg, args):
        parent = await cg.get_variable(config[CONF_ID])
        if name == "set_segment":
            state = await cg.get_variable(config[CONF_LIGHT_ID])
            var = cg.new_Pvariable(action_id, template_arg, parent, state)
        else:
            var = cg.new_Pvariable(action_id, template_arg, parent)
        for key in fields:
            value = await cg.templatable(
                config[key], args, cg.bool_ if key == CONF_GRADIENT else cg.int_
            )
            cg.add(getattr(var, f"set_{key}")(value))
        return var


for _name, (_class_name, _fields) in ACTION_FIELDS.items():
    register_govee_action(_name, _class_name, _fields)
