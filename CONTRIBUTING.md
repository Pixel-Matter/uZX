# Contributing to μZX

Thank you for your interest in contributing! μZX currently targets AY-3-8910/YM2149-based platforms (ZX Spectrum, Amstrad CPC, MSX, Atari ST, etc.), and the architecture is designed to take other sound chips later.

## Building from Source

### Prerequisites

- CMake 3.22+
- C++23 compiler (Clang, GCC, or MSVC)
- JUCE dependencies (included via submodules)
- macOS: Xcode command line tools
- Linux: ALSA, X11, and related development packages
- Windows: Visual Studio 2019+

### Setup

```bash
git clone --recursive https://github.com/Pixel-Matter/uZX.git
cd uZX

# If submodules weren't cloned recursively:
git submodule update --init --depth=1

# Build
cmake -S . -B build
cmake --build build
```

### Build Targets

| Target | Command                                  | Description          |
|--------|------------------------------------------|----------------------|
| Studio | `cmake --build build --target uZX`       | The editor           |
| Player | `cmake --build build --target uZXPlayer` | The player           |
| Tuning | `cmake --build build --target uZXTuning` | Tuning table editor  |
| Tests  | `cmake --build build --target uZXTests`  | Unit tests           |

### Running

```bash
# macOS
build/src/uZX_artefacts/Debug/μZX.app/Contents/MacOS/μZX                        # Studio
build/src/uZXPlayer_artefacts/Debug/μZX\ Player.app/Contents/MacOS/μZX\ Player  # Player

# Tests
build/src/uZXTests_artefacts/Debug/uZXTests                   # All tests
build/src/uZXTests_artefacts/Debug/uZXTests AYChip            # Tests whose name contains "AYChip"
build/src/uZXTests_artefacts/Debug/uZXTests --list-tests      # List test names
```

### Code Signing (macOS)

Set `CODESIGN_IDENTITY` before configuring and the apps are signed after each build:

```bash
export CODESIGN_IDENTITY="Apple Development: your.email@domain.com (TEAMID)"
cmake -S . -B build
cmake --build build
```

List available identities with `security find-identity -v -p codesigning`. To sign by hand:

```bash
codesign --force --sign "YOUR_IDENTITY" --deep "build/src/uZX_artefacts/Debug/μZX.app"
codesign --verify --verbose "build/src/uZX_artefacts/Debug/μZX.app"
```

### Editor Setup (clangd)

`.clangd` reads `build/compile_commands.json`. JUCE headers are generated per app target, so build `uZX`, `uZXTuning`, and `uZXPlayer` once before expecting clean diagnostics. If clangd reports bogus errors after a CMake change, re-run `cmake -S . -B build` and restart the language server (VS Code: "clangd: Restart language server").

## Code Style

- **Namespaces**: `MoTool::` with sub-namespaces (e.g., `MoTool::uZX`)
- **Classes**: PascalCase (`AYInterface`, `PsgFile`)
- **Methods**: camelCase (`setEnvelopePeriod`, `getTonePeriod`)
- **Private members**: camelCase with trailing underscore (`psgData_`, `Ayumi_`)
- **Constants**: UPPER_CASE or PascalCase for enum values
- **Indentation**: 4 spaces, no tabs
- **Braces**: same line for functions/methods, new line for class/struct definitions

Run `./format-code.sh` before committing. Code must build warning-free on Clang, GCC, and MSVC; see the cross-compiler pitfalls in [AGENTS.md](AGENTS.md).

## Testing

Tests live alongside source files with `.test.cpp` extension (e.g., `Scales.test.cpp` tests `Scales.h`).

Tests use the JUCE `UnitTest` framework:

```cpp
class MyTest : public juce::UnitTest {
public:
    MyTest() : UnitTest("TestName", "MoTool") {}
    void runTest() override {
        beginTest("Test case description");
        expectEquals(actual, expected);
    }
};
static MyTest myTest;
```

New source files must be added to `src/sources.cmake`:
- `.cpp` files go in `SHARED_SOURCES` (or `GUI_SOURCES` for UI/app-only code)
- `.test.cpp` files go in `TEST_SOURCES`

## Architecture Overview

MoTool is built on [Tracktion Engine](https://github.com/Tracktion/tracktion_engine/) and [JUCE](https://juce.com/). The source layout is described in [AGENTS.md](AGENTS.md). Design notes are in `docs/design/`, indexed in [docs/README.md](docs/README.md):

- `docs/design/parameter-binding.md`: parameter binding system
- `docs/design/tuning.md`: tuning model and detection
- `docs/design/psg-timing.md`: PSG frame timing

## Submitting Changes

### Branching Model

- **`develop`**: active development branch. Protected: changes land through squash-merged PRs with green CI. Maintainers may push commits that touch only `docs/` directly; PRs that change no code (docs, `scripts/`, the Python tests) skip the builds and C++ tests.
- **`main`**: stable branch. Protected: only PRs from `develop`, merge commit only, green CI. No direct pushes.
- **Feature branches**: branch off `develop`, merge back into `develop` via PR.

### Workflow

1. Fork the repository (or work in a branch if you have write access).
2. Create a feature branch from `develop`:
   ```bash
   git checkout develop && git pull
   git checkout -b feature/my-feature
   ```
3. Make your changes with tests where applicable, and make sure `uZXTests` passes.
4. Push and open a pull request targeting `develop` with a clear description of your changes:
   ```bash
   git push -u origin feature/my-feature
   ```
5. After review and CI pass, the PR is merged.

## Release Process

Releases are triggered by pushing a tag. Each app ships from its own tags and has its own version in `versions.cmake`:

| App | Tag | Version variable |
|-----|-----|------------------|
| μZX Studio | `v*` (e.g. `v0.7.0-alpha`) | `PROJECT_CORE_VERSION` |
| μZX Player | `player-v*` (e.g. `player-v1.0.0`) | `UZX_PLAYER_VERSION` |

The flows below show Studio; for Player, bump `UZX_PLAYER_VERSION` and prefix the tag with `player-`.

Tags can be created on either `develop` or `main`:
- **`develop`**: alpha/dev pre-releases (tagged with `-alpha`, `-dev`, etc.)
- **`main`**: stable releases only (tagged without suffix)

The `main` branch is protected, so changes must go through a PR.

### Alpha/Pre-release (from `develop`)

1. Bump the version on `develop`:
   ```bash
   git checkout develop
   # Edit versions.cmake — update PROJECT_CORE_VERSION
   git add versions.cmake
   git commit -m "bump version to 0.4.9"
   git push origin develop
   ```

2. Tag `develop` HEAD and push:
   ```bash
   git tag v0.4.9-alpha
   git push origin v0.4.9-alpha
   ```

No PR to `main` is needed: the tag triggers the full release pipeline from `develop`.

### Stable Release (from `main`)

1. Bump the version on `develop`:
   ```bash
   git checkout develop
   # Edit versions.cmake — update PROJECT_CORE_VERSION
   git add versions.cmake
   git commit -m "bump version to 0.5.0"
   git push origin develop
   ```

2. Create a PR from `develop` to `main`:
   ```bash
   gh pr create --base main --head develop \
     --title "Release v0.5.0" \
     --body "Stable release v0.5.0."
   ```

3. Wait for CI, then merge the PR.

4. Tag the merged commit on `main`:
   ```bash
   git fetch origin main
   git tag v0.5.0 origin/main
   git push origin v0.5.0
   ```

Both flows trigger the full release pipeline: build + test + package on macOS/Linux/Windows, then upload artifacts to a GitHub Release with SHA256 checksums.

### Version Tag Convention

| Tag | Branch | Meaning |
|-----|--------|---------|
| `v0.5.0` | `main` | Stable release |
| `v0.4.9-alpha` | `develop` | Alpha pre-release |
| `v0.4.9-dev` | `develop` | Dev pre-release |
| `player-v1.0.0` | `main` | Stable Player release |
| `player-v1.0.1-alpha` | `develop` | Player alpha pre-release |

The numeric part of the tag must match the app's version in `versions.cmake`.

### What CI Does

| Trigger | Jobs |
|---|---|
| Push to `main` or `develop` | Build + test on all platforms |
| PR to `main` or `develop` | Build + test on all platforms |
| Tag push (`v*` / `player-v*`) | Create a draft GitHub Release, make the user guide the Player carries, build + test + package + upload Studio / Player on all platforms, then wait for approval to generate SHA256SUMS.txt and publish |
| Player release published | Deploy the home page and the user guide, made of the tag's README and `docs/`, to [pixelmatter.org/uZX](https://pixelmatter.org/uZX) (`pages.yml`); run it by hand from **Actions → Pages** for a docs fix between releases |
| PR touching `*.md` or `docs/` | Build that site, so a broken link or Markdown it can't show fails the PR |

### Testing a Release Before It's Public

A tag's release stays a draft, which only the repository's maintainers can see, until a reviewer of the `release` environment approves the run's last job. Download the files from the draft in a browser (so macOS shows the first-launch steps a tester would see) and try them, then open the run and choose **Review deployments → Approve and deploy** to publish. If something is wrong, reject it, delete the draft and the tag, and tag again after the fix.

## Reporting Issues

Please use the [GitHub issue tracker](https://github.com/Pixel-Matter/uZX/issues) with the provided templates for bug reports and feature requests.

## License

By contributing, you agree that your contributions will be licensed under the [GPL-3.0 License](LICENCE.md).
