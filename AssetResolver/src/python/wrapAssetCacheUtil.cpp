//
// Copyright 2026 Autodesk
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

#include <AdskUsdAssetResolver/AssetCacheUtil.h>

#include <pxr/external/boost/python.hpp>
#include <pxr/external/boost/python/class.hpp>
#include <pxr/external/boost/python/def.hpp>
#include <pxr/pxr.h>

using namespace pxr;
using namespace BOOST_NS;

PXR_NAMESPACE_USING_DIRECTIVE

void wrapAssetCacheUtil()
{
    using This = Adsk::UsdAssetResolver::AssetCacheUtil;

    python::def(
        "ExportResolvedPathCacheToFile",
        &This::ExportResolvedPathCacheToFile,
        (python::args("path"), python::args("forceOverwrite") = false),
        "Export the resolved path cache to a file.");

    python::def(
        "ImportResolvedPathCacheFromFile",
        &This::ImportResolvedPathCacheFromFile,
        (python::args("path"), python::args("autoEnableAfterLoad") = true),
        "Load the resolved path cache from a file.");
}
