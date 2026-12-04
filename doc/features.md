# Resolver features and configuration

## Contents

| Section | Description |
|---------|-------------|
| [Token mapping](#token-mapping) | Placeholders in asset paths replaced at resolve time |
| [Path remapping](#path-remapping) | Replace path substrings with mapped targets |
| [Regex mapping](#regex-mapping) | Replace path elements via regular expressions |
| [Search paths](#search-paths) | Resolve relative paths outside the working directory |
| [Collecting asset paths from a stage](#collecting-asset-paths-from-a-stage) | Traverse a stage and audit asset dependencies |
| [Caching](#caching) | Optional caches for resolved paths and stage scans |
| [Context data plugins](#context-data-plugins) | Ship mapping files through USD resource plugins |
| [Extension points](#extension-points) | C++ and Python plugin extension hooks |

## Token mapping

Token mapping lets an asset path include placeholders that are replaced when the path is resolved. There are two kinds of tokens, distinguished by their delimiters.

### Mapping tokens

Delimiters: `<token>`

Mapping tokens are defined in the resolver context—typically from a token mapping file, the C++/Python API, or pipeline-specific context data. Each token may be:

- **Static** — a fixed string value (for example `<project>` → `C:/files/myProject`)
- **Dynamic** — the result of a function evaluated at resolve time (each resolution may produce a different value)

#### Token mapping file

Create a token mapping file:

```
#usda 1.0
(
    customLayerData = {
        string[] adsk_ar_token_mapping_pairs = [
            "project", "C:/files/myProject",
            "camera", "cam_1",
            "shot", "shot001",
            "render", "arnold",
            "version", "v001",
            "kind", "component",
            "ext", "usd"
        ]
    }
)
```

Register it with:

```bat
set ADSK_AR_MAPPING_FILE=path/to/mapping.usda
```

Example path:

```
<project>/<camera>/<shot>/<render>/<version>/<kind>/newFile.<ext>
```

Resolves to:

```
C:/files/myProject/cam_1/shot001/arnold/v001/component/newFile.usd
```

Mapping tokens are **case-sensitive**.

Dynamic mapping tokens can be registered at runtime through the C++ or Python API (`AddTokenMappingPair` with a callback, or `AddDynamicToken` on a context data builder).

For packaging static mappings as a USD plugin, see [Context data plugins](#context-data-plugins).

### Environment variable tokens

Delimiters: `{token}`, `%token%`, `$token`

Environment variable tokens are replaced with the value of a host environment variable at resolve time. They do not use the token mapping file; register values with your process environment instead.

Example:

```bat
set HOME=C:\Users\me\project
```

A path such as `{HOME}/assets/scene.usd` resolves using the `HOME` variable.

Supported delimiter styles:

| Style | Example |
|-------|---------|
| Curly braces | `{HOME}` |
| Percent signs | `%HOME%` |
| Dollar sign | `$HOME` |

Delimiters can be mixed in the same path (for example `%DATAFOLDER%\{FILENAME}.usda`).

On Windows, environment variable tokens are **case-insensitive**. Mapping tokens (`<>`) remain case-sensitive.

## Path remapping

Path remapping replaces parts of an asset path by matching a fixed substring, not a regular expression. When that registered source appears in the path being resolved, it is substituted with the mapped target path.

Like token mapping and search paths, path remappings can be defined through:

- **C++ or Python API** — `AddRemappingPath`, `RemoveRemappingPath`, and `ClearRemappingPath` on `ResolverContext`, or `AddPathRemapping` on a context data builder
- **Mapping file** — `adsk_ar_path_mapping_pairs` in the USD layer metadata registered with `ADSK_AR_MAPPING_FILE`

> **Performance:** Path remapping scans the asset path for each registered mapping. Large mapping lists or paths with many remapping rules can add noticeable resolve cost.

#### Path remapping in a mapping file

Pairs are stored as alternating old path and new path strings:

```
#usda 1.0
(
    customLayerData = {
        string[] adsk_ar_path_mapping_pairs = [
            "assetA/assetA.usd", "assetA/assetA_v002.usd"
        ]
    }
)
```

#### Path remapping from C++

```cpp
#include <AdskUsdAssetResolver/ResolverContext.h>

auto& ctx = /* your ResolverContext */;
ctx.AddRemappingPath("assetA/assetA.usd", "assetA/assetA_v002.usd");
auto pairs = ctx.GetRemappingPaths();
ctx.RemoveRemappingPath("assetA/assetA.usd");
```

## Regex mapping

Regex mapping replaces elements of an asset path based on regular-expression matching against the path. Like path remapping, rules can be defined in C++, Python, or a mapping file (`adsk_ar_regex_mapping_pairs`).

> **Note:** Regex mapping is implemented in the resolver but is not yet exposed through all host-application integration surfaces.
>
> **Performance:** Each resolve may compile and evaluate regular expressions against the path. This can be costly on the resolver side, and rules are often tedious to set up. Prefer literal path remapping when it is sufficient.

#### Regex mapping in a mapping file

Pairs are stored as alternating pattern and replacement path strings:

```
#usda 1.0
(
    customLayerData = {
        string[] adsk_ar_regex_mapping_pairs = [
            "v\\d\\d\\d", "v002"
        ]
    }
)
```

#### Regex mapping from C++

```cpp
#include <AdskUsdAssetResolver/ResolverContext.h>

auto& ctx = /* your ResolverContext */;
ctx.AddRemappingRegex("v\\d\\d\\d", "v002");
auto patterns = ctx.GetRemappingRegex();
ctx.RemoveRemappingRegex("v\\d\\d\\d");
```

## Search paths

Search paths apply to **relative** asset paths. When the current working directory does not contain the asset being looked up, the resolver tries each registered search path in order until a match is found.

Like mapping tokens, search paths can be defined through:

- **C++ or Python API** — `AddSearchPath`, `RemoveSearchPath`, and `ClearSearchPath` on `ResolverContext`, or `AddSearchPath` on a context data builder
- **Mapping file** — `adsk_ar_search_paths` in the same USD layer metadata used for token mapping (registered with `ADSK_AR_MAPPING_FILE`)
- **Environment variables** — `ADSK_AR_SEARCH_PATH` and `PXR_AR_DEFAULT_SEARCH_PATH`; multiple paths in one variable are separated by the platform path-list separator (`;` on Windows, `:` on Linux and macOS)

#### Search paths in a mapping file

```
#usda 1.0
(
    customLayerData = {
        string[] adsk_ar_search_paths = [
            "/volume/film/scene/v1",
            "/volume/film/scene/v2"
        ]
    }
)
```

#### Search paths from environment variables

```bat
set ADSK_AR_SEARCH_PATH=C:\assets\v1;C:\assets\v2
```

```bash
export ADSK_AR_SEARCH_PATH=/volume/film/scene/v1:/volume/film/scene/v2
```

Given a relative asset path such as `props/chair.usd`, the resolver checks the working directory first, then each search path until the file is found.

## Collecting asset paths from a stage

`CollectAssetPathsFromStage` (implemented in
[`AssetResolver/src/CollectAssetPathsFromStage.cpp`](../AssetResolver/src/CollectAssetPathsFromStage.cpp)) traverses a `UsdStage` and collects every asset path referenced by asset-valued attributes, references, payloads, sublayers, and related composition arcs.

For each path it records:

- Where the opinion came from (`fileOrigin`, `sourceType`, `sourceIntroPath`)
- The composed prim and attribute (`primPath`, `attrName`, `arrayIndex`)
- The authored path, expression-evaluated path, and resolver output (`originalPath`, `evaluatedPath`, `resolvedPath`)
- Whether resolution succeeded and any resolver diagnostics (`resolved`, `resolutionDetails`)

Expression variables in asset paths are evaluated by the stage before resolution. Duplicate logical paths can be merged when using the C++ `UsdUtilsCollectAssetPaths` overload with `deduplicateLogicalPaths=True` (the default).

This utility powers tooling such as the optional **Asset Path Viewer** extension and is useful for validating pipeline configuration, auditing dependencies, or reporting unresolved assets.

### Result details (`UsdUtilsAssetPathInfo`)

Each entry returned by `CollectAssetPathsFromStage` is a `UsdUtilsAssetPathInfo` object with
read-only fields:

| Field | Description |
|-------|-------------|
| `fileOrigin` | Layer or compositional source where the path opinion was introduced |
| `sourceType` | How the path entered the stage (`Root`, `Reference`, `Payload`, `Sublayer`, `Inherit`, `Variant`, `Specialize`, `Relocate`, `LayerAuthoredAttribute`, etc.) |
| `sourceIntroPath` | Prim where a composition arc applies (empty for root layers or sublayers) |
| `primPath` | Composed prim path for the opinion |
| `attrName` | Attribute or metadata key (empty for refs, payloads, or sublayers) |
| `arrayIndex` | Index when the opinion is an asset-array element (`-1` when not applicable) |
| `originalPath` | Authored asset path string from the layer |
| `evaluatedPath` | Path after USD expression evaluation (when supported by your OpenUSD build) |
| `resolvedPath` | Final path after Adsk resolver processing (may be partial when unresolved) |
| `resolved` | `True` when resolution produced a non-empty resolved path |
| `resolutionDetails` | Breakdown of how the resolver processed the path (see below) |

Calling `str(info)` on a resolved path returns a short success message. For unresolved paths it returns a human-readable explanation (missing tokens, possible search-path issue, and the path resolved so far).

### Resolution details (`ResolveDetailsInfo`)

The `resolutionDetails` field describes resolver steps applied to that asset path:

| Field | Description |
|-------|-------------|
| `tokens` | List of token substitutions attempted; each entry has `type` (`Regular` or `Environment`), `token`, and `value` |
| `remapMatch` | `True` when a path remapping rule matched |
| `regexMatch` | `True` when a regex remapping rule matched |
| `searchPath` | Search path used to locate a relative asset (empty when none applied) |
| `resolvedPathExists` | `True` when the resolved path points at an existing file |

Use `str(info.resolutionDetails)` for a compact diagnostic string, or inspect individual fields
for tooling and reports.

### Python

```python
from pxr import Ar, Usd
from AdskUsdAssetResolver import (
    CollectAssetPathsFromStage,
    CollectUnresolvedAssetPathsFromStage,
)

stage = Usd.Stage.Open("/path/to/scene.usda")

# List every asset path on the stage with resolution context
for info in CollectAssetPathsFromStage(stage):
    status = "resolved" if info.resolved else "unresolved"
    print(
        f"{info.primPath}.{info.attrName} [{info.sourceType}]: "
        f"{info.originalPath} -> {info.resolvedPath} ({status})"
    )

    if not info.resolved:
        print(f"  Reason: {info}")
        details = info.resolutionDetails
        for token in details.tokens:
            print(f"  token {token.token} ({token.type}): {token.value!r}")
        if details.searchPath:
            print(f"  search path tried: {details.searchPath}")
        if details.remapMatch or details.regexMatch:
            print(f"  remap={details.remapMatch}, regex={details.regexMatch}")

# Map unresolved authored paths to a diagnostic string
for authored_path, details in CollectUnresolvedAssetPathsFromStage(stage).items():
    print(f"Unresolved: {authored_path}\n  {details}")
```

Ensure the Adsk USD Asset Resolver plugin is loaded and runtime paths are configured. See [Runtime setup](runtime.md).

### C++

```cpp
#include <AdskUsdAssetResolver/CollectAssetPathsFromStage.h>

pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("/path/to/scene.usda");
auto paths = Adsk::UsdAssetResolver::UsdUtilsCollectAssetPathsFromStage(stage);

for (const auto& info : paths) {
    std::cout << info.primPath << " " << info.attrName << ": "
              << info.originalPath << " -> " << info.resolvedPath << "\n";
}
```

## Caching

The resolver provides optional caches to avoid repeating expensive work.

### Resolved path cache

When enabled, the resolver stores successful `input path → resolved path` lookups in an in-memory map. This cache is **off by default** (`UseResolvedPathCache()` returns `False` until you turn it on).

Enable it when resolving the same asset paths repeatedly in a stable context—for example during batch processing or after warming a cache from disk:

```python
from pxr import Ar
from AdskUsdAssetResolver import Resolver, ExportResolvedPathCacheToFile, ImportResolvedPathCacheFromFile

resolver = Ar.GetUnderlyingResolver()
resolver.SetUseResolvedPathCache(True)

# Optional: save or restore a cache between sessions
ExportResolvedPathCacheToFile("/path/to/resolved_cache.txt")
ImportResolvedPathCacheFromFile("/path/to/resolved_cache.txt")
```

Call `ClearResolvedPathCache()` when resolver context changes (token mappings, search paths, remapping rules) or when using dynamic tokens whose values must be recomputed on each resolve. Entries are keyed by the authored path string only, not by the active context.

### Stage asset path cache

`AssetPathInfoCache` (C++) caches the results of `CollectAssetPathsFromStage` per open `UsdStage`. Extensions such as the Asset Path Viewer use this to avoid rescanning unchanged stages. Call `AddStage(stage, force=True)` to refresh after edits, and `RemoveStage(stage)` or `Clear()` when stages close.

## Context data plugins

Besides setting `ADSK_AR_MAPPING_FILE`, you can package resolver configuration as an OpenUSD **resource plugin**. At startup the resolver discovers plugins whose `plugInfo.json` declares `AdskUsdAssetResolverContextData` metadata and loads a bundled `mapping.usda` file.

This is the lightweight option when you only need static tokens, search paths, and remapping rules—no custom C++ or Python code required.

### Layout

```
MyStudioMapping/
  plugInfo.json
  resources/
    mapping.usda
```

### `plugInfo.json`

The plugin `Name` becomes the context data set name exposed through `ContextDataRegistry`.

```json
{
  "Plugins": [
    {
      "Info": {
        "AdskUsdAssetResolverContextData": {}
      },
      "Name": "MyStudioDefaults",
      "Type": "resource",
      "ResourcePath": "resources"
    }
  ]
}
```

| Field | Purpose |
|-------|---------|
| `Info.AdskUsdAssetResolverContextData` | Marks this plugin as an Adsk context data provider |
| `Name` | Context data set name used when activating the plugin |
| `Type` | Must be `resource` for file-based mapping plugins |
| `ResourcePath` | Subdirectory containing `mapping.usda` |

### `resources/mapping.usda`

Use the same `customLayerData` keys documented elsewhere in this file (`adsk_ar_token_mapping_pairs`, `adsk_ar_search_paths`, `adsk_ar_path_mapping_pairs`, `adsk_ar_regex_mapping_pairs`):

```
#usda 1.0
(
    customLayerData = {
        string[] adsk_ar_token_mapping_pairs = [
            "project", "C:/studio/show",
            "version", "v001"
        ]
        string[] adsk_ar_search_paths = [
            "C:/studio/assets"
        ]
    }
)
```

See [`AssetResolver/tests/data/ExtendTestPlugin/`](../AssetResolver/tests/data/ExtendTestPlugin/) for a complete example in the repository.

### Discovery and activation

1. Install the plugin folder where OpenUSD can find it and add that directory to `PXR_PLUGINPATH_NAME` (see [Runtime setup](runtime.md)).
2. On first resolver use, `ContextDataRegistry` loads resource plugins and reads    `resources/mapping.usda` from each.
3. Activate one or more data sets by name. Later entries in the list override earlier ones when    values conflict; built-in `API Mapping` and `Environment Mapping` sets are merged after plugin data unless you reorder them explicitly.

```python
from pxr import Ar
from AdskUsdAssetResolver import ContextDataRegistry

# List discovered data sets (plugin Name values plus built-in sets)
print(ContextDataRegistry.GetAvailableContextData())

ContextDataRegistry.SetActiveContextDataSets([
    "MyStudioDefaults",
])
```

For **programmatic** context data (dynamic tokens, runtime search paths), use a library or Python plugin instead—see [`samples/MyResolverDataSet/`](../samples/MyResolverDataSet/) and [`samples/MyPythonResolverDataSet/`](../samples/MyPythonResolverDataSet/).

## Extension points

- **C++**: subclass resolver hooks and register USD plugins (see `samples/`)
- **Python**: extend via `AdskUsdAssetResolver` bindings and sample Python extension plugin
