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
#include <AdskUsdAssetResolver/CollectAssetPathsFromStage.h>

#include <pxr/pxr.h>
#include <pxr/usd/ar/resolver.h>
#include <pxr/usd/ar/resolverContextBinder.h>
#include <pxr/usd/pcp/composeSite.h>
#include <pxr/usd/pcp/expressionVariables.h>
#include <pxr/usd/pcp/layerStack.h>
#include <pxr/usd/pcp/node.h>
#include <pxr/usd/pcp/primIndex.h>
#include <pxr/usd/pcp/types.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/sdf/layerUtils.h>
#include <pxr/usd/sdf/payload.h>
#include <pxr/usd/sdf/primSpec.h>
#include <pxr/usd/sdf/reference.h>
#include <pxr/usd/sdf/schema.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/sdf/variableExpression.h>
#include <pxr/usd/sdf/variantSetSpec.h>
#include <pxr/usd/sdf/variantSpec.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/resolveInfo.h>
#include <pxr/usd/usd/stage.h>

#include <set>
#include <stack>
#include <unordered_set>
#include <vector>
#include <sstream>

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;

namespace {

static void _SetResolvedFlag(UsdUtilsAssetPathInfo* info)
{
    info->resolved = !info->resolvedPath.empty();
}

/// Dedup key: resolved path wins for logical identity; otherwise full authoring
/// identity so distinct opinions are kept even if unresolved strings match.
static std::string _DedupKey(const UsdUtilsAssetPathInfo& info)
{
    if (!info.resolvedPath.empty()) {
        return std::string("r:") + info.resolvedPath;
    }
    std::string key = "u:";
    key += info.fileOrigin;
    key += '\0';
    key += info.primPath.GetString();
    key += '\0';
    key += info.attrName.GetString();
    key += '\0';
    key += info.originalPath;
    key += '\0';
    key += std::to_string(static_cast<int>(info.sourceType));
    key += '\0';
    key += std::to_string(info.arrayIndex);
    return key;
}

static void _DeduplicateLogicalPaths(std::vector<UsdUtilsAssetPathInfo>* v)
{
    std::unordered_set<std::string>    seen;
    std::vector<UsdUtilsAssetPathInfo> out;
    out.reserve(v->size());
    for (UsdUtilsAssetPathInfo& row : *v) {
        const std::string k = _DedupKey(row);
        if (seen.insert(k).second) {
            out.push_back(std::move(row));
        }
    }
    v->swap(out);
}

static UsdUtilsAssetPathSourceType _PcpArcTypeToSourceType(PcpArcType arcType)
{
    switch (arcType) {
    case PcpArcTypeRoot: return UsdUtilsAssetPathSourceType::Root;
    case PcpArcTypeReference: return UsdUtilsAssetPathSourceType::Reference;
    case PcpArcTypePayload: return UsdUtilsAssetPathSourceType::Payload;
    case PcpArcTypeInherit: return UsdUtilsAssetPathSourceType::Inherit;
    case PcpArcTypeVariant: return UsdUtilsAssetPathSourceType::Variant;
    case PcpArcTypeSpecialize: return UsdUtilsAssetPathSourceType::Specialize;
    case PcpArcTypeRelocate: return UsdUtilsAssetPathSourceType::Relocate;
    default: return UsdUtilsAssetPathSourceType::Unknown;
    }
}

static std::string _GetFileOrigin(const UsdResolveInfo& resolveInfo)
{
    const PcpNodeRef node = resolveInfo.GetNode();
    if (!node) {
        return std::string();
    }
    const PcpLayerStackRefPtr& layerStack = node.GetLayerStack();
    if (!layerStack) {
        return std::string();
    }
    const PcpLayerStackIdentifier& id = layerStack->GetIdentifier();
    if (!id.rootLayer) {
        return std::string();
    }
    return id.rootLayer->GetIdentifier();
}

static void _FillSourceInfo(const UsdResolveInfo& resolveInfo, UsdUtilsAssetPathInfo* info)
{
    const PcpNodeRef node = resolveInfo.GetNode();
    if (!node) {
        info->sourceType = UsdUtilsAssetPathSourceType::Unknown;
        return;
    }
    info->sourceType = _PcpArcTypeToSourceType(node.GetArcType());
    info->sourceIntroPath = (node.GetArcType() != PcpArcTypeRoot) ? node.GetIntroPath() : SdfPath();
}

/// Resolve an authored asset path using the given anchor layer and expression
/// variables, with the resolver context bound (e.g. from the stage).
#if !defined(PXR_VERSION) || PXR_VERSION < 2511
// OpenUSD 24.11 and older: no SdfResolveAssetPaths; evaluate expression
// manually then anchor and resolve.
void UsdUtils_CollectResolveAuthoredPath(
    const SdfLayerHandle&    anchorLayer,
    const VtDictionary&      exprVars,
    const ArResolverContext& resolverContext,
    const std::string&       authoredPath,
    std::string*             evaluatedPath,
    std::string*             resolvedPath)
{
    if (authoredPath.empty()) {
        return;
    }
    ArResolverContextBinder binder(resolverContext);
    std::string             pathToResolve = authoredPath;
    if (SdfVariableExpression::IsExpression(authoredPath)) {
        SdfVariableExpression::Result r
            = SdfVariableExpression(authoredPath).EvaluateTyped<std::string>(exprVars);
        if (!r.errors.empty() || !r.value.IsHolding<std::string>()) {
            return;
        }
        pathToResolve = r.value.UncheckedGet<std::string>();
        *evaluatedPath = pathToResolve;
    }
    const std::string anchored = SdfComputeAssetPathRelativeToLayer(anchorLayer, pathToResolve);
    if (!anchored.empty()) {
        *resolvedPath = ArGetResolver().Resolve(anchored);
    }
}
#else
void UsdUtils_CollectResolveAuthoredPath(
    const SdfLayerHandle&    anchorLayer,
    const VtDictionary&      exprVars,
    const ArResolverContext& resolverContext,
    const std::string&       authoredPath,
    std::string*             evaluatedPath,
    std::string*             resolvedPath)
{
    if (authoredPath.empty()) {
        return;
    }
    ArResolverContextBinder  binder(resolverContext);
    SdfAssetPath             ap(authoredPath);
    std::vector<std::string> errors;
    SdfResolveAssetPaths(anchorLayer, exprVars, TfSpan<SdfAssetPath>(&ap, 1), &errors);
    *evaluatedPath = ap.GetEvaluatedPath();
    *resolvedPath = ap.GetResolvedPath();
}
#endif

static void _ResolveAuthoredPath(
    const SdfLayerHandle&    anchorLayer,
    const VtDictionary&      exprVars,
    const ArResolverContext& resolverContext,
    const std::string&       authoredPath,
    std::string*             evaluatedPath,
    std::string*             resolvedPath)
{
    UsdUtils_CollectResolveAuthoredPath(
        anchorLayer, exprVars, resolverContext, authoredPath, evaluatedPath, resolvedPath);
}

static void _CollectReferencesAndPayloads(
    const UsdPrim&                      prim,
    const UsdStageRefPtr&               stage,
    std::set<PcpLayerStackRefPtr>*      seenLayerStacks,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    const PcpPrimIndex& primIndex = prim.GetPrimIndex();
    if (!primIndex.IsValid()) {
        return;
    }
    const SdfPath           primPath = prim.GetPath();
    const ArResolverContext resolverContext = stage->GetPathResolverContext();

    for (const PcpNodeRef& node : primIndex.GetNodeRange()) {
        const PcpLayerStackRefPtr& layerStack = node.GetLayerStack();
        if (!layerStack) {
            continue;
        }
        seenLayerStacks->insert(layerStack);
        const VtDictionary& exprVars = layerStack->GetExpressionVariables().GetVariables();

        // References
        SdfReferenceVector refs;
        PcpArcInfoVector   refInfo;
        PcpComposeSiteReferences(node, &refs, &refInfo);
        for (size_t i = 0; i < refs.size(); ++i) {
            const std::string& authored = refs[i].GetAssetPath();
            if (authored.empty()) {
                continue;
            }
            const PcpArcInfo& arcInfo = refInfo[i];
            SdfLayerHandle    anchorLayer = arcInfo.sourceLayer;
            if (!anchorLayer) {
                anchorLayer = layerStack->GetIdentifier().rootLayer;
            }
            UsdUtilsAssetPathInfo info;
            info.primPath = primPath;
            info.sourceIntroPath = primPath;
            info.sourceType = UsdUtilsAssetPathSourceType::Reference;
            info.arrayIndex = static_cast<int>(i);
            info.fileOrigin = arcInfo.sourceLayer
                ? arcInfo.sourceLayer->GetIdentifier()
                : (anchorLayer ? anchorLayer->GetIdentifier() : std::string());
            info.originalPath = authored;
            if (anchorLayer) {
                _ResolveAuthoredPath(
                    anchorLayer,
                    exprVars,
                    resolverContext,
                    authored,
                    &info.evaluatedPath,
                    &info.resolvedPath);
            }
            _SetResolvedFlag(&info);
            out->push_back(std::move(info));
        }

        // Payloads
        SdfPayloadVector payloads;
        PcpArcInfoVector payloadInfo;
        PcpComposeSitePayloads(node, &payloads, &payloadInfo);
        for (size_t i = 0; i < payloads.size(); ++i) {
            const std::string& authored = payloads[i].GetAssetPath();
            if (authored.empty()) {
                continue;
            }
            const PcpArcInfo& arcInfo = payloadInfo[i];
            SdfLayerHandle    anchorLayer = arcInfo.sourceLayer;
            if (!anchorLayer) {
                anchorLayer = layerStack->GetIdentifier().rootLayer;
            }
            UsdUtilsAssetPathInfo info;
            info.primPath = primPath;
            info.sourceIntroPath = primPath;
            info.sourceType = UsdUtilsAssetPathSourceType::Payload;
            info.arrayIndex = static_cast<int>(i);
            info.fileOrigin = arcInfo.sourceLayer
                ? arcInfo.sourceLayer->GetIdentifier()
                : (anchorLayer ? anchorLayer->GetIdentifier() : std::string());
            info.originalPath = authored;
            if (anchorLayer) {
                _ResolveAuthoredPath(
                    anchorLayer,
                    exprVars,
                    resolverContext,
                    authored,
                    &info.evaluatedPath,
                    &info.resolvedPath);
            }
            _SetResolvedFlag(&info);
            out->push_back(std::move(info));
        }
    }
}

static void _GatherUniqueEncounteredLayers(
    const std::set<PcpLayerStackRefPtr>& layerStacks,
    const UsdStageRefPtr&                stage,
    std::vector<SdfLayerHandle>*         out)
{
    std::set<const void*> seen;

    // Use GetUsedLayers() to pick up every layer the composed scene depends
    // on (root + sublayers + session + references + loaded payloads, etc.)
    // rather than just the stage's own layer stack.
    if (stage) {
        for (const SdfLayerHandle& layer : stage->GetUsedLayers()) {
            if (!layer) {
                continue;
            }
            if (seen.insert(layer.GetUniqueIdentifier()).second) {
                out->push_back(layer);
            }
        }
    }

    for (const PcpLayerStackRefPtr& layerStack : layerStacks) {
        if (!layerStack) {
            continue;
        }
        for (const SdfLayerHandle& layer : layerStack->GetLayers()) {
            if (!layer) {
                continue;
            }
            if (seen.insert(layer.GetUniqueIdentifier()).second) {
                out->push_back(layer);
            }
        }
    }
}

static bool _SdfVtValueHoldsAssetPaths(const VtValue& val)
{
    return val.IsHolding<SdfAssetPath>() || val.IsHolding<VtArray<SdfAssetPath>>()
        || val.IsHolding<VtDictionary>();
}

static bool _ShouldFilterLayerMetadataKey(const std::string& keyPath)
{
    return keyPath == "assetInfo:identifier";
}

static void _AddLayerAuthoredAssetRecord(
    const SdfLayerHandle&               layer,
    const VtDictionary&                 exprVars,
    const ArResolverContext&            resolverContext,
    const SdfPath&                      sdfPath,
    UsdUtilsAssetPathSourceType         sourceType,
    const TfToken&                      fieldName,
    int                                 arrayIndex,
    const std::string&                  authored,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    if (authored.empty()) {
        return;
    }
    UsdUtilsAssetPathInfo info;
    info.primPath = sdfPath;
    info.attrName = fieldName;
    info.sourceType = sourceType;
    info.arrayIndex = arrayIndex;
    info.fileOrigin = layer->GetIdentifier();
    info.originalPath = authored;
    _ResolveAuthoredPath(
        layer, exprVars, resolverContext, authored, &info.evaluatedPath, &info.resolvedPath);
    _SetResolvedFlag(&info);
    out->push_back(std::move(info));
}

static void _WalkLayerMetadataVtValue(
    const SdfLayerHandle&               layer,
    const VtDictionary&                 exprVars,
    const ArResolverContext&            resolverContext,
    const SdfPath&                      primPath,
    const std::string&                  keyPath,
    const VtValue&                      val,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    if (_ShouldFilterLayerMetadataKey(keyPath)) {
        return;
    }
    if (val.IsHolding<SdfAssetPath>()) {
        const SdfAssetPath& ap = val.UncheckedGet<SdfAssetPath>();
        if (!ap.GetAssetPath().empty()) {
            _AddLayerAuthoredAssetRecord(
                layer,
                exprVars,
                resolverContext,
                primPath,
                UsdUtilsAssetPathSourceType::LayerAuthoredMetadata,
                TfToken(keyPath),
                -1,
                ap.GetAssetPath(),
                out);
        }
        return;
    }
    if (val.IsHolding<VtArray<SdfAssetPath>>()) {
        const VtArray<SdfAssetPath>& arr = val.UncheckedGet<VtArray<SdfAssetPath>>();
        int                          idx = 0;
        for (const SdfAssetPath& ap : arr) {
            if (!ap.GetAssetPath().empty()) {
                _AddLayerAuthoredAssetRecord(
                    layer,
                    exprVars,
                    resolverContext,
                    primPath,
                    UsdUtilsAssetPathSourceType::LayerAuthoredMetadata,
                    TfToken(keyPath),
                    idx,
                    ap.GetAssetPath(),
                    out);
            }
            ++idx;
        }
        return;
    }
    if (val.IsHolding<VtDictionary>()) {
        const VtDictionary& dict = val.UncheckedGet<VtDictionary>();
        for (const auto& p : dict) {
            const std::string subKey = keyPath.empty() ? p.first : keyPath + ':' + p.first;
            _WalkLayerMetadataVtValue(
                layer, exprVars, resolverContext, primPath, subKey, p.second, out);
        }
    }
}

static void _ProcessLayerPrimMetadata(
    const SdfLayerHandle&               layer,
    const VtDictionary&                 exprVars,
    const ArResolverContext&            resolverContext,
    const SdfPrimSpecHandle&            primSpec,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    for (const TfToken& infoKey : primSpec->GetMetaDataInfoKeys()) {
        VtValue value = primSpec->GetInfo(infoKey);
        if (!_SdfVtValueHoldsAssetPaths(value)) {
            continue;
        }
        _WalkLayerMetadataVtValue(
            layer, exprVars, resolverContext, primSpec->GetPath(), infoKey.GetString(), value, out);
    }
}

static void _ProcessLayerPrimReferences(
    const SdfLayerHandle&               layer,
    const VtDictionary&                 exprVars,
    const ArResolverContext&            resolverContext,
    const SdfPrimSpecHandle&            primSpec,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    SdfReferencesProxy references = primSpec->GetReferenceList();
    if (!references.HasKeys()) {
        return;
    }
    int i = 0;
    for (const SdfReference& ref : references.GetAppliedItems()) {
        const std::string& ap = ref.GetAssetPath();
        if (!ap.empty()) {
            _AddLayerAuthoredAssetRecord(
                layer,
                exprVars,
                resolverContext,
                primSpec->GetPath(),
                UsdUtilsAssetPathSourceType::LayerAuthoredReference,
                TfToken(),
                i,
                ap,
                out);
        }
        ++i;
    }
}

static void _ProcessLayerPrimPayloads(
    const SdfLayerHandle&               layer,
    const VtDictionary&                 exprVars,
    const ArResolverContext&            resolverContext,
    const SdfPrimSpecHandle&            primSpec,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    SdfPayloadsProxy payloads = primSpec->GetPayloadList();
    if (!payloads.HasKeys()) {
        return;
    }
    int i = 0;
    for (const SdfPayload& payload : payloads.GetAppliedItems()) {
        const std::string& ap = payload.GetAssetPath();
        if (!ap.empty()) {
            _AddLayerAuthoredAssetRecord(
                layer,
                exprVars,
                resolverContext,
                primSpec->GetPath(),
                UsdUtilsAssetPathSourceType::LayerAuthoredPayload,
                TfToken(),
                i,
                ap,
                out);
        }
        ++i;
    }
}

static void _ProcessLayerPrimProperties(
    const SdfLayerHandle&               layer,
    const VtDictionary&                 exprVars,
    const ArResolverContext&            resolverContext,
    const SdfPrimSpecHandle&            primSpec,
    UsdTimeCode                         time,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    const VtValue propertyNames = primSpec->GetField(SdfChildrenKeys->PropertyChildren);
    if (!propertyNames.IsHolding<std::vector<TfToken>>()) {
        return;
    }
    for (const TfToken& name : propertyNames.UncheckedGet<std::vector<TfToken>>()) {
        const SdfPath propPath = primSpec->GetPath().AppendProperty(name);

        for (const TfToken& infoKey : layer->ListFields(propPath)) {
            if (infoKey == SdfFieldKeys->Default || infoKey == SdfFieldKeys->TimeSamples) {
                continue;
            }
            VtValue value = layer->GetField(propPath, infoKey);
            if (!_SdfVtValueHoldsAssetPaths(value)) {
                continue;
            }
            // Keep primPath as the owning prim; disambiguate property metadata keys.
            const std::string metaKey = name.GetString() + ':' + infoKey.GetString();
            _WalkLayerMetadataVtValue(
                layer, exprVars, resolverContext, primSpec->GetPath(), metaKey, value, out);
        }

        const VtValue vtTypeName = layer->GetField(propPath, SdfFieldKeys->TypeName);
        if (!vtTypeName.IsHolding<TfToken>()) {
            continue;
        }
        const TfToken typeName = vtTypeName.UncheckedGet<TfToken>();
        if (typeName != SdfValueTypeNames->Asset && typeName != SdfValueTypeNames->AssetArray) {
            continue;
        }

        VtValue assetValue;
        if (time.IsDefault()) {
            assetValue = layer->GetField(propPath, SdfFieldKeys->Default);
        } else {
            if (!layer->QueryTimeSample(propPath, time.GetValue(), &assetValue)) {
                assetValue = layer->GetField(propPath, SdfFieldKeys->Default);
            }
        }

        if (assetValue.IsHolding<SdfAssetPath>()) {
            const SdfAssetPath& ap = assetValue.UncheckedGet<SdfAssetPath>();
            if (!ap.GetAssetPath().empty()) {
                _AddLayerAuthoredAssetRecord(
                    layer,
                    exprVars,
                    resolverContext,
                    propPath.GetPrimPath(),
                    UsdUtilsAssetPathSourceType::LayerAuthoredAttribute,
                    name,
                    -1,
                    ap.GetAssetPath(),
                    out);
            }
        } else if (assetValue.IsHolding<VtArray<SdfAssetPath>>()) {
            const VtArray<SdfAssetPath>& arr = assetValue.UncheckedGet<VtArray<SdfAssetPath>>();
            int                          idx = 0;
            for (const SdfAssetPath& ap : arr) {
                if (!ap.GetAssetPath().empty()) {
                    _AddLayerAuthoredAssetRecord(
                        layer,
                        exprVars,
                        resolverContext,
                        propPath.GetPrimPath(),
                        UsdUtilsAssetPathSourceType::LayerAuthoredAttribute,
                        name,
                        idx,
                        ap.GetAssetPath(),
                        out);
                }
                ++idx;
            }
        }
    }
}

static void _CollectSublayersForEncounteredLayers(
    const std::vector<SdfLayerHandle>&  layers,
    const UsdStageRefPtr&               stage,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    const ArResolverContext resolverContext = stage->GetPathResolverContext();

    for (const SdfLayerHandle& layer : layers) {
        if (!layer) {
            continue;
        }
        const VtDictionary             exprVars = layer->GetExpressionVariables();
        const std::vector<std::string> sublayerPaths = layer->GetSubLayerPaths();
        for (size_t i = 0; i < sublayerPaths.size(); ++i) {
            const std::string& authored = sublayerPaths[i];
            if (authored.empty()) {
                continue;
            }
            UsdUtilsAssetPathInfo info;
            info.primPath = SdfPath::AbsoluteRootPath();
            info.sourceType = UsdUtilsAssetPathSourceType::Sublayer;
            info.arrayIndex = static_cast<int>(i);
            info.fileOrigin = layer->GetIdentifier();
            info.originalPath = authored;
            _ResolveAuthoredPath(
                layer,
                exprVars,
                resolverContext,
                authored,
                &info.evaluatedPath,
                &info.resolvedPath);
            _SetResolvedFlag(&info);
            out->push_back(std::move(info));
        }
    }
}

static void _CollectAuthoredAssetPathsInEncounteredLayers(
    const std::vector<SdfLayerHandle>&  layers,
    const UsdStageRefPtr&               stage,
    UsdTimeCode                         time,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    const ArResolverContext resolverContext = stage->GetPathResolverContext();

    for (const SdfLayerHandle& layer : layers) {
        if (!layer) {
            continue;
        }
        const VtDictionary exprVars = layer->GetExpressionVariables();

        std::stack<SdfPrimSpecHandle> dfs;
        dfs.push(layer->GetPseudoRoot());

        while (!dfs.empty()) {
            SdfPrimSpecHandle curr = dfs.top();
            dfs.pop();
            if (!curr) continue;

            _ProcessLayerPrimMetadata(layer, exprVars, resolverContext, curr, out);

            if (curr != layer->GetPseudoRoot()) {
                _ProcessLayerPrimPayloads(layer, exprVars, resolverContext, curr, out);
                _ProcessLayerPrimReferences(layer, exprVars, resolverContext, curr, out);
                _ProcessLayerPrimProperties(layer, exprVars, resolverContext, curr, time, out);
            }

            if (curr->GetVariantSets()) {
                for (const auto& variantNameAndSet : curr->GetVariantSets()) {
                    const SdfVariantSetSpecHandle& vset = variantNameAndSet.second;
                    if (!vset) {
                        continue;
                    }
                    for (const SdfVariantSpecHandle& variantSpec : vset->GetVariantList()) {
                        if (variantSpec) {
                            dfs.push(variantSpec->GetPrimSpec());
                        }
                    }
                }
            }

            for (const SdfPrimSpecHandle& child : curr->GetNameChildren()) {
                dfs.push(child);
            }
        }
    }
}

static void _CollectFromAssetAttr(
    const UsdAttribute&                 attr,
    const SdfPath&                      primPath,
    const UsdUtilsAssetPathInfo&        templateInfo,
    UsdTimeCode                         time,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    SdfAssetPath ap;
    if (!attr.Get(&ap, time)) {
        return;
    }
    if (ap.GetAssetPath().empty()) {
        return;
    }
    UsdUtilsAssetPathInfo info = templateInfo;
    info.primPath = primPath;
    info.attrName = attr.GetName();
    info.arrayIndex = -1;
#if !defined(PXR_VERSION) || PXR_VERSION < 2511
    // OpenUSD 24.11 and older: SdfAssetPath has only GetAssetPath() and GetResolvedPath()
    info.originalPath = ap.GetAssetPath();
    info.resolvedPath = ap.GetResolvedPath();
#else
    info.originalPath = ap.GetAuthoredPath();
    info.evaluatedPath = ap.GetEvaluatedPath();
    info.resolvedPath = ap.GetResolvedPath();
#endif
    _SetResolvedFlag(&info);
    out->push_back(std::move(info));
}

static void _CollectFromAssetArrayAttr(
    const UsdAttribute&                 attr,
    const SdfPath&                      primPath,
    const UsdUtilsAssetPathInfo&        templateInfo,
    UsdTimeCode                         time,
    std::vector<UsdUtilsAssetPathInfo>* out)
{
    VtArray<SdfAssetPath> arr;
    if (!attr.Get(&arr, time) || arr.empty()) {
        return;
    }
    UsdUtilsAssetPathInfo info = templateInfo;
    info.primPath = primPath;
    info.attrName = attr.GetName();
    info.arrayIndex = 0;
    for (const SdfAssetPath& ap : arr) {
        if (!ap.GetAssetPath().empty()) {
#if !defined(PXR_VERSION) || PXR_VERSION < 2511
            info.originalPath = ap.GetAssetPath();
            info.resolvedPath = ap.GetResolvedPath();
#else
            info.originalPath = ap.GetAuthoredPath();
            info.evaluatedPath = ap.GetEvaluatedPath();
            info.resolvedPath = ap.GetResolvedPath();
#endif
            _SetResolvedFlag(&info);
            out->push_back(info);
        }
        ++info.arrayIndex;
    }
}

void _RefineResolvedPaths(const UsdStageRefPtr& stage, std::vector<UsdUtilsAssetPathInfo>& infos)
{
    const ArResolverContext resolverContext = stage->GetPathResolverContext();
    auto&                   underlyingResolver = ArGetUnderlyingResolver();
    Resolver*      resolver = dynamic_cast<Resolver*>(&underlyingResolver);
    if (!resolver) {
        // if the resolver involved is not an AdskUsdAssetResolver, we cannot get the details on how
        // the path was resolved, so we skip refinement.
        return;
    }
    for (UsdUtilsAssetPathInfo& info : infos) {
        if (!info.resolved) {
            info.resolvedPath = resolver->ResolveWithDetails(
                info.evaluatedPath.empty() ? info.originalPath : info.evaluatedPath,
                resolverContext,
                info.resolutionDetails);
        }
    }
}

} // anonymous namespace

namespace Adsk {
namespace UsdAssetResolver {

std::string UsdUtilsAssetPathInfo::to_str() const
{
    if (resolved) {
        return "Asset Path was properly resolved.";
    }
    const auto&       details = resolutionDetails;
    bool              tokenIssueFound = false;
    std::stringstream tokenIssues;
    for (const auto& tokenInfo : details.tokens) {
        if (tokenInfo.value.empty()) {
            tokenIssueFound = true;
            tokenIssues
                << (tokenInfo.type == ResolveDetailsInfo::TokenInfo::Type::Regular
                        ? " Regular"
                        : " Environment Variable")
                << " token '" << tokenInfo.token << "' with no matching value.\n";
        }
    }

    std::stringstream errorMessage;
    if (tokenIssueFound) {
        errorMessage << "Asset path could not be resolved due to missing token values.\n"
                     << tokenIssues.str();
    } else {
        errorMessage << "Asset path could not be resolved."
                     << (details.tokens.empty()
                             ? "" // do not mention tokens if there are none at all
                             : "No token issues found, but asset path "
                               "could not be resolved.")
                     << " Might be a search path issue.\n";
    }
    errorMessage << " Asset Path was resolved up to this path '" << resolvedPath << "'";
    return errorMessage.str();
}

std::vector<UsdUtilsAssetPathInfo> UsdUtilsCollectAssetPaths(
    const UsdStageRefPtr&                  stage,
    const UsdUtilsCollectAssetPathsParams& params)
{
    std::vector<UsdUtilsAssetPathInfo> result;
    if (!stage) {
        return result;
    }

    const SdfValueTypeName assetType = SdfValueTypeNames->Asset;
    const SdfValueTypeName assetArrayType = SdfValueTypeNames->AssetArray;

    std::set<PcpLayerStackRefPtr> seenLayerStacks;

    // UsdPrimDefaultPredicate includes UsdPrimIsLoaded, which silently skips
    // prims whose payloads are not loaded. Drop that filter so payload and
    // reference arcs are still discovered on unloaded prims.
    const auto traversePred = UsdPrimIsActive && UsdPrimIsDefined && !UsdPrimIsAbstract;
    for (UsdPrim prim : stage->Traverse(traversePred)) {
        for (const UsdAttribute& attr : prim.GetAttributes()) {
            const SdfValueTypeName typeName = attr.GetTypeName();
            if (typeName != assetType && typeName != assetArrayType) {
                continue;
            }

            UsdResolveInfo        resolveInfo = attr.GetResolveInfo();
            UsdUtilsAssetPathInfo templateInfo;
            templateInfo.fileOrigin = _GetFileOrigin(resolveInfo);
            _FillSourceInfo(resolveInfo, &templateInfo);

            if (typeName == assetType) {
                _CollectFromAssetAttr(attr, prim.GetPath(), templateInfo, params.time, &result);
            } else {
                _CollectFromAssetArrayAttr(
                    attr, prim.GetPath(), templateInfo, params.time, &result);
            }
        }

        _CollectReferencesAndPayloads(prim, stage, &seenLayerStacks, &result);
    }

    std::vector<SdfLayerHandle> encounteredLayers;
    _GatherUniqueEncounteredLayers(seenLayerStacks, stage, &encounteredLayers);
    _CollectSublayersForEncounteredLayers(encounteredLayers, stage, &result);
    _CollectAuthoredAssetPathsInEncounteredLayers(encounteredLayers, stage, params.time, &result);

    if (params.deduplicateLogicalPaths) {
        _DeduplicateLogicalPaths(&result);
    }

    _RefineResolvedPaths(stage, result);

    return result;
}

std::vector<UsdUtilsAssetPathInfo> UsdUtilsCollectAssetPathsFromStage(const UsdStageRefPtr& stage)
{
    return UsdUtilsCollectAssetPaths(stage, UsdUtilsCollectAssetPathsParams());
}

} // namespace UsdAssetResolver
} // namespace Adsk
