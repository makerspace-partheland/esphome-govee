[Deutsch](#deutsch) | [English](#english)

# Deutsch

Govee RGBICW Smart Stehlampe Basic (H6076)

## Konfiguration

1. [h6076.de.yaml](h6076.de.yaml) in das ESPHome-Konfigurationsverzeichnis als `govee-h6076.yaml` kopieren.
2. In `secrets.yaml` die Werte für `wifi_ssid`, `wifi_password` und `api_encryption_key` eintragen. Die [ESPHome-API-Seite](https://esphome.io/components/api/#configuration-variables) erzeugt einen gültigen API-Schlüssel.

Werden mehrere Lampen mit ESPHome betrieben, für jede Lampe eine eigene YAML-Datei anlegen, zum Beispiel `govee-h6076-1.yaml` und `govee-h6076-2.yaml`. In jeder Datei unter `esphome.name` einen anderen Gerätenamen eintragen, etwa `govee-h6076-1` und `govee-h6076-2`. Über `esphome.friendly_name` lässt sich zusätzlich ein passender Anzeigename vergeben.

Im ESPHome Device Builder prüft **Validate** die Konfiguration. Auf der Kommandozeile baut `esphome compile govee-h6076.yaml` die Firmware. Anschließend die Firmware nach der [Flashanleitung](flashing.md#deutsch) auf die Lampe flashen.

## Anzeigenamen

Der Anzeigename des Geräts steht unter `esphome.friendly_name`. Für Lampe und Regler die `name`-Einträge unter `light`, `sleep_timer` und `music_sensitivity` ändern. Effektnamen stehen jeweils unter `name` in `effects`.

ESPHome speichert die Position des aktiven Effekts. Damit nach einem Update derselbe Effekt startet, in bestehenden Konfigurationen die bisherige Reihenfolge unter `effects` beibehalten.

## Hardwareeinstellungen

Die Vorlage verwendet `variant: ESP32C3`, `flash_size: 4MB` und ESP-IDF für den ESP8685. Die Verbindung zum FR8018HD nutzt GPIO19 als TX und GPIO18 als RX bei 115200 Baud, 8N1. Die USB-Konsole bleibt deaktiviert, weil sie dieselben Pins belegt.

## Bluetooth-Proxy

Der Bluetooth-Proxy leitet BLE-Daten an Home Assistant weiter.

## Anpassungen in der YAML

- Unter `light.music_palette` für die Musikmodi sieben oder acht RGB-Farben festlegen.
- Bei `govee_h6076_scene` unter `effects` den Wert von `scene` ändern. Beispiele sind `rainbow`, `fireworks` und `meteor`.
- Beim Effekt `govee_h6076_segments` unter `segments` die Werte `color` und `brightness` für die sieben Segmente ändern. `brightness` liegt zwischen 0 und 100.
- `music_sensitivity.initial_value` legt den Anfangswert der Musikempfindlichkeit fest. Ein zuvor gespeicherter Reglerwert hat Vorrang.
- Für einen Betrieb ohne Bluetooth-Proxy die Blöcke `bluetooth_proxy` und `esp32_ble_tracker` entfernen.

## Bedienung in Home Assistant

Die vier lokalen Animationen „Tidal Drift“, „Copper Glow“, „Chase Light“ und „Echo Wave“ erscheinen in der Effektliste des Hauptlichts. ESPHome berechnet den Verlauf auf der Stehlampe und sendet veränderte Segmentfarben über den internen UART. Der Szenenimport ist optional, sodass die Standard-Firmware ohne den externen Szenenkatalog gebaut werden kann. Die Katalogdaten stammen aus [teh-hippo/ha-govee-led-ble](https://github.com/teh-hippo/ha-govee-led-ble). Die [Quellenübersicht](../../UPSTREAM.md#deutsch) gibt die genaue Revision an.

Für 101 weitere Szenen `external_scenes: true` im Lichteintrag mit `platform: govee_h6076` festlegen und die Firmware neu bauen. Beim ersten Import lädt der Builder den Katalog und nutzt danach die geprüfte Kopie im lokalen Cache. Die importierten Szenen erscheinen in der Effektliste des Hauptlichts.

Der Regler „Musikempfindlichkeit“ stellt die Empfindlichkeit von 0–99 ein. Änderungen werden auf dem ESP gespeichert.

Der Regler „Schlafmodus“ startet den Timer mit 10–240 ganzen Minuten; 0 beendet ihn. Die Lampe muss eingeschaltet sein und mindestens 10 % Helligkeit haben. Die Uhrzeit muss von Home Assistant synchronisiert sein.

## Segmentsteuerung

Jedes der sieben Segmente kann als normale RGB-Lichtentität bereitgestellt werden. Dazu erhält der betreffende Eintrag unter `govee_h6076_segments.segments` einen optionalen Eintrag `light`, beispielsweise `light: {name: Segment 1}`. Die Vorlagen enthalten diese sieben Einzellichter. Segment 1 befindet sich unten, Segment 7 oben.

Das Einschalten eines Segments aktiviert den Segmentmodus und die Hauptlampe. Andere Segmente behalten ihre Einstellungen. Das Ausschalten des letzten aktiven Segments schaltet auch die Hauptlampe aus. Die Hauptlampe regelt die Gesamthelligkeit und unterstützt weiterhin Warmweiß, Szenen und Musikmodi. Mit `resume_effect: true` kehrt sie nach Aus/Ein zum zuletzt aktiven Effekt zurück. Nach einem ESP-Neustart gelten für das Segmentmuster wieder die YAML-Werte.

Ohne eine eigene `esphome.project`-Angabe meldet die Komponente `Govee.H6076` und ihre Komponentenversion. Home Assistant zeigt daraus Hersteller „Govee“ und Modell „H6076“ an. Eine ausdrücklich konfigurierte Projektkennung hat Vorrang.

## Musikpalette in Home Assistant

[Dashboard und optionale Lichtgruppen](../home-assistant/README.md#deutsch).

Unter „Konfiguration“ stellen die Gerätevorlagen acht RGB-Farbwähler bereit. Jeder Farbplatz enthält eine vollständige RGB-Farbe; selbst wenn nur ein Farbplatz aktiviert ist, bleiben alle RGB-Farben wählbar. Die Plätze entsprechen keinen Lampensegmenten. `music_colors` bestimmt die Farbentitäten, `music_palette` deren Startfarben.

Konfigurationen mit sieben Palettenfarben oder sieben Farblichtern bleiben gültig. Für den achten Farbwähler erhält `music_colors` einen weiteren Eintrag. Fehlt in `music_palette` eine achte Farbe, ist deren Anfangswert Weiß. Mit `initial_state: {state: false}` kann der neue Farbplatz anfangs ausgeschaltet bleiben. Gespeicherte Zustände haben Vorrang; die ersten sieben Farblichter behalten ihre Werte und Einträge.

Ein Klick auf den Namen einer Musikfarbe ruft den nativen Farbdialog auf. Der Schalter bestimmt, ob die Farbe zum Effekt gehört: Eingeschaltete Farben werden in der Reihenfolge ihrer Plätze verwendet. Ausgeschaltete Farben entfallen aus der übertragenen Palette und werden nicht durch schwarze Paletteneinträge ersetzt.

Sind alle acht Farben deaktiviert, sendet die Komponente eine schwarze Palette. Bei DreamView setzt sie zusätzlich die Gruppenhelligkeit auf null. Dabei bleiben Programm und DreamView-Gruppe erhalten. Wird eine Farbe erneut aktiviert, greift der Effekt auf deren zuvor gespeicherte Farbe und Helligkeit zurück. Die Lampe speichert Farben und Schalterzustände und stellt sie nach einem Neustart wieder her. Gespeicherte Werte gehen der anfänglichen YAML-Palette vor.

Die Palette gilt für DreamView und die palettenbasierten Musikmodi. Auch bei aktivem Effekt werden Änderungen übernommen; die optionalen DreamView-Musikregler sind dafür nicht nötig. Die native Effektgestaltung bleibt unverändert; „Hüpfen“ kann beispielsweise unabhängig von der Palette Weiß ausgeben. Die Farbwähler verändern die Palette; Hauptlampe und DreamView-Synchronisierung werden weiterhin über ihre eigenen Schalter bedient.

## DreamView

Der UDP-Statuskanal für die Teilnehmersperre nutzt den in der [DreamView-Anleitung](../dreamview/README.md#deutsch) beschriebenen Gruppenschlüssel.

Für eine in Govee Home verwaltete Gruppe gilt die [Anleitung zur Gruppenverwaltung in der App](../dreamview/README.md#deutsch).

In diesem Beispiel steuert die H6076 die Gruppe. Als Teilnehmer eignen sich DreamView-fähige Geräte desselben oder anderer Modelle. Die YAML der Steuerlampe nimmt unter `members` bis zu fünf Bluetooth-Adressen auf.

### Bluetooth-MAC-Adressen ermitteln

Zur ersten Einrichtung die spätere steuernde Lampe zunächst mit der [Gerätevorlage](h6076.de.yaml) ohne DreamView flashen und in Home Assistant einbinden. Die Vorlage aktiviert bereits den Bluetooth-Proxy. Damit leitet die Lampe die Bluetooth-Meldungen der anderen Lampen an Home Assistant weiter.

Die anderen Lampen mit Strom versorgen und in Reichweite aufstellen. Ihre Adressen lassen sich dann im [Bluetooth-Advertisement-Monitor von Home Assistant](https://my.home-assistant.io/redirect/bluetooth_advertisement_monitor/) ablesen. Anschließend den Abschnitt `dreamview` wie unten beschrieben ergänzen und die steuernde Lampe erneut flashen.

Im Monitor nach dem jeweiligen Gerät suchen, bei einer H6076 zum Beispiel nach `Govee_H6076`. Eine Lampe vom Strom trennen: Bei ihrem Eintrag steigt diese Zeit stetig an. Die Lampe wieder anschließen und abwarten, bis der Eintrag erneut aktualisiert wird. So lässt sich die angezeigte Bluetooth-MAC-Adresse der Lampe zuordnen.

### Gruppe einrichten

1. Die Bluetooth-MAC-Adressen der übrigen Lampen in `secrets.yaml` eintragen. Das Beispiel nutzt dafür die Namen `dreamview_member_1_mac` und `dreamview_member_2_mac`.
2. In der YAML-Konfiguration der steuernden Lampe den bestehenden Eintrag `- platform: govee_h6076` suchen. Dort den Abschnitt `dreamview` aus dem Beispiel ergänzen. Die bisherigen Einstellungen der Lampe bleiben erhalten.
3. Falls `select:`, `switch:`, `button:`, `binary_sensor:` oder `number:` noch nicht in der YAML-Datei stehen, die fehlenden Zeilen ohne Einrückung ergänzen. Schon vorhandene Abschnitte bleiben unverändert.

```yaml
select:
switch:
button:
binary_sensor:
number:

light:
  - platform: govee_h6076
    # Vorhandene Einstellungen der Lampe beibehalten.
    dreamview:
      members:
        - !secret dreamview_member_1_mac
        - !secret dreamview_member_2_mac
      music_effect:
        name: DreamView Musikeffekt
      music_variant:
        name: DreamView Dynamik
      music_sensitivity:
        name: DreamView Musikempfindlichkeit
      same_brightness:
        name: Gleiche Helligkeit
      member_brightness:
        - name: DreamView Teilnehmer 1 Helligkeit
        - name: DreamView Teilnehmer 2 Helligkeit
      synchronization:
        name: DreamView Synchronisierung
      remove_group:
        name: DreamView Gruppe entfernen
      connection:
        name: DreamView Verbindung
      problem:
        name: DreamView Störung
```

Anschließend die Firmware mit der geänderten Konfiguration kompilieren und auf die steuernde Lampe flashen. Die Gruppe wird danach automatisch eingerichtet. Bei einem Neustart des ESP bleibt eine bereits eingerichtete Gruppe erhalten, solange sich die Teilnehmerliste nicht ändert.

Beim Einrichten der Gruppe kann sich die steuernde Lampe kurz einschalten. War sie zuvor ausgeschaltet, wird sie danach wieder ausgeschaltet. Ein laufender Schlafmodus muss zuerst beendet sein, bevor die Gruppe automatisch eingerichtet wird.

### Gruppe in Home Assistant bedienen

Ist DreamView aktiv, dimmt der Hauptlichtregler standardmäßig alle Lampen gemeinsam. Mit dem optionalen Schalter „Gleiche Helligkeit“ (`same_brightness`) lässt sich bewusst zur Einzelregelung wechseln. Dann dimmt der Hauptlichtregler nur den Master; die optionalen Regler `member_brightness` dimmen jeweils einen Teilnehmer. Ihre Reihenfolge entspricht der Liste `members`. Beim erneuten Einschalten von „Gleiche Helligkeit“ gilt der Masterwert gemeinsam; die individuellen Teilnehmerwerte bleiben gespeichert.

Solange „DreamView Synchronisierung“ eingeschaltet ist, sind „Gleiche Helligkeit“ und die Einzelregler auch bei ausgeschalteter Hauptlampe bedienbar. Die Lampe übernimmt und bestätigt die Änderungen, ohne die Beleuchtung einzuschalten. Beim nächsten Einschalten greifen der gewählte Helligkeitsmodus und die gespeicherten Werte.

Master und Teilnehmer melden ihre Helligkeit getrennt. Die Komponente koordiniert beide Werte bei gemeinsamer Bedienung; die Hauptlichtanzeige zeigt die vom Master selbst bestätigte Helligkeit. Die Einzelregler nutzen den wirksamen Dimmbereich von 1 bis 100 Prozent. Ein- und Ausschalten erfolgt gemeinsam über das Hauptlicht. Änderungen aus der Govee-App werden ebenfalls übernommen. Beim Dimmen bleiben Gruppe, Musikprogramm, Dynamik und Palette erhalten. Ohne die optionalen Einzelregler bleibt die bisherige gemeinsame Bedienung bestehen. Ein ESP-Neustart übernimmt eine bereits laufende native Sitzung, ohne Palette oder Programm erneut zu schreiben.

Die Teilnehmer mit Strom versorgen und ihre Einzellichter zunächst ausgeschaltet lassen. Danach den Schalter „DreamView Synchronisierung“ einschalten. DreamView schaltet die Beleuchtung der Teilnehmer für die gemeinsamen Musiklichteffekte ein. Der Schalter bleibt beim Ausschalten der Hauptlampe eingeschaltet. Zum erneuten Start reicht das Einschalten der Hauptlampe; die bestehende Gruppe wird fortgesetzt.

Das Ausschalten der Hauptlampe sendet den nativen BLE-Ein/Aus-Befehl über den UART an den FR8018HD. Es sendet keinen vorgeschalteten DreamView-Aus-Befehl und entfernt keine Teilnehmer. Solange die Hauptlampe aus ist, kann der Verbindungssensor „Nicht verbunden“ anzeigen. Der DreamView-Schalter zeigt weiterhin die eingeschaltete Auswahl. Diese Auswahl bleibt auch nach einem ESP-Neustart im ausgeschalteten Zustand erhalten.

Der native Ablauf entspricht der Govee-App: Separat eingeschaltete Teilnehmer können nach dem Ausschalten der Hauptlampe in ihren eigenen Ein-Zustand zurückkehren. Für die gemeinsame Ein-/Aus-Bedienung werden daher nur die Hauptlampe und der DreamView-Schalter bedient. Wird der DreamView-Schalter selbst ausgeschaltet, endet die Synchronisierung; die Gruppe bleibt gespeichert.

Ist die Synchronisierung aktiv, kann das Musikprogramm der Gruppe über „DreamView Musikeffekt“ gewechselt werden. Die Auswahl enthält zwölf Lichtshow- und zehn Karneval-Effekte unter ihren Namen. Der optionale YAML-Eintrag `music_variant` definiert eine eigene Auswahl „DreamView Dynamik“ mit den Optionen „Dynamisch“ und „Ruhig“. Beim Variantenwechsel bleiben Familie, Programm, Empfindlichkeit und Palette unverändert. Beim Effektwechsel bleibt die Variante unverändert. Beide Auswahlen spiegeln den von der Lampe bestätigten Zustand wider. Bei beiden Änderungen bleibt die Synchronisierung aktiv. Effekt und Dynamik sind nur bei eingeschalteter Hauptlampe änderbar.

Vorhandene Automationen und Skripte mit `select.select_option` müssen die bisherigen Optionen `1` bis `12` durch die jeweils passenden Namen in gleicher Reihenfolge ersetzen, etwa `1` durch `Rhythmus` und `12` durch `Hüpfen`. Die gültigen Namen finden sich im Attribut `options` der Effektauswahl. Die weiteren Karneval-Effekte schließen sich daran an.

Der optionale Eintrag `music_sensitivity` innerhalb von `dreamview` ergänzt einen Regler zur DreamView-Musikempfindlichkeit von 0 bis 100. Er zeigt den von der Lampe bestätigten Wert an und übernimmt ebenfalls Änderungen aus der Govee-App. Solange DreamView ausgewählt bleibt, lässt sich der Wert auch bei ausgeschalteter Hauptlampe anpassen. Effekt, Dynamik und Palette bleiben erhalten. Der gleichnamige Eintrag direkt an der Lichtkomponente steuert weiterhin ausschließlich lokale Musikmodi von 0 bis 99.

Der Sensor „DreamView Verbindung“ gibt an, ob alle Lampen der Teilnehmerliste mit der steuernden Lampe verbunden sind. Der Sensor „DreamView Störung“ meldet einen Fehler, wenn ein Befehl fehlschlägt oder nach 30 Sekunden noch nicht alle Teilnehmer verbunden sind. Auch bei fehlender Verbindung lässt sich die Synchronisierung ausschalten.

Über den Button „DreamView Gruppe entfernen“ wird die Gruppe aufgelöst. Wird danach der Schalter „DreamView Synchronisierung“ wieder eingeschaltet, wird die Gruppe aus der YAML-Teilnehmerliste neu eingerichtet.

DreamView wird durch eine feste Farbe, eine Szene, den Segmentmodus oder einen lokalen Musikeffekt beendet. Die Hauptlampe erwartet die native Bestätigung, dass die Synchronisierung deaktiviert und keine Teilnehmerverbindung mehr aktiv ist. Erst danach wird der gewählte Modus gestartet. Ohne Bestätigung wird der Wechsel abgebrochen. Auch der Schlafmodus erwartet vor dem Start diese Bestätigung. Die Gruppe bleibt gespeichert.

Der optionale YAML-Eintrag `status` fügt einen Textsensor zur Diagnose hinzu. Dieser Sensor ist in Home Assistant standardmäßig deaktiviert.

### Passive UART-Diagnose

Der nachfolgende Block erweitert die bestehenden YAML-Abschnitte für passive UART-Diagnosen. Die regulären Lampenbefehle bleiben davon unberührt. Das Protokoll umfasst Richtung, Header, Befehl, Länge und Zustandsdaten. Nutzdaten anderer Befehle werden ausgeblendet. Separate Puffer im RAM begrenzen den Speicherbedarf für Empfangs- und Sendedaten. Nach Abschluss der Diagnose werden die zusätzlichen Einträge wieder entfernt.

```yaml
logger:
  level: DEBUG
  initial_level: WARN
  logs:
    govee_uart_diag: INFO

globals:
  - id: govee_uart_trace
    type: esphome::govee_h6076::UartDiagnostics
    restore_value: no

uart:
  id: fr8018h_uart
  debug:
    direction: BOTH
    dummy_receiver: false
    after:
      bytes: 64
      timeout: 10ms
    sequence:
      - lambda: |-
          id(govee_uart_trace).consume(direction == uart::UART_DIRECTION_TX, bytes.data(), bytes.size());
```

### Teilnehmer ändern oder die Gruppe dauerhaft auflösen

Um eine Lampe aus der Gruppe zu entfernen, ihre MAC-Adresse aus der Liste `members` und den zugehörigen Eintrag aus `member_brightness` löschen. Beide Listen müssen dieselbe Reihenfolge beibehalten; ungenutztes `member_brightness` vollständig entfernen. Anschließend die Firmware mit der geänderten Konfiguration kompilieren und auf die steuernde Lampe flashen. Die entfernte Lampe gehört danach nicht mehr zur Gruppe. Die übrigen aufgeführten Lampen bleiben Teilnehmer; die Synchronisierung muss über den Schalter erneut eingeschaltet werden.

Zur vollständigen Auflösung der Gruppe die Teilnehmerliste durch `members: []` ersetzen, `member_brightness` komplett entfernen und die Firmware erneut auf die steuernde Lampe flashen. Solange die Liste leer ist, lässt sich die Synchronisierung nicht einschalten.

[Projekt](../../README.md#deutsch) | [Flashen](flashing.md#deutsch)

---

# English

Govee RGBICW Smart Floor Lamp Basic (H6076)

## Configuration

1. Copy [h6076.en.yaml](h6076.en.yaml) into the ESPHome configuration directory as `govee-h6076.yaml`.
2. Set `wifi_ssid`, `wifi_password` and `api_encryption_key` in `secrets.yaml`. The [ESPHome API page](https://esphome.io/components/api/#configuration-variables) generates a valid API key.

When ESPHome is used on multiple lamps, create an individual YAML file per lamp, for example `govee-h6076-1.yaml` and `govee-h6076-2.yaml`. Assign a distinct device name under `esphome.name` in each file, such as `govee-h6076-1` and `govee-h6076-2`. Use `esphome.friendly_name` to give each lamp an appropriate display name.

Use **Validate** in Device Builder to check the configuration, or run `esphome compile govee-h6076.yaml` to build the firmware from the command line. For the first installation, follow the [flashing guide](flashing.md#english).

## Display names

The display name of the device is defined by `esphome.friendly_name`. For the light and its controls, adjust the `name` entries under `light`, `sleep_timer` and `music_sensitivity`. The effect names are defined by `name` in each entry under `effects`.

ESPHome saves the active effect’s position. To restore the same effect after an update, keep the original order under `effects` in existing configurations.

## Hardware settings

The template uses `variant: ESP32C3`, `flash_size: 4MB` and ESP-IDF for the ESP8685. The connection to the FR8018HD uses GPIO19 for TX and GPIO18 for RX at 115200 baud, 8N1. The USB console is disabled because it occupies the same pins.

## Bluetooth proxy

The Bluetooth proxy passes BLE data on to Home Assistant.

## YAML adjustments

- Assign seven or eight RGB colors for music modes under `light.music_palette`.
- Set `scene` in the `govee_h6076_scene` entry under `effects`. Examples include `rainbow`, `fireworks` and `meteor`.
- Within the `govee_h6076_segments` effect, set `color` and `brightness` for the seven entries under `segments`. The range for `brightness` is 0–100.
- `music_sensitivity.initial_value` defines the starting music sensitivity. A previously stored control value takes precedence.
- To run without the Bluetooth proxy, delete the `bluetooth_proxy` and `esp32_ble_tracker` blocks.

## Controls in Home Assistant

The effect list of the main light includes “Tidal Drift”, “Copper Glow”, “Chase Light” and “Echo Wave”. ESPHome calculates each effect on the floor lamp and transmits updated segment colors over its internal UART. Scene import is optional, so the standard firmware can build without the external scene catalogue. The catalogue data is sourced from [teh-hippo/ha-govee-led-ble](https://github.com/teh-hippo/ha-govee-led-ble). The [source overview](../../UPSTREAM.md#english) lists the exact revision.

To add 101 catalogue scenes, set `external_scenes: true` in the `platform: govee_h6076` light entry and rebuild the firmware. The builder downloads the catalogue on first use and reuses the verified copy in its local cache. The imported scenes appear in the effect list of the main light.

The “Music sensitivity” control adjusts sensitivity from 0–99. Changes are stored on the ESP.

The “Sleep mode” control starts the timer with 10–240 whole minutes; 0 cancels it. The lamp must be on with at least 10% brightness. Its clock must be synchronized from Home Assistant.

## Segment control

Each of the seven segments can be exposed as a regular RGB light entity. Add an optional `light` entry to the corresponding item under `govee_h6076_segments.segments`, for example `light: {name: Segment 1}`. The templates include these seven individual lights. Segment 1 is at the bottom and segment 7 at the top.

Turning on a segment activates segment mode and the main light. Other segments retain their settings. Turning off the last enabled segment also turns off the main light. The main light controls overall brightness and still supports warm white, scenes and music modes. With `resume_effect: true`, turning it off and back on restores its last active effect. After an ESP restart, the YAML values apply to the segment pattern again.

Without an explicit `esphome.project` configuration, the component reports `Govee.H6076` and its component version. Home Assistant uses these values to display manufacturer “Govee” and model “H6076”. An explicitly configured project identifier takes precedence.

## Music palette in Home Assistant

[Dashboard and optional light groups](../home-assistant/README.md#english).

The device templates offer eight RGB color controls under “Configuration”. Every slot holds a complete RGB color; the full RGB range remains reachable even with only one slot active. Slots are not tied to lamp segments. `music_colors` creates the color entities, while `music_palette` supplies their initial colors.

Configurations using seven palette colors or seven color lights remain valid. An extra entry under `music_colors` exposes the eighth color control. If `music_palette` lacks an eighth color, its initial value is white. Setting `initial_state: {state: false}` keeps the new slot disabled initially. Restored state takes precedence; the first seven color lights retain their values and entries.

Selecting a music color by name opens its native color dialog. Its switch controls whether the color is part of the effect. Active colors are applied in slot order. Inactive colors are dropped from the transmitted palette instead of being substituted with black entries.

If all eight colors are off, the component transmits a black palette. In DreamView, it additionally sets group brightness to zero. The selected program and DreamView group are preserved. Switching a color back on returns its stored color and brightness to the effect. Colors and switch states are stored on the lamp and recalled after a restart. Saved values override the initial YAML palette.

The palette is active in DreamView and palette-based music modes. Changes apply even while an effect is running, without needing the optional DreamView music controls. Native effect behavior stays the same; for instance, “Hüpfen” can produce white independently of the palette. These controls modify the palette; the main lamp and DreamView synchronization keep their own switches.

## DreamView

The UDP channel for the participant lock uses the group key described in the [DreamView guide](../dreamview/README.md#english).

For a group managed in Govee Home, see the [app-managed DreamView guide](../dreamview/README.md#english).

In this example the H6076 controls the group. Members can be DreamView devices of the same or different models. The controller’s YAML accepts up to five Bluetooth addresses under `members`.

### Find the Bluetooth MAC addresses

For the initial setup, first flash the future controller lamp using the [device template](h6076.en.yaml) without DreamView and add it to Home Assistant. The template already enables the Bluetooth proxy. This lets the lamp forward Bluetooth advertisements from the other lamps to Home Assistant.

Connect the other lamps to power and place them within range. Their addresses can then be read in [Home Assistant's Bluetooth Advertisement Monitor](https://my.home-assistant.io/redirect/bluetooth_advertisement_monitor/). Afterwards, add the `dreamview` section as described below and flash the controller lamp again.

In the monitor, search for the device being added, for example `Govee_H6076` for an H6076. Disconnect a lamp from power: the time shown for its entry keeps increasing. Reconnect the lamp and wait until the entry refreshes. This identifies which Bluetooth MAC address belongs to the lamp.

### Set up the group

1. Add the Bluetooth MAC addresses of the other lamps to `secrets.yaml`. The example uses the names `dreamview_member_1_mac` and `dreamview_member_2_mac`.
2. In the controller lamp's YAML configuration, locate the existing `- platform: govee_h6076` entry. Add the `dreamview` section from the example to that entry. Keep the lamp's existing settings.
3. If `select:`, `switch:`, `button:`, `binary_sensor:` or `number:` are missing from the YAML file, add the missing lines without indentation. Leave any existing sections unchanged.

```yaml
select:
switch:
button:
binary_sensor:
number:

light:
  - platform: govee_h6076
    # Existing light settings remain here.
    dreamview:
      members:
        - !secret dreamview_member_1_mac
        - !secret dreamview_member_2_mac
      music_effect:
        name: DreamView music effect
      music_variant:
        name: DreamView dynamics
      music_sensitivity:
        name: DreamView music sensitivity
      same_brightness:
        name: Same brightness
      member_brightness:
        - name: DreamView participant 1 brightness
        - name: DreamView participant 2 brightness
      synchronization:
        name: DreamView synchronization
      remove_group:
        name: DreamView remove group
      connection:
        name: DreamView connection
      problem:
        name: DreamView problem
```

Build the firmware with the updated configuration and flash it onto the controller lamp. The group is then configured automatically. An existing group is retained through an ESP restart as long as the member list remains unchanged.

The controller lamp may briefly switch on during group setup. If it was off before, it is switched off again afterwards. Automatic group setup waits for any active sleep mode to end.

### Control the group in Home Assistant

With DreamView active, the main light control dims all lamps as a group by default. The optional “Same brightness” switch (`same_brightness`) explicitly chooses individual control. The main light then dims only the master; the optional `member_brightness` controls each dim one participant, following the `members` list order. Re-enabling “Same brightness” applies the master's value to the group while keeping the stored individual participant levels.

As long as “DreamView synchronization” stays selected, “Same brightness” and the individual controls also function with the main light off. The lamp applies and confirms these adjustments without switching the lights on. The chosen brightness mode and saved levels take effect when the main light is turned on again.

The master and participants report distinct brightness values. The component coordinates them for shared control; the main light shows the master's own confirmed brightness. The individual controls operate within the effective dimming range of 1 to 100 percent. Changes made in the Govee app are likewise displayed. The main light provides shared power control. Dimming preserves the group, music program, dynamics and palette. Without the optional individual controls, the existing shared control stays available. An ESP restart picks up an active native session without rewriting its palette or programme.

Power the members and keep their individual lights off initially. Then switch on the “DreamView synchronization” switch. DreamView activates the members for the shared music lighting effects. The switch remains on when the main light is switched off. Switching the main light on resumes the existing group.

Switching off the main light sends the native BLE power command to the FR8018HD via UART. It sends no preceding DreamView disable command and removes no members. While the main light is off, the connection sensor may report “Disconnected”. The DreamView switch keeps showing the enabled selection. That selection also persists through an ESP restart while the light is off.

The native behavior corresponds to the Govee app: members that were switched on individually may return to their own on-state when the main light is switched off. Shared power control therefore uses the main light and the DreamView switch. Switching off the DreamView switch itself stops synchronization and retains the group.

While synchronization is active, the “DreamView music effect” selector changes the group's program. It names twelve Lightshow and ten Carnival effects. The optional YAML entry `music_variant` adds a “DreamView dynamics” selector with the native options “Dynamisch” and “Ruhig”. Changing the variant keeps the family, program, sensitivity and palette. Changing the effect keeps the variant. Both selectors display the state confirmed by the lamp and keep synchronization active. Changes to effect and dynamics require the main light to be on.

Automations and scripts currently using `select.select_option` must swap the previous options `1` to `12` for the matching names in the same order, for instance `1` with `Rhythmus` and `12` with `Hüpfen`. The selector's `options` attribute contains the current names, with the additional Carnival effects listed after them.

The optional `music_sensitivity` entry within `dreamview` provides a control for DreamView music sensitivity from 0 to 100. It displays the value confirmed by the lamp and reflects changes made in the Govee app. As long as DreamView remains selected, the value can also be adjusted with the main light off. The effect, dynamics and palette are preserved. The entry with the same name directly on the light component continues to control local music modes only, from 0 to 99.

The “DreamView connection” sensor shows whether all lamps in the member list are connected to the controller lamp. The “DreamView problem” sensor flags an error if a command fails or some members remain disconnected after 30 seconds. Synchronization can be disabled even if connections are missing.

The “DreamView remove group” button deletes the group. Switching the “DreamView synchronization” switch on again rebuilds the group from the YAML member list.

Choosing a fixed color, a scene, segment mode or a local music effect exits DreamView. The main lamp awaits native confirmation that synchronization is disabled and no participant connection is still active. Only then does the selected mode begin. Without confirmation, the change is cancelled. Sleep mode likewise awaits this confirmation before starting. The group remains stored.

The optional YAML entry `status` adds a diagnostic text sensor. This sensor is disabled by default in Home Assistant.

### Passive UART diagnostics

Integrate the [UART diagnostic configuration](#passive-uart-diagnose) into the current YAML sections. Lamp commands stay unchanged. The log records direction, header, command, length and state data. Payloads of other commands are excluded. Separate receive and transmit buffers consume a limited amount of RAM. The additional entries are removed after diagnosis.

### Change members or remove the group permanently

To take a lamp out of the group, delete its MAC address from `members` and the matching entry from `member_brightness`. Keep both lists in the same order; delete `member_brightness` completely once it is no longer in use. Afterward, build the firmware with the updated configuration and flash it onto the controller lamp. The lamp that was removed is no longer in the group. The remaining lamps on the list stay in the group; re-enable synchronization with the switch.

To delete the whole group, replace the member list with `members: []`, delete `member_brightness` completely and flash the firmware onto the controller lamp again. Synchronization cannot be enabled while the list is empty.

[Project](../../README.md#english) | [Flashing](flashing.md#english)
