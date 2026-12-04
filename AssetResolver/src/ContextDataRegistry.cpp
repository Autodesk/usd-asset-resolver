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

#include "Internal.h"

#include <AdskUsdAssetResolver/ContextDataBuilder.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>
#include <AdskUsdAssetResolver/Notice.h>

#include <pxr/base/arch/fileSystem.h>
#include <pxr/base/js/converter.h>
#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/debug.h>
#include <pxr/base/tf/diagnostic.h>
#include <pxr/base/tf/getenv.h>
#include <pxr/base/tf/instantiateSingleton.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/staticTokens.h>
#include <pxr/base/tf/stl.h>
#include <pxr/base/tf/stringUtils.h>

#include <iostream>

PXR_NAMESPACE_OPEN_SCOPE

// clang-format off
TF_DEFINE_PRIVATE_TOKENS(
    _tokens,
    (AdskUsdAssetResolverContextData)
);

TF_DEBUG_CODES(AR_ADSK);

// clang-format on
PXR_NAMESPACE_CLOSE_SCOPE

PXR_NAMESPACE_USING_DIRECTIVE

#define CONVERT_STRING(string) #string
#define DEFINE_STRING(string)  CONVERT_STRING(string)

namespace Adsk {
namespace UsdAssetResolver {

const char* ENVIRONMENT_MAPPING = "Environment Mapping";
const char* API_MAPPING = "API Mapping";

static bool _ReadNestedDict(const JsObject& data, const std::vector<TfToken>& keys, JsObject* dict)
{
    JsObject currDict = data;
    TF_FOR_ALL(iter, keys)
    {
        const TfToken& currKey = *iter;
        JsValue        any;
        if (!TfMapLookup(currDict, currKey, &any)) {
            return false;
        }

        if (!any.IsObject()) {
            TF_CODING_ERROR("bad plugInfo data.");
            return false;
        }
        currDict = any.GetJsObject();
    }
    *dict = currDict;
    return true;
}

ContextData LoadEnvironmentMappings()
{
    PreventContextDataChangedNotification blockContextDataNotifications;

    ContextData environmentData;

    std::string mappingPath = TfGetenv(DEFINE_STRING(ADSK_AR_MAPPING_FILE));
    auto        contextData = GetContextDataFromFile(mappingPath);
    if (contextData.has_value()) {
        TF_DEBUG(AR_ADSK).Msg(
            "AdskUsdAssetResolver: Environment Mapping File ('%s') loaded.\n", mappingPath.c_str());
        environmentData = contextData.value();
    }

    // Both ADSK_AR_SEARCH_PATH and PXR_AR_DEFAULT_SEARCH_PATH are supported
    // ADSK_AR_SEARCH_PATH has higher priority
    std::vector<std::string> searchPathsEnvs
        = { TfGetenv(DEFINE_STRING(ADSK_AR_SEARCH_PATH)),
            TfGetenv(DEFINE_STRING(PXR_AR_DEFAULT_SEARCH_PATH)) };
    for (const auto& searchPathsEnv : searchPathsEnvs) {
        if (!searchPathsEnv.empty()) {
            std::vector<std::string> searchPaths
                = TfStringTokenize(searchPathsEnv, ARCH_PATH_LIST_SEP);
            if (!searchPaths.empty()) {
                TF_DEBUG(AR_ADSK).Msg(
                    "AdskUsdAssetResolver: Adding Environment Search Paths = %s\n",
                    std::accumulate(
                        searchPaths.begin(),
                        searchPaths.end(),
                        std::string {},
                        [](const std::string& a, const std::string& b) {
                            return a + (a.empty() ? "" : ", ") + "'" + b + "'";
                        })
                        .c_str());
            }
            for (auto path : searchPaths) {
                environmentData.searchPaths.AddPath(path);
            }
        }
    }
    return environmentData;
}

struct ContextDataSet
{
    std::string                name;
    bool                       active;
    std::optional<ContextData> data;

    ContextDataSet(const std::string& name)
        : name(name)
        , active(true)
        , data(std::nullopt)
    {
    }
    ContextDataSet(const std::string& name, const ContextData& data)
        : name(name)
        , active(true)
        , data(data)
    {
    }
    ContextDataSet(ContextDataSet&&) = default;
    ContextDataSet& operator=(ContextDataSet&&) = default;
    ContextDataSet(const ContextDataSet&) = default;
    ContextDataSet& operator=(const ContextDataSet&) = default;
};
std::vector<ContextDataSet> g_contextDataSets;
// Functor to find ContextData by name
struct FindByName
{
    explicit FindByName(const std::string& n)
        : name(n)
    {
    }
    inline bool operator()(const ContextDataSet& x) const { return x.name == name; }

private:
    std::string name;
};

std::once_flag    ContextDataRegistry::ms_initFlag;
std::atomic<bool> ContextDataRegistry::ms_initializing(false);
void              InitializeManager()
{
    std::call_once(ContextDataRegistry::ms_initFlag, []() {
        ContextDataRegistry::ms_initializing = true;
        auto guard = ScopeExit([]() { ContextDataRegistry::ms_initializing = false; });
        PreventContextDataChangedNotification blockContextDataNotifications;
        g_contextDataSets.emplace_back(ContextDataRegistry::GetApiMappingContextDataName());
        g_contextDataSets.emplace_back(
            ContextDataRegistry::GetEnvironmentMappingContextDataName(), LoadEnvironmentMappings());
    });
    ContextDataRegistry::LoadPluginDataSets();
}

std::vector<std::string> ContextDataRegistry::GetActiveContextDataSetNames()
{
    InitializeManager();
    std::vector<std::string> activeContextData;
    for (const auto& item : g_contextDataSets) {
        if (item.active) {
            activeContextData.push_back(item.name);
        }
    }
    return activeContextData;
}

const char* ContextDataRegistry::GetEnvironmentMappingContextDataName()
{
    return ENVIRONMENT_MAPPING;
}

const char* ContextDataRegistry::GetApiMappingContextDataName() { return API_MAPPING; }

void ContextDataRegistry::ReloadEnvironmentMappings()
{
    auto contextData = LoadEnvironmentMappings();
    GetContextData(GetEnvironmentMappingContextDataName(), true)->get() = contextData;
}

std::vector<std::pair<std::string, bool /*active*/>> ContextDataRegistry::GetAvailableContextData()
{
    InitializeManager();
    std::vector<std::pair<std::string, bool>> availableContextData;
    for (const auto& item : g_contextDataSets) {
        availableContextData.push_back({ item.name, item.active });
    }
    return availableContextData;
}

void ContextDataRegistry::SetActiveContextDataSets(
    const std::vector<std::string>& contextDataOrderedList)
{
    InitializeManager();
    {
        PreventContextDataChangedNotification blockContextDataNotifications;

        // clean the ordered context data from invalid data + make sure all are unique
        std::vector<std::string> orderedContextDataFiltered(
            contextDataOrderedList.begin(), contextDataOrderedList.end());
        auto removeIter
            = std::unique(orderedContextDataFiltered.begin(), orderedContextDataFiltered.end());
        orderedContextDataFiltered.resize(
            std::distance(orderedContextDataFiltered.begin(), removeIter));
        orderedContextDataFiltered.erase(
            std::remove_if(
                orderedContextDataFiltered.begin(),
                orderedContextDataFiltered.end(),
                [](const std::string& item) {
                    return std::find_if(
                               g_contextDataSets.begin(), g_contextDataSets.end(), FindByName(item))
                        == g_contextDataSets.end();
                }),
            orderedContextDataFiltered.end());
        std::vector<ContextDataSet>::iterator dataSetsIter = g_contextDataSets.begin();

        std::vector<std::string>::const_iterator orderedDataSetsIter
            = orderedContextDataFiltered.begin();
        std::vector<std::string>::const_iterator orderedDataSetsEndIter
            = orderedContextDataFiltered.end();
        for (; orderedDataSetsIter != orderedDataSetsEndIter
             && dataSetsIter != g_contextDataSets.end();
             ++orderedDataSetsIter, ++dataSetsIter) {
            if (*orderedDataSetsIter == dataSetsIter->name) {
                dataSetsIter->active = true;
                continue;
            }
            auto foundIter = std::find_if(
                dataSetsIter, g_contextDataSets.end(), FindByName(*orderedDataSetsIter));
            if (foundIter != g_contextDataSets.end()) {
                std::iter_swap(dataSetsIter, foundIter);
                // remap dataSetsIter since the vector was swapped around
                dataSetsIter = g_contextDataSets.begin()
                    + std::distance(orderedContextDataFiltered.cbegin(), orderedDataSetsIter);
                dataSetsIter->active = true;
            }
        }
        for (; dataSetsIter != g_contextDataSets.end(); ++dataSetsIter) {
            dataSetsIter->active = false;
        }
    }
    SendContextDataChanged();
}

std::optional<std::reference_wrapper<ContextData>>
ContextDataRegistry::GetContextData(const std::string& name, bool insert, bool leaveEmpty)
{
    InitializeManager();
    for (auto& contextData : g_contextDataSets) {
        if (contextData.name == name) {
            if (contextData.data.has_value()) {
                return contextData.data.value();
            } else if (insert) {
                contextData.data = ContextData();
                return contextData.data.value();
            }
            break;
        }
    }
    if (insert) {
        if (leaveEmpty) {
            g_contextDataSets.emplace(g_contextDataSets.begin(), name);
        } else {
            g_contextDataSets.emplace(g_contextDataSets.begin(), name, ContextData());
            return g_contextDataSets.begin()->data.value();
        }
    }
    return std::nullopt;
}

std::optional<std::reference_wrapper<const ContextData>>
ContextDataRegistry::GetContextData(const std::string& name)
{
    InitializeManager();
    for (const auto& contextData : g_contextDataSets) {
        if (contextData.name == name && contextData.data.has_value()) {
            return contextData.data.value();
        }
    }
    return std::nullopt;
}

ContextDataBuilder ContextDataRegistry::RegisterContextData(const std::string& name)
{
    GetContextData(name, true);
    return ContextDataBuilder(name);
}

void ContextDataRegistry::RemoveContextData(const std::string& name)
{
    if (GetApiMappingContextDataName() == name || GetEnvironmentMappingContextDataName() == name) {
        // cannot remove built-in context data
        return;
    }
    auto it = std::find_if(g_contextDataSets.begin(), g_contextDataSets.end(), FindByName(name));
    if (it != g_contextDataSets.end()) {
        g_contextDataSets.erase(it);
    }
}

void ContextDataRegistry::LoadPluginDataSets()
{
    TfRegistryManager::GetInstance().SubscribeTo<ContextDataRegistry>();

    static const TfTokenVector SCOPE = { _tokens->AdskUsdAssetResolverContextData };
    PlugPluginPtrVector        plugins = PlugRegistry::GetInstance().GetAllPlugins();
    TF_FOR_ALL(plugIter, plugins)
    {
        PlugPluginPtr plug = *plugIter;
        JsObject      metadata = plug->GetMetadata();
        JsObject      dataSetsMetadata;

        if (!_ReadNestedDict(metadata, SCOPE, &dataSetsMetadata)) {
            // Plug-in has no AdskUsdAssetResolverContextData metadata.
            continue;
        }

        const std::string& name = plug->GetName();
        if (std::find_if(
                g_contextDataSets.begin(),
                g_contextDataSets.end(),
                [&name](auto& item) { return item.name == name; })
            != g_contextDataSets.end()) {
            // if plugin already in the list; skip it
            // this only applies to resource plugins (w/ mapping.usda)
            continue;
        }

        if (plug->IsResource()) {
            auto mappingFile = plug->FindPluginResource("mapping.usda");
            auto data = GetContextDataFromFile(mappingFile);
            if (!data.has_value()) {
                TF_WARN("Unable to properly read '%s'.", mappingFile.c_str());
                continue;
            }
            g_contextDataSets.emplace(g_contextDataSets.begin(), name, data.value());
        } else {
            plug->Load();
        }
    }
}

} // namespace UsdAssetResolver
} // namespace Adsk
