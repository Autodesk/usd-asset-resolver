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

#include "wrapContextData.h"

PXR_NAMESPACE_USING_DIRECTIVE

using namespace BOOST_NS;

struct MappingPairsToPython
{
    static PyObject* convert(const Adsk::UsdAssetResolver::MappingPairs& container)
    {
        python::list result;

        for (Adsk::UsdAssetResolver::MappingPairs::const_iterator item = container.cbegin();
             item != container.cend();
             ++item) {
            result.append(python::make_tuple(
                item->first,
                python::object(static_cast<const Adsk::UsdAssetResolver::TokenValueEvaluator*>(
                                   item->second.get())
                                   ->operator()())));
        }

        // Return a new reference to the list
        // The list will be automatically decref'd when it goes out of scope
        // in Python.

        return python::incref(result.ptr());
    }
};

void wrapMappingPairs()
{
    python::to_python_converter<Adsk::UsdAssetResolver::MappingPairs, MappingPairsToPython>();
}

ContextDataWrapper::ContextDataWrapper(const base_t& base)
    : base_t(base)
{
}

python::object ContextDataWrapper::GetSearchPaths() const
{
    python::list result;
    for (const auto& item :
         searchPaths.operator const std::vector<std::string, std::allocator<std::string>>&()) {
        result.append(item);
    }
    return result;
}

python::object ContextDataWrapper::GetTokenMappingPairs() const
{
    python::list result;
    for (auto item = tokenPairs.cbegin(); item != tokenPairs.cend(); ++item) {
        result.append(python::make_tuple(
            item->first,
            (item->second->IsStatic() ? "s\"" : "d\"")
                + Adsk::UsdAssetResolver::TokenValueEvaluator(*item->second)() + "\""));
    }
    return result;
}

python::object
ContextDataWrapper::GetMappingPairsHelper(const Adsk::UsdAssetResolver::MappingPairs& pairs) const
{
    python::list result;
    for (auto item = pairs.cbegin(); item != pairs.cend(); ++item) {
        result.append(python::make_tuple(item->first, item->second->operator()()));
    }
    return result;
}

python::object ContextDataWrapper::GetRemappingPaths() const
{
    return GetMappingPairsHelper(remappingPaths);
}

python::object ContextDataWrapper::GetRemappingRegex() const
{
    return GetMappingPairsHelper(remappingRegex);
}

void wrapContextData()
{
    python::class_<ContextDataWrapper>(
        "ContextData",
        "Provides access to asset resolver context data including search paths and asset "
        "remappings.",
        python::no_init)
        .def(
            "GetSearchPaths",
            &ContextDataWrapper::GetSearchPaths,
            "Returns a list of search paths used for asset resolution.")
        .def(
            "GetMappingPairs",
            &ContextDataWrapper::GetTokenMappingPairs,
            "Returns a list of token mapping pairs as tuples of (token_name, token_value).")
        .def(
            "GetRemappingPaths",
            &ContextDataWrapper::GetRemappingPaths,
            "Returns a list of path remapping pairs as tuples of (old_path, new_path).")
        .def(
            "GetRemappingRegex",
            &ContextDataWrapper::GetRemappingRegex,
            "Returns a list of regex remapping pairs as tuples of (pattern, replacement_path).");
}