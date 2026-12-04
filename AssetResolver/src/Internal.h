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

#ifndef ADSK_USD_ASSET_RESOLVER_INTERNAL_H
#define ADSK_USD_ASSET_RESOLVER_INTERNAL_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>

#include <functional>
#include <regex>
#include <string>

namespace Adsk {
namespace UsdAssetResolver {

// For token and envvar resolving
using TokenValue = std::function<std::string(const std::string&)>;

// tokens are found inside <>, {}, %% and $ delimiters
// the <> delimiters are for regular tokens  (match group 1)
// the {}, %% and $ delimiters are for environment variables
//   {} - match group 2
//   %% - match group 3
//   $  - match group 4
constexpr char const* TOKENS_REGEX
    = "[<]([^>]+)[>]|[{]([^}]+)[}]|[%]([^%]+)[%]|[$]([^$ {}%<>.\\/\\\\]+)(?=[$ {}%<>.\\/\\\\]|$)";

enum class MatchType
{
    FullMatch = 0,
    // regular token delimiters <>
    TokenGroup = 1,
    // env var token delimiters
    CurlyBraceGroup = 2,
    PercentGroup = 3,
    DollarGroup = 4
};

// exposed for unit testing
ADSKUSDASSETRESOLVER_EXPORT std::string _ResolveToken(
    const std::string& path,
    const std::regex&  tokensRegex,
    TokenValue         token_evaluator,
    TokenValue         envvar_evaluator);

// simple RAII class to set and reset a flag
class ScopeExit
{
public:
    // Constructor takes a callable object (e.g., a lambda)
    template <typename F>
    ScopeExit(F&& func)
        : m_func(std::forward<F>(func))
        , m_active(true)
    {
    }

    // Destructor executes the stored function if active
    ~ScopeExit()
    {
        if (m_active) {
            m_func();
        }
    }

    // Disable copy construction and assignment to prevent unintended multiple executions
    ScopeExit(const ScopeExit&) = delete;
    ScopeExit& operator=(const ScopeExit&) = delete;

    // Move constructor to transfer ownership and deactivate the source
    ScopeExit(ScopeExit&& other) noexcept
        : m_func(std::move(other.m_func))
        , m_active(other.m_active)
    {
        other.m_active = false;
    }

    // Move assignment operator
    ScopeExit& operator=(ScopeExit&& other) noexcept
    {
        if (this != &other) {
            if (m_active) { // Execute current function if active before overwriting
                m_func();
            }
            m_func = std::move(other.m_func);
            m_active = other.m_active;
            other.m_active = false;
        }
        return *this;
    }

    // Method to explicitly release the guard, preventing execution on destruction
    void release() { m_active = false; }

private:
    std::function<void()> m_func;   // Stores the callable object
    bool                  m_active; // Flag to control execution
};

} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_INTERNAL_H