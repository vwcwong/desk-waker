# Desk Waker

ESP32-S3 firmware that wakes a desktop from sleep over Tailscale.

The board joins the tailnet via [MicroLink](https://github.com/CamM2325/microlink)
and plugs into the desktop as a USB keyboard. When it receives any UDP packet
on its port (`CONFIG_WAKE_UDP_PORT`, default 9), it sends a USB remote wakeup
(host suspended) or taps Shift (host awake), then replies `ok` or `failed`.
The tailnet policy decides who can send that packet.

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
2. Add the [Tailscale policy](#tailscale-policy) below to your tailnet, then
   create an auth key with the tag `tag:desk-waker`. Tagged devices have key
   expiry disabled.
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

## Tailscale policy

In the admin console's policy file, declare the tag and allow your devices to
reach the board on its UDP port only:

```jsonc
"tagOwners": {
  "tag:desk-waker": ["autogroup:admin"],
},
"grants": [
  {"src": ["autogroup:member"], "dst": ["tag:desk-waker"], "ip": ["udp:9"]},
],
```

Grants only add access, so the default policy's allow-all grant
(`"src": ["*"], "dst": ["*"]`) still opens every port on the board. Replace it
with grants for your other traffic, such as
`{"src": ["autogroup:member"], "dst": ["autogroup:self"], "ip": ["*"]}` to let
your own devices reach each other.

## Use

From a device the policy allows (replace `9` if you changed the port):

```bash
echo -n wake | nc -u -w2 desk-waker 9
```

## Notes

- MicroLink defaults to the Dallas DERP relay; set `CONFIG_ML_DERP_REGION` for
  your nearest region.
- Credentials are compiled into the firmware and stored unencrypted in flash.
