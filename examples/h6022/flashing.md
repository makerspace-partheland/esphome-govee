[Deutsch](#deutsch) | [English](#english)

# Deutsch

Govee Tischlampe 2 (H6022)

## Platine und Anschlüsse

Diese Anleitung gilt für die Platine `H6022_MAIN_V1.3` mit dem WLAN-Modul `PKM8720CM`. Die Platine sitzt im Lampenfuß.

<img src="assets/board.svg" alt="H6022-Platine im Lampenfuß mit WLAN-Modul und Flashanschluss" width="720">

## Anschließen

Das Netzteil abziehen, bevor das Gehäuse geöffnet wird.

<img src="assets/flash.svg" alt="H6022 mit beschriftetem UART2-Anschluss und Bootbrücke von Modul-Pin 1 an Modul-Pin 8" width="720">

Das UART-Foto markiert die drei Steckerpositionen über den verdeckten Metallkontakten. Einen USB-UART-Adapter mit **3,3-V-Signalpegeln** an UART2 anschließen. Adapter-`GND` geht an `GND`, Adapter-`TX` an `LOG_RXD` und Adapter-`RX` an `LOG_TXD`. Adapter-VCC bleibt frei. Das Originalnetzteil versorgt die Lampe beim Flashen. [LibreTiny-Anleitung für den RTL8720CM](https://docs.libretiny.eu/docs/platform/realtek-ambz2/)

## Flashen

1. Die Firmware mit der [Gerätekonfiguration](README.md#deutsch) erstellen.
2. Die markierte Bootbrücke zwischen Modul-Pin 1 (`PA00`) und Modul-Pin 8 (3,3 V) setzen. Den Adapter am Rechner und dann das Netzteil an der Lampe anschließen. Die ROM-Meldung `Open Download Mode on UART` bei 115200 Baud bestätigt den Downloadmodus. Ein dafür geöffnetes serielles Terminal vor der Übertragung schließen. [Modulbelegung, Abschnitt 4.1](https://device.report/m/533f8e9bc59064fa06329651018602418a44150b27a3c0e2533d1c3f76fe29b1.pdf#page=11)
3. Im ESPHome-Konfigurationsverzeichnis `esphome upload h6022.de.yaml --device SERIAL_PORT` ausführen. Für `SERIAL_PORT` den Adapterport einsetzen, zum Beispiel `/dev/ttyUSB0`. `python -m serial.tools.list_ports -v` listet im ESPHome-Python-Umfeld die seriellen Ports. Bei manueller Übertragung `firmware.uf2` mit [ltchiptool](https://docs.libretiny.eu/docs/flashing/tools/ltchiptool/#flashing-firmware) schreiben.
4. Nach der Übertragung das Netzteil abziehen, Brücke und Adapterleitungen entfernen und das Gehäuse schließen. Danach das Netzteil wieder anschließen.
5. Die Lampe über die [ESPHome-Integration in Home Assistant](https://www.home-assistant.io/integrations/esphome/) einbinden. Ein- und Ausschalten, Dimmen und Farbwechsel prüfen.

Bleibt der Downloadmodus aus, die Bootbrücke prüfen. `PA13` darf beim Start nicht auf Low liegen.

Weitere Firmwareupdates erfolgen [über WLAN mit ESPHome OTA](https://esphome.io/components/ota/esphome/). Dabei dieselbe [LibreTiny-Boardkennung](https://docs.libretiny.eu/boards/generic-rtl8720cm-4mb-1712k/) beibehalten.

[Projekt](../../README.md#deutsch) | [Konfiguration](README.md#deutsch)

---

# English

Govee Smart Table Lamp 2 (H6022)

## Board and connections

This guide applies to the `H6022_MAIN_V1.3` board with the `PKM8720CM` Wi-Fi module. The board sits in the lamp base.

<img src="assets/board.svg" alt="H6022 board in the lamp base with the revision marking at the top and the Wi-Fi module at the bottom right" width="720">

## Connect the adapter

Disconnect the power adapter before opening the lamp.

<img src="assets/flash.svg" alt="H6022 with labelled UART2 contacts and the boot jumper from module pin 1 to module pin 8" width="720">

The UART photo marks the three positions on the plug covering the metal contacts. Connect a USB-UART adapter with **3.3 V signal levels** to UART2. Connect adapter `GND` to `GND`, adapter `TX` to `LOG_RXD` and adapter `RX` to `LOG_TXD`. Leave adapter VCC disconnected. The original power adapter powers the lamp during flashing. [LibreTiny instructions for the RTL8720CM](https://docs.libretiny.eu/docs/platform/realtek-ambz2/)

## Flash the firmware

1. Build the firmware with the [device configuration](README.md#english).
2. Fit the marked boot jumper between module pin 1 (`PA00`) and module pin 8 (3.3 V). Plug the USB-UART adapter into the computer, then reconnect the power adapter. The ROM message `Open Download Mode on UART` at 115200 baud confirms download mode. Close the serial terminal before uploading. [Module pinout, section 4.1](https://device.report/m/533f8e9bc59064fa06329651018602418a44150b27a3c0e2533d1c3f76fe29b1.pdf#page=11)
3. In the ESPHome configuration directory, run `esphome upload h6022.en.yaml --device SERIAL_PORT`. Replace `SERIAL_PORT` with the adapter’s port, such as `/dev/ttyUSB0`. In ESPHome’s Python environment, `python -m serial.tools.list_ports -v` lists serial ports. For a manual transfer, write `firmware.uf2` with [ltchiptool](https://docs.libretiny.eu/docs/flashing/tools/ltchiptool/#flashing-firmware).
4. After the upload, disconnect the power adapter, remove the jumper and adapter wires, and close the lamp. Reconnect the power adapter.
5. Add the lamp through the [ESPHome integration in Home Assistant](https://www.home-assistant.io/integrations/esphome/). Check power, dimming and colour changes.

If the chip fails to enter download mode, check the boot jumper. At startup, `PA13` must stay high or be left floating.

Subsequent firmware updates use [ESPHome OTA over Wi-Fi](https://esphome.io/components/ota/esphome/). Keep the same [LibreTiny board definition](https://docs.libretiny.eu/boards/generic-rtl8720cm-4mb-1712k/).

[Project](../../README.md#english) | [Configuration](README.md#english)
