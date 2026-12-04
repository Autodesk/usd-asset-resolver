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

#include <AdskUsdAssetResolverExtensions/Settings/SettingsManagement.h>

#include <pxr/external/boost/python.hpp>
#include <pxr/external/boost/python/wrapper.hpp>

PXR_NAMESPACE_USING_DIRECTIVE

using namespace BOOST_NS;
using namespace Adsk::UsdAssetResolver::Extensions;

void wrapSettingsManagement()
{
    python::scope().attr("__doc__")
        = "This module provides access to the SettingsManagement class, which manages "
          "the settings for the Autodesk Asset Resolver in applications. It includes constants for "
          "dataset names used in settings and session user paths.";
    // string as a constant attribute of the module
    python::scope().attr("PROJECT_TOKENS_DATA_SET_NAME")
        = SettingsManagement::PROJECT_TOKENS_DATA_SET_NAME;
    python::scope().attr("SETTINGS_MAPPING_FILE_DATA_SET_NAME")
        = SettingsManagement::SETTINGS_MAPPING_FILE_DATA_SET_NAME;
    python::scope().attr("SESSION_USER_PATHS_DATA_SET_NAME")
        = SettingsManagement::SESSION_USER_PATHS_DATA_SET_NAME;
}
