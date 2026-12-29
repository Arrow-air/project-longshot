# LBMS_PCB Rev 44 · changes from Rev 43

> [LBMS_Rev45_Changes.md](LBMS_Rev45_Changes.md) and [LBMS_Rev46_Changes.md](LBMS_Rev46_Changes.md) replace the firmware of this revision. Four statements below were wrong for Rev 44: the last measurement before the main switch closes is up to 5 ms old, one low reading counted as unplugged, a forgotten pack could be switched off although a condition had just ended, and after a trip a generator was cut off within 5 s if it pushed more than 2 A into the pack.

28 December 2026. Bench prototype, not built yet. Read this after the [Rev 43 note](LBMS_Rev43_Changes.md). The points come from an external review of the Rev 43 firmware. The decisions are in [Design_Decisions.md](Design_Decisions.md).

**Only firmware and notes change. The board stays Rev 42.** Schematic, layout, Gerbers, BOM and CPL are the same files as before. An order placed with the Rev 42 files is valid. The script `longshot_bms.lisp` did not change either.

**Use Rev 46 for any work at P08.** With Rev 43 firmware an aircraft that was switched off could start on the dock by itself, and P08 could close while the controller was locked.

## What the review found

All four points were reproduced with the reviewer's programs and with the closed-loop test of this project.

| Situation | Rev 43 | Rev 44 |
| --- | --- | --- |
| Key OFF on the dock, then a restart of the controller with the charger still attached | the aircraft switched on again by itself | stays off until the charger was unplugged, or start by key |
| Start failed or latch lost, controller locked, output still charged | P08 could close | P08 does not close while locked |
| Pack above about 4.04 V per cell, source too low | accepted, the voltage comparison was skipped there | comparison always applies |
| Source drops in the last moment before the main switch closes | accepted, the reading was up to 34 ms old | measured in the same 2 ms step |

### Restart of the controller

After a watchdog, crash, reset or loss of supply nobody knows any more whether the output was switched off on purpose. A source that is attached at that moment is therefore ignored until it was unplugged for 0.3 s or the output was started by key. A charger that is plugged into a sleeping aircraft is a new one and starts it as before.

In flight nothing changes. The main switch is a latch in hardware and stays on, and the generator is taken back about one second after the restart.

### Lock

A failed start or a lost latch locks the controller. P08 then makes no new connection. The lock survives deep sleep and a restart, not a loss of supply (SW301).

One exception keeps the avionics alive: if the overcurrent trip opens the main switch in flight, a generator that was already connected stays connected while the output is at most 4 V below the pack. If the output breaks down, for example into a short, P08 opens within 0.1 s.

### Source voltage

A source has to be at most 3 V below the pack, 2.5 V with the main switch off, up to the full pack. The two dividers together have a tolerance of about ±1 V, so a source close to the limit may go either way. If the source cannot be judged in three attempts, the firmware gives up until it was unplugged or the output was started by key.

## Forgotten pack

New: an aircraft that was left switched on no longer drains its pack to zero. The output goes off after 30 minutes in which all of this was true without a break:

- at least one cell below 3.10 V
- pack current below 2 A
- P08 open

The display shows OFF IN 5 MIN for the last five minutes, and bit 13 is set in CAN frame 0x0B5. Before it switches off, the firmware runs the same load check as key OFF. A load of 2 A or more, or a missing current value, refuses it.

**The flight rule stands.** In flight the BMS does not open the main switch because of voltage or temperature. "Land now" is active from 3.10 V on, and a flight does not go on for half an hour below 2 A.

Some smart batteries use a timer on the load alone. The cell voltage is part of the rule here for one reason: a dead current sensor reads zero in flight too. With a timer on the load alone it would switch the aircraft off in the air after 30 minutes. The price is that a forgotten aircraft with a full pack stays on until a cell has come down to 3.10 V. The limits are `LS_REST_CELL`, `LS_REST_A` and `LS_REST_MS` in [supervisor.h](../firmware/supervisor.h).

After an emergency landing with an empty pack the avionics go off after half an hour as well, radio and beacon included. An aircraft that came down out of sight has to be found before that, or needs a beacon with its own battery.

## Limits to know

- A rejected source leaves the output precharged. With only bleed resistors it takes up to about 40 s (10 kΩ, 4.7 mF) until the next start is possible, on the dock and by key.
- If the controller restarts on the dock with the main switch off, charging over P08 does not resume by itself.
- 20 A stays the limit for P08 and 4.7 mF the limit for the output until both were measured.

## Checks

| Check | Result |
| --- | --- |
| Schematic, layout and manufacturing files against Rev 42 | identical, checksums compared |
| verify.py and verify_panel.py | pass |
| Firmware host tests | 74 pass lines, 114 script checks |
| Closed-loop test ([test_dock.c](../firmware/test_dock.c)) | now with the reviewer's cases: low sources at 58.1 to 58.8 V pack voltage, 672 changes of the source up to the last tick before SET, five ways into the lock, restart, 4,576 sources from 0 to 58.8 V |
| Reviewer's own programs against Rev 44 | no main switch pulse and no P08 in any of the reported cases, valid starts unchanged (P08 after 0.9 s). His restart program sets up the state by hand and skips the new start value, so that case is covered by test_dock.c and the emulator |
| Firmware image in QEMU | [four runs](../firmware/emulator/run.txt): normal time line, stalled task, shorted output, restart on the dock |

**The hardware watchdog timer has never been seen to fire.** The emulator does not deliver its interrupt. The run with the stalled task uses the software timer of ESP-IDF. The timer is set up and armed in the delivered image, test it on the bench.

Nothing here has run on hardware.

## Open points

Those of the [Rev 43 note](LBMS_Rev43_Changes.md#open-points), and before an aircraft with propellers stands on a dock:

1. Key OFF while charging, then reset the controller with the charger attached. The aircraft has to stay off.
2. Let a task stall on purpose (test build) and check that the chip restarts and the main switch stays on.
3. Force a failed start with a charger attached. P08 has to stay off until the lock was cleared.
4. Test the forgotten pack rule with a short `LS_REST_MS` and a supply in place of the cells.
