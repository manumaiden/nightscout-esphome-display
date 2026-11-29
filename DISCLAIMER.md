# Disclaimer

## Not a medical device

Nightscout ESPHome Display is a hobby project shared for educational purposes. It is **not** a medical device,
it has **not** been cleared or approved by any regulatory authority, and it must **not** be used to make
treatment or dosing decisions.

Readings can be **delayed, missing or wrong**: the display depends on your sensor app, your phone, the network,
your Nightscout site and, with the starter kit, an unofficial cloud API. Any of them can fail silently or with
a delay. The display has no sound and is dimmed at night: it is **not an alarm**. Keep the alarms of your sensor
app, always confirm values with the official app or a blood glucose meter, and follow the advice of your
healthcare professional.

## No affiliation

This is an independent open-source project. It is **not affiliated with, endorsed by, sponsored by or
supported by** any of the following:

- Abbott (FreeStyle Libre, LibreLink, LibreLinkUp, LibreView)
- The Nightscout Foundation or the Nightscout project
- ESPHome, Open Home Foundation, Espressif
- Sunton (the ESP32-3248S035C board)
- The authors of nightscout-librelink-up or ESP Web Tools

All product names, logos and trademarks belong to their respective owners. They are mentioned only to describe
compatibility.

## Unofficial API (starter kit)

LibreLinkUp has no public API. The optional starter kit uses a community bridge that calls the same endpoints
as the official follower app. They can change or stop working at any time, and using them may be subject to
the vendor's terms of service. You are responsible for checking that your use complies with them.

## No warranty

The software is provided "as is", without warranty of any kind. See [LICENSE](LICENSE). You run it, and flash
it to your hardware, at your own risk.
