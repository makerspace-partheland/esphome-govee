[Deutsch](#deutsch) | [English](#english)

# Deutsch

## Herkunft und Lizenzen

Die ESPHome-Komponente wurde in C++ und Python eigenständig entwickelt. Das H6076-Gruppenprofil und die Ein-/Aus-Steuerung wurden außerdem mit BLE-Mitschnitten der Govee-App am Gerät abgeglichen. Eigene Analysen der UART-Kommunikation zwischen ESP8685 und FR8018HD sowie Gerätetests ergänzten die verwendeten Upstream-Protokollangaben.

- Protokollreferenz: [scroom/ha-govee-local-segments](https://github.com/scroom/ha-govee-local-segments), Stand `997a72e85e6613b270aa66b9f0694cdfb039e725`, Datei `custom_components/govee_light_local/music.py`. Ausgangspunkt für Musikbefehle und Paketformate. Lizenz des Referenzprojekts: [Apache-2.0](THIRD-PARTY-LICENSES.md#apache-20).

- Optionaler H6076-Szenenimport: [teh-hippo/ha-govee-led-ble](https://github.com/teh-hippo/ha-govee-led-ble), Stand `cecb397844d5b97a25dae976a482ac0aa83a2c0c`, Datei `custom_components/ha_govee_led_ble/scene_catalogues/H6076.json`. Ist der Import aktiviert, entnimmt der Builder Namen, Szenencodes und Animationsdaten aus dieser Datei. `transport.py`, `native_scenes.py` und `tools/ble/kaitai/command_write.ksy` dienten als Referenz für das A3-Paketformat. Die Struktur der H6076-Animationsebenen richtet sich nach der Feldbeschreibung in `tools/ble/kaitai/govee_shared.ksy`. Lizenz des Szenenkatalogs: [MIT, Copyright 2024 teh-hippo](THIRD-PARTY-LICENSES.md#mit).

- Optionaler H6056-Szenenimport: [H6056.json im Projekt Beshelmek/govee_ble_lights](https://github.com/Beshelmek/govee_ble_lights/blob/fc13097ef54c7b4a77f044659c138965e8b2d91a/custom_components/govee-ble-lights/jsons/H6056.json). [MIT, Copyright 2021 Vladimir Votyakov](THIRD-PARTY-LICENSES.md#mit).

- H6022-Szenenparameter aus [dvdavd/govee-lan-ha](https://github.com/dvdavd/govee-lan-ha), Version `bc6a10252f46b6c6caf1536a05c9c2f9a9c096ab`. Ist der Import aktiviert, liest der Builder die Parameter aus `custom_components/govee_lan/scenes.py`. `govee_scene.py` beschreibt das A3-Paketformat, die Matrixebenen und die Kurzpresets mit eigener Farbpalette. [MIT, Copyright 2026 dvdavd](THIRD-PARTY-LICENSES.md#mit).

- Zusätzliche Protokollreferenz: [artur-safonov/govee-music-bridge](https://github.com/artur-safonov/govee-music-bridge), Stand `7209bbae55016a9888999d865b33eb2ed439f024`, Datei `govee_music/govee_ble.py`. Der Acht-Farben-Ablauf wurde mit der eigenen UART-Komponente am Gerät geprüft. Die Palette wird weiterhin über den bestätigten nativen Programmbefehl aktiviert.

---

# English

## Provenance and licenses

The ESPHome component was developed independently in C++ and Python. The H6076 group profile and power control were likewise verified against BLE captures from the Govee app on the device. Analyses of UART communication between the ESP8685 and FR8018HD, alongside device tests, complemented the upstream protocol information.

- Protocol reference: [scroom/ha-govee-local-segments](https://github.com/scroom/ha-govee-local-segments), revision `997a72e85e6613b270aa66b9f0694cdfb039e725`, file `custom_components/govee_light_local/music.py`. Starting point for music commands and packet formats. Reference project license: [Apache-2.0](THIRD-PARTY-LICENSES.md#apache-20).

- Optional H6076 scene import: [teh-hippo/ha-govee-led-ble](https://github.com/teh-hippo/ha-govee-led-ble), revision `cecb397844d5b97a25dae976a482ac0aa83a2c0c`, file `custom_components/ha_govee_led_ble/scene_catalogues/H6076.json`. When the import is enabled, the builder reads scene names, codes and animation data from this file. `transport.py`, `native_scenes.py` and `tools/ble/kaitai/command_write.ksy` were used as references for the A3 packet format. The H6076 animation encoder follows the layer format in `tools/ble/kaitai/govee_shared.ksy`. Scene catalogue license: [MIT, Copyright 2024 teh-hippo](THIRD-PARTY-LICENSES.md#mit).

- Optional H6056 scene import: [H6056.json in Beshelmek/govee_ble_lights](https://github.com/Beshelmek/govee_ble_lights/blob/fc13097ef54c7b4a77f044659c138965e8b2d91a/custom_components/govee-ble-lights/jsons/H6056.json). [MIT, copyright 2021 Vladimir Votyakov](THIRD-PARTY-LICENSES.md#mit).

- H6022 scene parameters drawn from [dvdavd/govee-lan-ha](https://github.com/dvdavd/govee-lan-ha), revision `bc6a10252f46b6c6caf1536a05c9c2f9a9c096ab`. If the import is enabled, the builder fetches the parameters from `custom_components/govee_lan/scenes.py`. `govee_scene.py` covers the A3 packet format, matrix layers and short presets with custom palettes. [MIT, Copyright 2026 dvdavd](THIRD-PARTY-LICENSES.md#mit).

- Additional protocol reference: [artur-safonov/govee-music-bridge](https://github.com/artur-safonov/govee-music-bridge), revision `7209bbae55016a9888999d865b33eb2ed439f024`, file `govee_music/govee_ble.py`. The eight-color sequence was verified on hardware via the independent UART component. Palette activation continues to use the confirmed native program command.
