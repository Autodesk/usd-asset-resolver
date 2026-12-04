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

#include "Internal.h"

#include <AdskUsdAssetResolver/AssetCacheUtil.h>
#include <AdskUsdAssetResolver/Resolver.h>

#include <pxr/base/arch/fileSystem.h>
#include <pxr/base/tf/fileUtils.h>
#include <pxr/base/tf/getenv.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/safeOutputFile.h>
#include <pxr/base/tf/stringUtils.h>
#include <pxr/base/vt/value.h>
#include <pxr/pxr.h>
#include <pxr/usd/ar/resolver.h>

#include <fstream>
#include <iostream>
#include <regex>

PXR_NAMESPACE_USING_DIRECTIVE

namespace Adsk {
namespace UsdAssetResolver {

bool AssetCacheUtil::ExportResolvedPathCacheToFile(
    std::string const& path,
    bool               forceOverwrite /*= false*/)
{
    ArResolver& underlyingResolver = ArGetUnderlyingResolver();
    Resolver*   adskResolver = dynamic_cast<Resolver*>(&underlyingResolver);
    if (!adskResolver) {
        return false;
    }
    const Resolver::ResolvedCache& resolvedCache = adskResolver->GetResolvedPathCache();

    const bool fileExists = TfPathExists(path);
    if (fileExists && !forceOverwrite) {
        TF_WARN(
            "DumpResolvedPathCacheToFile: File '%s' already exists and forceOverwrite is false.",
            path.c_str());
        return false;
    }

    if (fileExists) {
        TfDeleteFile(path);
    }

    // Create all parent directories
    std::string dirPath = TfGetPathName(path);
    if (!TfMakeDirs(dirPath, -1, true)) {
        TF_WARN(
            "DumpResolvedPathCacheToFile: File '%s' cannot create the directories.", path.c_str());
        return false;
    }

    TfTouchFile(path, true);

    TfSafeOutputFile outputFile = TfSafeOutputFile::Update(path);
    FILE*            file = outputFile.Get();

    for (const auto& entry : resolvedCache) {
        std::string keyPath = entry.first + "\n";
        std::string valuePath = entry.second.GetPathString() + "\n";
        fputs(keyPath.c_str(), file);
        fputs(valuePath.c_str(), file);
    }
    outputFile.Close();
    return true;
}

bool AssetCacheUtil::ImportResolvedPathCacheFromFile(
    std::string const& path,
    bool               autoEnableAfterLoad /*= true*/)
{
    ArResolver& underlyingResolver = ArGetUnderlyingResolver();
    Resolver*   adskResolver = dynamic_cast<Resolver*>(&underlyingResolver);

    if (!adskResolver) {
        return false;
    }

    const bool fileExists = TfPathExists(path);
    if (!fileExists) {
        TF_WARN("LoadResolvedPathCacheFromFile: File '%s' does not exist.", path.c_str());
        return false;
    }

    adskResolver->ClearResolvedPathCache();

    std::ifstream stream(path);
    std::string   newContent;
    std::string   keyPath;
    std::string   valuePath;

    while (std::getline(stream, keyPath) && std::getline(stream, valuePath)) {
        adskResolver->CacheResolvedPath(keyPath, ArResolvedPath(valuePath));
    }

    if (autoEnableAfterLoad) {
        adskResolver->SetUseResolvedPathCache(true);
    }

    return true;
}

} // namespace UsdAssetResolver
} // namespace Adsk
