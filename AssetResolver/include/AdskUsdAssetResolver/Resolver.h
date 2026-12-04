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

#ifndef ADSK_USD_ASSET_RESOLVER_RESOLVER_H
#define ADSK_USD_ASSET_RESOLVER_RESOLVER_H

#include <AdskUsdAssetResolver/AdskUsdAssetResolver_export.h>
#include <AdskUsdAssetResolver/ResolverContext.h>

#include <pxr/base/tf/debug.h>
#include <pxr/pxr.h>
#include <pxr/usd/ar/resolver.h>

#include <shared_mutex>
#include <unordered_map>

PXR_NAMESPACE_OPEN_SCOPE
TF_DEBUG_CODES(AR_ADSK);
PXR_NAMESPACE_CLOSE_SCOPE

namespace Adsk {
namespace UsdAssetResolver {

ADSKUSDASSETRESOLVER_EXPORT std::string VersionInfo();

struct ResolveDetailsInfo
{
    struct TokenInfo
    {
        enum class Type
        {
            Regular,
            Environment
        } type;
        std::string token;
        // would only apply on environment variables, but set it for all token types for simplicity
        // TODO - implement the malformed token/value handling and set these flags accordingly
        bool        tokenMalformed { false };
        std::string value;
        // would only apply on environment variables, but set it for all token types for simplicity
        bool valueMalformed { false };

        ADSKUSDASSETRESOLVER_EXPORT explicit TokenInfo(
            Type               type,
            const std::string& token,
            const std::string& value)
            : type(type)
            , token(token)
            , tokenMalformed(false)
            , value(value)
            , valueMalformed(false)
        {
        }
    };
    std::vector<TokenInfo> tokens;
    bool                   remapMatch { false };
    bool                   regexMatch { false };
    std::string            searchPath;
    bool                   resolvedPathExists { true };

    ADSKUSDASSETRESOLVER_EXPORT std::string to_str() const;
};

class Resolver : public PXR_INTERNAL_NS::ArResolver
{
public:
    ADSKUSDASSETRESOLVER_EXPORT Resolver();

    ADSKUSDASSETRESOLVER_EXPORT virtual ~Resolver() = default;

    using ResolvedCache = std::unordered_map<std::string, PXR_INTERNAL_NS::ArResolvedPath>;

protected:
    ADSKUSDASSETRESOLVER_EXPORT std::string _CreateIdentifier(
        const std::string&                     assetPath,
        const PXR_INTERNAL_NS::ArResolvedPath& anchorAssetPath) const override;
    ADSKUSDASSETRESOLVER_EXPORT std::string _CreateIdentifierForNewAsset(
        const std::string&                     assetPath,
        const PXR_INTERNAL_NS::ArResolvedPath& anchorAssetPath) const override;
    ADSKUSDASSETRESOLVER_EXPORT PXR_INTERNAL_NS::ArResolvedPath
                                _Resolve(const std::string& path) const override;
    ADSKUSDASSETRESOLVER_EXPORT PXR_INTERNAL_NS::ArResolvedPath
                                _ResolveForNewAsset(const std::string& assetPath) const override;

    ADSKUSDASSETRESOLVER_EXPORT PXR_INTERNAL_NS::ArResolverContext
                                _CreateDefaultContext() const override;
    ADSKUSDASSETRESOLVER_EXPORT PXR_INTERNAL_NS::ArResolverContext
    _CreateContextFromString(const std::string& contextStr) const override;
    ADSKUSDASSETRESOLVER_EXPORT bool
    _IsContextDependentPath(const std::string& assetPath) const override;
    ADSKUSDASSETRESOLVER_EXPORT PXR_INTERNAL_NS::ArTimestamp _GetModificationTimestamp(
        const std::string&                     path,
        const PXR_INTERNAL_NS::ArResolvedPath& resolvedPath) const override;

    ADSKUSDASSETRESOLVER_EXPORT std::shared_ptr<PXR_INTERNAL_NS::ArAsset>
    _OpenAsset(const PXR_INTERNAL_NS::ArResolvedPath& resolvedPath) const override;
    ADSKUSDASSETRESOLVER_EXPORT std::shared_ptr<PXR_INTERNAL_NS::ArWritableAsset>
    _OpenAssetForWrite(const PXR_INTERNAL_NS::ArResolvedPath& resolvedPath, WriteMode writeMode)
        const override;
    ADSKUSDASSETRESOLVER_EXPORT
    PXR_INTERNAL_NS::ArResolverContext
    _CreateDefaultContextForAsset(const std::string& assetPath) const override;

public:
    // \brief Resolve a path and fill resolve details. Contrary to the regular Resolve method, this
    // method will attempt to resolve the path as much as possible and fill in the details of the
    // resolution process in the provided ResolveDetailsInfo struct. This is useful for debugging
    // and understanding why a path resolution may have failed.
    // \return The resolved path. If the resolution fails, the path returned is the path until the
    // failure point (e.g. if a token is not resolved, the returned path would be the original path
    // with that token).
    ADSKUSDASSETRESOLVER_EXPORT
    PXR_INTERNAL_NS::ArResolvedPath ResolveWithDetails(
        const std::string&                        path,
        const PXR_INTERNAL_NS::ArResolverContext& context,
        ResolveDetailsInfo&                       details) const;

    // \brief Retrieve a resolved path from the cache for a given input path.
    ADSKUSDASSETRESOLVER_EXPORT PXR_INTERNAL_NS::ArResolvedPath
                                GetResolvedPathFromCache(const std::string& path) const;
    // \brief Cache a resolved path for a given input path.
    ADSKUSDASSETRESOLVER_EXPORT bool
    CacheResolvedPath(const std::string& path, PXR_INTERNAL_NS::ArResolvedPath resolvedPath) const;
    // \brief Check if a resolved path is cached for a given input path.
    ADSKUSDASSETRESOLVER_EXPORT bool ResolvedPathCacheContains(const std::string& path) const;
    // \brief Clears the resolved path cache.
    ADSKUSDASSETRESOLVER_EXPORT bool ClearResolvedPathCache() const;
    // \brief Check if the resolved path cache is being used.
    ADSKUSDASSETRESOLVER_EXPORT bool UseResolvedPathCache() const;
    // \brief Set whether to use the resolved path cache.
    ADSKUSDASSETRESOLVER_EXPORT bool SetUseResolvedPathCache(bool useResolvedPathCache) const;
    // \brief Get the entire resolved path cache.
    ADSKUSDASSETRESOLVER_EXPORT Resolver::ResolvedCache GetResolvedPathCache() const;

private:
    mutable ResolvedCache     m_resolvedPathCache;
    mutable bool              m_useResolvedCache { false };
    mutable std::shared_mutex m_resolvedPathCacheMutex;
};

} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_RESOLVER_H
