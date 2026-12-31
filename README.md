# Glass

**G.L.A.S.S.**: *Gives Laptops A Second Screen*. Phones are welcome too.

Mirror your Omarchy screen to a phone or laptop on the same network, or use that device as a second monitor. The other device only needs a web browser.

![Glass waiting for a device, showing a QR code, address and PIN](docs/window.png)

## Features

- **Mirror** a monitor to up to 5 devices.
- **Extend** your desktop onto a device with a virtual monitor.
- **PIN pairing** by QR code or typed address.
- **Nothing to install** on the phone or laptop.
- Follows your Omarchy theme. Available in English and Danish.

## Install

Glass needs Omarchy (Hyprland). Install anything that is missing:

```bash
omarchy-pkg-add base-devel cmake qt6-base qt6-declarative qt6-svg qt6-wayland ffmpeg gpu-screen-recorder grim qrencode
```

Then, from the project folder:

```bash
bin/build
cmake --install build --prefix ~/.local
```

Open Glass from the app launcher (`Super + Space`).

## Allow it through the firewall

Omarchy blocks incoming connections. Start sharing, press **C** to copy the command for your network, and run it in a terminal. It looks like this:

```bash
sudo ufw allow from 10.0.0.0/24 to any port 4747 proto tcp
```

## Connect a device

1. Press **Space** to start sharing.
2. On the device, scan the QR code or type the address into a browser.
3. Enter the 6-digit PIN.
4. Tap or click the picture for full screen.

<img src="docs/phone.png" alt="The page on a phone asking for the PIN" width="280">

## Use it as a second monitor

While sharing, press **E**. Glass adds a virtual monitor, and the device displays it. Move your mouse off that side of your screen to reach it, and drag or send windows there.

- **S** moves it to the right, bottom, left or top.
- **Z** switches between 1920x1080 and 1280x720. Use 720p for larger text on phones.

The device is only a display: you control it with your computer's mouse and keyboard. The virtual monitor is removed when you stop sharing or quit.

## Shortcuts

![The shortcut list](docs/shortcuts.png)

| Key | Action |
| --- | --- |
| Space | Start or stop sharing |
| M | Share the next monitor |
| E | Use the device as a second monitor |
| S | Move the second monitor to another side |
| Z | Change the second monitor's size |
| N | New PIN |
| D | Disconnect every device |
| C | Copy the firewall command |
| ? | Show or hide the shortcuts |
| Q | Quit |

## Security

- The connection is plain HTTP. The picture and PIN are **not encrypted**, so use networks you trust.
- Five wrong PINs change the PIN and pause pairing for 30 seconds.
- Glass listens only while sharing, on your Wi-Fi or wired address.
- The screen is captured only while a device is watching.

## Troubleshooting

| Problem | Try |
| --- | --- |
| The page doesn't load | Add the firewall rule, and check both devices are on the same network |
| The cursor lags | Use 5 GHz Wi-Fi, or press Z for 720p |
| Screen capture stopped | Start the app from a terminal to see the reason |

Some lag is normal: Glass sends a series of pictures, so it suits documents, chat and terminals better than video or games. No sound is sent.

## Development

```bash
bin/test
```

## License

MIT. See [LICENSE](LICENSE).
