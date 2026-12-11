# Library GUI

Desktop GUI (Dear ImGui + GLFW + OpenGL3) for the Library Circulation system.
Everything lives in this folder; it compiles the project's existing `src/` and
`include/` and does not change any other file.

Put this `gui/` folder in the project root (next to `src/`, `include/`, `data/`).
All commands below are run **from the project root**.

## Windows (PowerShell)

Requires Visual Studio 2022 (C++ workload), CMake 3.24+, and vcpkg at `C:\vcpkg`.

```powershell
cmake -S gui -B gui/build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build gui/build --config Release
.\gui\build\Release\library_gui.exe -u
```

The first configure downloads and builds glfw3, imgui and libsodium through vcpkg (a few minutes).
`x64-windows-static` produces a single `library_gui.exe` with no DLLs next to it.

## macOS (Apple Silicon)

```bash
cmake -S gui -B gui/build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=arm64-osx -DCMAKE_BUILD_TYPE=Release
cmake --build gui/build
./gui/build/library_gui -u
```

Intel Mac: use `x64-osx`.

## Linux

```bash
sudo apt-get install -y libxinerama-dev libxcursor-dev xorg-dev libglu1-mesa-dev pkg-config
cmake -S gui -B gui/build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-linux -DCMAKE_BUILD_TYPE=Release
cmake --build gui/build
./gui/build/library_gui -u
```

## Options

| Flag | Meaning |
| --- | --- |
| `-u [file]` | Import users from a CSV (default `data/users_demo.csv`), same as the CLI |
| `--root <dir>` | Project folder containing `data/` (only needed if launched from elsewhere) |

Without `-u`, use the **Import demo users** button on the sign-in screen.
Demo logins: `alice@lib.com` / `alice` (librarian), `david@lib.com` / `david` (patron); see `data/users_demo.csv`.

## What it does

- **Sign in / create account** (patron or librarian; 8+ character password)
- **Advance days** from the top bar (expires missed hold pickups)
- **Librarian:** browse/search/filter the catalog, check out for a patron (joins the hold queue if no copy is free),
  add items or copies, remove copies (confirms before removing a last copy with a waitlist), patron overview
- **Patron:** browse the catalog, see loans with due dates and overdue fees, return or report lost ($75),
  see and cancel holds, pay fees
- **Activity log:** every message the core prints is shown at the bottom

Data is saved to the same files the CLI uses (`data/Accounts.csv`, `data/Items/*.csv`).
