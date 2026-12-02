[Deutsch](#deutsch) | [English](#english)

# Deutsch

## Vorhandene DreamView-Gruppe verwenden

In Govee Home lassen sich DreamView-fähige Geräte desselben oder unterschiedlicher Modelle koppeln, zum Beispiel mehrere H6056. Für die Gruppe eine Steuerlampe und die gewünschten Teilnehmer auswählen.

Für die zusätzliche Steuerung über ESPHome auf der Steuerlampe `dreamview` wie im [YAML-Beispiel](#yaml) einrichten. In ihrer `secrets.yaml` für jeden Teilnehmer die Bluetooth-Adresse seines Lichtcontrollers unter einem eigenen Namen hinterlegen. Für `members` die Adressen aller Teilnehmer in derselben Reihenfolge wie unter „Gesteuertes Gerät“ in der App eintragen. Optionale `member_brightness`-Regler folgen derselben Reihenfolge. Mit `manage_group: false` bleibt die Gruppenverwaltung in der App. In diesem Modus entfällt `remove_group`. Für die Statusmeldungen auf Steuerlampe und Teilnehmern denselben UDP-Port einstellen.

Der Statuskanal nutzt einen eigenen Gruppenschlüssel. Mit `openssl rand -base64 32` einmal einen Schlüssel erzeugen und auf allen Lampen der Gruppe als `dreamview_status_key` in der `secrets.yaml` hinterlegen. Beim Umstieg zuerst die Steuerlampe und anschließend zeitnah alle Teilnehmer aktualisieren. Alte und neue Firmware tauschen keinen Teilnehmerstatus untereinander aus. Auch nach einem Schlüsselwechsel übernehmen die Teilnehmer ihre Zuordnung mit der nächsten bestätigten Meldung der Steuerlampe.

Bei einer H6056 oder H6076 als ESPHome-Steuerlampe gehören `dreamview_status` und `dreamview` in den bestehenden Lichteintrag für `govee_h6076`. Der UDP-Kanal sowie die Komponenten `switch` und `binary_sensor` sind auf die oberste YAML-Ebene zu setzen. Bestehende Abschnitte ergänzen und für den UDP-Kanal denselben Port wie an den Teilnehmern einstellen.

---

# English

## Using an existing DreamView group

Govee Home can pair DreamView devices of the same or different models, including multiple H6056 units. Select a controller and the devices that will join its group.

To control the group from ESPHome as well, configure `dreamview` on the controller as shown in the [YAML example](#yaml). In its `secrets.yaml`, give each member a separate entry for the Bluetooth address of its light controller. List every member’s address under `members` in the order shown in the app’s controlled-device list. Optional `member_brightness` controls follow that order. With `manage_group: false`, the app manages group membership. Omit `remove_group` in this mode. Use the same UDP port on the controller and its members for local broadcast status messages.

The status channel uses a distinct group key. Generate a key using `openssl rand -base64 32` and save it as `dreamview_status_key` in `secrets.yaml` for each lamp in the group. During an upgrade, update the controller first, then update all members promptly. Old and new firmware cannot exchange participant status. Following a key change, members re-establish their binding when they confirm the controller's next report.

When using an H6056 or H6076 as the ESPHome controller, add `dreamview_status` and `dreamview` to its existing `govee_h6076` light entry. The UDP channel, `switch` and `binary_sensor` go at the top level of the YAML. Extend any existing sections and use the same UDP port as the members.

## YAML

```yaml
udp:
  id: dreamview_udp
  port: 18512

switch: []
binary_sensor: []
```

**Im vorhandenen Lichteintrag / Inside the existing light entry**

```yaml
dreamview_status:
  udp_id: dreamview_udp
  key: !secret dreamview_status_key
dreamview:
  manage_group: false
  members:
    - !secret dreamview_member_1_mac
  synchronization:
    name: DreamView synchronization
  connection:
    name: DreamView connection
  problem:
    name: DreamView problem
```
