# Contributing

Thanks for your interest! This is a personal hobby project (provided as-is), but
issues and pull requests are welcome.

## Reporting bugs

Open a **Bug report** issue and fill in the form. The firmware version, the board,
the training device and app, and the serial log make problems much faster to fix.
Check the README's **Troubleshooting** table first.

## Building and testing

See the README: [Build it yourself](README.md#build-it-yourself) and
[For developers](README.md#for-developers). Before a pull request:

```bash
test/run.sh                   # tests on the PC
python3 tools/embed_web.py    # after changes in web/
pio run                       # firmware builds
```

For changes to the web interface, look at it in a phone-sized and a wide window
(`python3 tools/dev_server.py`).

## Where things go

- One topic per file, in the folder where you would look for it (`input/`, `output/`,
  `net/`, `web/`, `update/`, `storage/`). Keep files below about 500 lines; split by
  topic when they grow.
- Only the main loop changes state. Other tasks post an event (`app_events.h`).
- Logic without hardware (decoders, parsing) goes into plain C++ files with a test in
  `test/`.

## Common changes

### Add a language

1. Copy `web/i18n/en.json` to `web/i18n/xx.json` and translate every text (keep the keys).
2. Add a button with `data-lang="xx"` to the language switch in `web/index.html` and to
   the welcome step in `web/js/6-wizard.js`.

### Add a key

1. Add the name and its code to `NAMED` in `RideToWooshHID/src/output/keymap.cpp`
   (and a check to `test/test_main.cpp`).
2. Offer it in the picker: `SPECIAL` or `MORE` in `web/js/4-keys.js`, and for a real
   keyboard in `NAMED` there.

## Conventions

- Match the surrounding style; plain Arduino C++ for the firmware, plain JavaScript
  without a build step for the web interface.
- Texts of the web interface go into **both** `en.json` and `de.json`.
- Keep it brand-neutral: no Zwift or MyWhoosh logos, fonts or assets.
- Commits carry only their author's name, no tool or vendor attribution.
- Every user-visible change gets a line in `CHANGELOG.md`.

## License

By contributing you agree that your contributions are licensed under the project's
**GPL-3.0** (see [LICENSE](LICENSE)).
