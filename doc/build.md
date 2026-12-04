# Building

## Overview

This project is built with **CMake ≥ 3.26** against a **prebuilt OpenUSD** install. There is no
package manager integration in the public repository: you provide OpenUSD (and optional GoogleTest
and Qt 6 installs) yourself.

## Repository layout

| Location | Description |
|----------|-------------|
| `AssetResolver/` | Core USD asset resolver plugin and C++/Python APIs |
| `AssetResolverExtensions/` | Optional Qt-based extensions (settings UI, asset path viewer) |
| `samples/` | Example resolver and context data plugins |
| `cmake/` | CMake package config templates |
| `doc/` | Documentation |

## Prerequisites

- **CMake** ≥ 3.26
- **C++17** compiler supported by your OpenUSD build
- **Python 3** development headers/libs matching your OpenUSD build
- **OpenUSD** ≥ 0.24.11 (built separately; see below)
- **GoogleTest** — only if `ADSK_AR_TESTS=ON` (default **OFF**); point `GTEST_LOCATION` at your install
- **Qt 6** (Core, Gui, Widgets) — only if `ADSK_AR_EXTENSIONS=ON` (default **OFF**); point
  `QT6_LOCATION` at your Qt prefix (≥ 6.5 < 6.9)

> Use the same Python major/minor version that was used to build OpenUSD.

## 1. Build OpenUSD

You must build or obtain OpenUSD before configuring this project. Follow the OpenUSD section in
one of these guides (pick the stack that matches your target DCC):

- **3ds Max USD**: [Download and Build OpenUSD](https://github.com/Autodesk/3dsmax-usd/blob/dev/doc/build.md#2-download-and-build-openusd)
- **Maya USD**: [Download and Build Pixar USD](https://github.com/Autodesk/maya-usd/blob/dev/doc/build.md#2-download-and-build-pixar-usd)

Official Pixar instructions: https://github.com/PixarAnimationStudios/OpenUSD

Set `PXR_USD_LOCATION` to the OpenUSD **install prefix** (the directory that contains
`pxrConfig.cmake`).

OpenUSD **26.08+** installs the `pxr` Python package under site-packages (`Lib/site-packages`
on Windows, `lib/pythonX.Y/site-packages` on Linux/macOS). Older builds use `lib/python`. CTest
adds every layout that exists under `PXR_USD_LOCATION` automatically; see [Runtime setup](runtime.md).

> Avoid stale USD entries in `PATH` and `PYTHONPATH`. When testing, prefer the paths from your
> OpenUSD install and this project's `build/bin` install tree.

## 2. Optional dependencies

### GoogleTest (unit tests)

Build and install [GoogleTest](https://github.com/google/googletest) (1.15.x recommended), then
set `GTEST_LOCATION` to the install prefix containing `lib/cmake/GTest`.

### Qt 6 (extensions module)

Install Qt 6 (Core, Gui, Widgets, and **LinguistTools** for translations) matching your compiler,
then set `QT6_LOCATION` to the Qt kit prefix, for example:

- Windows: `C:/Qt/6.5.3/msvc2019_64`
- Linux: `/opt/Qt/6.5.3/gcc_64`

Enable extensions only when you need the Qt-based UI modules:

```bash
cmake .. -DADSK_AR_EXTENSIONS=ON -DQT6_LOCATION=/path/to/qt6
```

**Qt localization:** `.ts` catalogs are under `AssetResolverExtensions/L10N/`. Building the
extensions library runs **lrelease** and embeds `.qm` files as Qt resources (`:/AdskUsdAssetResolver/...`).
Hosts call `ApplicationHost::loadTranslations(locale)` before constructing UI widgets. To refresh
the English catalog from sources:

```bash
cmake --build . --config RelWithDebInfo --target update-translations
```

Commit updated `L10N/adskusdassetresolver_en_US.ts`. Optional:
`cmake --build . --target release-translations` to compile `.qm` without a full library rebuild.

## 3. Clone and configure

Minimal configure (resolver only):

```bash
git clone https://github.com/Autodesk/usd-asset-resolver.git
cd usd-asset-resolver
mkdir build && cd build
cmake .. \
  -DPXR_USD_LOCATION=/path/to/openusd/install \
  -DBUILD_SAMPLES=OFF
```

With unit tests:

```bash
cmake .. \
  -DPXR_USD_LOCATION=/path/to/openusd/install \
  -DGTEST_LOCATION=/path/to/gtest/install \
  -DADSK_AR_TESTS=ON \
  -DBUILD_SAMPLES=OFF
```

With Qt extensions:

```bash
cmake .. \
  -DPXR_USD_LOCATION=/path/to/openusd/install \
  -DGTEST_LOCATION=/path/to/gtest/install \
  -DQT6_LOCATION=/path/to/qt6 \
  -DADSK_AR_TESTS=ON \
  -DADSK_AR_EXTENSIONS=ON
```

With sample plugins (see [Developer guide — Samples](developer.md#samples)):

```bash
cmake .. \
  -DPXR_USD_LOCATION=/path/to/openusd/install \
  -DBUILD_SAMPLES=ON
```

### CMake options

| Option | Description | Default |
|--------|-------------|---------|
| `PXR_USD_LOCATION` | OpenUSD install prefix | *(required)* |
| `GTEST_LOCATION` | GoogleTest install prefix | empty (required if `ADSK_AR_TESTS=ON`) |
| `QT6_LOCATION` | Qt 6 install prefix | empty (required if `ADSK_AR_EXTENSIONS=ON`) |
| `ADSK_AR_TESTS` | Build C++ and Python unit tests | `OFF` |
| `ADSK_AR_EXTENSIONS` | Build Qt extensions module | `OFF` |
| `BUILD_SHARED_LIBS` | Shared libraries | `ON` |
| `BUILD_SAMPLES` | Build sample plugins | `OFF` |
| `ADSK_AR_VERSION` | Release version string written into headers and CMake package | `0.0.0` |

## 4. Build and install

**Windows (Visual Studio generator):**

```bash
cmake --build . --config RelWithDebInfo
cmake --build . --config RelWithDebInfo --target install
```

**Single-config generators (Ninja, Make):**

```bash
cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPXR_USD_LOCATION=/path/to/openusd/install
cmake --build .
cmake --build . --target install
```

Install output defaults to `build/install/` when using the default install prefix.

### Install layout

During development, build artifacts are staged under `<build>/bin/` (plugin, Python bindings,
and test executables). After install (prefix `<install>`, typically `<build>/install`):

| Artifact | Windows | Linux / macOS |
|----------|---------|---------------|
| Resolver plugin + `plugInfo.json` | `<install>/bin` | `<install>/lib` |
| Python module | `<install>/bin/python/AdskUsdAssetResolver` | `<install>/lib/python/AdskUsdAssetResolver` |
| Headers + CMake package | `<install>/include`, `<install>/lib/cmake/AdskUsdAssetResolver` | same |
| Sample plugins (`BUILD_SAMPLES=ON`) | `<install>/samples/<SampleName>/` | same |

See [Runtime setup](runtime.md) for environment variables that point at these paths.

> **Debug builds:** OpenUSD debug binaries are not always available for all versions. Prefer
> `RelWithDebInfo` or `Release` unless you have a matching OpenUSD debug build.

## 5. Run tests

Configure with `-DADSK_AR_TESTS=ON` and `GTEST_LOCATION` set.

**Recommended:** build the project, then invoke CTest from the build directory:

```bash
cmake --build .
ctest -V --output-on-failure
```

On multi-config generators (Visual Studio, Xcode), pass the same configuration you built
(for example `RelWithDebInfo`). Manual `ctest` requires `-C`:

```bash
cmake --build . --config RelWithDebInfo
ctest -C RelWithDebInfo -V --output-on-failure
```

`-V` (verbose) tells CTest to print each test's stdout/stderr, including gtest's `[ RUN ]` /
`[  OK ]` lines. `--output-on-failure` alone only shows output when a test fails.

To build registered test executables and run CTest in one step, use the project target
`adsk_ar_run_tests` (depends on `adsk_ar_test_deps`, then runs `ctest` with `-C` matching
`--config` on multi-config generators, plus `CMAKE_CTEST_ARGUMENTS` for verbosity):

```bash
cmake --build . --config RelWithDebInfo --target adsk_ar_run_tests   # Visual Studio
cmake --build . --target adsk_ar_run_tests                          # Ninja / Makefiles
```

CMake’s built-in `RUN_TESTS` / `test` targets run CTest for the active configuration on
multi-config generators (they do **not** build test binaries on a clean tree). Prefer
`adsk_ar_run_tests`, or build `adsk_ar_test_deps` (or the whole project) before calling
`ctest` or `RUN_TESTS`/`test`.

CTest configures runtime paths from `PXR_USD_LOCATION` and the Python 3 found at configure
time (OpenUSD libraries, plugins, and `python3.dll` on Windows). Python unittests under
`AssetResolver/tests/python` are registered as `AdskUsdAssetResolver_python_tests`. When running a test executable
directly, set the environment as described in [runtime.md](runtime.md).

## Using as a CMake dependency

Find OpenUSD and Python **before** `AdskUsdAssetResolver` so `pxr` is discovered with your
`PXR_USD_LOCATION` (and its TBB and other dependencies resolve correctly). Then point CMake at
this project's install prefix:

```cmake
set(PXR_USD_LOCATION "/path/to/openusd/install")

list(APPEND CMAKE_PREFIX_PATH "${PXR_USD_LOCATION}")
find_package(pxr CONFIG REQUIRED PATHS "${PXR_USD_LOCATION}")
find_package(Python3 REQUIRED COMPONENTS Interpreter Development)

list(APPEND CMAKE_PREFIX_PATH "/path/to/adsk-usd-asset-resolver/install")
find_package(AdskUsdAssetResolver CONFIG REQUIRED COMPONENTS Resolver)
target_link_libraries(my_tool AdskUsdAssetResolver::Resolver)
```

Alternatively, set `AdskUsdAssetResolver_DIR` to
`lib/cmake/AdskUsdAssetResolver` under the install prefix.

The installed package config (`AdskUsdAssetResolverConfig.cmake`) verifies that OpenUSD
(`usd` target) and `Python3::Python` are already available. It intentionally does **not** call
`find_dependency(pxr)` itself, so `pxr` (and its TBB and other dependencies) are resolved
through your `find_package(pxr … PATHS "${PXR_USD_LOCATION}")` call instead of CMake's default
search paths.

Use the same Python major/minor version as your OpenUSD build. Request the `Extensions`
component only if you installed the Qt module and can provide `Qt6` to CMake.

For runtime plugin and Python paths after linking, see [Runtime setup](runtime.md).
For extending the resolver or building sample plugins, see [Developer guide](developer.md).
