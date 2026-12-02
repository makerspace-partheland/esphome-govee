[Deutsch](#deutsch) | [English](#english)

# Deutsch

## Dashboard für zwei Lampen

Das [Dashboard-Beispiel](dashboard.yaml) enthält einen DreamView-Master und einen Teilnehmer. Es benötigt [button-card](https://github.com/custom-cards/button-card) und [Browser Mod](https://github.com/thomasloven/hass-browser_mod) im verwendeten Browser beziehungsweise in der Companion-App.

Die gesamte YAML in den Rohkonfigurationseditor eines leeren, manuell verwalteten Dashboards einfügen. Vor dem Speichern die Entitäts-IDs und Lampennamen unter `button_card_templates.h6076_entities.variables` zuordnen; YAML-Anker und Verweise erhalten.

Der Master erfordert die [DreamView-Konfiguration](../h6076/README.md#dreamview) mit genau einem Teilnehmer sowie `synchronization`, `music_effect`, `music_variant`, `music_sensitivity`, `same_brightness` und einem `member_brightness`-Eintrag.

Effekt und Dynamik werden nur bei ausgewähltem DreamView und eingeschalteter Hauptlampe angezeigt. In der Pause bleiben Empfindlichkeit, Helligkeitsmodus und bei Einzelregelung die Teilnehmerhelligkeit bedienbar. Der Regler für die Helligkeit der Hauptlampe ist deaktiviert.

### Teilnehmerstatus

DreamView nutzt den FR8018HD zur BLE-Kommunikation. Die ESPHome-Komponenten tauschen den Teilnehmerstatus und die lokale Bediensperre per UDP aus.

In die bestehende ESPHome-Konfiguration beider Lampen den folgenden Ausschnitt einfügen. Zusätzlich erhält nur der Master `dreamview` mit der Teilnehmerliste und den Gruppenreglern; die Teilnehmerlampe bekommt keinen `dreamview`-Abschnitt. Die Sensoren `participant` und `running` werden nur auf der Teilnehmerlampe benötigt. Im Dashboard deren Sensoren ausschließlich als `lock` und `running` zuordnen. Beide Lampen verwenden für UDP-Broadcasts denselben Port.

Der Master leitet den über UART bestätigten Verbindungsstatus aller Teilnehmer weiter. `running` meldet nur dann `on`, wenn der Master eingeschaltet und genau dieser Teilnehmer verbunden ist. Fehlt der aktuelle Status, ist `running` unbekannt; die Anzeige greift dann auf keinen lokalen Ersatzwert zurück. Eine aktive Sperre bleibt bei WLAN-Ausfall oder ESP-Neustart erhalten. Fehlt eine bekannte Masterzuordnung, bleibt die lokale Bedienung gesperrt, bis eine ausdrückliche Freigabe eintrifft.

Für den Gruppenschlüssel und den Firmwarewechsel gilt die [DreamView-Anleitung](../dreamview/README.md#deutsch).

```yaml
udp:
  - id: dreamview_udp
    port: 18511

binary_sensor:

light:
  - platform: govee_h6076
    # Vorhandene Lichtkonfiguration beibehalten / keep existing light settings.
    dreamview_status:
      udp_id: dreamview_udp
      key: !secret dreamview_status_key
      # Nur auf der Teilnehmerlampe / participant lamp only
      participant:
        name: DreamView participant lock
      running:
        name: DreamView participant active
```

### Optionale Lichtgruppen

Für `palette` einen nativen Lichtgruppen-Helfer mit den acht Musikfarben des Masters in Slot-Reihenfolge zuordnen; „Alle Entitäten“ bleibt ausgeschaltet. Ohne diesen Helfer die bedingte Karte „DreamView-Farben“ entfernen. Optional lassen sich die sieben Segmentlichter je Lampe ebenfalls gruppieren; beim Teilnehmer muss jeder zusätzliche Zugang innerhalb der Bedingung `lock: off` liegen.

---

# English

## Dashboard for two lamps

The [dashboard example](dashboard.yaml) contains one DreamView master and one participant. It requires [button-card](https://github.com/custom-cards/button-card) and [Browser Mod](https://github.com/thomasloven/hass-browser_mod) in the browser or Companion app used.

Paste the entire YAML into the raw configuration editor of an empty, manually managed dashboard. Before saving, assign entity IDs and lamp names under `button_card_templates.h6076_entities.variables`; retain YAML anchors and aliases. Control labels in the example are German.

The master requires the [DreamView configuration](../h6076/README.md#dreamview-1) with exactly one participant, plus `synchronization`, `music_effect`, `music_variant`, `music_sensitivity`, `same_brightness` and one `member_brightness` entry.

Effect and dynamics controls are visible only with DreamView selected and the main light on. Sensitivity, brightness mode and individual participant brightness remain adjustable while paused. The main light's brightness slider is disabled.

### Participant status

DreamView communicates over BLE via the FR8018HD. The ESPHome components share participant status and the local control lock over UDP.

Merge the [ESPHome fragment above](#teilnehmerstatus) into both lamps' existing configurations. Only the master also receives `dreamview` with the member list and group controls; the participant has no `dreamview` section. Only the participant needs the `participant` and `running` sensors. Map those participant sensors to `lock` and `running` in the dashboard. Both lamps use the same port for UDP broadcasts.

The master sends the UART-confirmed connection status of every participant. `running` reports `on` only when the master is on and that particular participant is connected. Without a current report, `running` remains unknown; the dashboard does not fall back to a local light state. An active lock persists through a WLAN outage or ESP restart. Without a known master binding, local controls stay locked until an explicit release arrives.

The [DreamView guide](../dreamview/README.md#english) describes how to set the group key and upgrade the lamps.

### Optional light groups

Assign a native light-group helper containing the master's eight music colors in slot order to `palette`; leave “All entities” disabled. Without this helper, remove the conditional “DreamView-Farben” card. The seven segment lights per lamp can optionally form another group; any additional participant access must stay inside the `lock: off` condition.
