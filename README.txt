Sticky Photo Frame

Turn a **Seeed Studio reTerminal Sticky** into an offline, e-paper photo frame.

The Sticky creates its own Wi-Fi network. Connect with your phone, choose a photo in the browser, convert it to black-and-white, and send it to the display. No internet connection, account, or companion app is required.

If your phone asks about the network, choose “Use network as is” / “Stay connected”.
Open:
Text
http://192.168.4.1
Most phones will also be redirected automatically by the captive portal.
Choose a photo and adjust it in the preview.
Tap Send to Sticky.
The Sticky refreshes the display, saves the photo, and enters deep sleep.
To show a new photo, press AI/OK to wake the Sticky and repeat the steps above.
To put the Sticky to sleep without sending a photo, tap Sleep Now in the web page or press AI/OK.

Option 1: Build and flash with Arduino IDE (recommended)

1. Install Arduino IDE
Download it from:
https://www.arduino.cc/en/software

2. Add ESP32 board support
Open File > Preferences.
Add the ESP32 board-manager URL for Espressif’s ESP32 Arduino core.
Open Tools > Board > Boards Manager.
Search for esp32.
Install esp32 by Espressif Systems.

3. Install the required library
This sketch uses:
Seeed_GFX
Install it with Sketch > Include Library > Manage Libraries, or install it from the Seeed Studio Seeed_GFX repository if you prefer installing from ZIP/source.

The sketch also uses libraries normally included with the ESP32 Arduino core:
WiFi
WebServer
DNSServer
FS
SD
SPI

4. Open the sketch
Download or clone this repository.
Open the main .ino file in Arduino IDE.

5. Select the board
Select the ESP32-S3 board/profile that matches your reTerminal Sticky / Seeed_GFX setup.
If your setup uses PSRAM, make sure PSRAM is enabled in the board options. The sketch allocates the 48,000-byte image buffer with ps_malloc() first.

6. Flash it
Connect the Sticky with a USB-C cable.
Select the correct port under Tools > Port.
Click Upload.
Wait for the upload to finish and for the QR screen to appear.

Option 2: Install with bmorcelli/Launcher
Use this option if you already use bmorcelli/Launcher to manage ESP32 firmware binaries.

1. Install Launcher
Install Launcher using one of its supported methods, for example:

Launcher Flasher: https://bmorcelli.github.io/Launcher/
M5Burner
A Launcher .bin from its GitHub Releases, flashed with a web flasher or esptool.py
See the Launcher repository for the exact build for your device:
https://github.com/bmorcelli/Launcher

2. Build this sketch into a binary
Open the sketch in Arduino IDE.
Select the correct reTerminal Sticky / ESP32-S3 board and settings.
Use:
Sketch > Export Compiled Binary
Open the generated build folder.
Find the application binary, normally named like:
Text
<SketchName>.ino.bin

3. Install the binary from Launcher
Launcher can install firmware binaries produced by Arduino IDE, PlatformIO, or ESP-IDF.
Depending on your Launcher setup, install the exported .bin using one of Launcher’s supported routes:
OTA / online install, if your Launcher build supports installing a binary from a URL
SD-card install, by placing the .bin on a FAT32 microSD card and installing it from Launcher
After installation, restart the Sticky. It should boot into the photo-frame firmware and show the QR screen.
If you publish a ready-made release binary in this repository, link it here so Launcher users do not need to compile the sketch themselves.
microSD files
File
Purpose
/photo.bin
Currently displayed photo
/photo.bak
Temporary backup while a new photo is installed
/upload.tmp
Temporary file used during upload
The Sticky only accepts an upload that is exactly 48,000 bytes, matching the 800 × 480 1-bit image format.

Troubleshooting
The QR screen does not appear
Make sure the correct board/profile and PSRAM settings were used.
Re-upload from Arduino IDE.
Check the serial output at 115200 baud for boot, display, SD, and Wi-Fi messages.
“Insert FAT32 microSD and restart”
Insert a microSD card.
Reformat it as FAT32 with an MBR partition scheme if needed.
Restart the Sticky.
Phone will not stay connected to Sticky-Display
Choose “Use network as is”, “Stay connected”, or the equivalent option when prompted.
Make sure mobile data does not force the phone away from a network without internet.
Reopen http://192.168.4.1 manually.
Upload fails
Use the Sticky-hosted page at http://192.168.4.1, not a saved/local copy of the page.
Make sure the preview finished converting before tapping Send to Sticky.
Stay close to the Sticky during upload.
Try again; an incomplete upload is discarded and does not replace the old photo.
The display does not update after upload
Wait for the e-paper refresh to complete.
Press AI/OK to wake the Sticky if it already entered deep sleep.
Check the serial log for SD or display errors.
Notes
The Wi-Fi network is open by design so setup stays simple. Do not use it on an untrusted network or expose it beyond local use.
E-paper refreshes are slow compared to LCD/OLED screens. This is normal.
The photo survives deep sleep because it is stored on microSD.
