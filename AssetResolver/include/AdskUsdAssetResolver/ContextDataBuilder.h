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
#ifndef ADSK_USD_ASSET_RESOLVER_CONTEXT_DATA_BUILDER_H
#define ADSK_USD_ASSET_RESOLVER_CONTEXT_DATA_BUILDER_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>
#include <AdskUsdAssetResolver/ContextData.h>

#include <memory>

namespace Adsk {
namespace UsdAssetResolver {

// \brief The ContextDataBuilder class provides an interface for extending the asset
// resolver context allowing users to add dynamic and static tokens, as well as search paths. This
// class is designed to be used in conjunction with the ContextDataRegistry, which
// manages the context data for the asset resolver.
class ContextDataBuilder
{
public:
    std::string name;

    ContextDataBuilder(const std::string& name)
        : name(name)
    {
    }
    virtual ~ContextDataBuilder() = default;

    // \brief Adds a dynamic token to the context.
    // \param token The name of the token to add.
    // \param callback A function that returns the value of the token when called.
    // \return A reference to this ContextDataBuilder object, allowing for method
    // chaining.
    ADSKUSDASSETRESOLVER_EXPORT
    ContextDataBuilder&
    AddDynamicToken(const std::string& token, TokenValueEvaluator::ValueEvaluator callback);

    // \brief Adds a dynamic token to the context.
    // \param token The name of the token to add.
    // \param evaluator A shared pointer to a TokenValueEvaluator that will evaluate the token's
    // value.
    // \return A reference to this ContextDataBuilder object, allowing for method
    // chaining.
    ADSKUSDASSETRESOLVER_EXPORT
    ContextDataBuilder&
    AddDynamicToken(const std::string& token, std::shared_ptr<TokenValueEvaluator> evaluator);

    // \brief Adds a static token to the context.
    // \param token The name of the token to add.
    // \param value The static value of the token.
    // \return A reference to this ContextDataBuilder object, allowing for method
    // chaining
    ADSKUSDASSETRESOLVER_EXPORT ContextDataBuilder&
    AddStaticToken(const std::string& token, const std::string& value);

    // \brief Adds a search path to the context.
    // \param path The search path to add.
    // \return A reference to this ContextDataBuilder object, allowing for method
    // chaining.
    ADSKUSDASSETRESOLVER_EXPORT ContextDataBuilder& AddSearchPath(const std::string& path);

    // \brief Adds a path remapping to the context.
    // \param oldPath The path to replace.
    // \param newPath The replaced path.
    // \return A reference to this ContextDataBuilder object, allowing for method
    // chaining
    ADSKUSDASSETRESOLVER_EXPORT ContextDataBuilder&
    AddPathRemapping(const std::string& oldPath, const std::string& newPath);

    // \brief Adds a regex remapping to the context.
    // \param expression The regular expression to find path.
    // \param newPath The replaced path.
    // \return A reference to this ContextDataBuilder object, allowing for method
    // chaining
    ADSKUSDASSETRESOLVER_EXPORT ContextDataBuilder&
    AddRemappingRegex(const std::string& expression, const std::string& newPath);

    // \brief Load mapping from a file and add to the context.
    // \param mappingFilePath The path to the mapping file to load.
    // \return A reference to this ContextDataBuilder object, allowing for method
    // chaining
    ADSKUSDASSETRESOLVER_EXPORT ContextDataBuilder&
    LoadMappingFile(const std::string& mappingFilePath);
};

} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_CONTEXT_DATA_BUILDER_H
