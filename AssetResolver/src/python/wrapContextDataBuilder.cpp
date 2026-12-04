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
#include "wrapContextData.h"
#include "wrapTokenValueEvaluator.h"

#include <AdskUsdAssetResolver/ContextData.h>
#include <AdskUsdAssetResolver/ContextDataBuilder.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>

#include <pxr/base/tf/pyPolymorphic.h>
#include <pxr/external/boost/python.hpp>
#include <pxr/external/boost/python/class.hpp>
#include <pxr/external/boost/python/def.hpp>
#include <pxr/external/boost/python/wrapper.hpp>
#include <pxr/pxr.h>

using namespace pxr;
using namespace pxr_boost;

using namespace Adsk::UsdAssetResolver;

// This file wraps the ContextDataBuilder and ContextDataRegistry classes
// for Python, allowing users to create and manage asset resolver context data sets
// and register context data in a Pythonic way.

// The ContextDataBuilderWrapper class provides a Python-friendly interface
class ContextDataBuilderWrapper : public ContextDataBuilder
{
public:
    typedef ContextDataBuilderWrapper This;
    typedef ContextDataBuilder        base_t;

    virtual ~ContextDataBuilderWrapper() = default;

    ContextDataBuilderWrapper(const ContextDataBuilder& dataSet)
        : ContextDataBuilder(dataSet.name)
    {
    }
    ContextDataBuilderWrapper(const ContextDataBuilderWrapper& dataSet)
        : ContextDataBuilder(dataSet.name)
    {
    }
    ContextDataBuilderWrapper(const std::string& name)
        : ContextDataBuilder(name)
    {
    }

    ContextDataBuilderWrapper
    AddStaticTokenWrapped(const std::string& tokenName, const std::string& tokenValue)
    {
        return base_t::AddStaticToken(tokenName, tokenValue);
    }

    ContextDataBuilderWrapper
    AddDynamicTokenWrapped(const std::string& tokenName, python::object& obj)
    {
        if (PythonObjectRegistry::IsPythonClass(obj)) {
            return base_t::AddDynamicToken(
                tokenName, TokenValueEvaluatorWrapper::Create(obj, tokenName));
        }
        return base_t::AddDynamicToken(tokenName, [=]() { return TfPyCall<std::string>(obj)(); });
    }

    ContextDataBuilderWrapper AddSearchPathWrapped(const std::string& searchPath)
    {
        return base_t::AddSearchPath(searchPath);
    }

    ContextDataBuilderWrapper
    AddPathRemappingWrapped(const std::string& oldPath, const std::string& newPath)
    {
        return base_t::AddPathRemapping(oldPath, newPath);
    }

    ContextDataBuilderWrapper
    AddRemappingRegexWrapped(const std::string& expression, const std::string& newPath)
    {
        return base_t::AddRemappingRegex(expression, newPath);
    }

    ContextDataBuilderWrapper LoadMappingFile(const std::string& mappingFilePath)
    {
        return base_t::LoadMappingFile(mappingFilePath);
    }
};

// This function wraps the ContextDataBuilder class for Python
void wrapContextDataBuilder()
{
    python::class_<ContextDataBuilderWrapper>("ContextDataBuilder", python::no_init)
        .def(
            "AddDynamicToken",
            &ContextDataBuilderWrapper::AddDynamicTokenWrapped,
            python::args("self", "tokenName", "tokenValueEvaluator"),
            "Adds a dynamic token to the context.")
        .def(
            "AddStaticToken",
            &ContextDataBuilderWrapper::AddStaticTokenWrapped,
            python::args("self", "tokenName", "tokenValue"),
            "Adds a static token to the context.")
        .def(
            "AddSearchPath",
            &ContextDataBuilderWrapper::AddSearchPathWrapped,
            python::args("self", "searchPath"),
            "Adds a search path to the context.")
        .def(
            "AddPathRemapping",
            &ContextDataBuilderWrapper::AddPathRemappingWrapped,
            python::args("self", "oldPath", "newPath"),
            "Adds a path remapping to the context.")
        .def(
            "AddRemappingRegex",
            &ContextDataBuilderWrapper::AddRemappingRegexWrapped,
            python::args("self", "expression", "newPath"),
            "Adds a regex remapping to the context.")
        .def(
            "LoadMappingFile",
            &ContextDataBuilderWrapper::LoadMappingFile,
            python::args("self", "mappingFilePath"),
            "Load mapping from a file and add to the context.");
}

// The ContextDataRegistryWrapper class provides a Python-friendly interface
class ContextDataRegistryWrapper
{
    ContextDataRegistryWrapper() = delete;
    ~ContextDataRegistryWrapper() = delete;

public:
    static const char* GetEnvironmentMappingContextDataName()
    {
        return ContextDataRegistry::GetEnvironmentMappingContextDataName();
    }
    static const char* GetApiMappingContextDataName()
    {
        return ContextDataRegistry::GetApiMappingContextDataName();
    }
    static void ReloadEnvironmentMappings() { ContextDataRegistry::ReloadEnvironmentMappings(); }

    static ContextDataBuilderWrapper RegisterContextData(const std::string& contextName)
    {
        return ContextDataRegistry::RegisterContextData(contextName);
    }

    static void RemoveContextData(const std::string& name)
    {
        ContextDataRegistry::RemoveContextData(name);
    }

    static std::vector<std::string> GetActiveContextDataSetNames()
    {
        return ContextDataRegistry::GetActiveContextDataSetNames();
    }

    static python::list GetAvailableContextData()
    {
        python::list contexts;
        for (const auto& [name, isActive] : ContextDataRegistry::GetAvailableContextData()) {
            contexts.append(python::make_tuple(name, isActive));
        }
        return contexts;
    }

    static ContextDataWrapper* GetContextData(const std::string& name)
    {
        auto data = ContextDataRegistry::GetContextData(name);
        if (data.has_value()) {
            return new ContextDataWrapper(data.value().get());
        }
        return nullptr;
    }

    static void SetActiveContextDataSets(const std::vector<std::string>& contextDataOrderedList)
    {
        ContextDataRegistry::SetActiveContextDataSets(contextDataOrderedList);
    }
};

// This function wraps the ContextDataRegistry class for Python
void wrapContextDataRegistry()
{
    python::class_<ContextDataRegistryWrapper, python::noncopyable>(
        "ContextDataRegistry", python::no_init)
        .def(
            "GetEnvironmentMappingContextDataName",
            &ContextDataRegistryWrapper::GetEnvironmentMappingContextDataName)
        .staticmethod("GetEnvironmentMappingContextDataName")
        .def(
            "GetApiMappingContextDataName",
            &ContextDataRegistryWrapper::GetApiMappingContextDataName)
        .staticmethod("GetApiMappingContextDataName")
        .def("ReloadEnvironmentMappings", &ContextDataRegistryWrapper::ReloadEnvironmentMappings)
        .staticmethod("ReloadEnvironmentMappings")
        .def("RegisterContextData", &ContextDataRegistryWrapper::RegisterContextData)
        .staticmethod("RegisterContextData")
        .def("RemoveContextData", &ContextDataRegistryWrapper::RemoveContextData)
        .staticmethod("RemoveContextData")
        .def(
            "GetActiveContextDataSetNames",
            &ContextDataRegistryWrapper::GetActiveContextDataSetNames)
        .staticmethod("GetActiveContextDataSetNames")
        .def("GetAvailableContextData", &ContextDataRegistryWrapper::GetAvailableContextData)
        .staticmethod("GetAvailableContextData")
        .def(
            "GetContextData",
            &ContextDataRegistryWrapper::GetContextData,
            python::return_value_policy<python::manage_new_object>())
        .staticmethod("GetContextData")
        .def("SetActiveContextDataSets", &ContextDataRegistryWrapper::SetActiveContextDataSets)
        .staticmethod("SetActiveContextDataSets");
}
