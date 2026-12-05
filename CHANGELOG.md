# Changelog

Release notes of every version, newest first. German first, English below.
Versions follow [SemVer](https://semver.org/).

## [2.0.0] – 2026-12-05

Große Überarbeitung. **Einmal per USB neu flashen** (neuer Speicheraufbau für Updates);
die Tastenbelegung muss danach neu eingestellt werden.

- **WLAN:** Der Stick meldet sich in deinem WLAN an und ist dort unter
  `http://ridetowoosh.local` erreichbar. Ein Assistent führt beim ersten Start durch die
  Einrichtung. Ist das WLAN nicht erreichbar, öffnet der Stick nach etwa 20 Sekunden
  wieder seinen eigenen Zugangspunkt.
- **Update über WLAN:** Beim Öffnen der Oberfläche prüft der Stick, ob es hier auf GitHub
  eine neuere Version gibt, zeigt sie mit den Neuerungen an und installiert sie auf
  Wunsch, oder automatisch, wenn der Lenker nicht verbunden ist. Größe und Prüfsumme
  werden geprüft. Bricht etwas ab oder startet die neue Version nicht, läuft die alte
  weiter. Für den Notfall lässt sich eine Firmware-Datei von Hand hochladen.
- **Oberfläche neu geordnet:** drei Bereiche statt Kacheln. *Start* zeigt Verbindungen,
  Live-Lenker und Verlauf. *Tasten* enthält die Belegung. *Einstellungen* enthält WLAN,
  Update, Bluetooth, Sprache und Gerät. Umgezogen: Verlauf und Geräte → Start,
  Sprachwahl → Einstellungen. Navigation am Handy unten, am Tablet und PC oben.
- **Tasten:** Jede Änderung ist sofort gespeichert, mit „Rückgängig“ (der Knopf
  „Speichern“ entfällt). Ein Tipp auf eine Taste im Live-Lenker öffnet die Auswahl.
  Neu belegbar: F1–F12, Bild auf/ab, Rücktaste, einige Zeichen.
- **Halten:** Auf Wunsch bleibt die Taste unten, solange der Knopf gedrückt ist
  (gut zum Lenken). Standard bleibt Antippen.
- **Bluetooth:** Der Stick verbindet sich nur noch mit dem Zwift Ride, nicht mehr mit
  anderen Zwift-Geräten in der Nähe. Kurze Tastendrücke gehen nicht mehr verloren.
  Die Kopplung zum Trainingsgerät lässt sich in den Einstellungen löschen.
  Anzeige des Lenker-Akkus (sofern der Lenker ihn meldet).
- **Behoben:** „Zurücksetzen“ in der Belegung wirkte nicht. Eine absichtlich geleerte
  Belegung kam nach dem Neustart mit den Standardtasten zurück. Die Tasten `"` und `\`
  machten die Belegung unlesbar. Speicherleck bei jedem Wiederverbinden des Lenkers.
- **Sicherheit:** Kennwort des Zugangspunkts änderbar. Fremde Webseiten können den
  Stick nicht über deinen Browser steuern.
- **Entfallen:** Hersteller-Anzeige des Trainingsgeräts. `GET /status` hat ein neues
  Format.
- **Für Entwickler:** Code nach Themen in `src/` geteilt, Oberfläche als normale
  Dateien in `web/`, Testserver ohne Hardware, Tests am PC, Release-Workflow.

### English

Major rework. **Flash once over USB** (new flash layout for updates); the key mapping
has to be set again afterwards.

- **Wi-Fi:** the stick joins your Wi-Fi and is reachable at `http://ridetowoosh.local`.
  A set-up assistant guides you on first start. If the Wi-Fi cannot be reached, the
  stick opens its own access point again after about 20 seconds.
- **Updates over Wi-Fi:** when you open the web interface, the stick checks GitHub for
  a newer version, shows it with its release notes and installs it on request, or
  automatically while the handlebar is not connected. Size and checksum are verified.
  If anything breaks off or the new version does not start, the old one keeps running.
  A firmware file can be uploaded by hand as a fallback.
- **Interface reorganised:** three sections instead of tiles. *Home* shows connections,
  the live handlebar and the history. *Keys* holds the mapping. *Settings* holds Wi-Fi,
  update, Bluetooth, language and device. Moved: history and devices → Home, language
  → Settings. Navigation at the bottom on phones, at the top on tablets and PCs.
- **Keys:** every change is saved at once, with Undo (the Save button is gone). Tapping
  a button on the live handlebar opens the key picker. New keys: F1–F12, Page Up/Down,
  Backspace, some symbols.
- **Hold:** optionally the key stays down as long as the button is pressed (good for
  steering). Tap stays the default.
- **Bluetooth:** the stick only connects to the Zwift Ride, no longer to other Zwift
  devices nearby. Short presses are no longer lost. The pairing with the training
  device can be deleted in the settings. Handlebar battery level (if reported).
- **Fixed:** "Revert" in the mapping had no effect. A mapping emptied on purpose came
  back with the default keys after a restart. The keys `"` and `\` made the mapping
  unreadable. Memory leak on every reconnect of the handlebar.
- **Security:** the access point password can be changed. Other websites cannot
  control the stick through your browser.
- **Removed:** vendor name of the training device. `GET /status` has a new format.
- **For developers:** code split by topic in `src/`, web interface as normal files in
  `web/`, test server without hardware, tests on a PC, release workflow.

## [1.0.0] – 2026-06-29

Erste Veröffentlichung · First public release.

- ESP32-S3 firmware: reads the Zwift Ride controller over Bluetooth and types
  configurable keys as a Bluetooth keyboard.
- Web interface (English/German) through the stick's own access point: live view of the
  handlebar, key mapping with on-screen key picker, presets for MyWhoosh and Zwift,
  history, connected devices.
- Analog steering levers as four assignable buttons.
- Key mapping stored in its own flash partition.
- `GET /status` as JSON.

[2.0.0]: https://github.com/TheInGoF/RideToWoosh/releases/tag/v2.0.0
[1.0.0]: https://github.com/TheInGoF/RideToWoosh/releases/tag/v1.0.0
