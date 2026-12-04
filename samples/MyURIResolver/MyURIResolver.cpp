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

#include <pxr/usd/ar/defineResolver.h>

#include <iostream>
#include <regex>

using namespace Adsk;
PXR_NAMESPACE_USING_DIRECTIVE

class MyURIResolver : public Adsk::UsdAssetResolver::Resolver
{
    using parent = Adsk::UsdAssetResolver::Resolver;

public:
    MyURIResolver();
    ~MyURIResolver() override;

protected:
    ArResolvedPath _Resolve(const std::string&) const override;
};

MyURIResolver::MyURIResolver()
    : parent()
{
}
MyURIResolver::~MyURIResolver() { }

ArResolvedPath MyURIResolver::_Resolve(const std::string& assetPath) const
{
    std::string resolved = assetPath;
    auto        delimIt = std::find(resolved.begin(), resolved.end(), ':');
    if (delimIt == resolved.end()) {
        return parent::_Resolve(assetPath);
    }
    resolved = std::regex_replace(resolved, std::regex("^(myfolder|mf):\\/\\/"), "c:/temp/");

    const auto path = parent::_Resolve(resolved);
    if (path) {
        return path;
    }
    std::cout << "asset path: " << resolved << std::endl;
    return ArResolvedPath();
}

PXR_NAMESPACE_OPEN_SCOPE
AR_DEFINE_RESOLVER(MyURIResolver, Adsk::UsdAssetResolver::Resolver);
PXR_NAMESPACE_CLOSE_SCOPE