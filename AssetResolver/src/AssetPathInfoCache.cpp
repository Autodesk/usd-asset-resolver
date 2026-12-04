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

#include <AdskUsdAssetResolver/AssetPathInfoCache.h>

namespace Adsk {
namespace UsdAssetResolver {

void AssetPathInfoCache::Clear() { m_cache.clear(); }

bool AssetPathInfoCache::RemoveStage(const pxr::UsdStageRefPtr& stage)
{
    return m_cache.erase(stage) > 0;
}

bool AssetPathInfoCache::AddStage(const pxr::UsdStageRefPtr& stage, bool force)
{
    if (!force && m_cache.find(stage) != m_cache.end()) {
        return false;
    }

    auto assetPathInfos = UsdUtilsCollectAssetPathsFromStage(stage);
    m_cache[stage] = assetPathInfos;
    return true;
}

bool AssetPathInfoCache::HasUnresolvedPaths(const pxr::UsdStageRefPtr& stage) const
{
    auto it = m_cache.find(stage);
    if (it != m_cache.end()) {
        const auto& assetPathInfos = it->second;
        for (const auto& info : assetPathInfos) {
            if (!info.resolved) {
                return true;
            }
        }
    }
    return false;
}

std::vector<pxr::UsdStageWeakPtr> AssetPathInfoCache::GetStages() const
{
    std::vector<pxr::UsdStageWeakPtr> stagePtrs;
    stagePtrs.reserve(m_cache.size());
    for (const auto& entry : m_cache) {
        stagePtrs.push_back(entry.first);
    }
    return stagePtrs;
}

const std::vector<UsdUtilsAssetPathInfo>&
AssetPathInfoCache::GetAssetInfoForStage(const pxr::UsdStageRefPtr& stage) const
{
    auto it = m_cache.find(stage);
    if (it != m_cache.end()) {
        return it->second;
    }

    return m_emptyResult;
}

} // namespace UsdAssetResolver
} // namespace Adsk
