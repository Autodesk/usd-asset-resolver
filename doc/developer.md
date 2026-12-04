# Developer guide

Technical documentation for extending the resolver, building sample plugins, and integrating
with studio pipelines.

## Repository layout

| Location | Description |
|----------|-------------|
| [`AssetResolver/`](../AssetResolver/) | Core USD asset resolver plugin and C++/Python APIs |
| [`AssetResolverExtensions/`](../AssetResolverExtensions/) | Optional Qt-based extensions (settings UI, asset path viewer); Qt `.ts`/`.qm` under `L10N/` |
| [`samples/`](../samples/) | Example resolver, URI resolver, and Python extension plugins |
| [`cmake/`](../cmake/) | CMake package config templates |

See [Building](build.md) for configure options and install layout.

## Samples

The [`samples/`](../samples/) directory contains minimal plugins you can copy as starting points:

| Sample | Description |
|--------|-------------|
| `MyResolverDataSet/` | C++ asset resolver data set plugin |
| `MyURIResolver/` | Custom URI resolver implementation |
| `MyPythonResolverDataSet/` | Python-based data set plugin |

Build samples by enabling the CMake option when configuring the project:

```bash
cmake .. -DPXR_USD_LOCATION=/path/to/openusd/install -DBUILD_SAMPLES=ON
```

Each sample includes a `plugInfo.json` and its own `CMakeLists.txt`.

### C++ samples (`MyResolverDataSet`, `MyURIResolver`)

These build shared libraries into `<build>/bin/samples/<SampleName>/` (library +
`plugInfo.json` copied there after each build) and install under
`<install>/samples/<SampleName>/`. For runtime, keep the main resolver paths from
[Runtime setup](runtime.md) and **also** prepend each sample’s directory, for example
`<build>/bin/samples/MyURIResolver` or `<install>/samples/MyURIResolver`, to
`PXR_PLUGINPATH_NAME` (OpenUSD loads plugins from the folder that contains `plugInfo.json`).

**In-tree build** (same configure as the main project):

```bash
cmake .. -DPXR_USD_LOCATION=/path/to/openusd/install -DBUILD_SAMPLES=ON
cmake --build . --config RelWithDebInfo --target install
```

**Standalone build** (against an installed resolver): configure from the sample directory
(`cmake -S samples/MyResolverDataSet -B build-myresolverdataset`). Set `PXR_USD_LOCATION` to OpenUSD and
add your resolver install prefix to `CMAKE_PREFIX_PATH`. Call `find_package(pxr)` before
`find_package(AdskUsdAssetResolver)` — the package config expects `usd` and `Python3::Python`
targets to exist and does not call `find_dependency(pxr)` itself.

```bash
cmake -S samples/MyURIResolver -B build-myuriresolver \
  -DPXR_USD_LOCATION=/path/to/openusd/install \
  -DCMAKE_PREFIX_PATH=/path/to/adsk-usd-asset-resolver/install \
  -DCMAKE_INSTALL_PREFIX=/path/to/adsk-usd-asset-resolver/install
cmake --build build-myuriresolver --config RelWithDebInfo
cmake --install build-myuriresolver --config RelWithDebInfo
```

Built artifacts are staged under `<build>/bin/samples/<SampleName>/` (library + `plugInfo.json`).
After install, each sample lives in `<install>/samples/<SampleName>/`.

### Python context-data sample (`MyPythonResolverDataSet`)

This sample is **install-only**: CMake copies `MyPythonResolverDataSet.py` and `plugInfo.json`
(no compiled target). At USD plugin load time, the module registers a context-data set named
`MyPythonResolverDataSet` with a dynamic token, a search path, and a static token.

After `cmake --build . --target install` with `-DBUILD_SAMPLES=ON`, add the sample directory
to your runtime environment so OpenUSD can load the plugin and import `AdskUsdAssetResolver`.
The sample source imports `from pxr import Ar` before `AdskUsdAssetResolver` (same rule as above).
Use the same resolver and OpenUSD paths as in [Runtime setup](runtime.md), plus the sample
plugin directory:

```bash
export PYTHONPATH=<install>/samples/MyPythonResolverDataSet:${PYTHONPATH}
export PXR_PLUGINPATH_NAME=<install>/samples/MyPythonResolverDataSet:${PXR_PLUGINPATH_NAME}
```

On Windows, use `set` instead of `export` and `;` as the path separator.

The sample registers a platform-specific search path (`C:/tmp` on Windows, `/tmp` on
Linux and macOS) to make it explicit that path strings must match the host OS.

## Python API

Import `pxr.Ar` before `AdskUsdAssetResolver`. The Adsk module registers as an OpenUSD asset-resolver plugin; loading `Ar` first ensures the plugin system is initialized in the right order.

```python
from pxr import Ar
import AdskUsdAssetResolver

print(AdskUsdAssetResolver.VersionInfo())
```

To enumerate and resolve asset paths on an open stage, see
[Collecting asset paths from a stage](features.md#collecting-asset-paths-from-a-stage).

After install, ensure the plugin and Python module paths are set. See [Runtime setup](runtime.md).

## C++ and CMake integration

Link your application against the installed package:

```cmake
list(APPEND CMAKE_PREFIX_PATH "${PXR_USD_LOCATION}")
find_package(pxr CONFIG REQUIRED PATHS "${PXR_USD_LOCATION}")
find_package(Python3 REQUIRED COMPONENTS Interpreter Development)

list(APPEND CMAKE_PREFIX_PATH "/path/to/adsk-usd-asset-resolver/install")
find_package(AdskUsdAssetResolver CONFIG REQUIRED COMPONENTS Resolver)
target_link_libraries(my_tool AdskUsdAssetResolver::Resolver)
```

Request the `Extensions` component only when you installed the Qt module and can provide
`Qt6` to CMake. Full details are in [Using as a CMake dependency](build.md#using-as-a-cmake-dependency).

When embedding the Extensions UI, call `ApplicationHost::instance().loadTranslations(locale)`
with the host locale (e.g. `en_US`) **before** creating settings or viewer widgets so
Qt loads embedded catalogs from `:/AdskUsdAssetResolver/`. See [Building — Qt localization](build.md#qt-6-extensions-module).

## OpenUSD and pipeline resources

- [OpenUSD `ArResolver` documentation](https://openusd.org/dev/api/ar_page_front.html)
- [AOUSD forum](https://forum.aousd.org/) — pipeline and resolver discussions
- [Resolver features and configuration](features.md)

## Coding guidelines

Contributions should follow [Coding guidelines](CodingGuidelines.md).
