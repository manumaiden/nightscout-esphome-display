# Contributing

Issues and pull requests are welcome. Please keep in mind that this is a small hobby project: simple changes
that keep the firmware easy to read are preferred over new options.

## Before you open a pull request

```bash
g++ -std=c++17 -Wall -Wextra -Werror -Ifirmware tests/test_glucose.cpp -o /tmp/test_glucose && /tmp/test_glucose
python3 tests/check_tz_options.py
cd firmware && ../.venv/bin/esphome compile boards/sunton-3248s035c.yaml
```

The CI runs the same checks. If you change what is drawn, add a screenshot from the emulator
(see [README.md](README.md#emulator-on-the-pc), `tests/fake_nightscout.py` serves synthetic data).

- Logic goes in `firmware/glucose.h` (plain C++, no ESPHome) with a test in `tests/test_glucose.cpp`;
  drawing in `firmware/ui.h`.
- New text on screen: add its characters to the `glyphs` of the font in `firmware/common.yaml`, otherwise
  they are not drawn.
- New time zone: add it to `firmware/tz.h` (values from `aioesphomeapi.posix_tz.parse_posix_tz`) and to the
  select options in `common.yaml`; `tests/check_tz_options.py` checks that the two lists match.
- Never commit real glucose data, tokens, URLs of real Nightscout sites or IP addresses.

## Adding a board

Copy `firmware/boards/sunton-3248s035c.yaml`, change platform, pins, display and touch, and keep the ids
`main_display`, `touch` and `rtc`. Write in the file where the pins come from and whether it was tested on the
real hardware. The display must be 480x320 (landscape) for the current layout.

## Reporting a problem

Include the board, the firmware version (double tap the value, or the "Firmware" line on the settings page), what you expected and the log
(`esphome logs boards/<board>.yaml`, or the browser installer's *Logs & Console*). Remove tokens and URLs
from the log before posting it.

## Security

Please report vulnerabilities privately (GitHub → Security → *Report a vulnerability*) instead of opening a
public issue.

## Releasing

Set `version` and `version_date` (ddmmyyyy) in `firmware/common.yaml`, then push the tag `v<version>`:
the workflow refuses a tag that does not match `version`.
