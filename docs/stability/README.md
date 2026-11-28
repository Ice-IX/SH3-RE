# Stage 2: the fixes of the original game

The fixes are set in the `[Stability]` section of `communitypatches.ini` (a few community-patch fixes in
`[Stiebler]` / `[HSie]`). `[Stability] Enabled=0` turns every one of them off and runs the original code.

| Page | What |
|---|---|
| [GAMEPLAY_FIXES.md](GAMEPLAY_FIXES.md) | **For players.** The bugs a player can notice, one switch each: what you see today, what changes with the fix, side effects, save and multiplayer notes, the default. |
| [STABILITY_FIXES.md](STABILITY_FIXES.md) | The crash, hang, corruption and leak fixes (no visible change in normal play), by cause: trigger, effect, fix, test; and the corrections of the reconstruction. |
| [PLAYTEST.md](PLAYTEST.md) | What to try in the game, and what to report. |
| [FIX_STATUS.md](FIX_STATUS.md) | One row per fix id: status and where it is in the code. |
| [WRITING_FIXES.md](WRITING_FIXES.md) | For developers: the rules every fix follows (the switches, what may change, what may not). |
| [SAVE_COMPAT_REVIEW.md](SAVE_COMPAT_REVIEW.md) | Which fixes touch saves, and why the save format stays the same. |
| [BUG_AUDIT.md](BUG_AUDIT.md) | The first audit of the whole source: every finding, the bugs kept on purpose. |
| [GROUNDWORK.md](GROUNDWORK.md) | Crash dumps, save logging and the early bug list. |
| [audit2/](audit2/README.md) | The second audit (the stage-2 diff) and its fixes. |
| [audit3/](audit3/verification.md) | The third audit (the whole source, and every DLL function against the original) and its fixes. |
