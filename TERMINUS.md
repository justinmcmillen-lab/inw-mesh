# Squatch Mesh, homelab fork

A fork of [Squatch Mesh](https://github.com/BamBam1121/inw-mesh) for one T-Lora Pager
that is linked to a home server named **Terminus**. Terminus runs a MeshCore companion
radio and `meshcore-hub` (a logger, web page and gateway for that radio).

Everything upstream does still works. The changes:

## Tools > terminus (home server)

`src/terminus.cpp`. It reaches Terminus in two ways.

**Over LoRa** (no Wi-Fi needed, anywhere in mesh range): it sends DMs to the contact
named `Terminus` (changeable under *setup*), and opens that chat so the answer shows up there:

| command | answer |
|---|---|
| `ping` | `pong from Terminus: snr 4.5 direct` |
| `status` | uptime, load, and how many of its services are running (and which are down) |
| `last [n]` | the last n messages Terminus heard from others (max 6) |
| `help` | the list |

If the pager has no contact named Terminus (its advert wasn't heard, or auto-add is off), it adds one from Terminus's public key. That key is built in (`TERMINUS_PUBKEY` in `platformio.ini`) and kept up to date from the pager API.

Terminus only answers nodes on its allowlist (`bot_keys` in `pager.json`). Ordinary DMs
aren't answered.

**Over Wi-Fi** (the hub's pager API, `Authorization: Bearer <token>`):
- the **home URL** first, `http://192.168.1.26:8098` on the home network
- then the **away URL**, Tailscale Funnel `https://terminus.<tailnet>.ts.net:8443`. The
  certificate is checked against Let's Encrypt's roots (`src/terminus_ca.h`: ISRG Root X1, X2,
  and Root YE cross-signed by X2, because Funnel's chain is leaf > YE1 > Root YE), because the
  token goes in the request.

The screen shows the link, Terminus's uptime and load, and its services (and which are
down). It also lists the last 15 messages Terminus's radio logged and the contacts Terminus
hears. You can send to any of its channels, or DM a contact, *through Terminus's radio*: from
anywhere with internet, a message goes out on the home mesh. While the screen is open it
refreshes every 30 s.

### Position to Terminus

Tools › terminus › *position to terminus* › **share every**: off, 1, 2, 5, 10, 15, 30 or 60
minutes. Each time, with a fresh GPS fix (GPS must be on), the pager reports where it is:

- **over Wi-Fi** when connected: `POST /pager/pos` (home URL, else Funnel)
- **otherwise over LoRa**: a DM to Terminus `#pos <lat>,<lon>,a<alt m>,s<satellites>,b<battery %>`.
  It never enters the pager's chat history, isn't retried, and goes at most once every 5
  minutes to save airtime.

Terminus stores the reports in `~/meshcore/positions.jsonl` and shows them on its map page
(`http://<terminus>:8095/map`, tailnet only): the track, the latest position, and every
contact that shares a position in its adverts. *send position now* sends one at once.

### Asking where the pager is (t11)

Send the pager `where` (or `gps`, `location`, `where are you?`) from Terminus's web page or the
Mac widget. It answers with its position the same way as a report, so it shows on the map, not in
the chat. Only Terminus's own key can ask. With no fix it waits up to 2 minutes, then answers with
a DM saying so (and its last fix, if it had one). It works with *share every* off; GPS must be on.
Test for the wording: `tools/test_where.cpp`.

### Backup to Terminus

Once a day on Wi-Fi (not in the first hour after a start), and from *back up now*, the
pager sends Terminus its MeshCore export: name, public **and private** key, radio and
position settings, channels with their secrets, and contacts. It's the same format as
Settings › Backups › export, but built in memory so no export files pile up on the card.
Terminus keeps the newest 30 in `~/backups/pager/` (folder 700, files 600).

To restore after a lost or wiped pager, copy one onto the SD card as
`meshcore-backup.json` before a first install (Squatch imports it on its first start),
or import it in the MeshCore app.

### Voice notes (t8)

Tools › **voice notes**. The Cardputer (Voice Notes app or Zero Bot) and the Whisplay (Zero Bot)
send a recording of up to 30 s to Terminus, which holds it for the pager. The pager looks
every minute while on Wi-Fi (*check every*: off, 1, 2, 5, 10, 30), downloads each note to
`/voice` on the **SD card** (required), tells Terminus it has it, and alerts as for a DM.
**A push of the roller plays a new note** (t10) on the home screen and with the screen off,
oldest first; a push while it plays stops it. On the lock screen it's a button (below). On
other screens the roller keeps its own job, and with sounds off it never plays. In the list,
press a note to play it, press again to stop. Played notes move to `/voice/played`; the last
20 are kept. Nothing is fetched twice, and Terminus keeps a note until it's safely on the card.
From t13 the pager also tells Terminus when a note was played (`POST /pager/voice/<id>/played`),
so its sender sees two ticks. Off Wi-Fi it waits in `/voice/to-tell.txt` until the next check.

Code: `src/voicenotes.*`, `src/voice_util.h`, `JinglePlayer::playPcm` in `src/audio_jingle.h`.
Tests that run on a computer: `sh tools/test_voicenotes.sh` and `tools/test_voice_util.cpp`.

### Texts over Wi-Fi (t13)

The pager is one of the devices that text each other through Terminus (`textbox.py` in
meshcore-hub). Messages > *new message* > **text a device over wi-fi** starts a chat with the
iMac, the Cardputer, the phone or everyone; after that it's a chat like the others, with the same
alerts and the lock screen's Read. *sent* means Terminus has it, *read* that the other end opened
it. With no Wi-Fi it says *sending* and goes when Wi-Fi is back (after a restart: *send again*;
Terminus keeps it once). It looks every 8 s in such a chat, 20 s with the screen on, else every
minute. Up to 150 characters each way out; longer ones coming in are split.

Code: `src/wifitexts.*` (test: `sh tools/test_wifitexts.sh`). API: `GET /pager/texts?after=<id>`,
`POST /pager/texts`, `POST /pager/texts/read`.

### `.` asks where it is (t15)

A message that is just `.` does the same as `where`. From Terminus's radio (the Mac widget, the web
page) the position goes to the map, as before. As a text over Wi-Fi from one of the owner's devices,
the map gets it and the chat an answer: position and battery. One to *everyone* isn't answered.

### Updates from the pager (t16)

Settings > System > **check for updates**, on Wi-Fi. It looks at this repo's GitHub release `pager`,
says what's new and asks first; nothing installs by itself. The file must be signed with the fork's
own key (`RELEASE_KEY` in `src/ota.cpp`), and its hash is checked before the pager switches over.

It goes into **another Launcher slot that already holds Squatch**, never over the running one,
Launcher or other firmware, so install the padded `-full.bin` twice from Launcher once. The two then
take turns, and the older version stays in Launcher's list (under the name it was installed with).
The data store isn't touched: contacts, messages and Wi-Fi stay. A cut-short download leaves the
running version as it was.

To publish: raise `FW_VERSION` (`-t<number>`, at most 15 characters in all), build, then
`sh tools/publish_pager.sh "what's new"`. The private key is only on the owner's iMac.
Test for the version order: `tools/test_ota_version.cpp`.

### Voice notes from the pager (t14)

In a device's chat, push the roller with nothing typed: it records at once. Push again to send,
backspace to throw it away; 30 seconds at most. Also under Messages > *new message* and Tools >
*voice notes*. It's kept in `/voice/out` on the SD card until Terminus has it, and says *played*
once the other end has listened. The bar shows how loud the microphone hears you. The ES8311 does
one thing at a time, so chimes are silent while it records.

Code: `src/voicerec.*`, `Es8311::startRecord()`, `JinglePlayer::record()` (test: `sh
tools/test_wifitexts.sh`). API: `POST /pager/voice?to=<device>`.

### The lock screen (t12)

**A push of the roller wakes the pager** to the lock screen, from a power-saving nap too. Turning
it and the keys still do nothing with the screen off. (If a voice note waits, that push plays it.)

When something is waiting, the lock screen has buttons: **Play voice**, **Read** and **Unlock**.
Turn the roller to pick one, push to do it; the first is picked already. **Read** shows the
unread messages large, one at a time, direct ones first: push for the next, turn to go back and
forth, `R` to reply (unlocks into that chat), Backspace to stop. A message counts as read once
you've pushed on from it or closed it; one left showing until the screen goes dark stays unread.

Code: `LockView` in `src/home.cpp`, `src/lock_inbox.h` (test: `tools/test_lock_inbox.cpp`).

### Wi-Fi networks (t9)

Saved networks are also kept in `/wifi.bin` in the data store (`src/wifi_store.h`), because NVS is
shared with Launcher, is full on this pager, and lost them at every restart. They're never copied
to the SD card (the passwords would be readable there), so after an install from Launcher, which
wipes the data store, join Wi-Fi again if NVS had no room for them. Test:
`tools/test_wifi_store.cpp`.

### Settings

Under Tools > terminus > *setup*, or over USB (115200 baud, pager unlocked):

```
terminus home=http://192.168.1.26:8098
terminus away=https://terminus.<tailnet>.ts.net:8443
terminus token=<token from pager.json on Terminus>
terminus radio=Terminus
terminus key=<Terminus's public key, 64 hex>
terminus name=<this pager's own mesh name>   # sends a flood advert
terminus who      # this pager's name and full public key
terminus pos=5    # share position every 5 minutes (0 = off)
terminus backup   # send a backup to Terminus now
terminus test     # one request to Terminus, result printed ("test home" / "test away" for one route)
terminus voice    # list the voice notes and look for new ones ("terminus voice play" plays one)
terminus show
```

They're kept in three places: NVS (namespace `terminus`), `/terminus.json` in the data store, and `/terminus.json` on the **SD card**. NVS is shared with Launcher and can be full, and the data store is wiped by every Launcher install, so after a reinstall the settings come back from the card. The card copy holds the token, like Squatch's own SD backups hold the node's keys. These USB commands work in the release build; most of upstream's USB commands are developer-build only.

## Removed for this fork (`TERMINUS_FORK=1`)

- **Problem reports and the daily check-in** to squatchmesh.com are off and can't be
  turned on. *Send log to the developer* is gone from Tools.
- **Upstream's updates** are off: their releases would replace this build, and are refused.
  The fork has its own, only when asked (see *Updates from the pager*).

- **Panhandle theme** (t7): western Nebraska at dusk. The lock scene changes place each
  time the screen comes on: Chimney Rock at sunset, Scotts Bluff with wagons on the Oregon
  Trail, an oil field of nodding pump jacks, or the Sandhills with a windmill, cattle and
  sandhill cranes. The sasquatch wears a cowboy hat and bandana. Its tunes are "Home on the
  Range" at start-up, clip-clop for a message, a train whistle for a DM, a yodel for a
  mention. The Chimney Rock outline, bluffs and pump jacks come from Pocket Tally's
  scenery. Code: `src/scene_panhandle.h`, the `prairie` namespace and the hat in
  `src/mascot.h`, the entry in `src/themes.h`, quips in `src/quips.cpp`. It's the 7th
  built-in theme, so a theme of your own moves up one number.

- **Pond theme**: the lock scene (t15-pond) and, from t17, the same creatures held still behind
  the menu's cards (`scenes::pondMenu` in `src/scene_pond.h`, `backdrop` in `src/carousel.h`).

- **Matrix theme** (t18): code rain behind the sasquatch, who wears a hoodie and dark glasses,
  and the same code held still behind the menu's cards. Terminal beeps for its sounds, and 20
  lines of its own. Code: `src/scene_matrix.h`, the hoodie in `src/mascot.h`. It's the 9th
  built-in theme, so a theme of your own moves up one number.

The version shows as `1.2.20-t18`.

## Build

```
pio run -e t-lora-pager
python tools/make_launcher_bin.py .pio/build/t-lora-pager squatch-terminus-1.2.20-t10-full.bin
```

Copy the `-full.bin` to the Launcher SD card and install it from Launcher. It uses the
same `squatch` data partition as upstream's Launcher image, and its contacts come back from
the SD backup and the NVS safety copy.

## Server side

`meshcore-hub` on Terminus: `bot.py` (radio commands) and `pagerapi.py` (port 8098, every
address, token required). The config is `~/meshcore-hub/pager.json` (mode 600) with
`token`, `bot_keys` and `services`. Voice notes: `voicebox.py`
(receives from the bots on port 8097, Tailscale only) and `/pager/voice` in the pager API. The source is kept in the homelab notes, not in this repo.

## Keeping up with upstream

```
git fetch upstream && git merge upstream/main
```

The fork's changes are small: `src/terminus.*`, a few lines in `main.cpp`, `tools.cpp`,
`bugreport.cpp`, `ota.cpp`, and `platformio.ini`.
