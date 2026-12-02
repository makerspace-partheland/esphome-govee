[Deutsch](#deutsch) | [English](#english)

# Deutsch

Govee Tischlampe 2 (H6022)

## Konfiguration

1. Die [Gerätevorlage h6022.de.yaml](h6022.de.yaml) in das ESPHome-Konfigurationsverzeichnis kopieren. Sie enthält die Boardeinstellungen für den RTL8720CM und lädt die Komponente aus diesem Repository.
2. In der `secrets.yaml` im selben Verzeichnis `wifi_ssid`, `wifi_password`, `api_encryption_key` und den [DreamView-Gruppenschlüssel](../dreamview/README.md#deutsch) `dreamview_status_key` eintragen. Für `api_encryption_key` lässt sich auf der [ESPHome-API-Seite](https://esphome.io/components/api/#configuration-variables) ein Schlüssel erzeugen.
3. Bei mehreren Geräten desselben Modells für jedes Gerät eine eigene YAML-Datei und einen eindeutigen Namen unter `esphome.name` verwenden.
4. In diesem Verzeichnis mit ESPHome ab 2026.10.2 die Firmware bauen:

   ```sh
   esphome compile h6022.de.yaml
   ```

5. Für die Erstinstallation der [Flashanleitung für die Tischlampe](flashing.md#deutsch) folgen. Nach dem Start die Lampe über die [ESPHome-Integration](https://www.home-assistant.io/integrations/esphome/) in Home Assistant hinzufügen. Fragt Home Assistant nach dem Verschlüsselungsschlüssel, den Wert von `api_encryption_key` verwenden.

## Bluetooth-Proxy

ESPHome 2026.10.2 bietet auf dem RTL8720CM keinen Bluetooth-Proxy. Die Tischlampe ist über WLAN und die ESPHome-Integration bedienbar.

## Bedienung in Home Assistant

Ist die Tischlampe eingeschaltet, stehen unter „Lichtprogramm“ die vier lokalen Animationen „Tidal Drift“, „Copper Glow“, „Carousel“ und „Echo Wave“ zur Verfügung. Farben und Übergänge berechnet die Lampe eigenständig. Der Szenenimport ist optional, sodass die Standard-Firmware ohne den externen Szenenkatalog gebaut werden kann. Die Katalogdaten kommen aus [dvdavd/govee-lan-ha](https://github.com/dvdavd/govee-lan-ha). Die genaue Revision gibt die [Quellenübersicht](../../UPSTREAM.md#deutsch) an.

Für 77 zusätzliche Szenen `external_scenes: true` im Lichteintrag mit `platform: govee_h6076` setzen und die Firmware neu bauen. Beim ersten Import lädt der Builder den Katalog und verwendet anschließend die geprüfte Kopie im lokalen Cache. Die importierten Szenen werden im Auswahlfeld „Lichtprogramm“ angezeigt.

- **Licht und Segmente.** „Tischlampe“ schaltet und dimmt die gesamte Lampe. Zur Wahl stehen RGB und Weißlicht von 2700 bis 6500 K. Für ein mehrfarbiges Muster die 15 einzelnen Lichtsegmente einstellen.
- **Szenen und Musik.** „Lichtprogramm“ wählt eine Szene, einen Musikmodus oder „Statische Farbe“. „Aktives Lichtprogramm“ zeigt die Rückmeldung der Lampe. Bei Musikprogrammen regelt „Musikempfindlichkeit“ die Empfindlichkeit von 0 bis 99. Die Musik-Palettenfarben legen die Farben für Programme mit einstellbarer Palette fest.
- **Szenentaste.** „Szenentaste 1“ bis „Szenentaste 6“ bestimmen die Belegung der sechs Speicherplätze. „Szenentasten einlesen“ liest die Belegung vom Gerät. Zum sofortigen Auslösen einer Szene dient „Lichtprogramm“.
- **Zeitsteuerung.** Der „Einschlaftimer“ ist auf 10 bis 240 Minuten einstellbar. Zum Starten muss die Lampe eingeschaltet und auf mindestens 10 % Helligkeit eingestellt sein. Der Wert 0 beendet den Timer. „Verbleibende Einschlafzeit“ zeigt die Restlaufzeit an.

Unter **Entwicklerwerkzeuge → Aktionen** finden sich für das Gerät weitere Einstellungen:

- `set_timer` gibt für einen der vier Plätze (`slot` 1–4) Uhrzeit und Schaltzustand vor. `enabled` aktiviert den Zeitplan. `power` legt fest, ob die Lampe zur eingestellten Zeit ein- oder ausschaltet.
- `set_wake` legt Weckzeit, Aufblenddauer (1–60 Minuten) und Zielhelligkeit (1–100 %) fest. Für beide Zeitpläne bedeutet `repeat_mask: 0` einmalig. Bei Wiederholungen die Tageswerte addieren (Mo 1, Di 2, Mi 4, Do 8, Fr 16, Sa 32, So 64). Montag bis Freitag ergibt 31.
- `set_touch_window` stellt das Zeitfenster des Berührungsschalters sowie dessen Empfindlichkeit (0–100) und Helligkeit (1–100 %) ein.
- `set_music_variant` wechselt die Variante des gewählten Musikprogramms, sofern das Programm Varianten unterstützt.

Die H6022 kann mit weiteren DreamView-fähigen Geräten desselben oder eines anderen Modells gekoppelt werden. Die ESPHome-Vorlage zeigt ihren Status als Teilnehmer an. Die Adresse für die Teilnehmerliste der Steuerlampe steht in Home Assistant unter „DreamView Controller-Adresse“. „DreamView Teilnehmersperre“ gibt an, ob die lokale Bedienung gesperrt ist. Für die Statusmeldungen müssen Teilnehmer und Steuerlampe denselben UDP-Port verwenden. Die Vorlage nutzt Port 18512. Das [YAML-Beispiel für die Steuerlampe](../dreamview/README.md#deutsch) zeigt die Einstellungen für eine in Govee Home verwaltete Gruppe. Für die Tischlampe unter `members` einen eigenen Eintrag wie `!secret h6022_fr_address` verwenden und die gemeldete Adresse in der `secrets.yaml` der Steuerlampe hinterlegen.

Für `dreamview_status` muss `time_id` auf die Home-Assistant-Uhr verweisen. Nach dem Löschen des Flashspeichers startet der Statuskanal mit der ersten Zeitmeldung über die verschlüsselte ESPHome-API. Bei späteren Neustarts genügt der gespeicherte Zähler.

---

# English

Govee Smart Table Lamp 2 (H6022)

## Configuration

1. Copy the [h6022.en.yaml device template](h6022.en.yaml) into the ESPHome configuration directory. It selects the RTL8720CM board and loads the component from this repository.
2. Enter `wifi_ssid`, `wifi_password`, `api_encryption_key` and the [DreamView group key](../dreamview/README.md#english) `dreamview_status_key` in `secrets.yaml` in the same directory. The [ESPHome API page](https://esphome.io/components/api/#configuration-variables) can generate a value for `api_encryption_key`.
3. For multiple devices of the same model, use a separate YAML file and a unique `esphome.name` for each device.
4. From that directory, compile the firmware with ESPHome 2026.10.2 or later:

   ```sh
   esphome compile h6022.en.yaml
   ```

5. For the first installation, follow the [table lamp flashing guide](flashing.md#english). Once the lamp starts, add it to Home Assistant via the [ESPHome integration](https://www.home-assistant.io/integrations/esphome/). If asked for the encryption key, enter the value of `api_encryption_key`.

## Bluetooth proxy

ESPHome 2026.10.2 offers no Bluetooth proxy on the RTL8720CM. Home Assistant operates the table lamp over Wi-Fi via the ESPHome integration.

## Controls in Home Assistant

With the table lamp switched on, the “Light program” selector offers “Tidal Drift”, “Copper Glow”, “Carousel” and “Echo Wave”. The lamp produces their colors and transitions. Scene import is optional, so the standard firmware can build without the external scene catalogue. The catalogue data is taken from [dvdavd/govee-lan-ha](https://github.com/dvdavd/govee-lan-ha). The [source overview](../../UPSTREAM.md#english) states the exact revision.

To add 77 catalogue scenes, set `external_scenes: true` in the `platform: govee_h6076` light entry and rebuild the firmware. On first use, the builder downloads the catalogue and reuses the verified copy in its local cache. The imported scenes appear in the “Light program” selector.

Built-in program options such as “Statische Farbe” retain their German names.

- **Light and segments.** “Table lamp” switches and dims the whole lamp. Choose RGB or tune the white light from 2700 to 6500 K. Set the 15 individual segment lights to create a multicolor pattern.
- **Scenes and music.** Use “Light program” to select a scene, a music mode or “Statische Farbe” (static color). “Active light program” displays the program the lamp reports. In music modes, “Music sensitivity” adjusts sensitivity from 0 to 99. The “Music palette color” lights define the colors for programs with a configurable palette.
- **Scene button.** “Scene preset 1” through “Scene preset 6” assign scenes to the six preset slots. “Read scene presets” reads back the assignments from the lamp. Select a scene under “Light program” to start it immediately.
- **Sleep timer.** “Sleep timer” runs for 10 to 240 minutes. To start it, turn the lamp on and set brightness to at least 10%. Set the timer to 0 to cancel it. “Sleep time remaining” shows the remaining time.

Under **Developer tools → Actions**, the device also provides these settings:

- `set_timer` sets the time and power state for one of four schedules (`slot` 1–4). `enabled` enables the schedule. `power` determines whether the lamp turns on or off at the set time.
- `set_wake` sets the wake-up time, fade-in duration (1–60 minutes) and target brightness (1–100%). For both types of schedule, `repeat_mask: 0` runs once. To repeat, add the day values (Mon 1, Tue 2, Wed 4, Thu 8, Fri 16, Sat 32, Sun 64). Monday to Friday is 31.
- `set_touch_window` defines the touch switch's operating hours, sensitivity (0–100) and brightness (1–100%).
- `set_music_variant` switches between variants when the selected music program supports them.

The H6022 can pair with other DreamView devices of the same or another model. The ESPHome template shows its status as a group member. In Home Assistant, “DreamView controller address” shows the address to enter in the controller lamp's member list. “DreamView local control lock” indicates whether local controls are locked. The participant and controller must use the same UDP port for status messages. The template uses port 18512. The [controller YAML example](../dreamview/README.md#english) shows the settings for a group managed in Govee Home. For the table lamp, use a dedicated entry such as `!secret h6022_fr_address` under `members` and set it to the reported address in the controller lamp's `secrets.yaml`.

For `dreamview_status`, `time_id` must refer to the Home Assistant clock. Following a flash erase, the status channel starts once the first time update arrives via the encrypted ESPHome API. Subsequent restarts use the stored counter.
