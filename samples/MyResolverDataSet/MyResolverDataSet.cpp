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

#include <AdskUsdAssetResolver/ContextDataBuilder.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>

#include <pxr/base/tf/registryManager.h>

#include <functional>

using namespace Adsk;

std::string MyDynamicMethod()
{
    return "DynamicMethod"; //"This is a dynamic method from MyARDataSet."; }
}

PXR_NAMESPACE_OPEN_SCOPE
TF_REGISTRY_FUNCTION_WITH_TAG(Adsk::UsdAssetResolver::ContextDataRegistry, MyResolverDataSet)
{
    Adsk::UsdAssetResolver::ContextDataRegistry::RegisterContextData("MyResolverDataSet")
        .AddDynamicToken(
            "MyResolverDataSet", []() { return "This is a dynamic token value from MyResolverDataSet."; })
        .AddDynamicToken("MyResolverDataSetDynamic", MyDynamicMethod)
        .AddStaticToken("MyResolverDataSetStatic", "This is a static token value from MyResolverDataSet.")
        .AddSearchPath("d:/my_extension_path");

    TfRegistryManager::GetInstance().AddFunctionForUnload(
        []() { Adsk::UsdAssetResolver::ContextDataRegistry::RemoveContextData("MyResolverDataSet"); });
}
PXR_NAMESPACE_CLOSE_SCOPE
