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

#ifndef ADSK_USD_ASSET_RESOLVER_CONTEXT_H
#define ADSK_USD_ASSET_RESOLVER_CONTEXT_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>
#include <AdskUsdAssetResolver/ContextData.h>
#include <AdskUsdAssetResolver/Notice.h>

#include <pxr/base/tf/hash.h>
#include <pxr/base/tf/notice.h>
#include <pxr/pxr.h>
#include <pxr/usd/ar/defineResolverContext.h>
#include <pxr/usd/ar/resolverContext.h>

#include <string>
#include <vector>

namespace Adsk {
namespace UsdAssetResolver {

class ResolverContext : public PXR_INTERNAL_NS::TfWeakBase
{
public:
    ADSKUSDASSETRESOLVER_EXPORT ResolverContext();
    ADSKUSDASSETRESOLVER_EXPORT ResolverContext(const std::string& path);

    ADSKUSDASSETRESOLVER_EXPORT
    ResolverContext(const std::vector<std::string>& searchPath);

    ADSKUSDASSETRESOLVER_EXPORT
    ResolverContext(const ResolverContext& copy);

    virtual ADSKUSDASSETRESOLVER_EXPORT ~ResolverContext();

    static ResolverContext* GetDefaultContext();

    ADSKUSDASSETRESOLVER_EXPORT bool operator<(const ResolverContext& rhs) const;
    ADSKUSDASSETRESOLVER_EXPORT bool operator==(const ResolverContext& rhs) const;
    ADSKUSDASSETRESOLVER_EXPORT bool operator!=(const ResolverContext& rhs) const;

    // \brief Get the token mapping pairs from the context.
    // \details This function retrieves the mapping pairs that are currently set in the context
    // which includes both environment and user-defined mappings (through this API and registered
    // data sets).
    // \return A vector of mapping pairs, where each pair consists of a key and a value.
    ADSKUSDASSETRESOLVER_EXPORT MappingPairs GetTokenMappingPairs() const;
    // \brief Add a token mapping pair to the context.
    // Any existing mapping for the given key will be overwritten.
    // \param key The key of the token mapping pair.
    // \param value The value of the token mapping pair.
    // \return True if the mapping pair was added successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT
    bool AddTokenMappingPair(const std::string& key, const std::string& value);
    ADSKUSDASSETRESOLVER_EXPORT
    bool
    AddTokenMappingPair(const std::string& token, TokenValueEvaluator::ValueEvaluator callback);
    ADSKUSDASSETRESOLVER_EXPORT
    bool
    AddTokenMappingPair(const std::string& token, std::shared_ptr<TokenValueEvaluator> callback);
    // \brief Remove a token mapping pair by key from the context.
    // \param key The key of the token mapping pair to remove.
    // \return True if the mapping pair was removed successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT bool RemoveTokenMappingByKey(const std::string& key);

    // \brief Get the search paths from the context.
    // \details This function retrieves the search paths that are currently set in the context
    // which includes both environment and user-defined paths (through this API and registered data
    // sets).
    // \return A vector of search paths.
    ADSKUSDASSETRESOLVER_EXPORT const std::vector<std::string>& GetSearchPaths() const;
    // \brief Add a search path to the context.
    // \param searchPath The path to add to the search paths.
    // \return True if the path was added successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT bool AddSearchPath(const std::string& searchPath);
    // \brief Remove a search path from the context.
    // \param searchPath The path to remove from the search paths.
    // \return True if the path was removed successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT bool RemoveSearchPath(const std::string& searchPath);
    // \brief Clear all search paths from the context set through this API only.
    // \return True if the search paths were cleared successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT bool ClearSearchPath();

    // \brief Get the path remapping pairs from the context.
    // \details This function retrieves the remapping pairs that are currently set in the context
    // which includes both environment and user-defined remappings (through this API and registered
    // data sets).
    // \return A vector of mapping pairs, where each pair consists of an old path and a new path.
    ADSKUSDASSETRESOLVER_EXPORT MappingPairs GetRemappingPaths() const;
    // \brief Add a remapping path to the context.
    // \param oldPath The path reference to remap.
    // \param newPath The new path to which the old path should be remapped.
    // \return True if the remapping was added successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT
    bool AddRemappingPath(const std::string& oldPath, const std::string& newPath);
    // \brief Remove a remapping path by old path from the context.
    // \param oldPath The old path to remove from the remapping paths.
    // \return True if the remapping was removed successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT bool RemoveRemappingPath(const std::string& oldPath);
    // \brief Clear all remapping paths from the context set through this API only.
    // \return True if the remapping paths were cleared successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT bool ClearRemappingPath();

    // \brief Get the remapping regex patterns from the context.
    // \details This function retrieves the remapping regex patterns that are currently set in the
    // context which includes both environment and user-defined regex remappings (through this API
    // and registered data sets).
    // \return A vector of mapping pairs, where each pair consists of a regex expression and a new
    // path.
    ADSKUSDASSETRESOLVER_EXPORT MappingPairs GetRemappingRegex() const;
    // Back-compat for C++ API in releases 0.5.0-12..0.5.0-14 (exported as GetRemappingRegexs).
    [[deprecated("Use GetRemappingRegex() instead.")]]
#if defined(AdskUsdAssetResolver_EXPORTS)
    ADSKUSDASSETRESOLVER_EXPORT MappingPairs GetRemappingRegexs() const;
#else
    MappingPairs GetRemappingRegexs() const { return GetRemappingRegex(); }
#endif
    // \brief Add a remapping regex to the context.
    // \param expression The regex expression to match against paths.
    // \param newPath The new path to which the matched paths should be remapped.
    // \return True if the remapping regex was added successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT bool
    AddRemappingRegex(const std::string& expression, const std::string& newPath);
    // \brief Remove a remapping regex by expression from the context.
    // \param expression The regex expression to remove from the remapping regex patterns.
    // \return True if the remapping regex was removed successfully, false otherwise.
    ADSKUSDASSETRESOLVER_EXPORT bool RemoveRemappingRegex(const std::string& expression);
    // \brief Clear all remapping regex patterns from the context set through this API only.
    ADSKUSDASSETRESOLVER_EXPORT bool ClearRemappingRegex();

protected:
    // Retrieve context data for a given context name
    // \param contextName The name of the context
    // \return An optional reference to the context data if found, std::nullopt otherwise
    ADSKUSDASSETRESOLVER_EXPORT std::optional<std::reference_wrapper<const ContextData>>
                                RetrieveContextData(const std::string& contextName) const;

    // For use by preview/testing subclasses only. Does NOT trigger
    // resolver refresh or context-data-changed notifications.
    void SetMergedDataDirect(const ContextData& data) { m_mergedData = data; }

private:
    // Handle context data change notices
    void HandleContextDataChange(const ArContextDataChanged& notice);

    // Update the merged context data
    // \param type The type of context data to update (ALL, TOKEN_MAPPING, SEARCH_PATH,
    // REMAPPING_PATH, REMAPPING_REGEX) (default: ALL)
    // \param refreshResolver Whether to refresh the resolver after updating the merged data
    void UpdateMergedData(
        const ContextDataType& type = ContextDataType::ALL,
        bool                   refreshResolver = true);

    // Context data merged from the registry (environment, API and registered data sets)
    // based on the active contexts
    ContextData m_mergedData;

    // Context data set specific to this instance through this API
    ContextData m_apiData;

    // Notice listener key for context data changes
    // needed to unregister this instance as a listener
    PXR_INTERNAL_NS::TfNotice::Key m_contextDataChangedNoticeKey;
};

ADSKUSDASSETRESOLVER_EXPORT
size_t hash_value(const ResolverContext& context);

} // namespace UsdAssetResolver
} // namespace Adsk

PXR_NAMESPACE_OPEN_SCOPE
AR_DECLARE_RESOLVER_CONTEXT(Adsk::UsdAssetResolver::ResolverContext);
PXR_NAMESPACE_CLOSE_SCOPE

#endif // ADSK_USD_ASSET_RESOLVER_CONTEXT_H
