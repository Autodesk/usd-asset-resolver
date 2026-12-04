# Runtime setup

After building and installing, USD tools and host applications must locate:

1. **OpenUSD** shared libraries
2. **This resolver** plugin (`AdskUsdAssetResolver` and `plugInfo.json`)
3. **Python** modules (`AdskUsdAssetResolver` package)

Replace:

- `<usd>` — OpenUSD install prefix (`PXR_USD_LOCATION`)
- `<build>` — CMake build directory
- `<install>` — install prefix (defaults to `<build>/install`)
- `<usd_py>` — directory where OpenUSD installs the `pxr` Python package (see below)

### OpenUSD `pxr` on `PYTHONPATH`

From **OpenUSD 26.08** onward, Python bindings install into **site-packages** under the USD
prefix ([BUILDING.md](https://github.com/PixarAnimationStudios/OpenUSD/blob/v26.08/BUILDING.md)):

| Platform | Default `<usd_py>` |
|----------|-------------------|
| Windows | `<usd>/Lib/site-packages` |
| Linux / macOS | `<usd>/lib/pythonX.Y/site-packages` (match the Python used to build USD) |

Older builds (or `-DPXR_PYTHON_INSTALL_DIR=lib/python`) use **`<usd>/lib/python`**. Some
Windows layouts also use `<usd>/bin/python`.

When `ADSK_AR_TESTS=ON`, CMake discovers existing directories under `PXR_USD_LOCATION` via
`cmake/AdskOpenUsdPaths.cmake` and prepends them to `PYTHONPATH` for CTest. Set `<usd_py>`
manually in shells using the table above if imports fail.

## Build tree (before install)

Use these paths when running against an uninstalled build. All resolver artifacts live under
`<build>/bin` (including the plugin `.so`/`.dylib` and `plugInfo.json`).

### Windows

```bat
set PATH=<usd>\bin;<build>\bin;%PATH%
set PYTHONPATH=<build>\bin\python;<usd_py>;<usd>\lib\python;%PYTHONPATH%
set PXR_PLUGINPATH_NAME=<build>\bin;<usd>\plugin\usd;%PXR_PLUGINPATH_NAME%
```

### Linux

```bash
export LD_LIBRARY_PATH=<usd>/lib:<build>/bin:${LD_LIBRARY_PATH}
export PYTHONPATH=<build>/bin/python:<usd_py>:<usd>/lib/python:${PYTHONPATH}
export PXR_PLUGINPATH_NAME=<build>/bin:<usd>/plugin/usd:${PXR_PLUGINPATH_NAME}
```

### macOS

Installed resolver dylibs are built **without `LC_RPATH`**, so `DYLD_LIBRARY_PATH` is required
to load the plugin and its dependencies at runtime.

```bash
export DYLD_LIBRARY_PATH=<usd>/lib:<build>/bin:${DYLD_LIBRARY_PATH}
export PYTHONPATH=<build>/bin/python:<usd_py>:<usd>/lib/python:${PYTHONPATH}
export PXR_PLUGINPATH_NAME=<build>/bin:<usd>/plugin/usd:${PXR_PLUGINPATH_NAME}
```

> **System Integrity Protection (SIP):** macOS strips `DYLD_*` environment variables for
> **system** binaries such as `/usr/bin/python3`. Use the Python interpreter from your OpenUSD
> build (or a virtualenv binary), not the system one, when testing plugins from a terminal.

> OpenUSD builds may reference `Python.framework`. Use the same Python installation that was
> used when building OpenUSD.

## Install tree (recommended)

After `cmake --build . --target install`, point runtime paths at `<install>` only. On Linux and
macOS the resolver shared library and `plugInfo.json` install to `<install>/lib`; Python modules
install to `<install>/lib/python`.

### Windows

```bat
set PATH=<usd>\bin;<install>\bin;%PATH%
set PYTHONPATH=<install>\bin\python;<usd_py>;<usd>\lib\python;%PYTHONPATH%
set PXR_PLUGINPATH_NAME=<install>\bin;<usd>\plugin\usd;%PXR_PLUGINPATH_NAME%
```

### Linux

```bash
export LD_LIBRARY_PATH=<usd>/lib:<install>/lib:${LD_LIBRARY_PATH}
export PYTHONPATH=<install>/lib/python:<usd_py>:<usd>/lib/python:${PYTHONPATH}
export PXR_PLUGINPATH_NAME=<install>/lib:<usd>/plugin/usd:${PXR_PLUGINPATH_NAME}
```

### macOS

```bash
export DYLD_LIBRARY_PATH=<usd>/lib:<install>/lib:${DYLD_LIBRARY_PATH}
export PYTHONPATH=<install>/lib/python:<usd_py>:<usd>/lib/python:${PYTHONPATH}
export PXR_PLUGINPATH_NAME=<install>/lib:<usd>/plugin/usd:${PXR_PLUGINPATH_NAME}
```

See the SIP note above when launching tools with a non-OpenUSD Python.

## Running USD tools

From a shell with the variables above:

```bash
# Example: usdview (if built with your OpenUSD)
python <usd>/bin/usdview /path/to/scene.usda
```

Import from Python (load `pxr.Ar` **before** `AdskUsdAssetResolver` so the plugin registers with OpenUSD):

```python
from pxr import Ar
import AdskUsdAssetResolver

print(AdskUsdAssetResolver.VersionInfo())
```

## CMake consumers

When linking against `AdskUsdAssetResolver::Resolver`:

1. Find OpenUSD and Python **first** (`find_package(pxr … PATHS "${PXR_USD_LOCATION}")`, then
   `find_package(Python3 …)`).
2. Then call `find_package(AdskUsdAssetResolver …)`.

The installed `AdskUsdAssetResolverConfig.cmake` checks that `usd` and `Python3::Python` targets
already exist; it does **not** call `find_dependency(pxr)` so your `PXR_USD_LOCATION` and TBB
dependencies resolve through your own `find_package(pxr)` call. See
[Using as a CMake dependency](build.md#using-as-a-cmake-dependency).

At runtime, load OpenUSD and this plugin using the environment variables above, or RPATH /
copying DLLs next to your binary on Windows.

## Extensions (Qt)

If you use `AssetResolverExtensions`, ensure Qt 6 is discoverable when running sandbox or test
binaries outside a DCC host:

| Platform | Typical settings |
|----------|------------------|
| Windows | `PATH` includes `<qt>/bin`; `QT_QPA_PLATFORM_PLUGIN_PATH=<qt>/plugins/platforms` |
| Linux | `LD_LIBRARY_PATH` includes `<qt>/lib`; `QT_QPA_PLATFORM=offscreen` for headless tests; `QT_QPA_PLATFORM_PLUGIN_PATH=<qt>/plugins/platforms` |
| macOS | `DYLD_FRAMEWORK_PATH` includes the directory that contains `QtWidgets.framework` (usually `<qt>/lib`); `QT_QPA_PLATFORM=offscreen` for headless tests; `QT_QPA_PLATFORM_PLUGIN_PATH=<qt>/plugins/platforms` |

When `ADSK_AR_TESTS=ON`, CTest prepends OpenUSD and Qt paths automatically for extension tests
on all platforms.
