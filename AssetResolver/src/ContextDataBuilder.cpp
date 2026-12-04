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
#include <AdskUsdAssetResolver/ContextDataBuilder.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>

#include <pxr/base/tf/diagnostic.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/pxr.h>

#include <algorithm>

PXR_NAMESPACE_USING_DIRECTIVE

namespace Adsk {
namespace UsdAssetResolver {

ContextDataBuilder& ContextDataBuilder::AddDynamicToken(
    const std::string&                  token,
    TokenValueEvaluator::ValueEvaluator callback)
{
    ContextDataRegistry::GetContextData(name, false)
        .value()
        .get()
        .tokenPairs.AddMappingPair(token, DYNAMIC_TOKEN_VALUE(callback));
    return *this;
}
ContextDataBuilder& ContextDataBuilder::AddDynamicToken(
    const std::string&                   token,
    std::shared_ptr<TokenValueEvaluator> evaluator)
{
    ContextDataRegistry::GetContextData(name, false)
        .value()
        .get()
        .tokenPairs.AddMappingPair(token, evaluator);
    return *this;
}

ContextDataBuilder&
ContextDataBuilder::AddStaticToken(const std::string& token, const std::string& value)
{
    ContextDataRegistry::GetContextData(name, false)
        .value()
        .get()
        .tokenPairs.AddMappingPair(token, STATIC_TOKEN_VALUE(value));
    return *this;
}
ContextDataBuilder& ContextDataBuilder::AddSearchPath(const std::string& path)
{
    const std::string absPath = TfAbsPath(path);
    if (absPath.empty()) {
        TF_WARN("Cannot add empty search path to context '%s'.", name.c_str());
        return *this;
    }
    ContextDataRegistry::GetContextData(name, false).value().get().searchPaths.AddPath(path);
    return *this;
}
ContextDataBuilder&
ContextDataBuilder::AddPathRemapping(const std::string& oldPath, const std::string& newPath)
{
    ContextDataRegistry::GetContextData(name, false)
        .value()
        .get()
        .remappingPaths.AddMappingPair(oldPath, newPath);
    return *this;
}
ContextDataBuilder&
ContextDataBuilder::AddRemappingRegex(const std::string& expression, const std::string& newPath)
{
    ContextDataRegistry::GetContextData(name, false)
        .value()
        .get()
        .remappingRegex.AddMappingPair(expression, newPath);
    return *this;
}
ContextDataBuilder& ContextDataBuilder::LoadMappingFile(const std::string& mappingFilePath)
{
    auto contextData = GetContextDataFromFile(mappingFilePath);
    if (contextData.has_value()) {
        ContextDataRegistry::GetContextData(name, true)->get() = contextData.value();
    } else {
        TF_WARN(
            "Failed to load mapping file '%s' for context '%s'.",
            mappingFilePath.c_str(),
            name.c_str());
    }
    return *this;
}

} // namespace UsdAssetResolver
} // namespace Adsk
