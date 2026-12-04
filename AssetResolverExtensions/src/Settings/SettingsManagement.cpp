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
#include <AdskUsdAssetResolver/Notice.h>
#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsManagement.h>

#include <pxr/usd/ar/defineResolverContext.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {
namespace SettingsManagement {

// Names of the asset resolver context data sets
const std::string SETTINGS_MAPPING_FILE_DATA_SET_NAME = "Settings Mapping File";
const std::string SESSION_USER_PATHS_DATA_SET_NAME = "Session User Paths";
const std::string PROJECT_TOKENS_DATA_SET_NAME = "Project Tokens";

// The asset resolver options/settings do not include the user data sets by default
// The data sets in this case excludes
//  - settings mapping file
//  - session user search paths
//  - project tokens
//  - ResolverContext mapping
const Settings FillSettingsWithAvailableDataSets()
{
    Settings options = Settings::GetInstance();

    // fill in the data sets' search paths from the context data manager
    const auto               contextDataList = ContextDataRegistry::GetAvailableContextData();
    std::vector<std::string> dataSets;
    for (const auto& contextData : contextDataList) {
        if (contextData.first != SETTINGS_MAPPING_FILE_DATA_SET_NAME
            && contextData.first != SESSION_USER_PATHS_DATA_SET_NAME
            && contextData.first != PROJECT_TOKENS_DATA_SET_NAME
            && contextData.first != ContextDataRegistry::GetApiMappingContextDataName()) {
            dataSets.push_back(contextData.first);
        }
    }
    options.SetDataSets(dataSets);

    return options;
}

void ApplySettings(const Settings& options, const Settings& newOptions)
{
    // track if any context data changed
    bool somethingChanged = false;
    {
        // prevent multiple notifications while we update context data
        // the notification will be sent at the end of this block
        // and will trigger the resolver to refresh
        PreventContextDataChangedNotification preventNotifications;

        auto allContextData = ContextDataRegistry::GetAvailableContextData();
        // helper to set the state of a context data, adding it if it does not exist
        auto setContextDataState
            = [&allContextData, &somethingChanged](const std::string& name, bool active) {
                  for (auto& contextData : allContextData) {
                      if (contextData.first == name) {
                          if (contextData.second != active) {
                              somethingChanged = true;
                          }
                          contextData.second = active;
                          return;
                      }
                  }
                  // introducing a new context data and its state
                  somethingChanged = true;
                  allContextData.insert(allContextData.begin(), { name, active });
              };
        if (options.GetMappingFile() != newOptions.GetMappingFile()) {
            auto mappingFileContent = GetContextDataFromFile(newOptions.GetMappingFile().string());
            if (mappingFileContent.has_value()) {
                auto preferenceMappingFileContextData = ContextDataRegistry::GetContextData(
                    SETTINGS_MAPPING_FILE_DATA_SET_NAME, true);
                if (preferenceMappingFileContextData.has_value()) {
                    preferenceMappingFileContextData.value().get() = mappingFileContent.value();
                    setContextDataState(SETTINGS_MAPPING_FILE_DATA_SET_NAME, true);
                }
            } else {
                ContextDataRegistry::RemoveContextData(SETTINGS_MAPPING_FILE_DATA_SET_NAME);
                setContextDataState(SETTINGS_MAPPING_FILE_DATA_SET_NAME, false);
            }
        }

        if (options.GetUserSearchPaths() != newOptions.GetUserSearchPaths()) {
            somethingChanged = true;
            auto userSearchPathsContextData
                = ContextDataRegistry::GetContextData(SESSION_USER_PATHS_DATA_SET_NAME, true);
            if (userSearchPathsContextData.has_value()) {
                userSearchPathsContextData.value().get().searchPaths.Clear();
                userSearchPathsContextData.value().get().searchPaths.AddPaths(
                    newOptions.GetUserSearchPaths());
                setContextDataState(SESSION_USER_PATHS_DATA_SET_NAME, true);
            } else {
                setContextDataState(SESSION_USER_PATHS_DATA_SET_NAME, false);
            }
        }

        setContextDataState(PROJECT_TOKENS_DATA_SET_NAME, newOptions.IsUsingProjectTokens());
        setContextDataState(
            ContextDataRegistry::GetEnvironmentMappingContextDataName(),
            !newOptions.IsUsingUserSearchPathsOnly());

        // now that we have processed options, we can make a list of the selected context data
        std::vector<std::string> selectedContextData;
        for (const auto& contextData : allContextData) {
            if (contextData.second) {
                selectedContextData.push_back(contextData.first);
            }
        }
        // ordering user search paths first if the option is set
        if (!newOptions.IsUsingUserSearchPathsOnly()) {
            auto userIt = std::find(
                selectedContextData.begin(),
                selectedContextData.end(),
                SESSION_USER_PATHS_DATA_SET_NAME);
            auto envIt = std::find(
                selectedContextData.begin(),
                selectedContextData.end(),
                ContextDataRegistry::GetEnvironmentMappingContextDataName());
            if (userIt != selectedContextData.end() && envIt != selectedContextData.end()) {
                if ((newOptions.IsUsingUserSearchPathsFirst()
                     && envIt < userIt /* 'env' appears before 'user' */)
                    || (!newOptions.IsUsingUserSearchPathsFirst()
                        && envIt > userIt /* 'env' appears after 'user' */)) {
                    // reorder user paths and environment paths context data
                    std::swap(*envIt, *userIt);
                }
            }
        }
        if (ContextDataRegistry::GetActiveContextDataSetNames() != selectedContextData) {
            somethingChanged = true;
            ContextDataRegistry::SetActiveContextDataSets(selectedContextData);
        }
    }
    if (somethingChanged) {
        // notify that context data has changed
        SendContextDataChanged(ContextDataType::ALL);
    }
}

// The ResolverContextPreview class is a temporary context used for previewing the effect of
// settings changes on the resolver context data without modifying the actual registry or sending
// notifications. It inherits from ResolverContext and overrides the notification handler to
// prevent any notifications from being sent when the context data is changed for preview purposes.
// note: the notifications should not be received as the preview context is not registered as a
// listener and is not meant to be binded to a stage.
class ResolverContextPreview : public ResolverContext
{
public:
    explicit ResolverContextPreview(const ResolverContext& baseContext);
    ~ResolverContextPreview() override = default;

    void BuildMergedDataForPreview(const Settings& settings);

private:
    // prevent context data change notifications from changing the merged data as this acts as a
    // temporary "snapshot" context for previewing the effect of settings changes
    void HandleContextDataChange(const ArContextDataChanged&) { }
};

ResolverContextPreview::ResolverContextPreview(const ResolverContext& baseContext)
    : ResolverContext(baseContext)
{
}

void ResolverContextPreview::BuildMergedDataForPreview(const Settings& settings)
{
    // this function is responsible for building the merged context data for the preview context
    // it should merge the context data from the current context with the settings options, and set
    // the merged data to the preview context

    // We don't want to change the state of the registry or send notifications. So we will
    // temporarily block notifications while we build the merged data.
    PreventContextDataChangedNotification blockContextDataNotifications;

    ContextData newMergedData;

    auto allContextData = ContextDataRegistry::GetAvailableContextData();
    // helper to set the state of a context data, adding it if it does not exist
    auto setContextDataState = [&allContextData](const std::string& name, bool active) {
        for (auto& contextData : allContextData) {
            if (contextData.first == name) {
                contextData.second = active;
                return;
            }
        }
        // introducing a new context data and its state
        allContextData.insert(allContextData.begin(), { name, active });
    };

    setContextDataState(SETTINGS_MAPPING_FILE_DATA_SET_NAME, !settings.GetMappingFile().empty());
    std::optional<ContextData> mappingFileData
        = GetContextDataFromFile(settings.GetMappingFile().string());

    setContextDataState(SESSION_USER_PATHS_DATA_SET_NAME, settings.GetUserSearchPaths().size() > 0);
    std::optional<ContextData> userSearchPathData = std::make_optional<ContextData>();
    userSearchPathData->searchPaths.AddPaths(settings.GetUserSearchPaths());

    setContextDataState(PROJECT_TOKENS_DATA_SET_NAME, settings.IsUsingProjectTokens());
    setContextDataState(
        ContextDataRegistry::GetEnvironmentMappingContextDataName(),
        !settings.IsUsingUserSearchPathsOnly());

    // now that we have processed options, we can make a list of the selected context data
    std::vector<std::string> selectedContextData;
    for (const auto& contextData : allContextData) {
        if (contextData.second) {
            selectedContextData.push_back(contextData.first);
        }
    }
    // ordering user search paths first if the option is set
    if (!settings.IsUsingUserSearchPathsOnly()) {
        auto userIt = std::find(
            selectedContextData.begin(),
            selectedContextData.end(),
            SESSION_USER_PATHS_DATA_SET_NAME);
        auto envIt = std::find(
            selectedContextData.begin(),
            selectedContextData.end(),
            ContextDataRegistry::GetEnvironmentMappingContextDataName());
        if (userIt != selectedContextData.end() && envIt != selectedContextData.end()) {
            if ((settings.IsUsingUserSearchPathsFirst()
                 && envIt < userIt /* 'env' appears before 'user' */)
                || (!settings.IsUsingUserSearchPathsFirst()
                    && envIt > userIt /* 'env' appears after 'user' */)) {
                // reorder user paths and environment paths context data
                std::swap(*envIt, *userIt);
            }
        }
    }

    auto GetPreviewContextData = [this, &settings, &mappingFileData, &userSearchPathData](
                                     const std::string& contextDataName) {
        if (contextDataName == SETTINGS_MAPPING_FILE_DATA_SET_NAME) {
            return std::optional<std::reference_wrapper<const ContextData>>(mappingFileData);
        } else if (contextDataName == SESSION_USER_PATHS_DATA_SET_NAME) {
            return std::optional<std::reference_wrapper<const ContextData>>(userSearchPathData);
        }
        // all other context data should be retrieved from the registry as they are not modified by
        // the settings options
        return this->RetrieveContextData(contextDataName);
    };

    for (const auto& contextDataName : selectedContextData) {
        auto contextData = GetPreviewContextData(contextDataName);
        if (contextData.has_value()) {
            // If the context data is valid, add its data
            const auto& data = contextData->get();
            newMergedData.tokenPairs.AddMappingPairs(
                    data.tokenPairs,
                    false /* prevent overriding the value if a
                             token was set already; keep declaration priority */);
            newMergedData.searchPaths.AddPaths(data.searchPaths);
            newMergedData.remappingPaths.AddMappingPairs(
                    data.remappingPaths,
                    false /* prevent overriding the value if a
                             token was set already; keep declaration priority */);
            newMergedData.remappingRegex.AddMappingPairs(
                    data.remappingRegex,
                    false /* prevent overriding the value if a
                             token was set already; keep declaration priority */);
        }
    }

    SetMergedDataDirect(newMergedData);
}

ResolverContext
GetResolverContextFromSettings(const ResolverContext& currentContext, const Settings& settings)
{
    // We don't want to change the state of the registry or send notifications. So we will
    // temporarily block notifications while we build the merged data.
    PreventContextDataChangedNotification blockContextDataNotifications;

    // the new context is the result of merging the original context with the settings
    ResolverContextPreview newContext(currentContext);
    newContext.BuildMergedDataForPreview(settings);

    return newContext;
}

} // namespace SettingsManagement
} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk
