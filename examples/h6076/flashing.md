[Deutsch](#deutsch) | [English](#english)

# Deutsch

Govee RGBICW Smart Stehlampe Basic (H6076)

## Platine und Anschlüsse

Die Platine befindet sich im Bedienteil im Kabel der Lampe. Das Netzteil abziehen und die vier Schrauben an der Rückseite lösen.

![Rückseite des H6076-Bedienteils mit vier Gehäuseschrauben](assets/controller-back.png)

![Geöffnetes H6076-Bedienteil mit Platine und Mikrofonkabel zwischen den Gehäusehälften](assets/controller-open.png)

ESPHome wird auf den **ESP8685** geflasht. Der **FR8018HD** steuert die LEDs, verarbeitet Tastendrücke und Mikrofonsignale und führt Szenen, Musikmodi sowie den Schlafmodus aus.

![H6076-Platine mit Chips und Anschlüssen](assets/board.svg)

## Anschließen

Neben dem ESP liegen die Pins mit den Beschriftungen `WIFI` und `MCU`. Zum Flashen die Pins bei **WIFI** verwenden.

![ESP8685, WIFI, GPIO9 und GND](assets/flash.svg)

Einen USB-UART-Adapter mit **3,3-V-Signalpegeln** an die Pins bei `WIFI` anschließen:

- Adapter `GND` mit `GND` verbinden.
- Adapter `RX` mit `TXD` verbinden.
- Adapter `TX` mit `RXD` verbinden.
- Am ESP `GPIO9` mit `GND` verbinden.

Die Lampe wird über ihr Originalnetzteil versorgt; Adapter-VCC bleibt frei.

## Flashen

1. Die [Geräte-YAML einrichten](README.md#deutsch).
2. Den USB-UART-Adapter am Rechner anschließen. Bei angeschlossener GPIO9-GND-Brücke das Netzteil der Lampe wieder anschließen; der ESP8685 startet im Downloadmodus.
3. Die Firmware nach der [offiziellen ESPHome-Anleitung](https://esphome.io/guides/faq/#how-do-i-install-esphome-onto-my-device) übertragen. Bei manuellem Download für die Erstinstallation das **Factory-Format** (`firmware.factory.bin`) nutzen.
4. Nach erfolgreicher Übertragung das Netzteil abziehen, Brücke und Adapterleitungen entfernen, das Bedienteil schließen und das Netzteil wieder anschließen.
5. Die Lampe über die [ESPHome-Integration in Home Assistant](https://www.home-assistant.io/integrations/esphome/) einbinden. Ein/Aus, Dimmen, RGB, Warmweiß und den Taster prüfen.

Weitere Firmwareupdates erfolgen [über WLAN mit ESPHome OTA](https://esphome.io/components/ota/esphome/).

Wird der ESP8685 nicht erkannt, die Verbindungen bei `WIFI` und die beim Einschalten eingesetzte GPIO9-GND-Brücke prüfen.

## BT

![FR8018HD und BT-Pins](assets/bluetooth-uart.svg)

Während der ESPHome-Installation bleibt BT unverbunden.

[Projekt](../../README.md#deutsch) | [Konfiguration](README.md#deutsch)

---

# English

Govee RGBICW Smart Floor Lamp Basic (H6076)

## Board and connections

The board is located in the lamp's inline control unit. Disconnect the power supply and remove the four screws on the back.

![Back of the H6076 control unit with four case screws](assets/controller-back.png)

![Open H6076 control unit with the board and microphone cable between the case halves](assets/controller-open.png)

Flash ESPHome onto the **ESP8685**. The **FR8018HD** controls the LEDs, processes button presses and microphone signals, and runs scenes, music modes and sleep mode.

![H6076 board with chips and connections](assets/board.svg)

## Connect the adapter

The pins labeled `WIFI` and `MCU` are next to the ESP. Use **WIFI** for flashing.

![ESP8685, WIFI, GPIO9 and GND](assets/flash.svg)

Attach a USB-UART adapter with **3.3 V signal levels** to the pins at `WIFI`:

- Connect adapter `GND` to `GND`.
- Connect adapter `RX` to `TXD`.
- Connect adapter `TX` to `RXD`.
- Connect `GPIO9` to `GND` on the ESP.

The lamp uses its original power supply; keep the adapter VCC disconnected.

## Flash the firmware

1. [Set up the device YAML](README.md#english).
2. Plug the USB-UART adapter into the computer. With GPIO9 connected to GND, reconnect the lamp's power supply to start the ESP8685 in download mode.
3. Upload the firmware following the [official ESPHome instructions](https://esphome.io/guides/faq/#how-do-i-install-esphome-onto-my-device). For a manual download, select **Factory format** (`firmware.factory.bin`) for the first installation.
4. Once the upload succeeds, unplug the lamp's power supply, remove the bridge and adapter wires, close the control unit and reconnect the power supply.
5. Add the lamp through the [ESPHome integration in Home Assistant](https://www.home-assistant.io/integrations/esphome/). Check power, dimming, RGB, warm white and the button.

Subsequent firmware updates use [ESPHome OTA over Wi-Fi](https://esphome.io/components/ota/esphome/).

If the ESP8685 is not detected, check the WIFI connections and that GPIO9 was connected to GND at power-on.

## BT

![FR8018HD and BT pins](assets/bluetooth-uart.svg)

Keep BT disconnected while installing ESPHome.

[Project](../../README.md#english) | [Configuration](README.md#english)
