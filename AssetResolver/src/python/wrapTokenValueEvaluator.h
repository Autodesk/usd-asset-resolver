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
#ifndef WRAP_TOKEN_VALUE_EVALUATOR_H
#define WRAP_TOKEN_VALUE_EVALUATOR_H

#include <AdskUsdAssetResolver/ContextData.h>

#include <pxr/base/tf/pyPolymorphic.h>
#include <pxr/external/boost/python/object_core.hpp>

class TokenValueEvaluatorWrapper
    : public Adsk::UsdAssetResolver::TokenValueEvaluator
    , public pxr::TfPyPolymorphic<Adsk::UsdAssetResolver::TokenValueEvaluator>
{
public:
    typedef TokenValueEvaluatorWrapper                  This;
    typedef Adsk::UsdAssetResolver::TokenValueEvaluator base_t;

    TokenValueEvaluatorWrapper(const std::string& pythonKey);
    virtual ~TokenValueEvaluatorWrapper();

    static std::shared_ptr<This> New(uintptr_t createdWrapper);

    const std::string default_Evaluate();
    const std::string Evaluate() override;

    static std::shared_ptr<TokenValueEvaluatorWrapper>
    Create(pxr::pxr_boost::python::object cl, const std::string& tokenName);

private:
    static std::string GetKey(pxr::pxr_boost::python::object cl, const std::string& tokenName);
    std::string        pythonRegistryKey;
};

#endif // WRAP_TOKEN_VALUE_EVALUATOR_H