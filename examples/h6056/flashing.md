[Deutsch](#deutsch) | [English](#english)

# Deutsch

Govee RGBICWW WiFi + Bluetooth Flow Plus Lichtbalken (H6056)

## Platine und Anschlüsse

Diese Anleitung gilt für die Platine `H6056-二次迭代-MAIN_V0.1` mit WLAN-Chip aus der ESP32-C3-Familie. Den Aufdruck im Bedienteil prüfen. Eine ältere H6056-Ausführung verwendet den RTL8710BN. [Fotos der älteren Platine](https://manuals.plus/m/f119c3b758b97e725285560a778919d7fc5a9a251cd9b7e72d8e51b24005cab6)

![H6056-Platine im Bedienteil mit WLAN-Modul und Flashanschluss](assets/board.svg)

## Anschließen

Das Netzteil abziehen und das Bedienteil öffnen.

![H6056 mit beschriftetem UART-Anschluss neben der USB-C-Buchse und Bootbrücke von GPIO9 zu GND](assets/flash.svg)

Das UART-Foto markiert die drei Steckerpositionen über den verdeckten Metallkontakten. Einen USB-UART-Adapter mit **3,3-V-Signalpegeln** an die markierte Kontaktreihe neben der USB-C-Buchse anschließen. Adapter-`GND` geht an `GND`, Adapter-`TX` an `RX` und Adapter-`RX` an `TX`. Adapter-VCC bleibt frei. Das Originalnetzteil versorgt das Bedienteil beim Flashen.

## Flashen

1. Die Firmware mit der [Gerätekonfiguration](README.md#deutsch) erstellen.
2. Die markierte Bootbrücke von `GPIO9` zu `GND` setzen. Den Adapter am Rechner und dann das Netzteil am Bedienteil anschließen. Beim Start mit `GPIO9` auf Low und `GPIO8` auf High wechselt der ESP in den Downloadmodus. [Espressif-Anleitung zum Downloadmodus](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html)
3. Im ESPHome-Konfigurationsverzeichnis `esphome upload h6056.de.yaml --device SERIAL_PORT` ausführen. Für `SERIAL_PORT` den Adapterport einsetzen, zum Beispiel `/dev/ttyUSB0`. `python -m serial.tools.list_ports -v` listet im ESPHome-Python-Umfeld die seriellen Ports. Bei manueller Übertragung das Factory-Image `firmware.factory.bin` verwenden. [ESPHome-Installationsanleitung](https://esphome.io/guides/faq/#how-do-i-install-esphome-onto-my-device)
4. Nach der Übertragung das Netzteil abziehen, Brücke und Adapterleitungen entfernen und das Bedienteil schließen. Danach das Netzteil wieder anschließen.
5. Das Gerät über die [ESPHome-Integration in Home Assistant](https://www.home-assistant.io/integrations/esphome/) einbinden. Ein- und Ausschalten, Dimmen und die getrennte Steuerung der Lichtbalken prüfen.

Weitere Firmwareupdates erfolgen [über WLAN mit ESPHome OTA](https://esphome.io/components/ota/esphome/).

[Projekt](../../README.md#deutsch) | [Konfiguration](README.md#deutsch)

---

# English

Govee 27cm RGBICWW Flow Plus Light Bars (H6056)

## Board and connections

This guide applies to the `H6056-二次迭代-MAIN_V0.1` board with a Wi-Fi chip from the ESP32-C3 family. Check the marking in the control box. An earlier H6056 version uses the RTL8710BN. [Photos of the earlier board](https://manuals.plus/m/f119c3b758b97e725285560a778919d7fc5a9a251cd9b7e72d8e51b24005cab6)

![H6056 control board with Wi-Fi module and flashing connector](assets/board.svg)

## Connect the adapter

Disconnect the power adapter and open the control box.

![H6056 with labelled UART contacts next to the USB-C socket and the boot jumper from GPIO9 to GND](assets/flash.svg)

The UART photo marks the three positions on the plug covering the metal contacts. Connect a USB-UART adapter with **3.3 V signal levels** to the marked connector beside the USB-C socket. Connect adapter `GND` to `GND`, adapter `TX` to `RX` and adapter `RX` to `TX`. Leave adapter VCC disconnected. The original power adapter powers the control box during flashing.

## Flash the firmware

1. Build the firmware with the [device configuration](README.md#english).
2. Fit the marked boot jumper from `GPIO9` to `GND`. Plug the USB-UART adapter into the computer, then reconnect the power adapter. The ESP enters download mode when it starts with `GPIO9` low and `GPIO8` high. [Espressif download mode instructions](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html)
3. In the ESPHome configuration directory, run `esphome upload h6056.en.yaml --device SERIAL_PORT`. Replace `SERIAL_PORT` with the adapter’s port, such as `/dev/ttyUSB0`. In ESPHome’s Python environment, `python -m serial.tools.list_ports -v` lists serial ports. For a manual transfer, use the `firmware.factory.bin` factory image. [ESPHome installation instructions](https://esphome.io/guides/faq/#how-do-i-install-esphome-onto-my-device)
4. After the upload, disconnect the power adapter, remove the jumper and adapter wires, and close the control box. Reconnect the power adapter.
5. Add the device through the [ESPHome integration in Home Assistant](https://www.home-assistant.io/integrations/esphome/). Check power, dimming and independent control of the light bars.

Subsequent firmware updates use [ESPHome OTA over Wi-Fi](https://esphome.io/components/ota/esphome/).

[Project](../../README.md#english) | [Configuration](README.md#english)
