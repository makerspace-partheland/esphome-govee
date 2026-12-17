"""Check the published templates using the component from the current checkout."""

import argparse
import base64
from pathlib import Path
import secrets
import subprocess
from tempfile import TemporaryDirectory

import yaml

ROOT = Path(__file__).resolve().parents[2]
MODELS = ("h6022", "h6056", "h6076")
SOURCE = """      type: git
      url: https://github.com/makerspace-partheland/esphome-govee.git
      ref: main"""
LIGHT = "  - platform: govee_h6076\n"
DREAMVIEW = """    dreamview_status:
      udp_id: dreamview_udp
      key: !secret dreamview_status_key
    dreamview:
      manage_group: false
      members: ["02:00:00:00:00:01"]
      synchronization:
        name: DreamView synchronization
      connection:
        name: DreamView connection
      problem:
        name: DreamView problem
"""


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Expected one occurrence of {old!r}")
    return text.replace(old, new)


def template(model, language):
    path = ROOT / "examples" / model / f"{model}.{language}.yaml"
    source = f"      type: local\n      path: {ROOT / 'components'}"
    return replace_once(path.read_text(encoding="utf-8"), SOURCE, source)


def with_dreamview(text):
    return (
        replace_once(text, LIGHT, LIGHT + DREAMVIEW)
        + """
udp:
  id: dreamview_udp
  port: 18512
switch: []
binary_sensor: []
"""
    )


def structure(node, path=()):
    """Compare values, tags and list order, allowing translated display names."""
    if isinstance(node, yaml.MappingNode):
        return {
            key.value: structure(value, (*path, key.value)) for key, value in node.value
        }
    if isinstance(node, yaml.SequenceNode):
        return [structure(item, path) for item in node.value]
    if path[-1] in ("name", "friendly_name") and path != ("esphome", "name"):
        return node.tag
    return node.tag, node.value


def run_esphome(path, text, command, expected_error=None):
    path.write_text(text, encoding="utf-8")
    print(command, path.name, expected_error or "", flush=True)
    result = subprocess.run(
        ["esphome", command, str(path)],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        check=False,
    )
    if expected_error is not None:
        if result.returncode == 2 and expected_error in result.stdout:
            return
        raise RuntimeError(
            f"{path.name}: expected rejection: {expected_error}\n{result.stdout[-1500:]}"
        )
    if result.returncode:
        print(result.stdout[-5000:])
        result.check_returncode()


def check_invalid(folder, model, text):
    def reject(old, new, error):
        run_esphome(
            folder / "invalid.yaml", replace_once(text, old, new), "config", error
        )

    if model == "h6022":
        board = "generic-rtl8720cm-4mb-1712k"
        reject(board, "generic-rtl8710bn-2mb-788k", "Cannot resolve pin name")
        reject(board, "generic-rtl8720cf-2mb-992k", "requires rtl87xx board")
        reject("tx_pin: PA14", "tx_pin: PA12", "has no hardware UART on these pins")
        # PA11 is a valid UART0 TX pin on the board, but the lamp uses PA14.
        reject("tx_pin: PA14", "tx_pin: PA11", "requires UART0")
        key = "\n    key: !secret api_encryption_key\n"
        reject(key, '\n    key: ""\n', "Encryption key must be base64")
        reject(key, "\n", "cannot be inherited at build time")
        text = replace_once(
            text,
            "    encryption:\n",
            "    encryption:\n      key: !secret api_encryption_key\n",
        )
        reject(key, "\n", "requires api.encryption.key")
    elif model == "h6056":
        reject("baud_rate: 115200", "baud_rate: 9600", "requires baud rate 115200")
        reject(
            "model: H6056",
            "model: H6076",
            "bar_switches and bar_segments require model: H6056",
        )
    else:
        reject("    time_id: govee_clock", "", "native_sleep requires time_id")
        invalid = text.replace(
            "custom_brightness_max: 100", "custom_brightness_max: 10", 1
        )
        run_esphome(
            folder / "invalid.yaml",
            invalid,
            "config",
            "custom_brightness_min must be less than or equal",
        )
        text = with_dreamview(text)
        run_esphome(folder / "dreamview.yaml", text, "config")
        address = "02:00:00:00:00:01"
        for value in ("00:00:00:00:00:00", "ff:ff:ff:ff:ff:ff"):
            reject(address, value, "individual Bluetooth MAC addresses")
        reject(
            address,
            '02:00:00:00:00:ab", "02:00:00:00:00:AB',
            "distinct Bluetooth MAC addresses",
        )


def check_device(folder, model, command):
    german = template(model, "de")
    english = template(model, "en")
    if command == "config":
        if structure(yaml.compose(german)) != structure(yaml.compose(english)):
            raise ValueError(f"{model}: German and English settings differ")
        run_esphome(folder / f"{model}.de.yaml", german, "config")
        run_esphome(folder / f"{model}.en.yaml", english, "config")
        check_invalid(folder, model, german)
        return

    run_esphome(folder / f"{model}.yaml", german, "compile")
    extended = replace_once(german, LIGHT, LIGHT + "    external_scenes: true\n")
    if model == "h6076":
        extended = with_dreamview(extended)
    run_esphome(folder / f"{model}.scenes.yaml", extended, "compile")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("config", "compile"))
    args = parser.parse_args()
    with TemporaryDirectory() as work:
        folder = Path(work)
        credentials = {"wifi_ssid": "test-network", "wifi_password": "test-password"}
        for name in ("api_encryption_key", "dreamview_status_key"):
            credentials[name] = base64.b64encode(secrets.token_bytes(32)).decode()
        (folder / "secrets.yaml").write_text(
            yaml.safe_dump(credentials), encoding="utf-8"
        )
        for model in MODELS:
            check_device(folder, model, args.command)


if __name__ == "__main__":
    main()
