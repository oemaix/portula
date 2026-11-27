# Contributing

The license is Apache 2.0 (`LICENSE`, [D-0010](docs/decisions.md#d-0010-license)). A contribution sent for this tree is under that license.

Read [docs/pitfalls.md](docs/pitfalls.md) before changing the design, the firmware, the devshell, the devcontainer, or the hook. The jobs and the phase order are in [docs/roadmap.md](docs/roadmap.md).

## Setup

Nix with flakes is required. The shell is `nix develop`. From that shell, in the repository root:

```sh
test/run
```

That runs the host suite, then builds the image. A green run is not a flash and not a listening test. The host, the branch names, and the commit subjects are in [docs/operations.md](docs/operations.md).

## Changes

The default branch is `main`. A topic branch is `category/short-topic`. A commit subject is `type: summary`. One concern per change.

GPIO numbers stay in Kconfig for the selected board. Do not add a second application, a later phase inside an earlier one, or a Spotify path. The Audio Kit pin probe is the default-off pass in [docs/operations.md](docs/operations.md). Extend `logic/` when a decision should be tested, and cover it from `test/portula_test.c`.

A defect in the image or the specification can be a public issue. A vulnerability is not a public issue. Use [SECURITY.md](SECURITY.md).
