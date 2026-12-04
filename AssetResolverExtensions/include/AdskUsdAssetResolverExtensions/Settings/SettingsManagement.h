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
#ifndef ADSK_USD_ASSET_RESOLVER_EXTENSIONS_SETTINGS_MANAGEMENT_H
#define ADSK_USD_ASSET_RESOLVER_EXTENSIONS_SETTINGS_MANAGEMENT_H

#include <AdskUsdAssetResolver/ResolverContext.h>
#include <AdskUsdAssetResolverExtensions/AdskUsdAssetResolverExtensions_export.h>
#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {
namespace SettingsManagement {

extern ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT const std::string PROJECT_TOKENS_DATA_SET_NAME;
extern ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT const std::string SETTINGS_MAPPING_FILE_DATA_SET_NAME;
extern ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT const std::string SESSION_USER_PATHS_DATA_SET_NAME;

// The asset resolver options/settings do not include the user data sets by default
// because the data sets are provided by the asset resolver directly and not saved in the settings.
// This function fills the settings with the data sets from the asset resolver, so that they can be
// displayed in the UI and saved in the settings if needed.
ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT const Settings FillSettingsWithAvailableDataSets();

// Applies the new settings to the asset resolver context data registry.
// The resolver context will be refreshed with the new settings, and the asset resolver will use the
// new settings for resolving assets.
ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT void ApplySettings(
    const Settings& options,
    const Settings& newOptions);

// Gets the resolver context from the settings. This function creates a new resolver context and
// fills it with the settings options, so that it can be used by the asset resolver to generate a
// preview of resolved assets before applying the settings.
// \param currentContext The current resolver context, which can be used as a base for the new context.
// \param settings The settings options to be applied to the new context.
// \return A new resolver context filled with the settings options.
ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT ResolverContext GetResolverContextFromSettings(
    const UsdAssetResolver::ResolverContext&   currentContext,
    const Settings& settings);

} // namespace SettingsManagement
} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_EXTENSIONS_SETTINGS_MANAGEMENT_H
