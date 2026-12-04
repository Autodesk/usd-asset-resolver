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

#include <AdskUsdAssetResolver/AdskUsdAssetResolverVersion.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>
#include <AdskUsdAssetResolver/Resolver.h>

#include <pxr/base/arch/fileSystem.h>
#include <pxr/base/arch/systemInfo.h>
#include <pxr/base/tf/errorMark.h>
#include <pxr/base/tf/fileUtils.h>
#include <pxr/base/tf/getenv.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/safeOutputFile.h>
#include <pxr/base/tf/staticData.h>
#include <pxr/base/tf/stringUtils.h>
#include <pxr/base/vt/value.h>
#include <pxr/pxr.h>
#include <pxr/usd/ar/defineResolver.h>
#include <pxr/usd/ar/filesystemAsset.h>
#include <pxr/usd/ar/filesystemWritableAsset.h>
#include <pxr/usd/ar/resolverScopedCache.h>

#include <cassert>
#include <fstream>
#include <iostream>
#include <regex>

PXR_NAMESPACE_USING_DIRECTIVE

PXR_NAMESPACE_OPEN_SCOPE
AR_DEFINE_RESOLVER(Adsk::UsdAssetResolver::Resolver, ArResolver);
PXR_NAMESPACE_CLOSE_SCOPE

namespace Adsk {
namespace UsdAssetResolver {

std::string VersionInfo()
{
    return ADSK_USD_ASSET_RESOLVER_FULL_VERSION "\nUSD " + std::to_string(PXR_MAJOR_VERSION) + "."
        + std::to_string(PXR_MINOR_VERSION) + "." + std::to_string(PXR_PATCH_VERSION);
}

static bool _IsFileRelative(const std::string& path)
{
    return path.find("./") == 0 || path.find("../") == 0;
}

static bool _IsRelativePath(const std::string& path)
{
    return (!path.empty() && TfIsRelativePath(path));
}

static bool _IsSearchPath(const std::string& path)
{
    return _IsRelativePath(path) && !_IsFileRelative(path);
}

static std::vector<std::string> _ParseSearchPaths(const std::string& pathStr)
{
    return TfStringTokenize(pathStr, ARCH_PATH_LIST_SEP);
}

static std::string _AnchorRelativePath(const std::string& anchorPath, const std::string& path)
{
    if (TfIsRelativePath(anchorPath) || !_IsRelativePath(path)) {
        return path;
    }

    // Ensure we are using forward slashes and not back slashes.
    std::string forwardPath = anchorPath;
    std::replace(forwardPath.begin(), forwardPath.end(), '\\', '/');

    // If anchorPath does not end with a '/', we assume it is specifying
    // a file, strip off the last component, and anchor the path to that
    // directory.
    const std::string anchoredPath
        = TfStringCatPaths(TfStringGetBeforeSuffix(forwardPath, '/'), path);
    return TfNormPath(anchoredPath);
}

static ArResolvedPath _ResolveAnchored(const std::string& anchorPath, const std::string& path)
{
    std::string resolvedPath = path;
    if (!anchorPath.empty()) {
        // XXX - CLEANUP:
        // It's tempting to use AnchorRelativePath to combine the two
        // paths here, but that function's file-relative anchoring
        // causes consumers to break.
        //
        // Ultimately what we should do is specify whether anchorPath
        // in both Resolve and _AnchorRelativePath can be files or directories
        // and fix up all the callers to accommodate this.
        resolvedPath = TfStringCatPaths(anchorPath, path);
    }

    // Use TfAbsPath to ensure we return an absolute path using the
    // platform-specific representation (e.g. '\' as path separators
    // on Windows.
    return TfPathExists(resolvedPath) ? ArResolvedPath(TfAbsPath(resolvedPath)) : ArResolvedPath();
}

static thread_local std::regex s_tokensRegex;
static thread_local bool       s_tokensRegexInitialized = false;
// Helper to ensure regex is compiled once per thread
static bool EnsureTokensRegexCompiled()
{
    if (!s_tokensRegexInitialized) {
        try {
            s_tokensRegex = std::regex(TOKENS_REGEX);
            s_tokensRegexInitialized = true;
        } catch (const std::regex_error& e) {
            TF_WARN("Invalid TOKENS_REGEX pattern: %s", e.what());
            return false;
        }
    }
    return true;
}

std::string _ResolveToken(
    const std::string& path,
    const std::regex&  tokensRegex,
    TokenValue         token_evaluator,
    TokenValue         envvar_evaluator)
{
    std::string result;
    auto        pos = path.cbegin();

    constexpr int fullMatchGroup = static_cast<int>(MatchType::FullMatch);
    constexpr int tokenGroup = static_cast<int>(MatchType::TokenGroup);
    std::string   to_solve = path;
    for (std::smatch match; std::regex_search(to_solve, match, tokensRegex);) {
        // Get the start and end positions of the match
        result += match.prefix(); // append text before the match

        // Extract the token
        bool replaced = false;
        for (auto i = 0; i < match.size(); ++i) {
            if (i == fullMatchGroup) {
                continue; // skip the full match
            }
            std::string replacement
                = (match[i].matched ? (i == tokenGroup ? token_evaluator(match[i].str())
                                                       : envvar_evaluator(match[i].str()))
                                    : "");
            if (!replacement.empty()) {
                replaced = true;
                result += replacement;
                break; // only one group will match, so we can break here
            }
        }
        if (!replaced) {
            result += match[0]; // if no replacement found, keep the original text
        }
        to_solve = match.suffix();
    }
    if (!to_solve.empty()) {
        if (result.empty()) {
            // no matches found, return original string
            return path;
        }
        result += to_solve; // append text after the last match
    }

    return result;
}

static std::string _ResolveRemap(const std::string& path, MappingPairs& remappingPaths)
{
    std::string result = TfNormPath(path);
    for (auto& remap : remappingPaths) {
        if (result.find(remap.first) != std::string::npos) {
            result = TfStringReplace(result, remap.first, remap.second->operator()());
        }
    }
    return TfNormPath(result);
}

static std::string _ResolveRegex(const std::string& path, MappingPairs& remappingRegex)
{
    std::string result = TfNormPath(path);
    for (auto& remap : remappingRegex) {
        try {
            // we might want to cache the compiled regexes if this becomes a bottleneck
            std::regex re(remap.first);
            result = std::regex_replace(result, re, remap.second->operator()());
        } catch (const std::regex_error& e) {
            TF_WARN("Invalid regex '%s': %s", remap.first.c_str(), e.what());
        }
    }
    return TfNormPath(result);
}

Resolver::Resolver()
{
    std::unique_lock<std::shared_mutex> lock(m_resolvedPathCacheMutex);
    // The number indicates the load factor threshold to trigger a rehash.
    m_resolvedPathCache.max_load_factor(0.7f);
    // Reserving for 32k to avoid rehashing costs
    m_resolvedPathCache.reserve(32768);
}

struct UnresolvedTokenInfo
{
    std::string originalText; // the full match text, e.g. "<myToken>" or "{MY_VAR}", "%MY_VAR%" and
                              // "$MY_VAR"
    std::string name;         // the extracted name, e.g. "myToken" or "MY_VAR"
    bool        isToken;      // true if it was a <> token, false if it was an envvar
};

std::vector<UnresolvedTokenInfo>
_FindUnresolvedTokens(const std::string& resolvedPath, const std::regex& tokensRegex)
{
    std::vector<UnresolvedTokenInfo> unresolved;

    constexpr int fullMatchGroup = static_cast<int>(MatchType::FullMatch);
    constexpr int tokenGroup = static_cast<int>(MatchType::TokenGroup);

    std::string to_scan = resolvedPath;
    for (std::smatch match; std::regex_search(to_scan, match, tokensRegex);) {
        for (auto i = 0; i < match.size(); ++i) {
            if (i == fullMatchGroup) {
                continue;
            }
            if (match[i].matched) {
                unresolved.push_back({ match[fullMatchGroup].str(),
                                       match[i].str(),
                                       /*isToken=*/i == tokenGroup });
                break; // only one group will match
            }
        }
        to_scan = match.suffix();
    }

    return unresolved;
}

ArResolvedPath Resolver::ResolveWithDetails(
    const std::string&       path,
    const ArResolverContext& context,
    ResolveDetailsInfo&      details) const
{
    if (path.empty()) {
        details.resolvedPathExists = false;
        return ArResolvedPath();
    }

    assert(
        !ContextDataRegistry::ms_initializing
        && "The ContextDataRegistry should already have been initialized.");
    if (ContextDataRegistry::ms_initializing) {
        return _ResolveAnchored(std::string(), path);
    }

    const ResolverContext* ctx = context.Get<ResolverContext>();
    if (ctx) {
        std::string result = path;

        // resolve token
        auto tokenPairs = ctx->GetTokenMappingPairs();
        if (!EnsureTokensRegexCompiled()) {
            result = path; // fallback: return input unchanged
        } else {
            result = _ResolveToken(
                result,
                s_tokensRegex,
                [&tokenPairs, &details](const std::string& token) {
                    auto it = tokenPairs.Find(token);
                    if (it != tokenPairs.end()) {
                        auto value = it->second->operator()();
                        details.tokens.push_back(ResolveDetailsInfo::TokenInfo(
                            ResolveDetailsInfo::TokenInfo::Type::Regular, token, value));
                        return value;
                    } else {
                        details.tokens.push_back(ResolveDetailsInfo::TokenInfo(
                            ResolveDetailsInfo::TokenInfo::Type::Regular, token, ""));
                        return std::string();
                    }
                },
                [&details](const std::string& token) {
                    auto value = TfGetenv(token);
                    details.tokens.push_back(ResolveDetailsInfo::TokenInfo(
                        ResolveDetailsInfo::TokenInfo::Type::Environment, token, value));
                    return value;
                });

            // Remap paths after the token and envvar resolution.
            auto remappingPaths = ctx->GetRemappingPaths();
            if (!remappingPaths.empty()) {
                auto output = _ResolveRemap(result, remappingPaths);
                // We consider it a remap match if the output is different from the input
                // TODO - list the specific remapping that was applied in the details
                details.remapMatch = (output != result);
                result = output;
            }

            auto remappingRegex = ctx->GetRemappingRegex();
            if (!remappingRegex.empty()) {
                auto output = _ResolveRegex(result, remappingRegex);
                // We consider it a remap match if the output is different from the input
                // TODO - list the specific remapping that was applied in the details
                details.regexMatch = (output != result);
                result = output;
            }

            if (_IsRelativePath(result)) {
                // First try to resolve relative paths against the current
                // working directory.
                ArResolvedPath resolvedPath = _ResolveAnchored(ArchGetCwd(), result);
                if (resolvedPath) {
                    details.searchPath = ArchGetCwd();
                    return resolvedPath;
                }

                // If that fails and the path is a search path, try to resolve
                // against each directory in the specified search paths.
                if (_IsSearchPath(result)) {
                    for (const auto& searchPath : ctx->GetSearchPaths()) {
                        resolvedPath = _ResolveAnchored(searchPath, result);
                        if (resolvedPath) {
                            details.searchPath = searchPath;
                            return resolvedPath;
                        }
                    }
                }
                details.resolvedPathExists = false;
                return ArResolvedPath(result);
            }
            ArResolvedPath anchoredResult = _ResolveAnchored(std::string(), result);
            if (anchoredResult.IsEmpty()) {
                details.resolvedPathExists = false;
                return ArResolvedPath(result);
            }
            return anchoredResult;
        }
    }
    // If no context was provided or the context didn't contain an ResolverContext, we won't
    // have any token mapping or remapping information to provide in the details.
    details.resolvedPathExists = false;
    return ArResolvedPath();
}

ArResolvedPath Resolver::_Resolve(const std::string& path) const
{
    if (path.empty()) {
        return ArResolvedPath();
    }

    if (ContextDataRegistry::ms_initializing) {
        // During initialization the resolver expects the file to exist; which is fine here, we
        // expect the file declared in ADSK_AR_MAPPING_FILE to exist (no tokens nor search paths
        // should be involved there).
        return _ResolveAnchored(std::string(), path);
    }

    if (UseResolvedPathCache() && ResolvedPathCacheContains(path)) {
        return GetResolvedPathFromCache(path);
    }
    const ResolverContext* contexts[2]
        = { _GetCurrentContextObject<ResolverContext>(), ResolverContext::GetDefaultContext() };
    for (const ResolverContext* ctx : contexts) {
        if (ctx) {
            std::string result = path;

            // resolve token
            auto tokenPairs = ctx->GetTokenMappingPairs();
            if (!EnsureTokensRegexCompiled()) {
                result = path; // fallback: return input unchanged
            } else {
                result = _ResolveToken(
                    result,
                    s_tokensRegex,
                    [&tokenPairs](const std::string& token) {
                        auto it = tokenPairs.Find(token);
                        if (it != tokenPairs.end())
                            return it->second->operator()();
                        else
                            return std::string();
                    },
                    [](const std::string& token) { return TfGetenv(token); });
            }

            // Remap paths after the token and envvar resolution.
            auto remappingPaths = ctx->GetRemappingPaths();
            auto remappingRegex = ctx->GetRemappingRegex();
            // The remappingPaths can be a regular expression (future work)
            result = remappingPaths.empty() ? result : _ResolveRemap(result, remappingPaths);
            result = remappingRegex.empty() ? result : _ResolveRegex(result, remappingRegex);

            if (_IsRelativePath(result)) {
                // First try to resolve relative paths against the current
                // working directory.
                ArResolvedPath resolvedPath = _ResolveAnchored(ArchGetCwd(), result);
                if (resolvedPath) {
                    if (UseResolvedPathCache()) {
                        CacheResolvedPath(path, resolvedPath);
                    }

                    return resolvedPath;
                }

                // If that fails and the path is a search path, try to resolve
                // against each directory in the specified search paths.
                if (_IsSearchPath(result)) {
                    for (const auto& searchPath : ctx->GetSearchPaths()) {
                        resolvedPath = _ResolveAnchored(searchPath, result);
                        if (resolvedPath) {
                            if (UseResolvedPathCache()) {
                                CacheResolvedPath(path, resolvedPath);
                            }

                            return resolvedPath;
                        }
                    }
                }
                TF_DEBUG(AR_ADSK).Msg(
                    "Adsk::UsdAssetResolver::Resolver: unable to resolve path:\n"
                    "  orig path: %s\n"
                    "  solved to: %s\n",
                    path.c_str(),
                    result.c_str());
                return ArResolvedPath();
            }
            ArResolvedPath anchoredResult = _ResolveAnchored(std::string(), result);
            if (UseResolvedPathCache() && !anchoredResult.IsEmpty()) {
                CacheResolvedPath(path, anchoredResult);
            }
            if (TfDebug::IsEnabled(AR_ADSK) && anchoredResult.IsEmpty()) {
                TfDebug::Helper().Msg(
                    "Adsk::UsdAssetResolver::Resolver: unable to resolve path:\n"
                    "  orig path: %s\n"
                    "  solved to: %s\n",
                    path.c_str(),
                    result.c_str());
            }
            return anchoredResult;
        }
    }
    ArResolvedPath anchoredResult = _ResolveAnchored(std::string(), path);
    if (UseResolvedPathCache() && !anchoredResult.IsEmpty()) {
        CacheResolvedPath(path, anchoredResult);
    }
    return anchoredResult;
}

std::string Resolver::_CreateIdentifier(
    const std::string&    assetPath,
    const ArResolvedPath& anchorAssetPath) const
{
    if (assetPath.empty()) {
        return assetPath;
    }

    if (!anchorAssetPath) {
        return TfNormPath(assetPath);
    }

    // If assetPath is a search path, we want to use that as the asset's
    // identifier instead of turning it into an absolute path by anchoring
    // it. This ensures that resolving that identifier will always invoke
    // the search path mechanism, so that assets that are added/removed
    // from directories in the search path can be discovered by re-resolving
    // the identifier.
    //
    // This is determined using the look-here-first scheme. For any relative
    // path, we first look relative to the specified anchor. If an asset
    // exists there, we just return the anchored path. Otherwise, we return
    // the asset path as-is.
    const std::string anchoredAssetPath = _AnchorRelativePath(anchorAssetPath, assetPath);

    if (_IsSearchPath(assetPath) && Resolve(anchoredAssetPath).empty()) {
        return TfNormPath(assetPath);
    }

    return TfNormPath(anchoredAssetPath);
}

std::string Resolver::_CreateIdentifierForNewAsset(
    const std::string&    assetPath,
    const ArResolvedPath& anchorAssetPath) const
{
    if (assetPath.empty()) {
        return assetPath;
    }

    if (_IsRelativePath(assetPath)) {
        return TfNormPath(
            anchorAssetPath ? _AnchorRelativePath(anchorAssetPath, assetPath)
                            : TfAbsPath(assetPath));
    }

    return TfNormPath(assetPath);
}

ArResolvedPath Resolver::_ResolveForNewAsset(const std::string& assetPath) const
{
    return ArResolvedPath(assetPath.empty() ? assetPath : TfAbsPath(assetPath));
}

ArResolverContext Resolver::_CreateDefaultContext() const
{
    return *ResolverContext::GetDefaultContext();
}

PXR_INTERNAL_NS::ArResolverContext
Resolver::_CreateContextFromString(const std::string& contextStr) const
{
    return ResolverContext(_ParseSearchPaths(contextStr));
}

bool Resolver::_IsContextDependentPath(const std::string& assetPath) const
{
    // TODO - determine if the path is context dependent based on
    // the presence of tokens (?) or if it requires a search path.
    // we need this to properly interact with the ArNotice::ResolverChanged
    // what about path or regex mappings?
    // should we always return 'true' here?
    // return true;
    if (!EnsureTokensRegexCompiled()) {
        return _IsSearchPath(assetPath);
    }
    std::smatch match;
    return _IsSearchPath(assetPath) || std::regex_search(assetPath, match, s_tokensRegex);
}

ArTimestamp Resolver::_GetModificationTimestamp(
    const std::string&    path,
    const ArResolvedPath& resolvedPath) const
{
    return ArFilesystemAsset::GetModificationTimestamp(resolvedPath);
}

std::shared_ptr<ArAsset> Resolver::_OpenAsset(const ArResolvedPath& resolvedPath) const
{
    return ArFilesystemAsset::Open(resolvedPath);
}

std::shared_ptr<ArWritableAsset>
Resolver::_OpenAssetForWrite(const ArResolvedPath& resolvedPath, WriteMode writeMode) const
{
    return ArFilesystemWritableAsset::Create(resolvedPath, writeMode);
}

ArResolverContext Resolver::_CreateDefaultContextForAsset(const std::string& assetPath) const
{
    if (assetPath.empty()) {
        return ArResolverContext(*ResolverContext::GetDefaultContext());
    }

    std::string assetDir = TfGetPathName(TfAbsPath(assetPath));

    return ArResolverContext(ResolverContext(std::vector<std::string>(1, assetDir)));
}

bool Resolver::ResolvedPathCacheContains(const std::string& path) const
{
    std::shared_lock<std::shared_mutex> lock(m_resolvedPathCacheMutex);
    return m_resolvedPathCache.find(path) != m_resolvedPathCache.end();
}

PXR_INTERNAL_NS::ArResolvedPath Resolver::GetResolvedPathFromCache(const std::string& path) const
{
    std::shared_lock<std::shared_mutex> lock(m_resolvedPathCacheMutex);

    auto it = m_resolvedPathCache.find(path);
    if (it != m_resolvedPathCache.end()) {
        return it->second;
    }

    return ArResolvedPath();
}

bool Resolver::CacheResolvedPath(
    const std::string&              path,
    PXR_INTERNAL_NS::ArResolvedPath resolvedPath) const
{
    std::unique_lock<std::shared_mutex> lock(m_resolvedPathCacheMutex);
    auto                                result = m_resolvedPathCache.insert({ path, resolvedPath });
    return result.second;
}

bool Resolver::ClearResolvedPathCache() const
{
    std::unique_lock<std::shared_mutex> lock(m_resolvedPathCacheMutex);
    m_resolvedPathCache.clear();
    return true;
}

bool Resolver::UseResolvedPathCache() const { return m_useResolvedCache; }

bool Resolver::SetUseResolvedPathCache(bool useResolvedPathCache) const
{
    m_useResolvedCache = useResolvedPathCache;
    return true;
}

Resolver::ResolvedCache Resolver::GetResolvedPathCache() const { return m_resolvedPathCache; }

std::string ResolveDetailsInfo::to_str() const
{
    std::string result;
    for (const TokenInfo& tokenInfo : tokens) {
        if (result.empty()) {
            result += "tokens=[";
        } else {
            result += ", ";
        }
        result += "(token=";
        result += tokenInfo.token;
        result += ", type=";
        switch (tokenInfo.type) {
        case TokenInfo::Type::Regular: result += "Regular"; break;
        case TokenInfo::Type::Environment: result += "Environment"; break;
        }
        if (tokenInfo.type == TokenInfo::Type::Environment && tokenInfo.tokenMalformed) {
            result += ", malformed token";
        }
        result += ", value=" + tokenInfo.value;
        if (tokenInfo.type == TokenInfo::Type::Environment && tokenInfo.valueMalformed) {
            result += ", malformed value";
        }
        result += ")";
    }
    if (!tokens.empty()) {
        result += "]";
    }
    if (remapMatch) {
        if (!result.empty()) {
            result += ", ";
        }
        result += "remap match";
    }
    if (regexMatch) {
        if (!result.empty()) {
            result += ", ";
        }
        result += "regex match";
    }
    if (searchPath.empty()) {
        if (!result.empty()) {
            result += ", ";
        }
        result += "no search path involved";
    } else {
        if (!result.empty()) {
            result += ", ";
        }
        result += "search path=" + searchPath;
    }
    return result;
}

} // namespace UsdAssetResolver
} // namespace Adsk
