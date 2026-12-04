//
// Copyright 2026 Autodesk
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//

#ifndef ADSK_USD_ASSET_RESOLVER_COLLECT_ASSET_PATHS_FROM_STAGE_H
#define ADSK_USD_ASSET_RESOLVER_COLLECT_ASSET_PATHS_FROM_STAGE_H

/// Utility to traverse a UsdStage and collect all asset path values from
/// asset-valued attributes, with file origin, prim path, original (authored)
/// path, and resolved path. Expression variables are resolved by the stage
/// when retrieving values.
///
/// For PXR_VERSION < 2511 (e.g. OpenUSD 24.11), SdfResolveAssetPaths and
/// SdfAssetPath::GetEvaluatedPath/GetAuthoredPath are not available; we use
/// a fallback (SdfVariableExpression + SdfComputeAssetPathRelativeToLayer + Ar).
#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>
#include <AdskUsdAssetResolver/Resolver.h>

#include <pxr/base/tf/token.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/stage.h>

#include <string>
#include <vector>

namespace Adsk {
namespace UsdAssetResolver {

/// Where the asset path was introduced for composed-stage attributes and arcs.
enum class UsdUtilsAssetPathSourceType
{
    Root,       ///< Root layer stack (local or sublayers).
    Reference,  ///< Reference arc (prim index).
    Payload,    ///< Payload arc (prim index).
    Sublayer,   ///< Sublayer path on a loaded layer (\c GetSubLayerPaths).
    Inherit,    ///< Inherit arc.
    Variant,    ///< Variant arc.
    Specialize, ///< Specialize arc.
    Relocate,   ///< Relocate arc.
    Unknown,    ///< Could not determine (e.g. no resolve info).
    /// Authored on an \c SdfPrimSpec in a loaded layer (layer stack walk).
    LayerAuthoredReference,
    LayerAuthoredPayload,
    LayerAuthoredMetadata,
    LayerAuthoredAttribute,
};

/// Parameters for \c UsdUtilsCollectAssetPaths.
struct UsdUtilsCollectAssetPathsParams
{
    /// Time at which to sample \c Asset / \c AssetArray opinions on the
    /// composed stage and in layer specs (time samples). Default() uses
    /// default opinions (not a particular numeric sample).
    pxr::UsdTimeCode time = pxr::UsdTimeCode::Default();

    /// If true, merge rows that describe the same logical asset: same
    /// non-empty \c resolvedPath, or the same unresolved \c originalPath with
    /// the same \c fileOrigin / \c primPath / \c attrName / \c sourceType /
    /// \c arrayIndex authoring identity. The first occurrence is kept.
    bool deduplicateLogicalPaths = true;
};

/// One discovered asset path and its resolution context.
struct UsdUtilsAssetPathInfo
{
    /// Compositional or layer identifier for "where this came from" (e.g. root
    /// of the layer stack for composed attrs, or authoring layer id for Sdf).
    std::string                 fileOrigin;
    UsdUtilsAssetPathSourceType sourceType = UsdUtilsAssetPathSourceType::Unknown;
    /// Prim where a composition arc applies (empty for root / sublayers).
    pxr::SdfPath sourceIntroPath;
    /// Prim path of the opinion (composed path or Sdf prim path).
    pxr::SdfPath primPath;
    /// Property or metadata key (empty for refs/payloads/sublayers).
    pxr::TfToken attrName;
    int          arrayIndex = -1;
    std::string  originalPath;
    std::string  evaluatedPath;
    std::string  resolvedPath;
    bool         resolved = false;
    // Detailed info from AdskResolverContext::Resolve, if available (e.g. for error reporting).
    ResolveDetailsInfo resolutionDetails;

    ADSKUSDASSETRESOLVER_EXPORT std::string to_str() const;
};

/// Collects asset paths from \p stage per \p params. Uses only public USD
/// headers; implementation does not depend on private usdUtils sources.
ADSKUSDASSETRESOLVER_EXPORT
std::vector<UsdUtilsAssetPathInfo> UsdUtilsCollectAssetPaths(
    const pxr::UsdStageRefPtr&             stage,
    const UsdUtilsCollectAssetPathsParams& params);

/// Equivalent to \c UsdUtilsCollectAssetPaths(stage, {}).
ADSKUSDASSETRESOLVER_EXPORT
std::vector<UsdUtilsAssetPathInfo>
UsdUtilsCollectAssetPathsFromStage(const pxr::UsdStageRefPtr& stage);

} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_COLLECT_ASSET_PATHS_FROM_STAGE_H
