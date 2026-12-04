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

#include <pxr/pxr.h>
#include <pxr/base/tf/pyModule.h>

#include <pxr/external/boost/python/docstring_options.hpp>

using namespace pxr;
using namespace BOOST_NS::python;

TF_WRAP_MODULE
{
    // This will enable user-defined docstrings and python signatures,
    // while disabling the C++ signatures
    docstring_options local_docstring_options(true, true, false);

    TF_WRAP(Utilities);
    TF_WRAP(Resolver);
    TF_WRAP(ResolveDetailsInfo);
    TF_WRAP(UsdUtilsAssetPathInfo);
    TF_WRAP(AssetCacheUtil);
    TF_WRAP(ResolverContext);
    TF_WRAP(MappingPairs);
    TF_WRAP(ContextData);
    TF_WRAP(TokenValueEvaluator);
    TF_WRAP(ContextDataBuilder);
    TF_WRAP(ContextDataRegistry);
}
