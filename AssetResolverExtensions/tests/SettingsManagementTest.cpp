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

#include <AdskUsdAssetResolver/CollectAssetPathsFromStage.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>
#include <AdskUsdAssetResolver/ResolverContext.h>
#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsManagement.h>

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/setenv.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>

extern const char* argv0;

namespace {

// Avoid ':' inside ADSK_AR_SEARCH_PATH values on POSIX (':' is the path-list separator).
#ifdef _WIN32
constexpr char kTmpApiPath[] = "C:/tmp/api_path";
constexpr char kTmpEnvPath[] = "C:/tmp/env_path";
constexpr char kTmpUserPathOnly[] = "C:/tmp/user_path_only";
constexpr char kTmpUserPathFirst[] = "C:/tmp/user_path_first";
constexpr char kTmpUserPath1[] = "C:/tmp/user_path_1";
constexpr char kTmpUserPath2[] = "C:/tmp/user_path_2";
#else
constexpr char kTmpApiPath[] = "/tmp/api_path";
constexpr char kTmpEnvPath[] = "/tmp/env_path";
constexpr char kTmpUserPathOnly[] = "/tmp/user_path_only";
constexpr char kTmpUserPathFirst[] = "/tmp/user_path_first";
constexpr char kTmpUserPath1[] = "/tmp/user_path_1";
constexpr char kTmpUserPath2[] = "/tmp/user_path_2";
#endif

} // namespace

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;
using namespace Extensions;

class AssetResolverSettingsManagementTestSuite : public ::testing::Test
{
public:
    AssetResolverSettingsManagementTestSuite() { }

    std::filesystem::path GetCurrentExecutablePath() const
    {
        auto path = std::filesystem::path(argv0).parent_path();
        if (!path.has_root_path()) {
            path = std::filesystem::current_path().append(path.string());
        }
        return path;
    }
    std::filesystem::path GetDataFolderLocation() const
    {
        return GetCurrentExecutablePath().parent_path().append("data");
    }
    void SetUp() override
    {
        // retrieve the full path of the executable
        auto path = GetCurrentExecutablePath();

        // set the executable path as a plugin path (a plugInfo.json to be found)
        // equivalent to setting up PXR_PLUGINPATH_NAME environment variable
        PlugRegistry::GetInstance().RegisterPlugins(path.string());

        // load all registered plugins
        PlugPluginPtrVector plugins = PlugRegistry::GetInstance().GetAllPlugins();
        TF_FOR_ALL(plugIter, plugins)
        {
            PlugPluginPtr plug = *plugIter;
            if (!plug->IsLoaded()) {
                plug->Load();
            }
        }
    }

    // Optionally override the base class's tearDown to clear out any changes
    // and release resources.
    void TearDown() override { }
};

TEST_F(
    AssetResolverSettingsManagementTestSuite,
    GetResolverContextFromSettingsMergesApiAndUserPaths)
{
    ResolverContext baseContext;
    ASSERT_TRUE(baseContext.AddSearchPath(kTmpApiPath));

    Settings settings;
    settings.SetMappingFile(std::filesystem::path());
    settings.SetUsingProjectTokens(false);
    settings.SetUsingUserSearchPathsOnly(true);
    settings.SetUsingUserSearchPathsFirst(true);
    settings.SetUserSearchPaths({ kTmpUserPath1, kTmpUserPath2 });

    ResolverContext previewContext
        = SettingsManagement::GetResolverContextFromSettings(baseContext, settings);

    const auto& mergedSearchPaths = previewContext.GetSearchPaths();

    const auto apiIt
        = std::find(mergedSearchPaths.begin(), mergedSearchPaths.end(), kTmpApiPath);
    const auto user1It
        = std::find(mergedSearchPaths.begin(), mergedSearchPaths.end(), kTmpUserPath1);
    const auto user2It
        = std::find(mergedSearchPaths.begin(), mergedSearchPaths.end(), kTmpUserPath2);

    EXPECT_NE(apiIt, mergedSearchPaths.end());
    EXPECT_NE(user1It, mergedSearchPaths.end());
    EXPECT_NE(user2It, mergedSearchPaths.end());
    EXPECT_LT(
        std::distance(mergedSearchPaths.begin(), user1It),
        std::distance(mergedSearchPaths.begin(), user2It));
}

TEST_F(
    AssetResolverSettingsManagementTestSuite,
    UserSearchPathsOnlyDisablesEnvironmentPathsInPreview)
{
    const char* originalSearchPath = std::getenv("ADSK_AR_SEARCH_PATH");
    const char* originalMappingFile = std::getenv("ADSK_AR_MAPPING_FILE");

    TfSetenv("ADSK_AR_SEARCH_PATH", kTmpEnvPath);
    TfUnsetenv("ADSK_AR_MAPPING_FILE");
    ContextDataRegistry::ReloadEnvironmentMappings();

    Settings settings;
    settings.SetMappingFile(std::filesystem::path());
    settings.SetUsingProjectTokens(false);
    settings.SetUsingUserSearchPathsFirst(true);
    settings.SetUsingUserSearchPathsOnly(true);
    settings.SetUserSearchPaths({ kTmpUserPathOnly });

    ResolverContext previewContext
        = SettingsManagement::GetResolverContextFromSettings(ResolverContext(), settings);

    const auto& mergedSearchPaths = previewContext.GetSearchPaths();
    const auto  envIt
        = std::find(mergedSearchPaths.begin(), mergedSearchPaths.end(), kTmpEnvPath);
    const auto userIt
        = std::find(mergedSearchPaths.begin(), mergedSearchPaths.end(), kTmpUserPathOnly);

    EXPECT_NE(userIt, mergedSearchPaths.end());
    EXPECT_EQ(envIt, mergedSearchPaths.end());

    if (originalSearchPath && *originalSearchPath) {
        TfSetenv("ADSK_AR_SEARCH_PATH", originalSearchPath);
    } else {
        TfUnsetenv("ADSK_AR_SEARCH_PATH");
    }
    if (originalMappingFile && *originalMappingFile) {
        TfSetenv("ADSK_AR_MAPPING_FILE", originalMappingFile);
    } else {
        TfUnsetenv("ADSK_AR_MAPPING_FILE");
    }
    ContextDataRegistry::ReloadEnvironmentMappings();
}

TEST_F(
    AssetResolverSettingsManagementTestSuite,
    UserSearchPathsFirstControlsRelativeOrderAgainstEnvironment)
{
    const char* originalSearchPath = std::getenv("ADSK_AR_SEARCH_PATH");
    const char* originalMappingFile = std::getenv("ADSK_AR_MAPPING_FILE");

    TfSetenv("ADSK_AR_SEARCH_PATH", kTmpEnvPath);
    TfUnsetenv("ADSK_AR_MAPPING_FILE");
    ContextDataRegistry::ReloadEnvironmentMappings();

    Settings settings;
    settings.SetMappingFile(std::filesystem::path());
    settings.SetUsingProjectTokens(false);
    settings.SetUsingUserSearchPathsOnly(false);
    settings.SetUserSearchPaths({ kTmpUserPathFirst });

    settings.SetUsingUserSearchPathsFirst(true);
    ResolverContext firstPreview
        = SettingsManagement::GetResolverContextFromSettings(ResolverContext(), settings);
    const auto& firstPaths = firstPreview.GetSearchPaths();

    const auto firstUserIt
        = std::find(firstPaths.begin(), firstPaths.end(), kTmpUserPathFirst);
    const auto firstEnvIt = std::find(firstPaths.begin(), firstPaths.end(), kTmpEnvPath);

    ASSERT_NE(firstUserIt, firstPaths.end());
    ASSERT_NE(firstEnvIt, firstPaths.end());
    EXPECT_LT(
        std::distance(firstPaths.begin(), firstUserIt),
        std::distance(firstPaths.begin(), firstEnvIt));

    settings.SetUsingUserSearchPathsFirst(false);
    ResolverContext secondPreview
        = SettingsManagement::GetResolverContextFromSettings(ResolverContext(), settings);
    const auto& secondPaths = secondPreview.GetSearchPaths();

    const auto secondUserIt
        = std::find(secondPaths.begin(), secondPaths.end(), kTmpUserPathFirst);
    const auto secondEnvIt = std::find(secondPaths.begin(), secondPaths.end(), kTmpEnvPath);

    ASSERT_NE(secondUserIt, secondPaths.end());
    ASSERT_NE(secondEnvIt, secondPaths.end());
    EXPECT_GT(
        std::distance(secondPaths.begin(), secondUserIt),
        std::distance(secondPaths.begin(), secondEnvIt));

    if (originalSearchPath && *originalSearchPath) {
        TfSetenv("ADSK_AR_SEARCH_PATH", originalSearchPath);
    } else {
        TfUnsetenv("ADSK_AR_SEARCH_PATH");
    }
    if (originalMappingFile && *originalMappingFile) {
        TfSetenv("ADSK_AR_MAPPING_FILE", originalMappingFile);
    } else {
        TfUnsetenv("ADSK_AR_MAPPING_FILE");
    }
    ContextDataRegistry::ReloadEnvironmentMappings();
}

TEST_F(
    AssetResolverSettingsManagementTestSuite,
    TestUsdUtilsCollectAssetPathsFromStageWithPreviewContext)
{
    // Load the CatBox stage test data, which contains asset paths requiring the use
    // of search paths and tokens. The initial stage load has no Context Data registered (no search
    // paths nor tokens). The stage will report missing paths. We then create settings to add a
    // search paths and we "preview" the resolver results based on this "preview" resolver context.

    ResolverContext mycontext;
    UsdStageRefPtr  stage = UsdStage::Open(
        TfAbsPath(GetDataFolderLocation().append("CatBox").append("CatBox.usda").string()),
        ArResolverContext(mycontext));

    auto assetPathsDetails = UsdUtilsCollectAssetPathsFromStage(stage);
    ASSERT_GE(assetPathsDetails.size(), 2u) << "Expected at least 2 asset paths in CatBox stage";
    auto details = assetPathsDetails[1];
    EXPECT_EQ(details.originalPath, "Cat.jpg");
    ASSERT_FALSE(details.resolved);
    ASSERT_FALSE(details.resolutionDetails.resolvedPathExists);

    Settings settings;
    settings.SetUserSearchPaths(
        { GetDataFolderLocation().append("CatBox").append("search1").string() });

    // to make sure the context data registry doesn't trigger notifications to the preview context
    PreventContextDataChangedNotification blockContextDataNotifications;
    auto newContext = SettingsManagement::GetResolverContextFromSettings(mycontext, settings);
    ArResolver& underlyingResolver = ArGetUnderlyingResolver();
    Resolver*   adskResolver = dynamic_cast<Resolver*>(&underlyingResolver);
    ASSERT_NE(adskResolver, nullptr) << "Expected AdskUsdAssetResolver to be the active resolver";
    ResolveDetailsInfo newResolverDetails;
    auto               newResolvedPath
        = adskResolver->ResolveWithDetails(details.originalPath, newContext, newResolverDetails);
    EXPECT_EQ(
        newResolvedPath.GetPathString(),
        GetDataFolderLocation().append("CatBox").append("search1").append(details.originalPath));
    ASSERT_TRUE(newResolverDetails.resolvedPathExists);
}
