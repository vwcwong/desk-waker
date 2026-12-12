# Desk Waker

ESP32-S3 firmware that wakes a desktop from sleep over Tailscale.

The board joins the tailnet via [MicroLink](https://github.com/CamM2325/microlink)
and plugs into the desktop as a USB keyboard. When it receives the configured
secret on its UDP port (`CONFIG_WAKE_UDP_PORT`, default 9), it sends a USB
remote wakeup (host suspended) or taps Shift (host awake), then replies `ok` or
`failed`.

## Hardware

- Freenove ESP32-S3-WROOM (N8R8: 8 MB flash, 8 MB octal PSRAM)
- Board's **USB** port (native USB) plugged into the desktop
- Desktop firmware must keep USB powered in sleep and allow USB wake

## Setup

1. Install [Nix](https://nixos.org/download) with flakes enabled. Enter the
   development shell, which provides ESP-IDF and its toolchain pinned by
   `flake.lock`:

   ```bash
   nix develop
   ```

   With [direnv](https://direnv.net), run `direnv allow` once to enter it
   automatically.
2. Create a Tailscale auth key, then disable key expiry for the device once it
   joins.
3. Copy `sdkconfig.credentials.example` to `sdkconfig.credentials` and fill it
   in. It is applied only when `sdkconfig` is created, so delete `sdkconfig`
   after changing it.
4. Put the board in download mode (hold BOOT, tap RST), then flash:

   ```bash
   idf.py set-target esp32s3
   idf.py -p /dev/ttyACM0 flash
   ```

   After flashing, tap RST to boot the firmware. Once running, the USB port is a
   keyboard only, so reflash via download mode.

## Use

From any tailnet device (replace `9` if you changed the port):

```bash
echo -n 'your-secret' | nc -u -w2 desk-waker 9
```

## Notes

- MicroLink defaults to the Dallas DERP relay; set `CONFIG_ML_DERP_REGION` for
  your nearest region.
- Credentials are compiled into the firmware and stored unencrypted in flash.
