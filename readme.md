# Sticky Photo Frame for the ReTerminal Sticky

An offline-first photo converter, microSD multi-image library, and web file manager for the **Seeed Studio reTerminal Sticky** e-paper display, built with Arduino (`esp32` core) and `Seeed_GFX2`.

## Features

* **Offline Browser Image Converter & File Manager (`http://192.168.4.1`):**
  * Converts any uploaded image to an **800 × 480** 1-bit monochrome bitmap (**48,000 bytes**).
  * Supports **Black and white (strong cutoff)** and **Floyd-Steinberg dither**, plus **Fill and crop** or **Fit entire image**.
  * Includes **Darkness** (`-100` to `+100`), **Threshold** (`1` to `254`), **Alternate B&W** (swaps black and white), and a **Reset Adjustments** button.
  * Saves photos into `/photos/` on the microSD card with custom names (e.g., `gym_01.bin`) or auto-numbered names (`001.bin`, `002.bin`, ...), and lets you **Show** or **Delete** saved images from the browser.
* **Standalone On-Device Controls:**
  * **UP (`GPIO5`) / DOWN (`GPIO6`):** Cycle through saved `.bin` photos in `/photos/` and refresh the e-paper screen.
  * **AI/OK (`GPIO4`):** Short press schedules deep sleep; pressing **AI/OK** while asleep wakes the device and restores the active photo if one was displayed before sleep.
  * **Buzzer (`GPIO48`):** Short audio feedback when cycling photos or entering deep sleep.
* **Captive Portal & Wi-Fi AP:**
  * Hosts an open `Sticky-Display` access point (`192.168.4.1`) with DNS and HTTP `302` redirects to guide phones to the upload page.

---

## Hardware & Software Requirements

* **Hardware:**
  * Seeed Studio **reTerminal Sticky** (ESP32-S3 + 800×480 e-paper display)
  * **FAT32 (MBR)** formatted microSD card (optional, required for saving/loading multi-photo library)
  * USB-C cable (and optional UART connection on `Serial1`: `RX = GPIO44`, `TX = GPIO43` at `115200` baud for logs)
* **Software:**
  * **Arduino IDE** (or `arduino-cli`)
  * **ESP32 Arduino Core** (`esp32` board package, e.g., `3.3.x`)
  * **Seeed_GFX2** library installed in your Arduino libraries folder

---

## GitHub Repository Layout

Keep the main sketch inside a folder matching its name so Arduino IDE opens and compiles it cleanly after cloning:

```text
sticky-photo-library/
├── README.md
└── sticky_photo_frame/
    └── sticky_photo_frame.ino
```

---

## Setup & Flashing Guide

### 1. Clone the Repository
```bash
git clone https://github.com/<your-username>/sticky-photo-library.git
cd sticky-photo-library
```

### 2. Configure Arduino IDE
1. Install the **ESP32** boards package via Boards Manager and install **Seeed_GFX2**.
2. Open `sticky_photo_frame/sticky_photo_frame.ino`.
3. Select your **reTerminal Sticky** / ESP32-S3 board profile under **Tools > Board** and enable **PSRAM** (e.g., `OPI PSRAM`) if required by your board target.
4. *(Optional)* If you hit linker errors after switching cores or boards, close Arduino IDE and clear stale build/core cache folders under `%LocalAppData%\arduino\sketches` and `%LocalAppData%\arduino\cores`, then recompile.

### 3. Prepare the microSD Card
1. Format a microSD card as **FAT32 (MBR)**.
2. Insert it into the reTerminal Sticky before powering on. On first boot with a valid card, the firmware creates `/photos/` automatically (and migrates any legacy `/photo.bin` into `/photos/001.bin`).

### 4. Flash & Monitor
1. Connect the reTerminal Sticky over USB-C and select the serial port in Arduino IDE.
2. Click **Upload**.
3. Open Serial Monitor at **115200 baud** to watch boot logs, SD mounting, connected client MAC/IP addresses, button presses, and e-paper refresh status.

---

## How to Use

1. **Power on / Wake up:** On a fresh boot, the Sticky displays the Wi-Fi setup QR code and instructions (`Sticky-Display`, `http://192.168.4.1`). If waking from deep sleep after displaying a photo, it restores that photo.
2. **Connect your phone:** Join the `Sticky-Display` Wi-Fi network. If your phone warns about no internet, tap **"Use network as is"** so local traffic to `192.168.4.1` isn't blocked.
3. **Open the web page:** Your browser should redirect to `http://192.168.4.1/` (or open `http://192.168.4.1` manually).
4. **Convert & upload:**
   * Pick a photo, choose **Fill and crop** or **Fit entire image**, and select **Black and white (strong cutoff)** or **Floyd-Steinberg dither**.
   * Adjust **Darkness**, **Threshold**, or **Alternate B&W** (or click **Reset Adjustments**).
   * Optionally enter a save name, then tap **Save & Show on Sticky**.
5. **Manage & browse:**
   * Use the **Saved Photos on Sticky** list in the browser to **Show** or **Delete** images.
   * Use **UP (`GPIO5`)** and **DOWN (`GPIO6`)** on the device to cycle saved photos, or press **AI/OK (`GPIO4`)** to sleep.

---

## Adding New Web Endpoints

In `sticky_photo_frame.ino`, register additional HTTP routes inside `routes()` using `server.on("/your-path", HTTP_GET, ...)` (or `HTTP_POST`, `HTTP_DELETE`), call `lastActivity = millis()` on active requests so the idle timer resets properly, and rebuild/flash the sketch since the HTML/JS UI is served from `PROGMEM`.

---

## Troubleshooting

* **Blank screen or stuck during boot:** Do a full power cycle (unplug power so `PWR_HOLD` / `PWR_LOCK` drop completely) and verify that `Seeed_GFX2` and your PSRAM/board settings match the reTerminal Sticky.
* **Phone doesn't open the page automatically:** Tap **"Use network as is"** on the Wi-Fi prompt and visit `http://192.168.4.1` directly in your browser.
* **SD card not mounting:** Confirm the card uses a **FAT32 MBR** partition table and is seated properly in the slot.

---

## Release Notes Template

```markdown
## v0.1.0 - Initial Multi-Photo Library
- Added `/photos/` microSD storage with automatic `/photo.bin` migration.
- Added web library management (`/api/files`, `/api/select`, `/api/file`) and named/auto-numbered `.bin` uploads.
- Added Darkness (`-100` to `+100`), Alternate B&W toggle, and Reset Adjustments controls.
- Added UP (`GPIO5`) / DOWN (`GPIO6`) photo cycling, AI/OK (`GPIO4`) deep sleep & wake restore, and GPIO48 buzzer beeps.
```

---

## License

Choose a license that fits your repository (such as **MIT** for open-source sharing) and include a `LICENSE` file in the root directory.
