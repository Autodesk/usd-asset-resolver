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
#include "wrapTokenValueEvaluator.h"

#include "pythonObjectRegistry.h"

#include <pxr/external/boost/python/class.hpp>
#include <pxr/external/boost/python/make_constructor.hpp>

using namespace pxr;
using namespace BOOST_NS;

TokenValueEvaluatorWrapper::TokenValueEvaluatorWrapper(const std::string& pythonKey)
    : base_t()
    , pythonRegistryKey(pythonKey)
{
}

TokenValueEvaluatorWrapper::~TokenValueEvaluatorWrapper()
{
    PythonObjectRegistry::UnregisterPythonObject(pythonRegistryKey);
}

std::shared_ptr<TokenValueEvaluatorWrapper::This>
TokenValueEvaluatorWrapper::New(uintptr_t createdWrapper)
{
    return *((std::shared_ptr<TokenValueEvaluatorWrapper::This>*)createdWrapper);
}

const std::string TokenValueEvaluatorWrapper::default_Evaluate() { return base_t::Evaluate(); }
const std::string TokenValueEvaluatorWrapper::Evaluate()
{
    return this->CallVirtual<>("Evaluate", &This::default_Evaluate)();
}

std::shared_ptr<TokenValueEvaluatorWrapper>
TokenValueEvaluatorWrapper::Create(python::object obj, const std::string& tokenName)
{
    auto pythonKey = GetKey(obj, tokenName);
    PythonObjectRegistry::RegisterPythonObject(obj, pythonKey);
    auto     evaluator = std::make_shared<TokenValueEvaluatorWrapper>(pythonKey);
    TfPyLock pyLock;

    try {
        python::object instance = obj((uintptr_t)&evaluator);
        python::incref(instance.ptr());
        python::detail::initialize_wrapper(instance.ptr(), evaluator.get());
    } catch (const python::error_already_set&) {
        PyErr_Print();
        throw;
    }
    return evaluator;
}

std::string TokenValueEvaluatorWrapper::GetKey(python::object cl, const std::string& tokenName)
{
    return PythonObjectRegistry::ClassName(cl) + "," + tokenName + "," + ",TokenValueEvaluator";
}

void wrapTokenValueEvaluator()
{
    typedef Adsk::UsdAssetResolver::TokenValueEvaluator This;

    python::class_<TokenValueEvaluatorWrapper, python::noncopyable>(
        "TokenValueEvaluator", python::no_init)
        .def("__init__", python::make_constructor(&TokenValueEvaluatorWrapper::New))
        .def(
            "__call__",
            (const std::string (This::*)()) // calling the non-const version of the operator
                & This::operator())
        .def("Evaluate", &TokenValueEvaluatorWrapper::Evaluate)
        .def("ChangeNotification", &This::ChangeNotification);
}
