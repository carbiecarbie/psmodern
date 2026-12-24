PSModern - Phantasy Star (Sega Master System), rebuilt in C++ - Linux

PSModern is an unofficial, open-source C++ reimplementation of Phantasy Star
for the Sega Master System. Graphics, maps, text, and music are read from your
own cartridge dump. It is not affiliated with or endorsed by SEGA or Tec Toy,
and no game data is included.

This is a single-file AppImage for 64-bit x86 Linux. It carries everything it
needs except the C library, so it runs on current distributions (Fedora,
Bazzite, SteamOS, Ubuntu 24.04, Arch and others) under Wayland or X11, with
PipeWire, PulseAudio or ALSA sound.

WHAT YOU NEED

An uncompressed .sms dump of your own cartridge (unzipped):

  US Rev-A          SHA-1 07fcf297be4f4c9d92cd3f119a7ac48467e06838
  Brazil (Tec Toy)  SHA-1 fd8dad6acb6fa75dc8e9bbaea2a7e9fd486fc2dd

Optional: your own Japanese cartridge dump
(SHA-1 c9a40ddd217c58dddcd6b5c0fe66c3a50d3e68e4), added through ADD ROM,
provides the original Japanese text on US Rev-A and FM music and sound
effects on either playable version. Select Japanese text under
Language > Cartridge > Japanese (ROM).

HOW TO START

1. Make the AppImage executable, from your file manager (Properties >
   Permissions > "Allow executing file as program") or a terminal:
     chmod +x PSModern-*-linux-x86_64.AppImage
2. Double-click it, or run it from a terminal.
3. On first launch, use Choose ROM file to select your .sms file (PSModern
   remembers it automatically). The file dialog is your desktop's own, shown
   through kdialog on KDE or zenity elsewhere; most desktops have one of them.
   Without either, start the game with the ROM path instead (this skips
   the start screen and is not remembered):
     ./PSModern-*-linux-x86_64.AppImage "/path/to/Phantasy Star.sms"
4. Choose PLAY on the start screen. ADD ROM, Language and Controls are
   there too; in-game Options (Escape / Y) open while walking freely.

If double-clicking does nothing, your system may lack FUSE support
(fusermount or fusermount3, usually in the fuse3 package). Either install it
or run:
  ./PSModern-*-linux-x86_64.AppImage --appimage-extract-and-run

The SMS Power! "Download and install" option uses your system's libcurl,
which every desktop distribution installs.

DEFAULT CONTROLS

Keyboard and the first connected controller work together. Every key and button
can be changed on the in-game Controls screen.

  Action               Keyboard        Controller
  Move                 Arrow keys      D-pad or left stick
  Button 1 / Button 2  Z / X           A / B (positional)
  Pause / Reset        Return / Backspace Start / Back
  Power cycle          F5              -
  Fast-forward         Tab             RB (right shoulder)
  Options menu         Escape          Y
  Dungeon map          M               X
  Fullscreen           Alt+Return      -

SAVES

Saves, settings and remembered ROMs live in
  ~/.config/PSModern/            ($XDG_CONFIG_HOME/PSModern if you set it)
The files inside shared/ are the same format as on Windows
(%APPDATA%\PSModern\shared), macOS and Android, so you can copy them between
devices while PSModern is closed.

Started from a desktop launcher, diagnostics go to
  ~/.local/state/PSModern/PSModern.log
Started from a terminal, they appear there instead.

COMMAND LINE

The AppImage takes the same flags as the Windows program, e.g.:
  ./PSModern-*-linux-x86_64.AppImage "game.sms" --encounter-rate 25 --experience-rate 400

Battle meseta follows EXP (100/150/200/300/400%) unless you set
--meseta-rate to 100, 200, 400 or 800. Enhanced displays the last save
time for each slot. Copy the .sav.times file with the save to keep it.

LICENSE

GPL-3.0-or-later (LICENSE.txt). Third-party notices: THIRD-PARTY.txt.
