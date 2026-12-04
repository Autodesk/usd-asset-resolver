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
#ifndef ADSK_USD_ASSET_RESOLVER_CONTEXT_DATA_REGISTRY_H
#define ADSK_USD_ASSET_RESOLVER_CONTEXT_DATA_REGISTRY_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>
#include <AdskUsdAssetResolver/ContextData.h>

#include <pxr/base/tf/singleton.h>

#include <mutex> // Required for std::once_flag
#include <optional>
#include <string>
#include <vector>

namespace Adsk {
namespace UsdAssetResolver {

class ContextDataBuilder;

/// \struct ContextDataRegistry
/// \brief Provides functionality to register and lookup Autodesk USD Asset Resolver
/// named context data sets plugins.
///
/// In order for the core system to discover the plugin, you should also
/// have a plugInfo.json file that contains plugin to load:
/// \code
/// {
///    "Plugins": [
///       {
///         "Info":
///         {
///             "AdskUsdAssetResolverContextData": { }
///         }
///         ...
///       }
///    ]
/// }
/// \endcode
///
struct ContextDataRegistry
{
    // predefined Context Data names used inside the ResolverContext class
    ADSKUSDASSETRESOLVER_EXPORT static const char* GetEnvironmentMappingContextDataName();
    ADSKUSDASSETRESOLVER_EXPORT static const char* GetApiMappingContextDataName();

    // \brief Reload environment variable mappings (search paths and mapping file).
    ADSKUSDASSETRESOLVER_EXPORT static void ReloadEnvironmentMappings();

    // \brief Get a list of active context data set names.
    // \return A vector of strings containing the names of the active context data sets.
    ADSKUSDASSETRESOLVER_EXPORT static std::vector<std::string> GetActiveContextDataSetNames();

    // \brief Get a list of all available context data sets, including their active status.
    // \return A vector of pairs, where each pair contains the name of the context data set and a
    // boolean indicating if it is active.
    ADSKUSDASSETRESOLVER_EXPORT static std::vector<std::pair<std::string, bool /*active*/>>
    GetAvailableContextData();

    // \brief Set the active context data sets by providing an ordered list of data set names.
    // \param dataSets A vector of strings (ordered) representing the names of the data sets to
    // activate.
    ADSKUSDASSETRESOLVER_EXPORT static void
    SetActiveContextDataSets(const std::vector<std::string>& dataSets);
    // \brief Get context data by name, optionally inserting a new one if it doesn't exist.
    // \param name The name of the context data to retrieve/insert.
    // \param insert If true, a new context data will be created if it does not exist.
    // \param leaveEmpty If true, an empty context data will be returned if the name does not
    // exist but a list entry will be created if 'insert' is set true.
    ADSKUSDASSETRESOLVER_EXPORT
    static std::optional<std::reference_wrapper<ContextData>>
    GetContextData(const std::string& name, bool insert, bool leaveEmpty = false);

    // \brief Get context data by name, returning a const reference.
    // \param name The name of the context data to retrieve.
    ADSKUSDASSETRESOLVER_EXPORT
    static std::optional<std::reference_wrapper<const ContextData>>
    GetContextData(const std::string& name);

    // \brief Register a new context data set with the given name.
    // \param name The name of the context data set to register.
    // \return An ContextDataBuilder object that can be used to modify the context data.
    ADSKUSDASSETRESOLVER_EXPORT
    static ContextDataBuilder RegisterContextData(const std::string& name);

    // \brief Remove context data set by name.
    // \param name The name of the context data to remove.
    ADSKUSDASSETRESOLVER_EXPORT static void RemoveContextData(const std::string& name);

    // \brief Load all available data sets (plugins).
    ADSKUSDASSETRESOLVER_EXPORT static void LoadPluginDataSets();

    // once flag to ensure the registry is initialized only once
    static std::once_flag ms_initFlag;

    // atomic flag to indicate if the registry has been initialized
    static std::atomic<bool> ms_initializing;
};

} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_CONTEXT_DATA_REGISTRY_H
