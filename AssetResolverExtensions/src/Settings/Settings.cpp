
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

#include <AdskUsdAssetResolver/ContextDataRegistry.h>
#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>

PXR_NAMESPACE_OPEN_SCOPE
TF_DEFINE_PUBLIC_TOKENS(AdskUsdAssetResolverSettingsTokens, ADSK_USD_AR_SETTINGS_TOKENS);
PXR_NAMESPACE_CLOSE_SCOPE

PXR_NAMESPACE_USING_DIRECTIVE

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

std::unique_ptr<Settings> Settings::ms_instance;

Settings::Settings() { m_settings = GetDefaultSettings(); }

Settings::~Settings() = default;

Settings& Settings::operator=(const Settings& other)
{
    m_settings[AdskUsdAssetResolverSettingsTokens->useProjectTokens] = VtDictionaryGet<bool>(
        other.m_settings, AdskUsdAssetResolverSettingsTokens->useProjectTokens);
    m_settings[AdskUsdAssetResolverSettingsTokens->mappingFile] = VtDictionaryGet<fs::path>(
        other.m_settings, AdskUsdAssetResolverSettingsTokens->mappingFile);
    m_settings[AdskUsdAssetResolverSettingsTokens->userSearchPaths]
        = VtDictionaryGet<std::vector<std::string>>(
            other.m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPaths);
    m_settings[AdskUsdAssetResolverSettingsTokens->userSearchPathsFirst] = VtDictionaryGet<bool>(
        other.m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPathsFirst);
    m_settings[AdskUsdAssetResolverSettingsTokens->userSearchPathsOnly] = VtDictionaryGet<bool>(
        other.m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPathsOnly);
    // not copying AdskUsdAssetResolverSettingsTokens->dataSets
    return *this;
}

bool Settings::operator==(const Settings& other) const
{
    return VtDictionaryGet<bool>(m_settings, AdskUsdAssetResolverSettingsTokens->useProjectTokens)
        == VtDictionaryGet<bool>(
               other.m_settings, AdskUsdAssetResolverSettingsTokens->useProjectTokens)
        && VtDictionaryGet<fs::path>(m_settings, AdskUsdAssetResolverSettingsTokens->mappingFile)
        == VtDictionaryGet<fs::path>(
               other.m_settings, AdskUsdAssetResolverSettingsTokens->mappingFile)
        && VtDictionaryGet<std::vector<std::string>>(
               m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPaths)
        == VtDictionaryGet<std::vector<std::string>>(
               other.m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPaths)
        && VtDictionaryGet<bool>(
               m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPathsFirst)
        == VtDictionaryGet<bool>(
               other.m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPathsFirst)
        && VtDictionaryGet<bool>(
               m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPathsOnly)
        == VtDictionaryGet<bool>(
               other.m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPathsOnly);
    // not comparing AdskUsdAssetResolverSettingsTokens->dataSets
}

// static
const VtDictionary& Settings::GetDefaultSettings()
{
    static VtDictionary   d;
    static std::once_flag once;
    std::call_once(once, []() {
        d[AdskUsdAssetResolverSettingsTokens->useProjectTokens] = true;
        d[AdskUsdAssetResolverSettingsTokens->mappingFile] = fs::path();
        d[AdskUsdAssetResolverSettingsTokens->userSearchPaths] = std::vector<std::string>();
        d[AdskUsdAssetResolverSettingsTokens->userSearchPathsFirst] = true;
        d[AdskUsdAssetResolverSettingsTokens->userSearchPathsOnly] = false;
        d[AdskUsdAssetResolverSettingsTokens->dataSets] = std::vector<std::string>();
    });
    return d;
}

// static
Settings& Settings::GetInstance()
{
    if (!ms_instance) {
        ms_instance = std::make_unique<Settings>();
    }
    return *ms_instance;
}

bool Settings::IsUsingProjectTokens() const
{
    return VtDictionaryGet<bool>(m_settings, AdskUsdAssetResolverSettingsTokens->useProjectTokens);
}

void Settings::SetUsingProjectTokens(bool useProjectTokens)
{
    m_settings[AdskUsdAssetResolverSettingsTokens->useProjectTokens] = useProjectTokens;
}

const fs::path& Settings::GetMappingFile() const
{
    return VtDictionaryGet<fs::path>(m_settings, AdskUsdAssetResolverSettingsTokens->mappingFile);
}

void Settings::SetMappingFile(const fs::path& mappingFile)
{
    m_settings[AdskUsdAssetResolverSettingsTokens->mappingFile] = mappingFile;
}

const std::vector<std::string> Settings::GetUserSearchPaths() const
{
    return VtDictionaryGet<std::vector<std::string>>(
        m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPaths);
}

void Settings::SetUserSearchPaths(const std::vector<std::string>& userSearchPaths)
{
    m_settings[AdskUsdAssetResolverSettingsTokens->userSearchPaths] = userSearchPaths;
}

bool Settings::IsUsingUserSearchPathsFirst() const
{
    return VtDictionaryGet<bool>(
        m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPathsFirst);
}

void Settings::SetUsingUserSearchPathsFirst(bool userPathsFirst)
{
    m_settings[AdskUsdAssetResolverSettingsTokens->userSearchPathsFirst] = userPathsFirst;
}

bool Settings::IsUsingUserSearchPathsOnly() const
{
    return VtDictionaryGet<bool>(
        m_settings, AdskUsdAssetResolverSettingsTokens->userSearchPathsOnly);
}

void Settings::SetUsingUserSearchPathsOnly(bool userSearchPathsOnly)
{
    m_settings[AdskUsdAssetResolverSettingsTokens->userSearchPathsOnly] = userSearchPathsOnly;
}

const Settings::searchPathsList Settings::GetDataSetSearchPaths() const
{
    searchPathsList list;
    auto            dataSets = VtDictionaryGet<std::vector<std::string>>(
        m_settings, AdskUsdAssetResolverSettingsTokens->dataSets);
    for (auto dataSet : dataSets) {
        const auto contextData = ContextDataRegistry::GetContextData(dataSet);
        if (contextData.has_value()) {
            list.push_back(std::make_pair(dataSet, contextData.value().get().searchPaths));
        }
    }
    return list;
}

const Settings::mappingPairsList Settings::GetDataSetMappingPairs(const ContextDataType& type) const
{
    Settings::mappingPairsList list;
    auto                       dataSets = VtDictionaryGet<std::vector<std::string>>(
        m_settings, AdskUsdAssetResolverSettingsTokens->dataSets);
    for (auto dataSet : dataSets) {
        const auto contextData = ContextDataRegistry::GetContextData(dataSet);
        if (contextData.has_value()) {
            list.push_back(
                std::make_pair(dataSet, contextData.value().get().GetPairsAsString(type)));
        }
    }
    return list;
}

void Settings::SetDataSets(const std::vector<std::string>& dataSets)
{
    m_settings[AdskUsdAssetResolverSettingsTokens->dataSets] = dataSets;
}

const VtDictionary& Settings::GetSettings() const { return m_settings; }

void Settings::SetSettings(const VtDictionary& newSettings)
{
    m_settings = VtDictionaryOver(newSettings, GetDefaultSettings());
}

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk
