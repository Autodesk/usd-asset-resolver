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
#ifndef ADSK_USD_ASSET_RESOLVER_ASSET_RESOLVER_CONTEXT_DATA_H
#define ADSK_USD_ASSET_RESOLVER_ASSET_RESOLVER_CONTEXT_DATA_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>

#include <pxr/base/tf/singleton.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Adsk {
namespace UsdAssetResolver {
class TokenValueEvaluator;
}
} // namespace Adsk

// Macro to define a static token value evaluator.
#define STATIC_TOKEN_VALUE(value) \
    std::make_shared<Adsk::UsdAssetResolver::TokenValueEvaluator>(true, [value]() { return value; })
// Macro to define a dynamic token value evaluator with a functor.
#define DYNAMIC_TOKEN_VALUE(functor) \
    std::make_shared<Adsk::UsdAssetResolver::TokenValueEvaluator>(false, functor)

namespace Adsk {
namespace UsdAssetResolver {

// \brief A class to evaluate token values dynamically or statically.
class ADSKUSDASSETRESOLVER_EXPORT TokenValueEvaluator
{
public:
    using ValueEvaluator = std::function<std::string(void)>;

    // \brief Constructor for dynamic token value evaluator (for derived class evaluator).
    // Those dynamic token evaluators will call the 'Evaluate' override to get the value.
    TokenValueEvaluator();
    // \brief Constructor for static or token value evaluator.
    explicit TokenValueEvaluator(bool is_static, ValueEvaluator functor);
    virtual ~TokenValueEvaluator() = default;

    // Enable move/copy operations. We don't mark noexcept because
    // `ValueEvaluator` (std::function) move is not guaranteed noexcept.
    TokenValueEvaluator(TokenValueEvaluator&&) = default;
    TokenValueEvaluator& operator=(TokenValueEvaluator&&) = default;
    TokenValueEvaluator(const TokenValueEvaluator&) = default;
    TokenValueEvaluator& operator=(const TokenValueEvaluator&) = default;

    // \brief Evaluates the token value.
    // If the token is static, it returns the value directly.
    // If the token is dynamic, it calls the evaluator function to get the value.
    // \return The evaluated token value as a string.
    const std::string operator()();
    // \brief Get the static token value (do not evaluate to stay const)
    // \return If the token is static, it returns the value directly.
    // If the token is dynamic, the static "</dynamic>" string
    const std::string operator()() const;

    // signal to the resolver context that the value has changed
    void ChangeNotification() const;

    bool IsStatic() const { return m_isStatic; }

protected:
    // \brief Override this method in derived classes to provide dynamic evaluation.
    virtual const std::string Evaluate();
    // The evaluator method to call when evaluating the token value.
    ValueEvaluator m_evaluator;

private:
    bool        m_isStatic { true };
    std::string m_value;
};

enum class ContextDataType
{
    TOKEN,
    SEARCHPATH,
    REMAPPING,
    REGEX,
    ALL
};

// \brief A class to hold pairs of string keys and values.
// The values can be either static or dynamic token evaluators.
class ADSKUSDASSETRESOLVER_EXPORT MappingPairs
{
public:
    MappingPairs();
    virtual ~MappingPairs();

    // Enable move/copy operations explicitly. Moves will be used when available.
    MappingPairs(MappingPairs&&) = default;
    MappingPairs& operator=(MappingPairs&&) = default;
    MappingPairs(const MappingPairs&) = default;
    MappingPairs& operator=(const MappingPairs& copy);

    using iterator
        = std::vector<std::pair<std::string, std::shared_ptr<TokenValueEvaluator>>>::iterator;
    using const_iterator
        = std::vector<std::pair<std::string, std::shared_ptr<TokenValueEvaluator>>>::const_iterator;

    iterator       begin();
    const_iterator begin() const;
    const_iterator cbegin() const;
    iterator       end();
    const_iterator end() const;
    const_iterator cend() const;
    size_t         size() const;
    bool           empty() const;

    ContextDataType GetDataType() const { return m_dataType; }

    // \brief Finds a mapping pair by key.
    // \param key The key to search for.
    // \return An iterator to the found pair, or end() if not found.
    iterator Find(const std::string& key);
    // \brief Finds a mapping pair by key (const version).
    // \param key The key to search for.
    // \return A const iterator to the found pair, or end() if not found.
    const_iterator Find(const std::string& key) const;

    // \brief Adds a mapping pair to the collection (for static value).
    // \param key The key for the mapping pair.
    // \param value The static value for the mapping pair.
    // \param update If true, updates the existing pair if found.
    // \return True if the pair was added or updated, false if the key already exists and update is
    // false.
    virtual bool
    AddMappingPair(const std::string& key, const std::string& value, bool update = true);

    // \brief Adds a mapping pair to the collection.
    // \param key The key for the mapping pair.
    // \param value The TokenValueEvaluator for the mapping pair.
    // \param update If true, updates the existing pair if found.
    // \return True if the pair was added or updated, false if the key already exists and update is
    // false.
    bool AddMappingPair(
        const std::string&                   key,
        std::shared_ptr<TokenValueEvaluator> value,
        bool                                 update = true);

    // \brief Adds multiple mapping pairs to the collection.
    // \param mappingPairs The mapping pairs to add.
    // \param update If true, updates existing pairs if found.
    // \return True if at least one pair was added or updated, false if no pairs were added.
    bool AddMappingPairs(const MappingPairs& mappingPairs, bool update = true);

    // \brief Removes a mapping pair by key.
    // \param key The key of the mapping pair to remove.
    // \return True if the pair was removed, false if the key was not found.
    virtual bool RemoveMappingByKey(const std::string& key);

    // \brief Clears all mapping pairs.
    void Clear();

protected:
    std::vector<std::pair<std::string, std::shared_ptr<TokenValueEvaluator>>> m_pairs;

    virtual bool IsValidKey(const std::string& key) const { return !key.empty(); }
    virtual bool IsValidValue(const std::string& value) const { return !value.empty(); }

    ContextDataType m_dataType { ContextDataType::TOKEN };
};

// \brief A class to hold token mapping pairs.
// Inherits from MappingPairs and keeps the same validation rules.
// This class is mainly for semantic clarity.
class ADSKUSDASSETRESOLVER_EXPORT TokenMappingPairs : public MappingPairs
{
public:
    TokenMappingPairs() = default;
    ~TokenMappingPairs() override = default;
    TokenMappingPairs(TokenMappingPairs&&) = default;
    TokenMappingPairs& operator=(TokenMappingPairs&&) = default;
    TokenMappingPairs(const TokenMappingPairs&) = default;
    TokenMappingPairs& operator=(const TokenMappingPairs&) = default;
};

// \brief A class to hold path mapping pairs.
// Inherits from MappingPairs and overrides validation rules
// to ensure keys and values are valid paths.
class ADSKUSDASSETRESOLVER_EXPORT PathMappingPairs : public MappingPairs
{
public:
    PathMappingPairs();
    ~PathMappingPairs() override = default;
    PathMappingPairs(PathMappingPairs&&) = default;
    PathMappingPairs& operator=(PathMappingPairs&&) = default;
    PathMappingPairs(const PathMappingPairs&) = default;
    PathMappingPairs& operator=(const PathMappingPairs&) = default;

    bool AddMappingPair(const std::string& key, const std::string& value, bool update = true)
        override final;
    bool RemoveMappingByKey(const std::string& key) override final;
};

// \brief A class to hold regex mapping pairs.
// Inherits from MappingPairs and overrides validation rules
// to ensure keys are valid regex patterns and values are valid paths.
class ADSKUSDASSETRESOLVER_EXPORT RegexMappingPairs : public MappingPairs
{
public:
    RegexMappingPairs();
    ~RegexMappingPairs() override = default;
    RegexMappingPairs(RegexMappingPairs&&) = default;
    RegexMappingPairs& operator=(RegexMappingPairs&&) = default;
    RegexMappingPairs(const RegexMappingPairs&) = default;
    RegexMappingPairs& operator=(const RegexMappingPairs&) = default;

    bool AddMappingPair(const std::string& key, const std::string& value, bool update = true)
        override final;
};

class ADSKUSDASSETRESOLVER_EXPORT PathArray
{
public:
    PathArray();
    ~PathArray();
    PathArray(PathArray&&) = default;
    PathArray& operator=(PathArray&&) = default;
    PathArray(const PathArray&) = default;
    PathArray& operator=(const PathArray& copy);

    operator const std::vector<std::string>&() const;

    // \brief Add a path to the path array
    // only inserts the path if it is not already in the search paths
    // \param path Path to add
    // \return true if the path was added, false if it was already present
    bool AddPath(const std::string& path);
    // \param paths Paths to add the path array (expected to be TfNorm)
    void AddPaths(const std::vector<std::string>& paths);
    bool RemovePath(const std::string& path);
    void Clear();

protected:
    std::vector<std::string> m_paths;
};

class ADSKUSDASSETRESOLVER_EXPORT ContextData
{
public:
    ContextData() = default;
    ContextData(const ContextData&) = default;
    ContextData& operator=(const ContextData& copy);
    ContextData(ContextData&&) = default;
    ContextData& operator=(ContextData&&) = default;

    // \brief Get the mapping pairs as a vector of string pairs for a given context data type.
    // This is useful for UI display purposes, where we want to show the values of
    // the mapping pairs. The value are not evaluated; if dynamic it will return '</dynamic>'. For
    // unsupported context data types, an empty vector will be returned and a warning will be
    // issued.
    // \param type The context data type to get the pairs for (supported types are TOKEN, REGEX,
    // REMAPPING).
    std::vector<std::pair<std::string, std::string>>
    GetPairsAsString(const ContextDataType& type) const;

    PathArray         searchPaths;
    TokenMappingPairs tokenPairs;
    PathMappingPairs  remappingPaths;
    RegexMappingPairs remappingRegex;
};

// \brief Retrieves the ContextData from a given mapping file.
// \param filePath The path to the mapping file (for now only support USD files)
// \return An optional ContextData object if the file was successfully read and parsed,
// 	   std::nullopt otherwise.
ADSKUSDASSETRESOLVER_EXPORT
std::optional<ContextData> GetContextDataFromFile(const std::string& filePath);

} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_ASSET_RESOLVER_CONTEXT_DATA_H
