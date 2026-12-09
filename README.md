# Deadly Days: Roadtrip – Online Multiplayer Mod

Fan mod that adds real online co-op to **Deadly Days: Roadtrip**. The game itself only offers local couch co-op, so playing
online currently means Steam Remote Play, where the host streams the picture. With this mod every player runs the game on
their own PC.

**Status (9 Dec 2026):** Release 1.1, experimental, [download on the releases page](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/releases/latest). On 17 Nov 2026 two PCs in separate households played a run over the internet through to the final victory without a crash ([test report](docs/archive/GAME_ANALYSIS.md#live-test-auf-zwei-pcs-am-17112026-livetest-1711)); on 24 Nov 2026 a run on the supported game build `26786272` (patch 1.0.3) went through 14 maps up to the HQ map ([test report](docs/archive/GAME_ANALYSIS.md#live-test-auf-zwei-pcs-am-24112026-livetest-2411)). On 8 Dec 2026 two PCs played a run on release 1.1's code base up to the boss victory on day 8 without cheats. Release 1.1 brings per-player airdrop choices, difficulty scaled by player count, more stable rejoining and many client-side fixes; open issues are listed under [known issues](docs/INSTALL.md#known-issues-in-11).

**Contributing:** Anyone can help, no invitation needed: C++, reverse engineering, testing with two players, or docs.
Start with [For new contributors](#for-new-contributors), open tasks are [GitHub issues](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues). Docs and the task list are written in German, but issues and pull requests in English are welcome. Fork the repo and open a pull request; for bigger changes please open an issue first.

The [roadmap graph](docs/ROADMAP.md) shows what is still open.

| | |
|---|---|
| Game | Deadly Days: Roadtrip (Steam AppID `3026450`) |
| Engine | Unreal Engine 5.8, internal project name `DDSurvivors` |
| Target | Up to 4 players online, host-authoritative, each with their own game copy |
| Tech | Native C++ DLL (Dumper-7 SDK + hooks), see [architecture](docs/ARCHITECTURE.md) |

## Progress

**All phases are complete** (24 Nov 2026, release 1.0). Open work is no longer planned in phases: [issues](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues) list problems and improvements without dependencies.

The table shows the final count of tasks per phase from [docs/ERLEDIGT.md](docs/ERLEDIGT.md), excluding maintenance and optional optimizations. **Fully completed phases are highlighted green.** Graphic and table are fixed and no longer generated, since new tasks belong to no phase.

![Project progress per phase; fully completed phases are highlighted green.](docs/assets/progress.svg)

<details>
<summary>Progress as text table with links to the phases</summary>


| Phase | Goal | Done | Progress |
|---|---|---|---|
| [0](docs/ROADMAP.md#gesamtweg) | Same toolchain for everyone | 11 of 11 | ███████████ |
| [1](docs/ROADMAP.md#gesamtweg) | Facts for gate G1 | 39 of 39 | ███████████ |
| [2](docs/ROADMAP.md#gesamtweg) | Stable mod foundation | 5 of 5 | ███████████ |
| [3](docs/ROADMAP.md#gesamtweg) | Connecting via Steam | 10 of 10 | ███████████ |
| [4](docs/ROADMAP.md#gesamtweg) | Playable slice | 16 of 16 | ███████████ |
| [5](docs/ROADMAP.md#gesamtweg) | Complete run for two | 52 of 52 | ███████████ |
| [6](docs/ROADMAP.md#gesamtweg) | Release | 9 of 9 | ███████████ |
| **Total** | | **142 of 142** | ███████████ |

</details>

`src/` holds the loader, core, the Steam network layer, an in-game tested [mod overlay](src/UI/README.md) and the
[game adapter layer](src/Game/README.md) with the co-op patches. Tasks differ in size, so the numbers say little about the remaining time. Status, bottlenecks and next steps are in the [roadmap](docs/ROADMAP.md#stand).

## Install (players)

Download `DDCoop-<version>.zip` from the [releases page](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/releases/latest), extract it and double-click `Install.cmd`. How to host and join, known issues, uninstall, error messages and antivirus notes are in the [installation guide](docs/INSTALL.md).

## Where to find what

| Document | Content |
|---|---|
| [Issues](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues) | Open tasks (problems and improvements) |
| [docs/ROADMAP.md](docs/ROADMAP.md) | Graph: what is still open until the mod is finished |
| [docs/themen/](docs/themen/README.md) | Current state per topic (network, players, travel, inventory, enemies, visuals), with code and tests; dated findings in `docs/archive/` |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Technical options, decisions, module boundaries |
| [docs/OFFSETS.md](docs/OFFSETS.md) | Offsets and function addresses of the supported build |
| [docs/SETUP.md](docs/SETUP.md) | Setting up the development environment |
| [docs/TESTING.md](docs/TESTING.md) | Starting two instances, analyzing crashes, recording results |
| [research/spikes/a-connect/](research/spikes/a-connect/README.md) | Spike status, patches, failed approaches |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Collaboration: branches, PRs, repo rules |
| [CLAUDE.md](CLAUDE.md) | Working rules for AI agents, also reachable via [AGENTS.md](AGENTS.md) |

## Project structure

```text
.
├─ README.md               Entry point
├─ CONTRIBUTING.md         Collaboration rules
├─ .github/                PR and issue templates
├─ config/                 Template for local paths (Local.props stays local)
├─ docs/                   Analysis, architecture, setup
├─ research/               Own RE notes, hook lists, spike results
├─ src/
│  ├─ Loader/              Proxy DLL, loads the mod into the game
│  ├─ Core/                Logging, config, hooks, game-thread dispatcher
│  ├─ Net/                 Transport, Steam lobby, session, handshake
│  ├─ Game/                Adapter to game classes (only place with SDK access)
│  ├─ Sync/                Game logic synchronization
│  └─ UI/                  Lobby overlay, status display
├─ tests/                  Tests for code without game dependency
├─ third_party/            Dependencies (notes, see README there)
└─ tools/                  Scripts (build and test the spike, later deploy)
```

Each module under `src/` has its own `README.md` with its purpose and limits, so the team can work in parallel without
writing into the same files (see [CONTRIBUTING.md](CONTRIBUTING.md)).

## For new contributors

Nobody has to repeat the analysis so far. Results, offsets, patches and test scripts are in the repo.

1. Install the game in Steam and bring it to the [supported version](docs/themen/SPIEL_UND_SDK.md).
2. Work through [docs/SETUP.md](docs/SETUP.md): set up, check with `tools/Test-Setup.ps1`, build the solution, run the tests.
3. Start a test session as described in [docs/TESTING.md](docs/TESTING.md); then the current state runs on your machine.
4. Read [CONTRIBUTING.md](CONTRIBUTING.md) and pick a task from the [issues](https://github.com/VitaminStack/Deadly-Days-Roadtrip-Multiplayer-Mod/issues) (`py tools/tasks.py list`).

## Legal

Unofficial fan project, not affiliated with Pixelsplit or the publisher. Every player needs their own copy of the
game. The code is under the [MIT License](LICENSE), which does not cover the game itself.
Game files, extracted assets and generated SDKs are **not** part of this repo
(see [CONTRIBUTING.md](CONTRIBUTING.md#was-nie-ins-repo-darf)).
