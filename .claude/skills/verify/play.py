#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Plays the real psmodern program with scripted keys and records evidence.

The game runs on an invisible X display with a private player folder and copies
of saves, so it never touches the player's screen, keyboard, saves or settings.
The Windows program runs under Wine; on Windows this script moves itself into
WSL. Every step leaves a numbered picture and the loudest sound since the one
before; the run ends with a contact sheet, a sound recording and a report. It
fails on a crash, a hang or a step that could not be done. It does not judge
the pictures: look at them.

  play.py --start extra/dungeon-f21 -c "load; key Up; key m"
  play.py --profile FOLDER -c "load; watch m 12"     (a PSModern folder to copy)
  play.py --title -c "key Down; key x"               (a cartridge with no save)
  play.py --launcher -c "key Down"                   (the start screen)
  play.py --compare RUN_BEFORE RUN_AFTER

Steps, one per line or separated by ';' ('#' starts a comment):
  key NAME [TIMES]    X key name: Up Down Left Right z x m Tab Return Escape F5
  hold NAME SECONDS   keep a key down (walking)
  watch NAME PICTURES press a key and take pictures 50 ms apart, for transitions
  load [SLOT]         from the title, choose Continue and the save slot (1 to 5)
  wait SECONDS        let animations, text or music run
  fullscreen          Alt+Enter: 1376x768, needed to see the wide modes and the side map
  expect TEXT         fail unless the window title contains this text
"""
import argparse
import array
import os
import pathlib
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import wave

REPO = pathlib.Path(__file__).resolve().parents[3]
TITLE = "PSModern"
SCREEN = (1376, 768)
SUSPECT = re.compile(r"cannot |failed|warning|error|invalid|unable|refus|stopped|exception|mismatch|not found", re.I)
# SDL announces its recording device, which also drains in bursts under Wine; the rest is the Linux graphics driver.
NOISE = re.compile(r"SDL disk i/o audio|Writing to file \[|^audio_event=underrun|^TU: |^MESA")


class Failed(Exception):
    pass


class Closed(Exception):
    """The game ended normally, as after quitting from its own menu."""


def tool(*command, check=True, **options):
    done = subprocess.run([str(part) for part in command], text=True, capture_output=True, **options)
    if check and done.returncode:
        raise Failed(f"{command[0]} failed: {(done.stderr or done.stdout).strip()}")
    return done.stdout.strip()


def local(path):
    """A Windows path as WSL sees it; any other path unchanged."""
    drive = re.match(r"([A-Za-z]):[\\/]", str(path))
    return f"/mnt/{drive[1].lower()}/{str(path)[3:]}".replace("\\", "/") if drive else str(path)


def cached(build, name):
    cache = build / "CMakeCache.txt"
    found = re.search(rf"^{name}:[A-Z]+=(.+)$", cache.read_text(errors="replace"), re.M) if cache.is_file() else None
    return local(found.group(1).strip()) if found else None


def parse(text):
    lines = (line.split("#", 1)[0] for line in text.splitlines())
    return [step.strip() for line in lines for step in line.split(";") if step.strip()]


def difference(left, right):
    """Share of pixels that differ, in percent."""
    a, b = (Image.open(path).convert("RGB") for path in (left, right))
    if a.size != b.size:
        return 100.0
    red, green, blue = ImageChops.difference(a, b).split()
    histogram = ImageChops.lighter(ImageChops.lighter(red, green), blue).histogram()
    return 100 * (1 - histogram[0] / (a.size[0] * a.size[1]))


def saved_slots(path):
    """What each used save slot says, for a reader. Layout: docs/development.md, "Playthrough chain"."""
    image = path.read_bytes() if path.is_file() else b""
    result = {}
    if len(image) != 8192:
        return result
    for slot in range(1, 6):
        if not image[0x200 + slot]:
            continue
        data = image[slot * 0x400:(slot + 1) * 0x400]
        party = []
        for index, who in enumerate(("Alis", "Myau", "Odin", "Noah")):
            r = data[0x100 + 16 * index:0x110 + 16 * index]
            if r[0] & 1:
                party.append(f"{who} L{r[5]} HP {r[1]}/{r[6]} MP {r[2]}/{r[7]} EXP {r[3] | r[4] << 8}")
        result[slot] = {"dungeon": f"floor {data[0x0D]} cell {data[0x0C]:02X} facing {'NESW'[data[0x0A] & 3]} (only meaningful in a dungeon)",
                        "meseta": str(data[0x1E0] | data[0x1E1] << 8), "party": "; ".join(party) or "nobody active",
                        "all bytes": data.hex()}
    return result


class Game:
    def __init__(self, options, run):
        self.options, self.run = options, run
        self.rows, self.problems, self.notes = [], [], []
        self.count = self.logged = 0
        self.last = self.window = self.game = self.display = None

    def start(self):
        o, run = self.options, self.run
        player = run / "appdata" / "PSModern"
        if o.profile:
            shutil.copytree(o.profile, player, ignore=shutil.ignore_patterns("*.lock"))
        else:
            player.mkdir(parents=True)
        self.save = player / "shared" / "phantasy-star.sav"
        if o.start:
            self.save.parent.mkdir(exist_ok=True)
            shutil.copyfile(o.start, self.save)
        self.slots = saved_slots(self.save)

        self.env = {k: v for k, v in os.environ.items() if not k.startswith(("SDL_", "PSMODERN_")) and k != "WAYLAND_DISPLAY"}
        self.env.update(SDL_AUDIODRIVER="disk", SDL_RENDER_DRIVER="software")
        self.open_display()
        arguments = [] if o.launcher else [o.rom, *o.flags]
        if o.exe.suffix == ".exe":
            self.env.update(WINEDEBUG="-all", WINEDLLOVERRIDES="mscoree,mshtml=", WINEPREFIX=str(o.prefix))
            windows = lambda path: "Z:" + str(path).replace("/", "\\")
            if o.libraries:
                self.env["WINEPATH"] = windows(o.libraries)
            # Wine replaces APPDATA at startup, so a batch file sets it again.
            quoted = " ".join(f'"{windows(a) if a.startswith("/") else a}"' for a in (str(o.exe), *arguments))
            (run / "start.bat").write_text(
                f'@set "APPDATA={windows(run / "appdata")}"\n@set "SDL_DISKAUDIOFILE={windows(run / "sound.raw")}"\n'
                f"@chcp 65001 >nul\n@{quoted}\n@exit /b %ERRORLEVEL%\n", encoding="utf-8", newline="\r\n")
            command = ["wine", "cmd", "/d", "/c", "start.bat"]
        else:
            self.env.update(APPDATA=str(run / "appdata"), SDL_VIDEODRIVER="x11", SDL_DISKAUDIOFILE=str(run / "sound.raw"))
            command = [str(o.exe), *arguments]
        with open(run / "console.log", "wb") as log:
            self.game = subprocess.Popen(command, cwd=run, env=self.env, stdout=log, stderr=log, start_new_session=True)
        self.focus(o.startup)
        time.sleep(1)
        self.shot("start")

    def open_display(self):
        # WSL mounts the X socket folder read-only, which defeats Xvfb's own -displayfd search.
        for number in range(100 + os.getpid() % 400, 600):
            self.display = subprocess.Popen(
                ["Xvfb", f":{number}", "-screen", "0", f"{SCREEN[0]}x{SCREEN[1]}x24", "-nolisten", "tcp"],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            self.env["DISPLAY"] = f":{number}"
            limit = time.monotonic() + 10
            while self.display.poll() is None and time.monotonic() < limit:
                time.sleep(0.2)
                if self.x("getdisplaygeometry", check=False) and self.display.poll() is None:
                    return
            self.display.kill()
            self.display.wait()
        raise Failed("Xvfb did not start")

    def x(self, *command, check=True):
        return tool("xdotool", *command, check=check, env=self.env, timeout=30)

    def focus(self, patience=10):
        limit = time.monotonic() + patience
        while time.monotonic() < limit:
            code = self.game.poll()
            if code == 0:
                raise Closed
            if code is not None:
                raise Failed(f"the game crashed or stopped with exit code {code}")
            found = self.x("search", "--onlyvisible", "--name", TITLE, check=False).split()
            if found:
                titles = [self.x("getwindowname", window, check=False) for window in found]
                if TITLE in titles:  # Bare name: a message box. The game and the start screen add to it.
                    self.window = found[titles.index(TITLE)]
                    raise Failed("the game shows a message box: read it in the last picture and console.log")
                if found[-1] != self.window:
                    self.window = found[-1]
                    self.x("windowmove", self.window, 0, 0)
                    self.x("windowfocus", "--sync", self.window)
                return
            time.sleep(0.1)
        raise Failed("no game window appeared")

    def title(self):
        return self.x("getwindowname", self.window, check=False)

    def tap(self, name):
        # Longer than a few game frames, so that the console's own polling sees it.
        self.x("keydown", name)
        time.sleep(0.09)
        self.x("keyup", name)

    def grab(self):
        shape = dict(re.findall(r"^(X|Y|WIDTH|HEIGHT)=(-?\d+)", self.x("getwindowgeometry", "--shell", self.window), re.M))
        x, y, w, h = (int(shape[key]) for key in ("X", "Y", "WIDTH", "HEIGHT"))
        return ImageGrab.grab(xdisplay=self.env["DISPLAY"]).convert("RGB").crop((x, y, x + w, y + h))

    def sound(self):
        raw = self.run / "sound.raw"
        return raw.stat().st_size if raw.is_file() else None

    def inspect(self, place):
        text = (self.run / "console.log").read_text(encoding="utf-8", errors="replace")
        fresh, self.logged = text[self.logged:], len(text)
        for line in fresh.splitlines():
            if SUSPECT.search(line) and not NOISE.search(line):
                self.notes.append(f"{place}: {line}")

    def shot(self, label, picture=None):
        name = f"{self.count:03d}-{re.sub(r'[^A-Za-z0-9]+', '-', label).strip('-')[:40]}.png"
        path = self.run / name
        (picture or self.grab()).save(path)
        changed = difference(self.last, path) if self.last else None
        details, slots = [], saved_slots(self.save)
        for slot, fields in slots.items():
            before = self.slots.get(slot, {})
            if fields != before:
                details.append(f"save slot {slot} written:")
                details += [f"  {key}: {before.get(key, '-')} -> {value}" for key, value in fields.items()
                            if key != "all bytes" and before.get(key) != value]
                old, new = (bytes.fromhex(f.get("all bytes", "")) for f in (before, fields))
                changed_bytes = sum(a != b for a, b in zip(old, new)) if old else len(new)
                details.append(f"  {changed_bytes} bytes differ in all, the place on the map included")
        self.slots = slots
        self.inspect(name)
        self.rows.append((name, changed, self.sound(), self.title(), details))
        self.last, self.count = path, self.count + 1

    def load(self, slot):
        """Title, Continue, slot; ends when the coloured picture of the place is on screen."""
        time.sleep(3)  # The title fades in before it reads the pad.
        self.tap("Down")
        time.sleep(0.4)
        self.shot("load: title")
        self.tap("x")
        time.sleep(1.5)
        for _ in range(slot - 1):
            self.tap("Down")
            time.sleep(0.4)
        self.shot(f"load: slot {slot}")
        self.tap("x")
        limit = time.monotonic() + 15
        while time.monotonic() < limit:
            time.sleep(1.5)
            self.focus()
            picture = self.grab()
            # Continue's own screens are black and white; some dungeons have only four colours.
            colours = picture.resize((256, 192), Image.NEAREST).getcolors(49152)
            if sum(count for count, colour in colours if max(colour) - min(colour) > 40) > 49152 // 4:
                time.sleep(1.5)
                return self.shot("load: arrived")
            self.tap("x")
        raise Failed("the saved place did not appear")

    def step(self, line):
        self.focus()
        verb, *words = line.split()
        if verb == "key" and len(words) in (1, 2):
            for _ in range(int(words[1]) if len(words) == 2 else 1):
                self.focus()
                self.tap(words[0])
                time.sleep(self.options.settle)
                self.shot(f"key {words[0]}")
            return
        if verb == "watch" and len(words) == 2:
            self.x("keydown", words[0])
            pictures, began = [], time.monotonic()
            for index in range(int(words[1])):
                time.sleep(max(0, began + 0.05 * (index + 1) - time.monotonic()))
                if index == 1:
                    self.x("keyup", words[0])
                pictures.append((time.monotonic() - began, self.grab()))
            self.x("keyup", words[0])
            for moment, picture in pictures:
                self.shot(f"{words[0]} +{round(1000 * moment)}ms", picture)
            return
        if verb == "load" and len(words) <= 1:
            return self.load(int(words[0]) if words else 1)
        if verb == "expect" and words:
            wanted, title = line.split(None, 1)[1], self.title()
            if wanted.lower() not in title.lower():
                raise Failed(f"the window title does not contain it: {title}")
            return
        if verb == "hold" and len(words) == 2:
            self.x("keydown", words[0])
            time.sleep(float(words[1]))
            self.x("keyup", words[0])
        elif verb == "wait" and len(words) == 1:
            time.sleep(float(words[0]))
        elif verb == "fullscreen" and not words:
            self.x("key", "alt+Return")
        else:
            raise Failed(f"unknown step: {line}")
        time.sleep(self.options.settle)
        self.focus()
        self.shot(line)

    def stop(self):
        self.x("key", "alt+F4")
        try:
            code = self.game.wait(15)
        except subprocess.TimeoutExpired:
            self.problems.append("the game ignored the window close for 15 s (hang)")
            return
        if code:
            self.problems.append(f"the game closed with exit code {code}")
        self.inspect("on close")

    def close(self):
        # Losing its display ends a Windows program that Wine detached from the group.
        if self.game and self.game.poll() is None:
            os.killpg(self.game.pid, signal.SIGKILL)
            self.game.wait()
        if self.display:
            self.display.kill()
            self.display.wait()


def peaks(data, marks):
    """Loudest sample between each mark and the one before, in percent."""
    result, previous = [], 0
    for mark in marks:
        mark = previous if mark is None else min(mark - mark % 2, len(data))
        samples = array.array("h", data[previous:mark])
        result.append(round(100 * max(max(samples), -min(samples)) / 32768) if samples else 0)
        previous = mark
    return result


def sheet(run, names, output):
    width, height, columns = 384, 288, 4
    page = Image.new("RGB", (columns * (width + 8), -(-len(names) // columns) * (height + 24)), "#222")
    draw = ImageDraw.Draw(page)
    for index, name in enumerate(names):
        x, y = index % columns * (width + 8) + 4, index // columns * (height + 24) + 4
        picture = Image.open(run / name)
        picture.thumbnail((width, height))
        page.paste(picture, (x, y))
        draw.text((x, y + height + 2), name[:-4], fill="white")
    page.save(output)


def outside(folder):
    parent = pathlib.Path(folder or REPO.parent / "verify-evidence").resolve()
    if parent == REPO or REPO in parent.parents:
        raise Failed("pictures hold original game art: choose --out outside the checkout")
    parent.mkdir(parents=True, exist_ok=True)
    return parent


def own_prefix():
    """A Wine folder no other run is using: games sharing one share its desktop and hide each other."""
    parent = pathlib.Path.home() / ".cache" / "psmodern-verify"
    parent.mkdir(parents=True, exist_ok=True)
    for number in range(16):
        hold = open(parent / f"wine-{number}.lock", "w")
        try:
            fcntl.flock(hold, fcntl.LOCK_EX | fcntl.LOCK_NB)
            return parent / f"wine-{number}", hold
        except BlockingIOError:
            hold.close()
    raise Failed("16 runs are already going")


def play(options, steps):
    parent = outside(options.out)
    run = pathlib.Path(tempfile.mkdtemp(prefix=f"{time.strftime('%m%d-%H%M%S')}-"))
    game = Game(options, run)
    done = 0
    try:
        game.start()
        for line in steps:
            done += 1
            game.step(line)
        game.stop()
    except Closed:
        game.inspect("on close")
        if done < len(steps):
            game.problems.append(f"the game closed at step {done} of {len(steps)}: {steps[max(done, 1) - 1]}")
    except (Failed, ValueError, subprocess.TimeoutExpired) as error:
        game.problems.append(f"{steps[done - 1] if done else 'start'}: {error}")
        try:
            game.shot("failure")
        except (Failed, Closed, OSError, KeyError, AttributeError, TypeError, subprocess.TimeoutExpired):
            pass
    finally:
        game.close()
    raw, loudness = run / "sound.raw", [None] * len(game.rows)
    if raw.is_file():
        loudness = peaks(raw.read_bytes(), [row[2] for row in game.rows])
        with wave.open(str(run / "sound.wav"), "wb") as sound:
            sound.setparams((1, 2, 48000, 0, "NONE", ""))
            sound.writeframes(raw.read_bytes())
        raw.unlink()
    report, titled = [f"{options.exe}", f"steps: {'; '.join(steps)}", ""], None
    for (name, changed, _, title, details), loud in zip(game.rows, loudness):
        moved = "first picture" if changed is None else f"{changed:.1f}% of the picture changed" if changed else "NO VISIBLE CHANGE"
        heard = "no sound device" if loud is None else f"sound peak {loud}%" if loud else "silent"
        report.append(f"{name}  {moved}, {heard}" + (f"  [{title}]" if title != titled else ""))
        report += [f"    {line}" for line in details]
        titled = title
    for heading, lines in (("LOG LINES TO EXPLAIN:", game.notes), ("FAILED:", game.problems)):
        if lines:
            report += ["", heading] + [f"  {line}" for line in lines]
    if not game.problems:
        report += ["", f"All {len(steps)} steps ran without a crash or hang. Now look at the pictures."]
    if game.rows:
        sheet(run, [row[0] for row in game.rows], run / "sheet.png")
    (run / "report.txt").write_text("\n".join(report) + "\n", encoding="utf-8")
    kept = shutil.copytree(run, parent / run.name, copy_function=shutil.copyfile)
    shutil.rmtree(run)
    print("\n".join(report))
    print(f"\nEvidence: {kept}")
    return 1 if game.problems else 0


def compare(left, right, out):
    """Pairs the pictures of two runs by step number, for example two builds."""
    sides = [{p.name[:3]: p for p in pathlib.Path(side).glob("[0-9][0-9][0-9]-*.png")} for side in (left, right)]
    if not all(sides):
        raise Failed("--compare needs the evidence folders of two runs")
    output = pathlib.Path(tempfile.mkdtemp(prefix="psmodern-versus-", dir=outside(out)))
    joined = []
    for number in sorted(sides[0].keys() | sides[1].keys()):
        pair = [side.get(number) for side in sides]
        if None in pair:
            print(f"{(pair[0] or pair[1]).name}: only in the {'first' if pair[0] else 'second'} run")
            continue
        share = difference(*pair)
        print(f"{pair[1].name}: " + (f"{share:.1f}% differs" if share else "identical"))
        if share:
            a, b = (Image.open(path) for path in pair)
            both = Image.new("RGB", (a.width + b.width + 8, max(a.height, b.height)), "red")
            both.paste(a, (0, 0))
            both.paste(b, (a.width + 8, 0))
            both.save(output / pair[1].name)
            joined.append(pair[1].name)
    if joined:
        sheet(output, joined, output / "sheet.png")
    print(f"\nSide by side, first run on the left: {output}")
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("route", nargs="?", help="file with the steps")
    p.add_argument("-c", "--commands", help="the steps themselves")
    p.add_argument("--start", help="save to copy: a .sav file, or a playthrough name such as link-05 or extra/town-04")
    p.add_argument("--profile", type=pathlib.Path,
                   help="PSModern folder to copy (saves, options, translations), for example another run's appdata/PSModern")
    p.add_argument("--title", action="store_true", help="start with no save")
    p.add_argument("--launcher", action="store_true", help="start at the start screen, without naming a cartridge")
    p.add_argument("--compare", nargs=2, metavar="RUN")
    p.add_argument("--region", choices=("us", "br", "jp"), default="us")
    p.add_argument("--build", type=pathlib.Path, default=REPO / "build-rel", help="build folder, or an extracted package")
    p.add_argument("--flags", default="", help='command-line options of the game: --flags="--encounter-rate 0"')
    p.add_argument("--out", help="parent folder for the evidence; default: verify-evidence beside the checkout")
    p.add_argument("--settle", type=float, default=0.6, help="seconds between an input and its picture")
    p.add_argument("--startup", type=float, default=60, help="seconds to wait for the window")
    o = p.parse_args()
    if o.compare:
        return compare(*o.compare, o.out)
    if not (o.start or o.profile or o.title or o.launcher):
        p.error("choose --start, --profile, --title or --launcher")
    if bool(o.route) == bool(o.commands):
        p.error("give the steps as a file or with -c")
    o.build, o.flags = o.build.resolve(), o.flags.split()
    o.exe = next((o.build / name for name in ("psmodern.exe", "psmodern") if (o.build / name).is_file()), None)
    if not o.exe:
        p.error(f"build first: no psmodern in {o.build}")
    missing = [name for name in ("Xvfb", "xdotool", *(["wine"] if o.exe.suffix else [])) if not shutil.which(name)]
    if missing:
        p.error(f"missing {', '.join(missing)}: install xvfb, xdotool, wine and python3-pil")
    o.prefix, hold = own_prefix() if o.exe.suffix else (None, None)
    settings = o.build if (o.build / "CMakeCache.txt").is_file() else REPO / "build-rel"
    # A package carries its own DLLs; a build folder needs the compiler's.
    compiler = cached(o.build, "CMAKE_CXX_COMPILER")
    o.libraries = pathlib.Path(compiler).parent if compiler and o.exe.suffix else None
    o.rom = cached(settings, f"PSMODERN_ROM_{o.region.upper()}")
    if not o.launcher and not (o.rom and pathlib.Path(o.rom).is_file()):
        p.error(f"no {o.region} ROM: {settings} was configured without PSMODERN_ROM_{o.region.upper()}")
    if o.start and not pathlib.Path(o.start).is_file():
        image = pathlib.Path(cached(settings, "PSMODERN_REFERENCE_DIR") or "none") / o.region / "playthrough" / o.start / "cart-ram.bin"
        if not image.is_file():
            p.error(f"no such save: {o.start}")
        o.start = image
    if o.profile and not o.profile.is_dir():
        p.error(f"no such folder: {o.profile}")
    return play(o, parse(o.commands or pathlib.Path(o.route).read_text(encoding="utf-8")))


if __name__ == "__main__":
    if sys.platform == "win32":
        sys.exit(subprocess.run(["wsl", "-e", "python3", "-B", local(pathlib.Path(__file__).resolve()),
                                 *map(local, sys.argv[1:])]).returncode)
    import fcntl  # Not on Windows.
    try:
        from PIL import Image, ImageChops, ImageDraw, ImageGrab
    except ImportError:
        sys.exit("play.py: Pillow is missing: install python3-pil")
    try:
        sys.exit(main())
    except Failed as error:
        sys.exit(f"play.py: {error}")
