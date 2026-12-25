import json
import random
import shlex
import sqlite3
import subprocess
import sys
from pathlib import Path

import yaml

RUN = "vkdaedalus-run"
WORDS = [
    "mangohud",
    "--dlsym",
    "env",
    "A=1",
    "gamescope",
    "-W",
    "2560",
    "--",
    "it's",
    'say "hi"',
    "ü",
    "日本",
    "🎮",
    "#1",
    "- x",
    ": y",
    "yes",
    "123",
    "~",
    "null",
    "{a}",
    "[b]",
    "&c",
    "*d",
    "!e",
    "%f",
    "@g",
    "`h",
    "|",
    ">",
    "\\",
    "\t",
    "é" * 30,
    "x" * 90,
    "$HOME",
    "",
]


def text(longest=8):
    return " ".join(random.choice(WORDS) for _ in range(random.randint(0, longest)))


def value(depth=0):
    kind = random.choice(
        ["text", "text", "long", "lines", "plain", "map", "list"]
        if depth < 3
        else ["text", "plain"]
    )
    if kind == "text":
        return text()
    if kind == "long":
        return text(20)
    if kind == "lines":
        return "line one\nline two " + text(3)
    if kind == "plain":
        return random.choice([True, False, None, 0, -7, 3.5])
    if kind == "map":
        return {text(2) or "key": value(depth + 1) for _ in range(random.randint(0, 4))}
    return [value(depth + 1) for _ in range(random.randint(0, 4))]


def game_settings():
    settings = {"game": {"exe": text(3), "args": text()}}
    for section in ("linux", "wine", "zz"):
        if random.random() < 0.4:
            settings[section] = {
                text(1) or "key": value() for _ in range(random.randint(0, 5))
            }
    if random.random() < 0.7:
        system = {
            random.choice(["env", "gamemode", "a", "z", "include_processes"]): value()
            for _ in range(random.randint(0, 5))
        }
        if random.random() < 0.6:
            system["prefix_command"] = random.choice(
                [text(4), text(30), None, "one\ntwo"]
            )
        settings["system"] = random.choice([system, system, system, None, {}])
    return settings


def prefix_of(settings):
    return (settings.get("system") or {}).get("prefix_command") or ""


def without_prefix(settings):
    rest = json.loads(json.dumps(settings))
    if rest.get("system"):
        rest["system"].pop("prefix_command", None)
    if not rest.get("system"):
        rest.pop("system", None)
    return rest


def can_be_split(command):
    try:
        shlex.split(command)
    except ValueError:
        return False
    return True


def compare(tool, home, count):
    lutris = home / ".local/share/lutris"
    (lutris / "games").mkdir(parents=True)
    run = home / "bin" / RUN
    run.parent.mkdir()
    run.write_text("#!/bin/sh\n")
    run.chmod(0o755)

    games = {}
    database = sqlite3.connect(lutris / "pga.db")
    database.execute(
        "CREATE TABLE games (id INTEGER PRIMARY KEY, name TEXT, runner TEXT, installed INTEGER, configpath TEXT)"
    )
    for number in range(1, count + 1):
        games[number] = game_settings()
        (lutris / f"games/{number}.yml").write_text(
            yaml.safe_dump(games[number], default_flow_style=False), encoding="utf-8"
        )
        database.execute(
            "INSERT INTO games VALUES (?, ?, 'linux', 1, ?)",
            (number, f"game {number}", str(number)),
        )
    database.commit()
    database.close()

    def switch(state, number):
        environment = {"HOME": str(home), "PATH": str(run.parent)}
        return subprocess.run(
            [tool, state, f"lutris:{number}"],
            env=environment,
            capture_output=True,
            text=True,
            check=False,
        )

    faults = []
    refused = 0
    for number, before in games.items():
        file = lutris / f"games/{number}.yml"
        written = file.read_bytes()
        prefix = prefix_of(before).strip(" \t\n")
        on = switch("on", number)
        if on.returncode:
            refused += 1
            if can_be_split(prefix):
                faults.append(f"{number}: refused: {on.stderr.strip()}")
            if file.read_bytes() != written:
                faults.append(f"{number}: refused and written")
            continue
        after = yaml.safe_load(file.read_text(encoding="utf-8"))
        wanted = f"{prefix} {RUN}" if prefix else RUN
        if (
            not can_be_split(prefix)
            or prefix_of(after) != wanted
            or without_prefix(after) != without_prefix(before)
        ):
            faults.append(
                f"{number}: on, PyYAML reads the prefix {prefix_of(after)!r}, wanted {wanted!r}"
            )
        off = switch("off", number)
        after = yaml.safe_load(file.read_text(encoding="utf-8")) or {}
        if (
            off.returncode
            or prefix_of(after) != prefix
            or without_prefix(after) != without_prefix(before)
        ):
            faults.append(
                f"{number}: off, PyYAML reads the prefix {prefix_of(after)!r}, wanted {prefix!r} {off.stderr.strip()}"
            )
    return faults, refused


if __name__ == "__main__":
    random.seed(20261225)
    asked = int(sys.argv[3])
    found, left_alone = compare(sys.argv[1], Path(sys.argv[2]), asked)
    print("\n".join(found))
    print(
        f"{asked} files of Lutris's writer switched on and off, {left_alone} left alone for a prefix no shell can split, {len(found)} faults"
    )
    sys.exit(1 if found or left_alone == 0 else 0)
