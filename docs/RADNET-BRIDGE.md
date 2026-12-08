<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Rev. J. Money -->
# RadNet bridge (axis_bridge)

`axis_bridge` moves posts between AXIS message areas and [NecroTechs RadNet](https://github.com/longwoodgeek/necrotechs-radnet), an offline-first Python BBS. Both sides read and write the same file, a **radnet-bridge v1 bundle** (JSON Lines). RadNet's side is `python -m radnet bridge export|import`, in RadNet's main branch since 2026-12-08; its format page there is `docs/axis-bridge-bundle-v1.md`.

## Status: merged into RadNet

**RadNet's half is in RadNet.** RadNet's author, Gerry Martin (LongwoodGeek), merged it into RadNet's main branch on 2026-12-08 through [longwoodgeek/necrotechs-radnet PR 10](https://github.com/longwoodgeek/necrotechs-radnet/pull/10), which brings together the original pull requests 8 and 9. The bundle format is unchanged (radnet-bridge v1). RadNet keeps its listener read only for remote callers: posting over `radnet serve` stays off until RadNet has signed-in remote sessions. RadNet's own notes list a physical modem retest and an independent security review as still open on their side.

| Piece | Where | State |
|---|---|---|
| `axis_bridge` (AXIS side, this page) | this repository | Built, not in a release |
| `radnet bridge export/import` (RadNet side) | RadNet main (PR 10) | Merged 2026-12-08 |
| `radnet serve` (telnet and LFD3K-SM callers into RadNet) | RadNet main (PR 10) | Merged 2026-12-08, read only for remote callers |

**What has been tested**
- A round trip between `axis_bridge` and RadNet main at `eea364c`, both ways, on 2026-12-08: CP437 text came through, a RadNet reply came back into the `radnet` area, and a second import added nothing.
- Before that, a round trip between `axis_bridge` and the PR 8 branch, both ways, on a message-base folder: text conversion, no repeats on a second import, no echo back. It passed on 2026-11-29 against PR 8 at `25f6156` on RadNet v0.8. Not yet tried with a live board's card.
- The whole AXIS host test suite passed in GitHub's Build for this code at `ff6d92f` (1262 tests on Linux, including the bridge tests in `tests/test_bridgebundle.cpp`).
- An LFD3K-SM radio caller reaching **RadNet itself** through the listener now in RadNet main. That path does not involve AXIS: the modem forwards the call straight to RadNet. Results and logs are in RadNet's `docs/validation/2026-11-29-lfd3k-lora-v0.8/`.

There is no live link between an AXIS board and a RadNet station, and AXIS callers cannot call RadNet from inside AXIS.

## What it is

It is a PC tool, built with the PC build like `axis_netpeer`. It is not in the board image. Nothing is sent over a network: carry the file however you like.

## Use

```
axis_bridge export --msgs <dir> --station <board id> [--config <axis.ini>] <out.jsonl> <area>[=<title>]...
axis_bridge import --msgs <dir> [--area <area>] <in.jsonl>
```

- `<dir>` is a message-base folder: a copy of the card's `/msgs`, or AXIS Native's `<data>/sd/msgs`.
- **Export** writes the named areas to a new file and never overwrites one.
  - `--station` is this board's id (the 16 hex characters `@NET` shows), or any short name using letters, digits, `.`, `_` and `-`.
  - Area titles come from `area=Title` on the command line, or from the `msgareaN=id|name` lines of `--config`.
- **Import** posts the bundle's posts into one area, `radnet` unless `--area` says otherwise. Add that area to the board's message areas (`msgareaN=radnet|RadNet`) so callers see it.
  - Run import while the BBS is stopped, or into a card copy you put back. The BBS keeps its own place in each area file.

Example, both ways (the `radnet` commands are in RadNet main):

```
axis_bridge export --msgs card/msgs --station 0a1b2c3d4e5f6789 --config card/axis.ini to-radnet.jsonl general cnc sn_support
python -m radnet --db radnet.sqlite3 bridge import to-radnet.jsonl

python -m radnet --db radnet.sqlite3 bridge export from-radnet.jsonl
axis_bridge import --msgs card/msgs from-radnet.jsonl
```

## What it does with posts

**Export** (AXIS to RadNet):
- Every area becomes a RadNet board and every post a RadNet post.
- Each post gets an **origin**:
  - A Sysop Net or User Net post is `axis:<poster board>:<post id>`, in board `axis:net:<area>`. That post exported from any AXIS board is the same post to RadNet, and every board's `sn_support` is one RadNet board.
  - A local post is `axis:<station>:<area>.<num>`, in board `axis:<station>:<area>`.
- Text goes from CP437 to UTF-8. Pipe colours `|00` to `|23` and ANSI codes are removed. Text over RadNet's limits (author 32, title 100, body 4000 characters) is cut and marked `[truncated]`.
- AXIS has no reply threading, so `parent` is always null. A reply keeps its `Re:` subject.

**Import** (RadNet to AXIS):
- Every post goes into the one area. Its subject is `[<RadNet board title>] <title>`, cut to 72 characters.
- From is the RadNet author, To is `All`, the date is the time of the import.
- Text goes from UTF-8 to CP437. A character CP437 lacks becomes `?`; dashes and curly quotes become their plain forms.
- The body ends with `[via radnet, unverified]`.
- Posts whose origin starts `axis:` are skipped: they are AXIS posts already.
- Each imported post is written to `<area>.bridge` beside `<area>.msg` (`<num> <origin>` per line). That file is how a second import skips posts it already took, and how export knows not to send them back to RadNet.

## Limits

- **Nothing is signed or checked.** A bundle can claim any author. That is why imported posts say "unverified". Imported posts are local posts: they never go out on Sysop Net or User Net.
- **No deletions travel** either way. A post removed on one side stays on the other.
- **No live link:** run it by hand, or from a job you control.
- Bundle caps match RadNet's: 8 MB, 16 KB per line, 5000 records. A record that breaks the format is reported by line number and skipped; a bad header refuses the whole file.

## Files

- `tools/bridge/bridgebundle.h`, `.cpp`: the format, text conversion, export and import (unit tested in `tests/test_bridgebundle.cpp`).
- `tools/bridge/main.cpp`: the command line.
