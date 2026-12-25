# PebbleRoutines

A clean, colorful **habit & daily routine app for Pebble Time 2** (`emery`, 200×228) — also compatible with **Pebble Time / Time Steel** (`basalt`, 144×168).

- **Configure everything on your phone** — no fiddling with watch buttons to type step names or set times.
- **Automatic scheduled start** — wake up and your morning routine is already waiting on your wrist with a gentle buzz (plus a 5-minute **Snooze** option).
- **Works 100% offline** — routines, timers, streaks, and the phone settings screen are all built right into the app. No account, no server, no subscription.
- **Built for quick glances** — crisp progress rings, segmented step bar, color-coded routines, and daily streak tracking.
- **Full touchscreen & button support** — tap, scroll, and swipe on Pebble Time 2 (`emery`), or use the physical buttons on any supported watch.

---

## Features at a Glance

- Up to **6 routines**, each with up to **10 steps**
- Mix **timed steps** (countdown ring from 1 second up to hours) and **check-off steps** (e.g., *Drink Water*)
- **Auto-start scheduler** using Pebble's built-in Wakeup API (pick time + days of the week; auto-snooze for 5 minutes)
- **Optional auto-advance** when a timer hits `00:00`
- **Quick-add templates** on your phone (*Morning*, *Deep Work*, *Workout*, *Evening*, or *Custom*)
- **8 Pebble theme colors** (Amber, Sky, Emerald, Violet, Coral, Teal, Rose, Indigo)
- **Daily streak counter** that persists safely on the watch and survives editing your routines
- **Comes pre-loaded** with *Morning Routine*, *Deep Work*, and *Evening Wind-Down* so you can try it immediately

---

## How to Install on Your Pebble (Beginner Guide)

Never installed a custom Pebble app before? Don't worry — it only takes a couple of minutes.

A Pebble app file ends in **`.pbw`**. You just need to **get the `.pbw` file** and **open it with the Pebble app on your phone**.

### Step 1: Get the `PebbleRoutines.pbw` file

#### Option A — Download the ready-made file (Easiest, no coding tools needed!)
1. Open this repository on GitHub in your browser.
2. Click the **Actions** tab near the top.
3. Click the latest green checkmark run named **Build PebbleRoutines**.
4. Scroll down to the **Artifacts** section and click **`PebbleRoutines-pbw`** to download a `.zip` file.
5. Unzip that file — inside is **`PebbleRoutines.pbw`**.
   *(Tip: doing this right on your phone saves you a step!)*

#### Option B — Build it yourself from source (Optional, for developers)
Want to compile locally on Linux (including Fedora) instead of downloading the pre-built file? Jump down to **[Compiling from Source on Linux (Fedora)](#compiling-from-source-on-linux-fedora)** below.

---

### Step 2: Install `PebbleRoutines.pbw` onto your watch

Make sure your Pebble Time 2 is paired and connected to your phone first.

#### On iPhone / iPad (iOS)
1. Save **`PebbleRoutines.pbw`** into the **Files** app (for example, by downloading it in Safari or AirDropping it from your computer).
2. Open the **Files** app and find `PebbleRoutines.pbw`.
3. Tap (or long-press) the file and tap the **Share** button (the square with an arrow pointing up).
4. Pick the **Pebble** app from the row of apps.
   - *Don't see Pebble?* Scroll right, tap **More**, and turn on **Pebble**.
5. The Pebble app will open and ask if you want to install **PebbleRoutines**. Tap **Install** — done!

#### On Android
1. Save **`PebbleRoutines.pbw`** to your phone's **Downloads** folder.
2. Open your phone's **Files** app and tap `PebbleRoutines.pbw`.
3. When asked which app to open it with, choose **Pebble**.
4. Tap **Install** when prompted — done!
   - *Doesn't give you the option to open with Pebble?* That happens on some Android versions. Install the free **Sideload Helper by Rebble** app from the Google Play Store or F-Droid, then tap `PebbleRoutines.pbw` and open it with **Sideload Helper**. It hands the file straight to your Pebble app!

#### From a Computer over Wi-Fi (Developer Connection alternative)
If mobile file sharing ever acts up, you can push the `.pbw` straight from a computer using `pebble-tool`:
1. In your phone's Pebble app, open **Settings** → turn on **Developer Mode** → turn on **Developer Connection** (note the phone's IP address shown there).
2. On your computer (on the same Wi-Fi network), run:
   ```bash
   pebble install --phone YOUR_PHONE_IP path/to/PebbleRoutines.pbw
   ```
   *(Or if using a cloud pairing relay: `pebble install --cloudpebble path/to/PebbleRoutines.pbw`.)*

---

## How to Configure Your Routines (From Your Phone)

1. Open the **Pebble app** on your phone.
2. Go to the **Apps** tab and find **PebbleRoutines**.
3. Tap the **Settings gear icon** (⚙️) next to PebbleRoutines.
4. Customize anything you like:
   - Tap a **Quick Add Template** button (`+ Morning`, `+ Deep Work`, `+ Workout`, `+ Evening`, `+ Custom`) to add a new routine in one tap.
   - Tap any routine card to expand and edit its **name**, **theme color**, **steps**, and **durations**.
   - Flip **Auto-start on schedule** ON, pick a **Start Time**, and tap the **Repeat Days** (`S M T W T F S`, or quick-select `All` / `Wkday` / `Wkend`).
   - Optionally flip **Auto-advance when timer hits 00:00** ON for hands-free flow.
   - Use **▲ / ▼** to reorder routines or steps, and **×** to remove them.
5. Tap **Save & Sync to Watch** at the bottom.
   Your watch will vibrate briefly and show **`Synced from phone!`** — your new routines and auto-start schedule are live right away!

---

## Watch Controls Cheat Sheet

On **Pebble Time 2** you can use either **touchscreen gestures** or the **physical buttons** — both work side by side!

### Home Screen (Routine List)
| Button | Touch (Time 2) | Action |
|---|---|---|
| **UP / DOWN** | Scroll up / down | Browse routines |
| **SELECT** (tap) | Tap a routine | Start the selected routine |
| **SELECT** (hold) | — | Quickly toggle **Auto-start ON / OFF** for that routine |

### Auto-Start Wakeup Screen
When a scheduled time arrives (or a snooze ends), PebbleRoutines opens automatically and buzzes gently:
| Button | Touch (Time 2) | Action |
|---|---|---|
| **UP** | Tap **Skip** / swipe right | **Skip** (dismiss for today) |
| **SELECT** | Tap **Start**, card, or swipe left | **Start** the routine right now |
| **DOWN** | Tap **Snooze** / swipe down | **Snooze** for 5 minutes |

### During a Routine
| Button | Touch (Time 2) | Action |
|---|---|---|
| **SELECT** (tap) | Tap right-edge check, tap check-off circle, or swipe left | Mark current step **done** and advance |
| **SELECT** (hold) | Swipe up | Add **+1 minute** to a timed step |
| **UP** (tap) | Tap timer / top-right icon | **Pause / Resume** (timed step) or **Go back** (check-off step) |
| **UP** (hold) | Swipe right | **Go back** to the previous step |
| **DOWN** (tap) | Tap bottom-right icon / swipe down | **Skip** current step (doesn't count toward completion) |
| **BACK** | Swipe right on first step | Return to Home screen |

### Completion Screen
- Press **SELECT** / **BACK**, **tap anywhere**, or **swipe right** to return to the Home screen.

---

## Compiling from Source on Linux (Fedora)

If you want to build `PebbleRoutines.pbw` yourself or tweak the code on **Fedora**, follow these steps:

### 1. Install system dependencies
```bash
sudo dnf install -y git curl nodejs SDL2 glib2 pixman zlib
```
*(Optional: if your Fedora repo includes `sndio`, you can install it too for sound support in the Pebble emulator. On **Ubuntu/Debian**, the equivalent packages are `libsdl2-2.0-0 libglib2.0-0 libpixman-1-0 zlib1g nodejs git curl` via `sudo apt-get install -y`.)*

### 2. Install `uv`
```bash
curl -LsSf https://astral.sh/uv/install.sh | sh
```
Restart your terminal (or run `source ~/.local/bin/env`) so `uv` is available on your `PATH`.

### 3. Install `pebble-tool` and the Pebble SDK
```bash
uv tool install pebble-tool --python 3.13
pebble sdk install latest
```
*(`--python 3.13` ensures compatibility on newer Fedora releases that ship Python 3.14 by default.)*

### 4. Clone and compile PebbleRoutines
```bash
git clone https://github.com/Vimlopop/PebbleRoutines.git
cd PebbleRoutines
pebble build
```
Your compiled `.pbw` file will be saved inside the `build/` folder.

### 5. Preview or install from Linux
- **Test in the Pebble Time 2 emulator:**
  ```bash
  pebble install --emulator emery
  ```
- **Push directly to your watch** (with Developer Mode & Developer Connection turned on in the Pebble phone app):
  ```bash
  pebble install --phone YOUR_PHONE_IP
  ```

---

## Troubleshooting FAQ

- **I tapped `Save & Sync to Watch`, but my watch didn't update yet.**
  Make sure your watch is connected over Bluetooth. Your phone saves your settings automatically and marks them as pending — the next time you open **PebbleRoutines** on your watch, it sends **`WATCH_READY`** and your phone automatically syncs the saved changes!

- **My auto-start didn't fire right after I saved.**
  Pebble requires scheduled wakeups to be at least ~30–45 seconds in the future. If you set the time to the exact current minute, it will schedule for the next selected day. Also check that at least one day pill is highlighted in blue.

- **Can I still use PebbleRoutines if my phone is offline or in airplane mode?**
  Yes! Once synced, all routines, timers, streaks, and auto-start wakeups live directly on the watch. Even the phone settings page is built into the app and needs zero internet access.

- **Why is there a limit of 6 routines and 10 steps each?**
  Pebble OS limits each app to 256 bytes per storage record and **8 scheduled wakeups** total. Keeping a max of 6 routines leaves 2 wakeup slots free for snoozing while keeping every routine compact and fast.

- **Does editing a routine wipe out my streak?**
  No! As long as you edit an existing routine (instead of deleting it and recreating it), its streak and completion history stay intact.

- **The Android app won't open the `.pbw` file.**
  Install **Sideload Helper by Rebble** from Google Play or F-Droid and open `PebbleRoutines.pbw` with it.

---

## License

MIT License — see [LICENSE](LICENSE).
