# Govee lights for ESPHome

[![ESPHome CI](https://github.com/makerspace-partheland/esphome-govee/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/makerspace-partheland/esphome-govee/actions/workflows/ci.yml?query=branch%3Amain)

[Deutsch](#deutsch) | [English](#english)

## Deutsch

Die ESPHome-Komponente `govee_h6076` verbindet drei Govee-Leuchten über das lokale WLAN mit Home Assistant. Jede Gerätevorlage lädt die Komponente aus diesem Repository. Die [ESPHome-Installationsanleitung](https://esphome.io/install/) beschreibt die Einrichtung des Device Builders und der Kommandozeile.

### Govee RGBICW Smart Stehlampe Basic (H6076)

Die Stehlampe verfügt über sieben Farbsegmente, Warmweiß, Szenen, Musik- und Schlafmodus sowie einen Bluetooth-Proxy. Sie kann eine DreamView-Gruppe steuern. Die Flashanleitung zeigt die Anschlüsse auf der Platine `H6076迭代_MAIN_V1.0` mit dem Aufdruck `2024/12/02`.

[Geräteanleitung](examples/h6076/README.md#deutsch) | [Flashanleitung](examples/h6076/flashing.md#deutsch) | [Deutsche YAML](examples/h6076/h6076.de.yaml) | [Govee-Store](https://eu.govee.com/de-de/products/govee-rgbicw-smart-corner-floor-lamp)

### Govee RGBICWW WiFi + Bluetooth Flow Plus Lichtbalken (H6056)

Die Vorlage ist für die Ausführung mit ESP32-C3 und 4 MB Flash bestimmt. Beide Lichtbalken lassen sich einzeln schalten. Jeder Balken hat sechs Farbsegmente. Die Anleitung beschreibt auch die Teilnahme an einer DreamView-Gruppe.

[Geräteanleitung](examples/h6056/README.md#deutsch) | [Flashanleitung](examples/h6056/flashing.md#deutsch) | [Deutsche YAML](examples/h6056/h6056.de.yaml) | [Govee-Store](https://eu.govee.com/de-de/products/govee-rgbicww-wifi-bluetooth-flow-plus-light-bars)

### Govee Tischlampe 2 (H6022)

Die Tischlampe bietet 15 Farbsegmente, einstellbares Weißlicht, Szenen und Musikprogramme. In Home Assistant lassen sich auch Timer, Weckplan und die sechs Speicherplätze der Szenentaste einstellen.

[Geräteanleitung](examples/h6022/README.md#deutsch) | [Flashanleitung](examples/h6022/flashing.md#deutsch) | [Deutsche YAML](examples/h6022/h6022.de.yaml) | [Govee-Store](https://eu.govee.com/de-de/products/led-table-lamp-2)

[DreamView-Gruppen in Govee Home einrichten](examples/dreamview/README.md#deutsch)

---

## English

The `govee_h6076` ESPHome component links three Govee lights to Home Assistant via local Wi-Fi. Each device template loads the component from this repository. The [ESPHome installation guide](https://esphome.io/install/) covers both Device Builder and the command line.

### Govee RGBICW Smart Floor Lamp Basic (H6076)

The floor lamp offers seven color segments, warm white, scenes, music and sleep modes, as well as a Bluetooth proxy. It can control a DreamView group. The flashing guide indicates the connections on the inline controller board marked `H6076迭代_MAIN_V1.0` and `2024/12/02`.

[Device guide](examples/h6076/README.md#english) | [Flashing guide](examples/h6076/flashing.md#english) | [English YAML](examples/h6076/h6076.en.yaml) | [Govee store](https://uk.govee.com/products/govee-rgbicw-smart-corner-floor-lamp)

### Govee 27cm RGBICWW Flow Plus Light Bars (H6056)

The template supports the version with an ESP32-C3 and 4 MB of flash. Each light bar has its own switch and six color segments. The guide also covers using the bars as a DreamView group member.

[Device guide](examples/h6056/README.md#english) | [Flashing guide](examples/h6056/flashing.md#english) | [English YAML](examples/h6056/h6056.en.yaml) | [Govee store](https://uk.govee.com/products/govee-rgbicww-light-bars)

### Govee Smart Table Lamp 2 (H6022)

The table lamp provides 15 color segments, tunable white light, scenes and music modes. Home Assistant also offers controls for timers, the wake-up schedule and the six presets for the scene button.

[Device guide](examples/h6022/README.md#english) | [Flashing guide](examples/h6022/flashing.md#english) | [English YAML](examples/h6022/h6022.en.yaml) | [Govee store](https://uk.govee.com/products/led-table-lamp-2)

[Set up DreamView groups in Govee Home](examples/dreamview/README.md#english)

---

## Quellen und Lizenzen / Sources and licenses

- [Quellen / Sources](UPSTREAM.md)
- [scroom/ha-govee-local-segments: Apache-2.0](THIRD-PARTY-LICENSES.md#apache-20)
- [Externe Szenenquellen / External scene sources](THIRD-PARTY-LICENSES.md#mit)
