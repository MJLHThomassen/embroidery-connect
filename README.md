# Embroidery Connect

Firmware for a homemade Wi-Fi "USB stick" for embroidery machines. An ESP32-S3 board plugs into the machine's USB port and shows up as an ordinary flash drive. You upload designs to it over Wi-Fi from a phone or computer, and the machine finds them in its USB menu.

It is an independent personal project. It doesn't talk to zigzag.diy or ZigZag Connect's cloud, and it contains no code from them. To send a design from ZigZag Studio, export the file first, then upload it here.

## Boards

| Board | Storage | Status light | Build defaults |
| --- | --- | --- | --- |
| Waveshare ESP32-S3-Zero | about 2.4 MB of internal flash, FAT16 | WS2812 on GPIO21 | `boards/s3_zero.defaults` |
| LilyGO T-Dongle-S3 | TF card (FAT16/32), falling back to about 12 MB of internal flash | APA102 on GPIO40/39 | `boards/t_dongle_s3.defaults` |
| Any ESP32-S3 dongle without a screen (4 MB flash) | about 2.4 MB of internal flash | optional WS2812 (`EC_GENERIC_LED_GPIO`) | `boards/generic_headless.defaults` |

The board must use the ESP32-S3's native USB pins (GPIO19/20) for its USB plug. The S3-Zero has USB-C, so it needs a C-to-A adapter to plug into a machine.

## Build and flash

You need ESP-IDF 5.3 or 5.4.

```sh
idf.py -B build-s3zero -D SDKCONFIG=build-s3zero/sdkconfig \
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/s3_zero.defaults" build
```

To flash, hold **BOOT** while plugging the board into your computer, then run `idf.py -B build-s3zero -p COMx flash`. Unplug it and plug it back in to run.

The native USB port is used for the flash drive, so logs come out on UART0 (TX GPIO43) at 115200 baud.

## Setup

1. Plug the stick in. The light blinks blue.
2. On your phone, join **DIY-Stick-Setup**. You can also scan a QR sticker printed with `WIFI:S:DIY-Stick-Setup;T:nopass;;`.
3. The setup page opens by itself. If it doesn't, visit `http://192.168.4.1`. Choose your 2.4 GHz network.
4. The stick restarts and joins your network. The light turns green.
5. Note the 8-digit access code shown on the setup page and on the Saved page. Then open `http://diy-stick.local` and enter it. If you lose it, see [Access code](#access-code).

Hold **BOOT** for 5 seconds to forget Wi-Fi and go back to setup.

## Access code

Sending files needs an 8-digit access code. It is shown on the setup page and on the Saved page, so note it then.

If you lost it, press **BOOT** once (a tap under 2 seconds) while the stick is on your Wi-Fi. The light pulses purple for 120 seconds, and pressing again extends the window. Open `http://diy-stick.local` in that time and the code fills in by itself; the page also lists it under "Access code" so you can copy it into ZigZag. The window closes shortly after a client sends the correct code.

A press of 2 to 5 seconds does nothing. Holding 5 seconds forgets Wi-Fi.

## Status light

| Light | Meaning |
| --- | --- |
| Blue blink | Setup network is open |
| Cyan pulse | Joining Wi-Fi |
| Dim green | Online, drive available to the machine |
| Slow purple pulse | Pairing window open; the access code is available |
| Amber | Writing over Wi-Fi; the machine doesn't see the drive |
| Three white flashes | A file arrived |
| Red | Something failed |

## Status API

`GET /api/status` needs no code. It returns `board`, `storage`, `ip`, `hostname`, `usbHost`, `busy`, `net` and `pairing` (`true` while the pairing window is open). `code` is included only while `pairing` is `true` or the setup network is up. `wifiError` appears after a failed join.

## Sending a design

```sh
curl -H "X-Access-Code: 12345678" --data-binary @poppy.jef \
  "http://diy-stick.local/files?path=EMB/Embf/poppy.jef"
```

| Rule | What happens otherwise |
| --- | --- |
| A path has at most 95 bytes and 3 folders | 400 |
| A file is at most 8 MiB | 413 |
| An existing name is kept unless you add `&replace=1` | 409 |
| There must be room for the file plus 16 KiB | 507 |

Uploads are written to a temporary file and renamed when complete, so a dropped connection never leaves half a design behind.

While a file is listed, written or deleted, the drive is briefly taken away from the machine. Keep the machine idle while you send. Some machines only notice new files after you leave and reopen their USB menu.

## License

MIT. See [LICENSE](LICENSE).
