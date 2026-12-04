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
#include <AdskUsdAssetResolver/ResolverContext.h>

#include <pxr/base/tf/debug.h>
#include <pxr/base/tf/diagnostic.h>
#include <pxr/base/tf/ostreamMethods.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/stringUtils.h>
#include <pxr/pxr.h>
#include <pxr/usd/ar/notice.h>
#include <pxr/usd/sdf/declareHandles.h>

#include <filesystem>
#include <fstream>

// Environment variables
// ADSK_AR_SEARCH_PATH
// ADSK_AR_MAPPING_FILE

PXR_NAMESPACE_USING_DIRECTIVE

namespace Adsk {
namespace UsdAssetResolver {

ResolverContext::ResolverContext()
{
    PreventContextDataChangedNotification blockContextDataNotifications;
    // when a data context element gets changed, we need to update our merged data
    m_contextDataChangedNoticeKey
        = TfNotice::Register(TfCreateWeakPtr(this), &ResolverContext::HandleContextDataChange);
    UpdateMergedData(ContextDataType::ALL, false);
}

ResolverContext::ResolverContext(const std::string& path)
{
    PreventContextDataChangedNotification blockContextDataNotifications;

    // when a data context element gets changed, we need to update our merged data
    m_contextDataChangedNoticeKey
        = TfNotice::Register(TfCreateWeakPtr(this), &ResolverContext::HandleContextDataChange);

    auto contextData = GetContextDataFromFile(path);
    if (contextData.has_value()) {
        m_apiData = contextData.value();
    }
    // minimally update merged data
    UpdateMergedData(ContextDataType::ALL, false);
}

ResolverContext::ResolverContext(const std::vector<std::string>& searchPath)
{
    PreventContextDataChangedNotification blockContextDataNotifications;
    // when a data context element gets changed, we need to update our merged data
    m_contextDataChangedNoticeKey
        = TfNotice::Register(TfCreateWeakPtr(this), &ResolverContext::HandleContextDataChange);

    {
        std::for_each(searchPath.begin(), searchPath.end(), [this](const std::string& path) {
            m_apiData.searchPaths.AddPath(path);
        });
    }
    // minimally update merged data
    UpdateMergedData(ContextDataType::ALL, false);
}

ResolverContext::ResolverContext(const ResolverContext& copy)
{
    PreventContextDataChangedNotification blockContextDataNotifications;
    // when a data context element gets changed, we need to update our merged data
    m_contextDataChangedNoticeKey
        = TfNotice::Register(TfCreateWeakPtr(this), &ResolverContext::HandleContextDataChange);

    {
        m_apiData = copy.m_apiData;
        m_mergedData = copy.m_mergedData;
    }
}

ResolverContext::~ResolverContext()
{
    // unregister the notice callback
    TfNotice::Revoke(m_contextDataChangedNoticeKey);
}

ResolverContext* ResolverContext::GetDefaultContext()
{
    static ResolverContext defaultContext;
    return &defaultContext;
}

bool ResolverContext::operator<(const ResolverContext& rhs) const
{
    // There is no actual usage for this operator for now
    // maybe in the future we can use this to sort contexts by priority
    return true;
}

bool ResolverContext::operator==(const ResolverContext& rhs) const { return true; }

bool ResolverContext::operator!=(const ResolverContext& rhs) const { return !(*this == rhs); }

void ResolverContext::HandleContextDataChange(const ArContextDataChanged& notice)
{
    UpdateMergedData(notice.GetContextDataType());
}

void ResolverContext::UpdateMergedData(const ContextDataType& type, bool refreshResolver)
{
    PreventContextDataChangedNotification blockContextDataNotifications;
    if (type == ContextDataType::ALL) {
        // For full update, start from scratch
        m_mergedData = ContextData();
    } else {
        // For partial update, start from existing merged data
        // and only update the relevant parts
        if (type == ContextDataType::TOKEN) {
            m_mergedData.tokenPairs.Clear();
        } else if (type == ContextDataType::SEARCHPATH) {
            m_mergedData.searchPaths.Clear();
        } else if (type == ContextDataType::REMAPPING) {
            m_mergedData.remappingPaths.Clear();
        } else if (type == ContextDataType::REGEX) {
            m_mergedData.remappingRegex.Clear();
        }
    }

    for (const auto& contextDataName : ContextDataRegistry::GetActiveContextDataSetNames()) {
        auto contextData = RetrieveContextData(contextDataName);
        if (contextData.has_value()) {
            // If the context data is valid, add its data
            const auto& data = contextData->get();
            if (type == ContextDataType::ALL || type == ContextDataType::TOKEN) {
                m_mergedData.tokenPairs.AddMappingPairs(
                    data.tokenPairs,
                    false /* prevent overriding the value if a
                             token was set already; keep declaration priority */);
            }
            if (type == ContextDataType::ALL || type == ContextDataType::SEARCHPATH) {
                m_mergedData.searchPaths.AddPaths(data.searchPaths);
            }
            if (type == ContextDataType::ALL || type == ContextDataType::REMAPPING) {
                m_mergedData.remappingPaths.AddMappingPairs(
                    data.remappingPaths,
                    false /* prevent overriding the value if a
                             token was set already; keep declaration priority */);
            }
            if (type == ContextDataType::ALL || type == ContextDataType::REGEX) {
                m_mergedData.remappingRegex.AddMappingPairs(
                    data.remappingRegex,
                    false /* prevent overriding the value if a
                             token was set already; keep declaration priority */);
            }
        }
    }

    if (refreshResolver) {
        ArNotice::ResolverChanged([this](const ArResolverContext& ctx) {
            return ctx.Get<ResolverContext>() == this;
        }).Send();
    }
}

MappingPairs ResolverContext::GetTokenMappingPairs() const { return m_mergedData.tokenPairs; }

bool ResolverContext::AddTokenMappingPair(const std::string& key, const std::string& value)
{
    return m_apiData.tokenPairs.AddMappingPair(key, value);
}

bool ResolverContext::AddTokenMappingPair(
    const std::string&                  key,
    TokenValueEvaluator::ValueEvaluator callback)
{
    return m_apiData.tokenPairs.AddMappingPair(key, DYNAMIC_TOKEN_VALUE(callback));
}

bool ResolverContext::AddTokenMappingPair(
    const std::string&                   key,
    std::shared_ptr<TokenValueEvaluator> evaluator)
{
    return m_apiData.tokenPairs.AddMappingPair(key, evaluator);
}

bool ResolverContext::RemoveTokenMappingByKey(const std::string& key)
{
    return m_apiData.tokenPairs.RemoveMappingByKey(key);
}

const std::vector<std::string>& ResolverContext::GetSearchPaths() const
{
    return m_mergedData.searchPaths;
}

bool ResolverContext::AddSearchPath(const std::string& searchPath)
{
    return m_apiData.searchPaths.AddPath(searchPath);
}

bool ResolverContext::RemoveSearchPath(const std::string& searchPath)
{
    return m_apiData.searchPaths.RemovePath(searchPath);
}

bool ResolverContext::ClearSearchPath()
{
    m_apiData.searchPaths.Clear();
    return true;
}

MappingPairs ResolverContext::GetRemappingPaths() const { return m_mergedData.remappingPaths; }

bool ResolverContext::AddRemappingPath(const std::string& oldPath, const std::string& newPath)
{
    return m_apiData.remappingPaths.AddMappingPair(oldPath, newPath);
}

bool ResolverContext::RemoveRemappingPath(const std::string& oldPath)
{
    return m_apiData.remappingPaths.RemoveMappingByKey(oldPath);
}

bool ResolverContext::ClearRemappingPath()
{
    m_apiData.remappingPaths.Clear();
    return true;
}

MappingPairs ResolverContext::GetRemappingRegex() const { return m_mergedData.remappingRegex; }

MappingPairs ResolverContext::GetRemappingRegexs() const { return GetRemappingRegex(); }

bool ResolverContext::AddRemappingRegex(const std::string& expression, const std::string& newPath)
{
    return m_apiData.remappingRegex.AddMappingPair(expression, newPath);
}

bool ResolverContext::RemoveRemappingRegex(const std::string& expression)
{
    return m_apiData.remappingRegex.RemoveMappingByKey(expression);
}

bool ResolverContext::ClearRemappingRegex()
{
    m_apiData.remappingRegex.Clear();
    return true;
}

std::optional<std::reference_wrapper<const ContextData>>
ResolverContext::RetrieveContextData(const std::string& contextName) const
{
    auto contextData = ContextDataRegistry::GetContextData(contextName, false);
    if (contextData.has_value()) {
        return contextData->get();
    } else {
        if (contextName == ContextDataRegistry::GetApiMappingContextDataName()) {
            return m_apiData;
        } else {
            TF_WARN("Context data not found: %s", contextName.c_str());
        }
    }
    return std::nullopt;
}

size_t hash_value(const ResolverContext& context) { return TfHash()(context.GetSearchPaths()); }

} // namespace UsdAssetResolver
} // namespace Adsk
