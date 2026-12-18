# Rules for AI helpers

Read this before you change anything. `README.md` lists what exists and which file it lives in.

## The game

Paragon World is a single-player superhero action RPG in Unreal Engine 5.8, written in C++ with the Gameplay
Ability System. It is a spiritual successor to City of Heroes: keep that style of play (archetypes, power sets,
endurance and recharge, target selection, street gangs, contacts and missions).

**Original work only.** Never use names, characters, places, lore, text, logos, art or sounds from City of Heroes
or any other game, film or comic. Invent them.

## How to work here

- **Pull requests only.** Work on a new branch of your own and open a pull request. Never push to
  `claude/festive-hamilton-26b7mi`, which is the main branch, never force-push, and do not merge your own work.
  The one exception is the owner's own Claude Code session on the owner's PC, which can build and test the game:
  the owner has told it to commit finished, tested work straight to the main branch and push it.
- **One small task per pull request.** Do not tidy, rename or reformat code the task does not need.
- **Say what you did not check.** The project cannot be built or run without Unreal Engine 5.8 on Windows and the
  asset packs. If you could not build it, write "not built" in the pull request. Never claim a test passed that
  you did not run.
- **Ask the owner in the pull request** when a request is unclear or is a matter of taste. The owner is new to
  Unreal: use plain words and say exactly what to click or type.

## Never put in this repository (it is public)

- Purchased or downloaded packs, or anything exported or copied from them: the folders listed in `.gitignore`
  (Paragon characters, Ariana, DownTown/PolyPixel, Infinity Blade effects, Fab and Megascans content). Do not
  change `.gitignore` to let them in.
- Passwords, keys, email addresses or other personal details, also not in comments or pull request text.
- `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`.

## Code

- Gameplay goes in C++ under `Source/ParagonWorld/`. No Blueprint gameplay and no Blueprint-heavy frameworks.
- The game must still start with every asset pack missing. Attach assets through the settings in
  `Core/PWAssetSettings.h` and `Config/DefaultGame.ini`, and handle an asset that is not there.
- Follow the code around you: tabs, braces on their own line, the `PW` prefix on our classes, short comments that
  say why. Include what each file uses, since the project is also built with `-DisableAdaptiveUnity`.
- Saved heroes must keep loading. Add fields to the save game; do not rename, reorder or reuse existing ones,
  including the order of enums that are saved.
- Our sounds, 3D shapes and crowd outfits are made by the scripts in `Tools/`. Change the script, not its output.

## Colours

- General interface (panels, titles, frames, body text) uses the PR7 family colours at the top of
  `UI/PWHUD.cpp`: onyx blacks, pearl text, accents from pink through red to orange.
- Colours that carry meaning (health, endurance, threat levels, gangs, status effects) are the owner's decision.
  Leave them as they are unless the task says otherwise.

## Building and testing (Windows, with Unreal Engine 5.8)

Close the game and the editor first. From the project folder, in PowerShell:

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ParagonWorldEditor Win64 Development "-Project=$PWD\ParagonWorld.uproject" -WaitMutex
```

The automated self-test is described in `README.md` under "Automated self-test". It plays the game by script and
writes `Saved/SelfTest/report.txt`. When you add something to the game, add checks for it in
`Source/ParagonWorld/Test/PWSelfTestSubsystem.cpp` and a line in `README.md`.
