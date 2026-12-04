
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
#ifndef ADSK_USD_ASSET_RESOLVER_EXTENSIONS_RESOLVER_SETTINGS_H
#define ADSK_USD_ASSET_RESOLVER_EXTENSIONS_RESOLVER_SETTINGS_H

#include <AdskUsdAssetResolver/ContextData.h>
#include <AdskUsdAssetResolverExtensions/AdskUsdAssetResolverExtensions_export.h>

#include <pxr/base/tf/staticTokens.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/pxr.h>

#include <filesystem>
namespace fs = std::filesystem;
#include <memory>

PXR_NAMESPACE_OPEN_SCOPE

// clang-format off
#define ADSK_USD_AR_SETTINGS_TOKENS \
    /* Dictionary keys */ \
    (useProjectTokens) \
    (mappingFile) \
    (userSearchPaths) \
    (userSearchPathsFirst) \
    (userSearchPathsOnly) \
    /* not saving this option ; this is provided by the asset resolver directly */ \
    (dataSets)

// clang-format on

TF_DECLARE_PUBLIC_TOKENS(
    AdskUsdAssetResolverSettingsTokens,
    ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT,
    ADSK_USD_AR_SETTINGS_TOKENS);

PXR_NAMESPACE_CLOSE_SCOPE

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

// Class to manage the settings options for the Asset Resolver Settings dialog. This class is
// responsible for loading and saving the settings options, as well as providing access to the
// current settings options.
class ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT Settings
{
public:
    Settings();
    ~Settings();

    static Settings&                GetInstance();
    static const pxr::VtDictionary& GetDefaultSettings();

    Settings& operator=(const Settings& other);
    bool      operator==(const Settings& other) const;
    bool      operator!=(const Settings& other) const { return !(*this == other); }

    bool IsUsingProjectTokens() const;
    void SetUsingProjectTokens(bool useProjectTokens);

    bool IsUsingUserSearchPathsFirst() const;
    void SetUsingUserSearchPathsFirst(bool userPathsFirst);

    const fs::path& GetMappingFile() const;
    void            SetMappingFile(const fs::path& mappingFile);

    const std::vector<std::string> GetUserSearchPaths() const;
    void SetUserSearchPaths(const std::vector<std::string>& userSearchPaths);

    bool IsUsingUserSearchPathsOnly() const;
    void SetUsingUserSearchPathsOnly(bool userSearchPathsOnly);

    using searchPathsList = std::vector<std::pair<std::string, std::vector<std::string>>>;
    const searchPathsList GetDataSetSearchPaths() const;
    using mappingPairsList
        = std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>>;
    const mappingPairsList
         GetDataSetMappingPairs(const Adsk::UsdAssetResolver::ContextDataType& type) const;
    void SetDataSets(const std::vector<std::string>& dataSets);

    const pxr::VtDictionary& GetSettings() const;
    void                     SetSettings(const pxr::VtDictionary& newSettings);

private:
    pxr::VtDictionary m_settings;

    static std::unique_ptr<Settings> ms_instance;
};

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_EXTENSIONS_RESOLVER_SETTINGS_H
