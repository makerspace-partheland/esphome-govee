[Deutsch](#deutsch) | [English](#english)

# Deutsch

Govee RGBICWW WiFi + Bluetooth Flow Plus Lichtbalken (H6056)

## Konfiguration

1. Die [Gerätevorlage h6056.de.yaml](h6056.de.yaml) in das ESPHome-Konfigurationsverzeichnis kopieren.
2. In der `secrets.yaml` im selben Verzeichnis `wifi_ssid`, `wifi_password`, `api_encryption_key` und den [DreamView-Gruppenschlüssel](../dreamview/README.md#deutsch) `dreamview_status_key` eintragen. Für `api_encryption_key` lässt sich auf der [ESPHome-API-Seite](https://esphome.io/components/api/#configuration-variables) ein Schlüssel erzeugen.
3. Bei mehreren Geräten desselben Modells für jedes Gerät eine eigene YAML-Datei und einen eindeutigen Namen unter `esphome.name` verwenden.
4. In diesem Verzeichnis `esphome compile h6056.de.yaml` ausführen. ESPHome lädt die Komponente aus dem Repository und baut die Firmware. Für die Erstinstallation der [Flashanleitung für die ESP32-C3-Ausführung](flashing.md#deutsch) folgen.

## Bluetooth-Proxy

Der Bluetooth-Proxy leitet BLE-Meldungen an Home Assistant weiter und ermöglicht aktive BLE-Verbindungen. Die folgenden Blöcke auf oberster Ebene der Geräte-YAML ergänzen.

```yaml
esp32_ble_tracker:
  scan_parameters:
    active: false

bluetooth_proxy:
  active: true
  connection_slots: 1
```

## Bedienung in Home Assistant

Ohne Import bleiben Ein/Aus, Helligkeit, Farbe und Segmentsteuerung verfügbar. Der Szenenimport ist optional, damit die Standard-Firmware ohne den externen Szenenkatalog gebaut werden kann. Die Katalogdaten kommen aus [Beshelmek/govee_ble_lights](https://github.com/Beshelmek/govee_ble_lights). Die [Quellenübersicht](../../UPSTREAM.md#deutsch) gibt die genaue Revision an.

Für die 31 Szenen der Lichtbalken im bestehenden Lichteintrag mit `platform: govee_h6076` die Option `external_scenes: true` setzen und die Firmware neu bauen. Der erste Import benötigt Zugriff auf GitHub. Danach greift der Builder auf die geprüfte Kopie im lokalen Cache zurück. In Home Assistant lassen sich die Szenen als Effekte des Hauptlichts auswählen.

Das Hauptlicht regelt die Gesamthelligkeit und bietet RGB und Weißlicht von 2200 bis 6500 K. Beim Dimmen bleiben Farben und relative Helligkeiten aller Segmente erhalten. Die beiden Schalter bedienen den linken und den rechten Stab unabhängig voneinander. Die Seiten entsprechen der Govee-App. Die Segmentliste beginnt mit dem linken Stab. Auf jeder Seite ist Segment 1 am Sockel und Segment 6 an der Spitze. Die relative Helligkeit eines Segments reicht von 1 bis 100 Prozent. Zum Ausschalten des Segments dient der Aus-Befehl seines RGB-Lichts.

Der optionale Binärsensor `local_music` zeigt an, ob ein lokales Musikprogramm läuft. In der App aktiviert die Auswahl eines Programms den Modus. Das Öffnen des Reiters „Musik“ allein genügt nicht. Der Sensor meldet bei ausgeschaltetem Hauptlicht und bei bestätigter DreamView-Steuerung „aus“. Fehlt eine aktuelle, auswertbare Rückmeldung des Lichtcontrollers, ist sein Zustand unbekannt.

## DreamView

Die [DreamView-Anleitung](../dreamview/README.md#deutsch) beschreibt die Einrichtung für gleiche und gemischte Modelle. Auf dem H6056-Teilnehmer liefert `dreamview_status.fr_address` die Bluetooth-Adresse des **Lichtcontrollers** für die Teilnehmerliste. Der Binärsensor `participant` meldet, ob die lokale Bedienung gesperrt ist. `running` zeigt an, ob genau dieser Teilnehmer mit der eingeschalteten Steuerlampe verbunden ist. Das lokale Hauptlicht kann dabei „aus“ anzeigen. Ohne aktive Gruppenzuordnung bleibt die H6056 nach dem Start einzeln bedienbar.

Bleibt ein Teilnehmer beim Start getrennt, eine offene Bluetooth-Einzelansicht der H6056 in der App verlassen und die Verbindungen in den Gruppendetails prüfen. Zeigt die App nach einem Effektwechsel in Home Assistant weiterhin den alten Effekt an, die Gruppendetails erneut öffnen.

# English

Govee 27cm RGBICWW Flow Plus Light Bars (H6056)

## Configuration

1. Copy the [h6056.en.yaml device template](h6056.en.yaml) to the ESPHome configuration directory.
2. Enter `wifi_ssid`, `wifi_password`, `api_encryption_key` and the [DreamView group key](../dreamview/README.md#english) `dreamview_status_key` in `secrets.yaml` in the same directory. The [ESPHome API page](https://esphome.io/components/api/#configuration-variables) can generate a value for `api_encryption_key`.
3. For multiple devices of the same model, use a separate YAML file and a unique `esphome.name` for each device.
4. Run `esphome compile h6056.en.yaml` in that directory. ESPHome downloads the component from the repository and builds the firmware. For the initial installation, follow the [flashing guide for the ESP32-C3 version](flashing.md#english).

## Bluetooth proxy

The Bluetooth proxy forwards BLE advertisements to Home Assistant and supports active BLE connections. Add the following blocks at the top level of the device YAML.

```yaml
esp32_ble_tracker:
  scan_parameters:
    active: false

bluetooth_proxy:
  active: true
  connection_slots: 1
```

## Controls in Home Assistant

Power, brightness, colour and segment controls are available without the import. The scene import is optional, allowing the standard firmware to build without the external scene catalogue. Catalogue data is sourced from [Beshelmek/govee_ble_lights](https://github.com/Beshelmek/govee_ble_lights). The [source overview](../../UPSTREAM.md#english) specifies the exact revision.

To enable the 31 light bar scenes, add `external_scenes: true` to the existing `platform: govee_h6076` light entry and rebuild the firmware. The first import requires access to GitHub. Subsequent builds use the verified copy in the local cache. The scenes appear in the main light's effect list in Home Assistant.

The main light controls overall brightness and supports RGB and white light from 2200 to 6500 K. Dimming preserves each segment’s color and relative brightness. The two switches control the left and right bars independently. Left and right match the Govee app. The list starts with the left bar. On each side, segment 1 is at the base and segment 6 at the tip. Relative segment brightness ranges from 1 to 100 percent. To turn off a segment, switch off its RGB light entity.

The optional `local_music` binary sensor shows whether a local music program is active. In the app, select a program to activate it. Opening the Music tab alone leaves the current mode in place. The sensor reports off when the main light is off or DreamView is controlling the bars. It reports unknown if the light controller has not provided a recent, recognized status.

## DreamView

The [DreamView guide](../dreamview/README.md#english) covers the setup for groups of identical or mixed models. On the H6056, `dreamview_status.fr_address` provides the Bluetooth address of the **light controller** for the member list. The `participant` binary sensor indicates whether local controls are locked. The `running` binary sensor shows whether this member is connected to the powered-on controller. The local main light can still show off. After startup, the H6056 accepts individual commands when no active group assignment is present.

If a member fails to connect when the group starts, leave the H6056’s individual Bluetooth control screen and check the connections in the app’s group details. If the app still shows the previous effect after a change in Home Assistant, reopen the group details.
