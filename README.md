![Autodesk Asset Resolver for OpenUSD](doc/images/header.png)

# Autodesk Asset Resolver for OpenUSD

**adsk-usd-asset-resolver** is an [OpenUSD](https://openusd.org/) asset resolver plugin for studio pipelines. It extends USD’s default `ArResolver` with configurable token mapping, search paths, remapping rules, and URI handling—so tools can resolve assets using pipeline conventions instead of only literal file paths.

The resolver ships as a USD plugin with **C++ and Python APIs**, optional Qt-based extensions, and sample plugins you can use as starting points.

## Features

- Resolve assets relative to project or stage context
- Token mapping from config files (Maya-style `<PATH>` patterns)
- Environment variable substitution in asset paths
- Custom URI resolvers and path remapping
- Configurable search paths and rules-based mapping
- Full **C++** and **Python** extension APIs
- Optional **Asset Resolver Extensions** (settings UI, asset path viewer, and related tooling)

For configuration details, token mapping file formats, and remapping examples, see [Resolver features and configuration](doc/features.md).

## Additional information

- [Building](doc/build.md)
- [Runtime setup](doc/runtime.md)
- [Resolver features and configuration](doc/features.md)
- [Developer guide](doc/developer.md)
- [Samples](samples/)
- [Contributing](doc/CONTRIBUTING.md)
- [Security](SECURITY.md)

## Building

Everything needed to build usd-asset-resolver is provided in the form of source.  Unit tests are provided and can be optionally built and executed using google tests. Full details on how to build and test usd-asset-resolver can be found in the [build documentation](doc/build.md).

## Contributions

We welcome your contributions to enhance and extend the tool set.  Please visit the [contributions](doc/CONTRIBUTING.md) page for further information.

## Security

We take security seriously at Autodesk and the same goes for our open source contributions.  Our guidelines are documented [here](SECURITY.md)