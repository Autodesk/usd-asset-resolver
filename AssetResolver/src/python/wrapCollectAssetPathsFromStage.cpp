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
#include <AdskUsdAssetResolver/Resolver.h>

#include <pxr/base/tf/pyEnum.h>
#include <pxr/external/boost/python.hpp>
#include <pxr/external/boost/python/class.hpp>
#include <pxr/external/boost/python/def.hpp>
#include <pxr/pxr.h>

using namespace pxr;
using namespace BOOST_NS;

using namespace Adsk::UsdAssetResolver;

namespace {

TF_REGISTRY_FUNCTION(TfEnum)
{
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Root, "Root");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Reference, "Reference");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Payload, "Payload");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Sublayer, "Sublayer");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Inherit, "Inherit");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Variant, "Variant");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Specialize, "Specialize");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Relocate, "Relocate");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::Unknown, "Unknown");

    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::LayerAuthoredReference, "LayerAuthoredReference");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::LayerAuthoredPayload, "LayerAuthoredPayload");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::LayerAuthoredMetadata, "LayerAuthoredMetadata");
    TF_ADD_ENUM_NAME(UsdUtilsAssetPathSourceType::LayerAuthoredAttribute, "LayerAuthoredAttribute");
}

python::list _UsdUtilsCollectAssetPathsFromStage(const pxr::UsdStageRefPtr& stage)
{
    std::vector<UsdUtilsAssetPathInfo> infoList = UsdUtilsCollectAssetPathsFromStage(stage);
    python::list                       result;
    for (const auto& info : infoList) {
        result.append(info);
    }
    return result;
}

python::dict _CollectUnresolvedAssetPathsFromStage(const pxr::UsdStageRefPtr& stage)
{
    std::vector<UsdUtilsAssetPathInfo> infoList = UsdUtilsCollectAssetPathsFromStage(stage);
    python::dict                       result;
    for (const auto& info : infoList) {
        if (info.resolved) {
            continue;
        }
        result[info.originalPath] = info.to_str();
    }
    return result;
}

} // namespace

void wrapUsdUtilsAssetPathInfo()
{
    TfPyWrapEnum<UsdUtilsAssetPathSourceType>();

    python::class_<UsdUtilsAssetPathInfo>("UsdUtilsAssetPathInfo")
        .def("__str__", &UsdUtilsAssetPathInfo::to_str)
        .def_readonly("fileOrigin", &UsdUtilsAssetPathInfo::fileOrigin)
        .def_readonly("sourceType", &UsdUtilsAssetPathInfo::sourceType)
        .def_readonly("sourceIntroPath", &UsdUtilsAssetPathInfo::sourceIntroPath)
        .def_readonly("primPath", &UsdUtilsAssetPathInfo::primPath)
        .def_readonly("attrName", &UsdUtilsAssetPathInfo::attrName)
        .def_readonly("arrayIndex", &UsdUtilsAssetPathInfo::arrayIndex)
        .def_readonly("originalPath", &UsdUtilsAssetPathInfo::originalPath)
        .def_readonly("evaluatedPath", &UsdUtilsAssetPathInfo::evaluatedPath)
        .def_readonly("resolvedPath", &UsdUtilsAssetPathInfo::resolvedPath)
        .def_readonly("resolved", &UsdUtilsAssetPathInfo::resolved)
        .def_readonly("resolutionDetails", &UsdUtilsAssetPathInfo::resolutionDetails);
    // expose the method UsdUtilsCollectAssetPathsFromStage
    python::def(
        "CollectAssetPathsFromStage",
        &_UsdUtilsCollectAssetPathsFromStage,
        python::args("stage"),
        "Collects asset paths from a USD stage and returns a list of UsdUtilsAssetPathInfo.");

    python::def(
        "CollectUnresolvedAssetPathsFromStage",
        &_CollectUnresolvedAssetPathsFromStage,
        python::args("stage"),
        "Collects unresolved asset paths from a USD stage and returns a dictionary of unresolved "
        "paths and a possible reason the asset path was not resolved.");
}
