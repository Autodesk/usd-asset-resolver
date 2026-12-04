//
// Copyright 2025 Autodesk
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
#include <AdskUsdAssetResolver/Notice.h>

#include <pxr/base/tf/type.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdUtils/stageCache.h>
#include <pxr/usd/sdf/layer.h>

PXR_NAMESPACE_USING_DIRECTIVE

TF_REGISTRY_FUNCTION(TfType)
{
    TfType::Define<Adsk::UsdAssetResolver::ArContextDataChanged, TfType::Bases<TfNotice>>();
    TfType::Define<Adsk::UsdAssetResolver::ArContextDataChangeCompleted, TfType::Bases<TfNotice>>();
}

namespace Adsk {
namespace UsdAssetResolver {

static std::atomic<int> preventNotification = 0;

ArContextDataChanged::ArContextDataChanged(const ContextDataType& type)
    : m_type(type)
{
}

ArContextDataChanged::~ArContextDataChanged() = default;

ArContextDataChangeCompleted::ArContextDataChangeCompleted() = default;
ArContextDataChangeCompleted::~ArContextDataChangeCompleted() = default;

void SendContextDataChanged(const ContextDataType& type)
{
    if (!preventNotification) {
        ArContextDataChanged(type).Send();

        // guard against re-entrant calls triggered during stage reload
        // (e.g. TokenValueEvaluator callbacks or Python registered data sets that mutate context data)
        PreventContextDataChangedNotification blockReentrantReloads;
        // brute force reload all stages to ensure they are using the latest context data
        // TODO: we should find a better way to do this (identify layers/ref requiring reload)
        auto stages = PXR_NS::UsdUtilsStageCache::Get().GetAllStages();
        for (auto& stage : stages) {
            if (stage) {
                // clear sublayers to force reload of layers (for example, search paths might change
                // or be removed from context data settings but already loaded layers could still
                // reference them)
                PXR_NS::SdfLayerHandle rootLayer = stage->GetRootLayer();
                if (rootLayer) {
                    // TODO: we should only remove sublayers that reference context data
                    rootLayer->GetSubLayerPaths().clear();
                }
                stage->Reload();
            }
        }
        ArContextDataChangeCompleted().Send();
    }
}

PreventContextDataChangedNotification::PreventContextDataChangedNotification()
{
    preventNotification++;
}

PreventContextDataChangedNotification::~PreventContextDataChangedNotification()
{
    preventNotification--;
}

} // namespace UsdAssetResolver
} // namespace Adsk