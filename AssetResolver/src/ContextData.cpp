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

#include <AdskUsdAssetResolver/ContextData.h>
#include <AdskUsdAssetResolver/Notice.h>

#include <pxr/base/tf/diagnostic.h>
#include <pxr/base/tf/instantiateSingleton.h>
#include <pxr/base/tf/notice.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/stringUtils.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/ar/resolver.h>
#include <pxr/usd/sdf/layer.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <functional>
#include <regex>

PXR_NAMESPACE_USING_DIRECTIVE

namespace Adsk {
namespace UsdAssetResolver {

TokenValueEvaluator::TokenValueEvaluator()
    : m_isStatic(false)
    , m_value()
{
    m_evaluator = std::bind(&TokenValueEvaluator::Evaluate, this);
}

TokenValueEvaluator::TokenValueEvaluator(bool is_static, ValueEvaluator functor)
    : m_isStatic(is_static)
    , m_value()
    , m_evaluator(functor)
{
    if (m_isStatic) {
        m_value = m_evaluator();
    }
}

const std::string TokenValueEvaluator::operator()() { return m_isStatic ? m_value : m_evaluator(); }
const std::string TokenValueEvaluator::operator()() const
{
    // the evaluator is not called to stay const
    return m_isStatic ? m_value : "</dynamic>";
}

const std::string TokenValueEvaluator::Evaluate() { return ""; }

void TokenValueEvaluator::ChangeNotification() const
{
    // TODO - notify owner MappingPairs if any [mappingpair:type]
    SendContextDataChanged(ContextDataType::TOKEN);
}

MappingPairs::MappingPairs() = default;
MappingPairs::~MappingPairs() = default;

MappingPairs::iterator       MappingPairs::begin() { return m_pairs.begin(); }
MappingPairs::const_iterator MappingPairs::begin() const { return m_pairs.begin(); }
MappingPairs::const_iterator MappingPairs::cbegin() const { return m_pairs.cbegin(); }
MappingPairs::iterator       MappingPairs::end() { return m_pairs.end(); }
MappingPairs::const_iterator MappingPairs::end() const { return m_pairs.end(); }
MappingPairs::const_iterator MappingPairs::cend() const { return m_pairs.cend(); }
size_t                       MappingPairs::size() const { return m_pairs.size(); }
bool                         MappingPairs::empty() const { return m_pairs.empty(); }

MappingPairs& MappingPairs::operator=(const MappingPairs& copy)
{
    m_dataType = copy.m_dataType;
    m_pairs = copy.m_pairs;
    SendContextDataChanged(m_dataType);
    return *this;
}

MappingPairs::iterator MappingPairs::Find(const std::string& key)
{
    return std::find_if(
        m_pairs.begin(), m_pairs.end(), [&key](const auto& pair) { return pair.first == key; });
}

MappingPairs::const_iterator MappingPairs::Find(const std::string& key) const
{
    return std::find_if(
        m_pairs.cbegin(), m_pairs.cend(), [&key](const auto& pair) { return pair.first == key; });
}

bool MappingPairs::AddMappingPair(
    const std::string& key,
    const std::string& value,
    bool               update /* true */)
{
    if (!IsValidKey(key) || !IsValidValue(value)) {
        return false; // Invalid key or value
    }
    return AddMappingPair(key, STATIC_TOKEN_VALUE(value), update);
}

bool MappingPairs::AddMappingPair(
    const std::string&                   key,
    std::shared_ptr<TokenValueEvaluator> value,
    bool                                 update /* true */)
{
    if (!IsValidKey(key)) {
        return false; // Invalid key
    }
    auto it = Find(key);
    if (it != m_pairs.end()) {
        if (update) {
            it->second = value; // Update existing value
            SendContextDataChanged(m_dataType);
            return true;
        } else {
            return false; // Key already exists and update is not allowed
        }
    }
    m_pairs.emplace_back(key, value); // Add new pair
    SendContextDataChanged(m_dataType);
    return true;
}

bool MappingPairs::AddMappingPairs(const MappingPairs& mappingPairs, bool update /* true */)
{
    if (mappingPairs.m_pairs.empty()) {
        return false; // No pairs to add
    }
    for (auto pair : mappingPairs.m_pairs) {
        AddMappingPair(pair.first, pair.second, update);
    }
    return true;
}

bool MappingPairs::RemoveMappingByKey(const std::string& key)
{
    auto it = Find(key);
    if (it != m_pairs.end()) {
        m_pairs.erase(it);
        SendContextDataChanged(m_dataType);
        return true;
    }
    return false;
}

void MappingPairs::Clear()
{
    if (m_pairs.empty()) {
        return; // No pairs to clear
    }
    m_pairs.clear();
    SendContextDataChanged(m_dataType);
    return; // Successfully cleared
}

PathMappingPairs::PathMappingPairs()
    : MappingPairs()
{
    m_dataType = ContextDataType::REMAPPING;
}

bool PathMappingPairs::AddMappingPair(
    const std::string& oldPath,
    const std::string& newPath,
    bool               update /* = true */)
{
    assert(!oldPath.empty() && !newPath.empty());
    if (oldPath.empty() || newPath.empty()) {
        TF_WARN("Empty original or replacement path in remappingPaths");
        return false;
    }
    // TfNormPath will not return an empty string or handle any validation
    std::string normalizedOldPath = TfNormPath(oldPath);
    std::string normalizedNewPath = TfNormPath(newPath);

    if (normalizedOldPath == normalizedNewPath) {
        TF_WARN("Original and replacement paths are the same: %s", oldPath.c_str());
        return false;
    }
    return MappingPairs::AddMappingPair(normalizedOldPath, normalizedNewPath, update);
}

bool PathMappingPairs::RemoveMappingByKey(const std::string& key)
{
    if (key.empty()) {
        TF_WARN("Empty path in remappingPaths");
        return false;
    }
    return MappingPairs::RemoveMappingByKey(TfNormPath(key));
}

RegexMappingPairs::RegexMappingPairs()
    : MappingPairs()
{
    m_dataType = ContextDataType::REGEX;
}

bool RegexMappingPairs::AddMappingPair(
    const std::string& expression,
    const std::string& newPath,
    bool               update /* = true */)
{
    assert(!expression.empty() && !newPath.empty());
    if (expression.empty() || newPath.empty()) {
        TF_WARN("Empty regular expression or replacement path in remappingRegex");
        return false;
    }
    try {
        std::regex re(expression);
    } catch (const std::regex_error& e) {
        TF_WARN("Invalid regex pattern '%s': %s", expression.c_str(), e.what());
        return false;
    }
    std::string normalizedNewPath = TfNormPath(newPath);
    return MappingPairs::AddMappingPair(expression, normalizedNewPath, update);
}

PathArray::PathArray() = default;
PathArray::~PathArray() = default;

PathArray::operator const std::vector<std::string>&() const { return m_paths; }

PathArray& PathArray::operator=(const PathArray& copy)
{
    m_paths = copy.m_paths;
    SendContextDataChanged(ContextDataType::SEARCHPATH);
    return *this;
}

bool PathArray::AddPath(const std::string& path)
{
    if (path.empty()) {
        return false;
    }
    std::string forwardPath = path;
    std::replace(forwardPath.begin(), forwardPath.end(), '\\', '/');
    // only insert the path if it is not already in the search paths
    if (std::find(m_paths.begin(), m_paths.end(), forwardPath) == m_paths.end()) {
        m_paths.push_back(forwardPath);
        SendContextDataChanged(ContextDataType::SEARCHPATH);
        return true;
    }
    return false;
}

void PathArray::AddPaths(const std::vector<std::string>& paths_to_insert)
{
    // only insert the path if it is not already in the search paths
    {
        PreventContextDataChangedNotification blockContextDataNotifications;
        std::copy_if(
            paths_to_insert.begin(),
            paths_to_insert.end(),
            std::back_inserter(m_paths),
            [this](auto path) {
                return std::find(m_paths.begin(), m_paths.end(), path) == m_paths.end();
            });
    }
    SendContextDataChanged(ContextDataType::SEARCHPATH);
}

bool PathArray::RemovePath(const std::string& path)
{
    if (path.empty()) {
        return false;
    }
    std::string forwardPath = path;
    std::replace(forwardPath.begin(), forwardPath.end(), '\\', '/');
    auto it = std::find(m_paths.begin(), m_paths.end(), forwardPath);
    if (it != m_paths.end()) {
        m_paths.erase(it);
        SendContextDataChanged(ContextDataType::SEARCHPATH);
        return true;
    }
    return false;
}

void PathArray::Clear()
{
    m_paths.clear();
    SendContextDataChanged(ContextDataType::SEARCHPATH);
}

ContextData& ContextData::operator=(const ContextData& copy)
{
    {
        PreventContextDataChangedNotification blockContextDataNotifications;
        searchPaths = copy.searchPaths;
        tokenPairs = copy.tokenPairs;
        remappingPaths = copy.remappingPaths;
        remappingRegex = copy.remappingRegex;
    }
    SendContextDataChanged();
    return *this;
}

std::vector<std::pair<std::string, std::string>>
ContextData::GetPairsAsString(const ContextDataType& type) const
{
    std::vector<std::pair<std::string, std::string>> pairsAsString;

    auto AddPairsAsString = [&pairsAsString](const auto& mappingPairs) {
        for (const auto& item : mappingPairs) {
            if (!item.second) {
                TF_WARN("Null TokenValueEvaluator for key '%s'", item.first.c_str());
                continue;
            }
            const auto* evaluator = static_cast<const TokenValueEvaluator*>(item.second.get());
            pairsAsString.emplace_back(item.first, (*evaluator)());
        }
    };

    switch (type) {
    case ContextDataType::TOKEN: AddPairsAsString(tokenPairs); break;
    case ContextDataType::REGEX: AddPairsAsString(remappingRegex); break;
    case ContextDataType::REMAPPING: AddPairsAsString(remappingPaths); break;
    default: TF_WARN("Unsupported context data type for GetPairsAsString");
    }
    return pairsAsString;
}

// static
std::optional<ContextData> GetContextDataFromFile(const std::string& filePath)
{
    PreventContextDataChangedNotification blockContextDataNotifications;

    if (filePath.empty()) {
        // skipping, load context data no possible from an empty file path
        return std::nullopt;
    }
    // For now only support USD files, but this could be extended to support Json
    std::array<std::string, 3> usdFilePathExts { "usd", "usdc", "usda" };
    auto                       filePathHasExt = [&filePath](const std::string& ext) {
        return TfStringToLower(TfGetExtension(filePath)) == ext;
    };
    if (std::none_of(usdFilePathExts.begin(), usdFilePathExts.end(), filePathHasExt)) {
        TF_WARN("The mapping file '%s' is not a USD file.", filePath.c_str());
        return std::nullopt;
    }

    SdfLayerRefPtr layer = SdfLayer::FindOrOpen(TfAbsPath(filePath));
    if (!layer) {
        TF_WARN("The mapping file '%s' cannot be loaded.", filePath.c_str());
        return std::nullopt;
    }

    ContextData context;

    VtDictionary layerMetaData = layer->GetCustomLayerData();
    // load the pairs to tokenMappingPairs
    VtDictionary::const_iterator it = layerMetaData.find("adsk_ar_token_mapping_pairs");
    if (it != layerMetaData.end()) {
        VtStringArray pairData = it->second.Get<VtStringArray>();
        if (pairData.size() % 2 != 0) {
            TF_WARN("Odd number of items in adsk_ar_token_mapping_pairs. Abandoning the token "
                    "loading process.");
            return std::nullopt;
        }
        for (size_t i = 1; i < pairData.size(); i += 2) {
            std::string value = pairData[i];
            context.tokenPairs.AddMappingPair(pairData[i - 1], STATIC_TOKEN_VALUE(value));
        }
    }

    // load the search path
    it = layerMetaData.find("adsk_ar_search_paths");
    if (it != layerMetaData.end()) {
        PXR_INTERNAL_NS::VtStringArray searchPathData
            = it->second.Get<PXR_INTERNAL_NS::VtStringArray>();
        // Convert to std::vector
        // Maybe we should use Vtarry to store it at the beginning?
        std::vector<std::string> searchPathVec(searchPathData.begin(), searchPathData.end());
        for (auto path : searchPathVec) {
            context.searchPaths.AddPath(path);
        }
    }

    // load the remapping paths
    it = layerMetaData.find("adsk_ar_path_mapping_pairs");
    if (it != layerMetaData.end()) {
        PXR_INTERNAL_NS::VtStringArray remappingPathData
            = it->second.Get<PXR_INTERNAL_NS::VtStringArray>();
        if (remappingPathData.size() % 2 != 0) {
            TF_WARN("Odd number of items in adsk_ar_path_mapping_pairs. Abandoning the remapping "
                    "loading "
                    "process.");
            return std::nullopt;
        }
        for (size_t i = 1; i < remappingPathData.size(); i += 2) {
            context.remappingPaths.AddMappingPair(remappingPathData[i - 1], remappingPathData[i]);
        }
    }

    // load the remapping regexs
    it = layerMetaData.find("adsk_ar_regex_mapping_pairs");
    if (it != layerMetaData.end()) {
        PXR_INTERNAL_NS::VtStringArray remappingRegexData
            = it->second.Get<PXR_INTERNAL_NS::VtStringArray>();
        if (remappingRegexData.size() % 2 != 0) {
            TF_WARN("Odd number of items in adsk_ar_regex_mapping_pairs. Abandoning the remapping "
                    "loading "
                    "process.");
            return std::nullopt;
        }
        for (size_t i = 1; i < remappingRegexData.size(); i += 2) {
            context.remappingRegex.AddMappingPair(remappingRegexData[i - 1], remappingRegexData[i]);
        }
    }

    return context;
}

} // namespace UsdAssetResolver
} // namespace Adsk
