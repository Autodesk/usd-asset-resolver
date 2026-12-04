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

#ifndef ADSK_USD_ASSET_RESOLVER_ASSET_PATH_INFO_CACHE_H
#define ADSK_USD_ASSET_RESOLVER_ASSET_PATH_INFO_CACHE_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>
#include <AdskUsdAssetResolver/CollectAssetPathsFromStage.h>

#include <pxr/base/tf/hash.h>
#include <pxr/usd/usd/stage.h>

#include <unordered_map>
#include <vector>

namespace Adsk {
namespace UsdAssetResolver {

class ADSKUSDASSETRESOLVER_EXPORT AssetPathInfoCache
{
public:
    using Cache
        = std::unordered_map<pxr::UsdStageWeakPtr, std::vector<UsdUtilsAssetPathInfo>, pxr::TfHash>;

    // \brief Clears the entire cache. Should be called when stages are closed to avoid keeping
    // stale entries.
    void Clear();
    // \brief Removes the cache entry for the given stage. Should be called when a stage is closed
    bool RemoveStage(const pxr::UsdStageRefPtr& stage);
    // \brief Adds a cache entry for the given stage, returns true if the stage was added and false
    // if it was already in the cache. The entry is created even when the stage has no asset paths,
    // so callers can distinguish "scanned and empty" from "not yet scanned" via GetStages().
    // If force is true, any existing cache entry for the stage will be replaced.
    bool AddStage(const pxr::UsdStageRefPtr& stage, bool force = false);
    // \brief Returns true if the cache has an entry for the stage and at least one of the asset
    // paths in that entry is unresolved.
    bool HasUnresolvedPaths(const pxr::UsdStageRefPtr& stage) const;
    // \brief Returns a list of the stages that have entries in the cache.
    std::vector<pxr::UsdStageWeakPtr> GetStages() const;
    // \brief Returns the cached asset path info for the given stage. If the stage has been
    // modified, call AddStage(stage, true) to refresh the cache before querying.
    const std::vector<UsdUtilsAssetPathInfo>&
    GetAssetInfoForStage(const pxr::UsdStageRefPtr& stage) const;

private:
    Cache                                    m_cache;
    const std::vector<UsdUtilsAssetPathInfo> m_emptyResult;
};

} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_ASSET_PATH_INFO_CACHE_H