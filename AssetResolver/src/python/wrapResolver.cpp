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

#include <AdskUsdAssetResolver/Resolver.h>

#include <pxr/base/tf/pyEnum.h>
#include <pxr/external/boost/python.hpp>
#include <pxr/external/boost/python/class.hpp>
#include <pxr/external/boost/python/def.hpp>
#include <pxr/external/boost/python/dict.hpp>
#include <pxr/external/boost/python/tuple.hpp>
#include <pxr/pxr.h>
#include <pxr/usd/ar/resolverContext.h>

using namespace pxr;
using namespace BOOST_NS;

void wrapUtilities()
{
    python::def(
        "VersionInfo",
        &Adsk::UsdAssetResolver::VersionInfo,
        "Returns version information of the AdskUsdAssetResolver.");
}

PXR_NAMESPACE_USING_DIRECTIVE

namespace {

TF_REGISTRY_FUNCTION(TfEnum)
{
    TF_ADD_ENUM_NAME(
        Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo::Type::Regular, "Regular");
    TF_ADD_ENUM_NAME(
        Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo::Type::Environment, "Environment");
}

python::list _GetResolveDetailsTokens(const Adsk::UsdAssetResolver::ResolveDetailsInfo& details)
{
    python::list result;
    for (const auto& token : details.tokens) {
        result.append(token);
    }
    return result;
}

} // namespace

void wrapResolveDetailsInfo()
{
    // The ResolveDetailsInfo struct is returned by the ResolveWithDetails method and contains
    // information about the resolution process, such as any tokens that were found and their
    // values. We expose this struct to Python so that users can inspect the details of the
    // resolution process when using ResolveWithDetails.
    TfPyWrapEnum<Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo::Type>();

    python::class_<Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo>(
        "TokenInfo", python::no_init)
        .def_readonly("type", &Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo::type)
        .def_readonly("token", &Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo::token)
        .def_readonly(
            "tokenMalformed",
            &Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo::tokenMalformed)
        .def_readonly("value", &Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo::value)
        .def_readonly(
            "valueMalformed",
            &Adsk::UsdAssetResolver::ResolveDetailsInfo::TokenInfo::valueMalformed);

    python::class_<Adsk::UsdAssetResolver::ResolveDetailsInfo>(
        "ResolveDetailsInfo", python::no_init)
        .add_property(
            "tokens",
            &_GetResolveDetailsTokens,
            "A list of tokens that were encountered during resolution. Each token has information "
            "about its type (e.g. environment variable, regular token), its name, whether the "
            "token itself was malformed, the value it resolved to (if any), and whether the value "
            "was malformed.")
        .def_readonly(
            "remapMatch",
            &Adsk::UsdAssetResolver::ResolveDetailsInfo::remapMatch,
            "If path remapping was applied during resolution")
        .def_readonly(
            "regexMatch",
            &Adsk::UsdAssetResolver::ResolveDetailsInfo::regexMatch,
            "If regex matching was applied during resolution")
        .def_readonly(
            "searchPath",
            &Adsk::UsdAssetResolver::ResolveDetailsInfo::searchPath,
            "The search path used during resolution, if any")
        .def("__str__", &Adsk::UsdAssetResolver::ResolveDetailsInfo::to_str);
}

namespace {

Adsk::UsdAssetResolver::ResolveDetailsInfo _ResolveWithDetailsWrapper(
    Adsk::UsdAssetResolver::Resolver&         self,
    const std::string&                        path,
    const PXR_INTERNAL_NS::ArResolverContext& context)
{
    Adsk::UsdAssetResolver::ResolveDetailsInfo details;
    self.ResolveWithDetails(path, context, details);
    return details;
}

python::dict _GetResolvedPathCacheWrapper(const Adsk::UsdAssetResolver::Resolver& self)
{
    python::dict                                          result;
    const Adsk::UsdAssetResolver::Resolver::ResolvedCache cache = self.GetResolvedPathCache();
    for (const auto& entry : cache) {
        result[entry.first] = entry.second.GetPathString();
    }
    return result;
}
} // namespace

void wrapResolver()
{
    using This = Adsk::UsdAssetResolver::Resolver;

    python::class_<This, python::bases<ArResolver>, python::noncopyable>(
        "Resolver", python::no_init)
        .def(
            "UseResolvedPathCache",
            &This::UseResolvedPathCache,
            "Check if the resolved path cache is being used.")
        .def(
            "SetUseResolvedPathCache",
            &This::SetUseResolvedPathCache,
            python::args("useResolvedPathCache"),
            "Set whether to use the resolved path cache.")
        .def(
            "GetResolvedPathFromCache",
            &This::GetResolvedPathFromCache,
            python::args("path"),
            "Get a resolved path from the cache for a given input path.")
        .def(
            "ResolvedPathCacheContains",
            &This::ResolvedPathCacheContains,
            python::args("path"),
            "Check if a resolved path is cached for a given input path.")
        .def(
            "ClearResolvedPathCache",
            &This::ClearResolvedPathCache,
            "Clears the resolved path cache.")
        .def(
            "GetResolvedPathCache",
            &_GetResolvedPathCacheWrapper,
            "Get the entire resolved path cache as a dict mapping input paths to resolved paths.")
        .def(
            "ResolveWithDetails",
            &_ResolveWithDetailsWrapper,
            python::args("path", "context"),
            "Resolve a path and fill resolve details. This method will attempt to resolve the path "
            "as much as possible and fill in the details of the resolution process in the provided "
            "ResolveDetailsInfo struct. This is useful for debugging and understanding why a path "
            "resolution may have failed. The returned path is the resolved path, or if the "
            "resolution fails, the path until the failure point (e.g. if a token is not resolved, "
            "the returned path would be the original path with that token).");
}