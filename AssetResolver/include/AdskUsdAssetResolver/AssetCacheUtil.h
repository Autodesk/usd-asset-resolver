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

#ifndef ADSK_USD_ASSET_RESOLVER_ASSET_CACHE_UTIL_H
#define ADSK_USD_ASSET_RESOLVER_ASSET_CACHE_UTIL_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>

#include <string>

namespace Adsk {
namespace UsdAssetResolver {

class AssetCacheUtil
{

public:
    // \brief Dump the resolved path cache to a file.
    ADSKUSDASSETRESOLVER_EXPORT static bool
    ExportResolvedPathCacheToFile(std::string const& path, bool forceOverwrite = false);
    // \brief Load the resolved path cache from a file.
    ADSKUSDASSETRESOLVER_EXPORT static bool
    ImportResolvedPathCacheFromFile(std::string const& path, bool autoEnableAfterLoad = true);
};

} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_ASSET_CACHE_UTIL_H
