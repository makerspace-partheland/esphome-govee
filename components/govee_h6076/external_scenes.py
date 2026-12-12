import ast
from base64 import b64decode
from hashlib import sha256
import json
from typing import NamedTuple

from esphome import external_files
import esphome.config_validation as cv
from esphome.core import CORE, EsphomeError

from . import DOMAIN, h6056_scenes
from .h6022_scenes import H6022_SCENE_NAMES


class Scene(NamedTuple):
    name: str
    body: bytes


SOURCES = {
    "H6056": h6056_scenes.SOURCE,
    "H6076": (
        (
            "https://raw.githubusercontent.com/teh-hippo/ha-govee-led-ble/"
            "cecb397844d5b97a25dae976a482ac0aa83a2c0c/custom_components/ha_govee_led_ble/scene_catalogues/H6076.json"
        ),
        "a2fe1e022e8eb96c5786ebc380e4f3dcfff6fcc99b8644ab28a6ebae0cf9e8c3",
    ),
    "H6022": (
        (
            "https://raw.githubusercontent.com/dvdavd/govee-lan-ha/"
            "bc6a10252f46b6c6caf1536a05c9c2f9a9c096ab/custom_components/govee_lan/scenes.py"
        ),
        "6bc236a06b7a0c9b2cf63d25c7ef852c533e1e01f00bc5acfa8cc3ffccc72e49",
    ),
}

H6022_VARIANTS = {0x2139: "Breathe", 0x213B: "Graffiti 3", 0x213C: "Dream 2"}


def _h6022_rows(data):
    for item in ast.parse(data).body:
        if (
            isinstance(item, ast.Assign)
            and len(item.targets) == 1
            and isinstance(item.targets[0], ast.Name)
            and item.targets[0].id == "BUILTIN_SCENES"
        ):
            rows = ast.literal_eval(item.value)["H6022"]
            return [
                row
                for row in rows
                if row["code"] in H6022_SCENE_NAMES
                and row["name"] == H6022_VARIANTS.get(row["code"], row["name"])
            ]
    raise ValueError("The H6022 catalogue has no BUILTIN_SCENES table.")


def load_external_scenes(model):
    cache = CORE.data.setdefault(DOMAIN, {}).setdefault("external_scenes", {})
    if model in cache:
        return cache[model]

    url, digest = SOURCES[model]
    try:
        path = external_files.compute_local_file_dir(DOMAIN) / digest
        data = (
            path.read_bytes()
            if path.is_file()
            else external_files.download_content(url, path)
        )
        if sha256(data).hexdigest() != digest:
            raise ValueError(f"SHA-256 verification failed. Remove {path} and retry.")
        if model == "H6056":
            rows = h6056_scenes.confirmed_rows(data)
        elif model == "H6022":
            rows = _h6022_rows(data)
        else:
            catalogue = json.loads(data)
            if catalogue["sku"] != model or catalogue["schema_version"] != 1:
                raise ValueError(f"Expected the version 1 catalogue for {model}.")
            rows = catalogue["effects"]

        scenes = {}
        for row in rows:
            if model != "H6056" and not row.get("param"):
                continue
            code = row["code"]
            if code in scenes:
                raise ValueError(f"Multiple animations have scene ID {code}.")
            scenes[code] = Scene(row["name"], b64decode(row["param"], validate=True))
    except (
        OSError,
        EsphomeError,
        cv.Invalid,
        SyntaxError,
        ValueError,
        KeyError,
        TypeError,
    ) as err:
        raise cv.Invalid(
            f"Could not import external scenes for {model}: {err}"
        ) from err
    cache[model] = scenes
    return scenes
