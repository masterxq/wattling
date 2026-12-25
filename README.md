# wattling

A charging screen for Linux phones with Plasma Mobile. The charging power is a speedometer; the voltage, the current and
the capabilities of the charger stand next to those of the battery, and the penguin of
[tuxling](https://github.com/masterxq/tuxling) fills up with the charge.

<img src="docs/screenshot.png" width="270" alt="The charging screen at 18.8 W">

- **Plugging in** shows it for 10 seconds above everything, the lock screen included. A tap closes it at once. The phone
  is left as it was: the running application goes on, and a display that was off goes off again.
- **Opened like an application** it stays until a tap. Without a charger it shows what the phone consumes.

No process runs in the background: a udev rule starts `wattling.service` in the session of the user when a partner
appears on the USB-C port. The partner stays while a USB Power Delivery charger resets its contract, so the screen comes
once per plugging in.

## Settings

`~/.config/wattling/wattling.ini`:

```ini
[General]
ShowWhenPlugged=true
Seconds=10
```

## What it reads

`/sys/class/power_supply` and `/sys/class/typec`, twice a second while it is visible. The power is measured at the input
of the charger; charge pumps in parallel (SC8551) are added. A charger without a measurement at the input shows the power
that goes into the battery. The contract of the port (`tcpm-source-psy-*`) only gives what the charger can deliver.

`WATTLING_ROOT=<dir>` reads the same tree below another directory.

## Building

`cmake -B build && cmake --build build && ctest --test-dir build`, or `debian/build.sh` for the Debian package.
The lock screen needs KWin (`kde_lockscreen_overlay_v1`, allowed through the desktop file).

GPL-3.0-or-later

Parts of this project were written with the help of an AI assistant.
