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

#include "pythonObjectRegistry.h"
#include "wrapTokenValueEvaluator.h"

#include <AdskUsdAssetResolver/ContextData.h>
#include <AdskUsdAssetResolver/ResolverContext.h>

#include <pxr/base/tf/pyCall.h>
#include <pxr/base/tf/pyUtils.h>
#include <pxr/external/boost/python.hpp>
#include <pxr/external/boost/python/class.hpp>
#include <pxr/external/boost/python/common.hpp>
#include <pxr/pxr.h>
#include <pxr/usd/ar/pyResolverContext.h>

#include <string>

PXR_NAMESPACE_USING_DIRECTIVE

using namespace BOOST_NS;

static size_t _Hash(const Adsk::UsdAssetResolver::ResolverContext& ctx) { return hash_value(ctx); }

static std::string _Repr(const Adsk::UsdAssetResolver::ResolverContext& ctx)
{
    return TF_PY_REPR_PREFIX + "AdskResolverContext";
}

//
static bool _AddTokenMappingPair(
    Adsk::UsdAssetResolver::ResolverContext& ctx,
    const std::string&                       key,
    python::object                           obj)
{
    // Try to extract as std::string first
    python::extract<std::string> stringExtract(obj);
    if (stringExtract.check()) {
        return ctx.AddTokenMappingPair(key, stringExtract());
    }
    // Otherwise, call the python::object version
    if (PythonObjectRegistry::IsPythonClass(obj)) {
        return ctx.AddTokenMappingPair(key, TokenValueEvaluatorWrapper::Create(obj, key));
    }
    return ctx.AddTokenMappingPair(
        key, DYNAMIC_TOKEN_VALUE([=]() { return TfPyCall<std::string>(obj /* callback */)(); }));
}

void wrapResolverContext()
{
    using This = Adsk::UsdAssetResolver::ResolverContext;

    python::class_<Adsk::UsdAssetResolver::ResolverContext>("ResolverContext", python::no_init)
        .def(python::init<>())
        .def(python::init<const std::string&>(python::args("mappingFile")))
        .def(python::init<const std::vector<std::string>&>(python::args("searchPaths")))
        .def("__hash__", _Hash)
        .def("__repr__", _Repr)
        .def(
            "GetTokenMappingPairs",
            &This::GetTokenMappingPairs,
            "Get the token mapping pairs from the context. This includes both environment and "
            "user-defined mappings (through this API and registered data sets).")
        .def(
            "AddTokenMappingPair",
            _AddTokenMappingPair,
            python::args("key", "value"),
            "Add a token mapping pair to the context.")
        .def(
            "RemoveTokenMappingByKey",
            &This::RemoveTokenMappingByKey,
            python::args("key"),
            "Remove a token mapping pair by key from the context.")
        .def(
            "GetSearchPaths",
            &This::GetSearchPaths,
            python::return_value_policy<python::return_by_value>(),
            "Get the search paths from the context. This includes both environment and "
            "user-defined "
            "paths (through this API and registered data sets).")
        .def(
            "AddSearchPath",
            &This::AddSearchPath,
            python::args("searchPath"),
            "Add a search path to the context.")
        .def(
            "RemoveSearchPath",
            &This::RemoveSearchPath,
            python::args("searchPath"),
            "Remove a search path from the context.")
        .def(
            "ClearSearchPath",
            &This::ClearSearchPath,
            "Clear all search paths from the context set through this API only.")
        .def(
            "GetRemappingPaths",
            &This::GetRemappingPaths,
            "Get the path remapping pairs from the context. This includes both environment and "
            "user-defined remappings (through this API and registered data sets).")
        .def(
            "AddRemappingPath",
            &This::AddRemappingPath,
            python::args("oldPath", "newPath"),
            "Add a remapping path to the context.")
        .def(
            "RemoveRemappingPath",
            &This::RemoveRemappingPath,
            python::args("oldPath"),
            "Remove a remapping path by old path from the context.")
        .def(
            "ClearRemappingPath",
            &This::ClearRemappingPath,
            "Clear all remapping paths from the context set through this API only.")
        .def(
            "GetRemappingRegex",
            &This::GetRemappingRegex,
            "Get the remapping regex patterns from the context. This includes both environment and "
            "user-defined regex remappings (through this API and registered data sets).")
        .def(
            "AddRemappingRegex",
            &This::AddRemappingRegex,
            python::args("expression", "newPath"),
            "Add a remapping regex to the context.")
        .def(
            "RemoveRemappingRegex",
            &This::RemoveRemappingRegex,
            python::args("expression"),
            "Remove a remapping regex by expression from the context.")
        .def(
            "ClearRemappingRegex",
            &This::ClearRemappingRegex,
            "Clear all remapping regex patterns from the context set through this API only.");
    ArWrapResolverContextForPython<This>();
}
