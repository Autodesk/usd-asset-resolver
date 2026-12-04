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
#ifndef WRAP_ASSET_RESOLVER_CONTEXT_DATA_H
#define WRAP_ASSET_RESOLVER_CONTEXT_DATA_H

#include <AdskUsdAssetResolver/ContextData.h>

#include <pxr/base/tf/pyPolymorphic.h>
#include <pxr/external/boost/python.hpp>
#include <pxr/pxr.h>

PXR_NAMESPACE_USING_DIRECTIVE

using namespace BOOST_NS;

class ContextDataWrapper
    : public Adsk::UsdAssetResolver::ContextData
    , public TfPyPolymorphic<Adsk::UsdAssetResolver::ContextData>
{
public:
    typedef ContextDataWrapper This;
    typedef Adsk::UsdAssetResolver::ContextData  base_t;

    ContextDataWrapper(const base_t& base);
    ContextDataWrapper(ContextDataWrapper&&) noexcept = default;
    virtual ~ContextDataWrapper() = default;

    python::object GetSearchPaths() const;
    python::object GetTokenMappingPairs() const;

    python::object GetRemappingPaths() const;
    python::object GetRemappingRegex() const;

private:
    python::object GetMappingPairsHelper(const Adsk::UsdAssetResolver::MappingPairs& pairs) const;
};

#endif // WRAP_ASSET_RESOLVER_CONTEXT_DATA_H