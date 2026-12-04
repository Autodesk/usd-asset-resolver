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
#include <AdskUsdAssetResolver/AssetCacheUtil.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>
#include <AdskUsdAssetResolver/Resolver.h>

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/setenv.h>
#include <pxr/usd/ar/resolverContextBinder.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/usd/stage.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

extern const char* argv0;

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;

class AdskUsdAssetResolverCachingTestSuite : public ::testing::Test
{
public:
    AdskUsdAssetResolverCachingTestSuite() { }

    std::filesystem::path GetCurrentExecutablePath() const
    {
        auto path = std::filesystem::path(argv0).parent_path();
        if (!path.has_root_path()) {
            path = std::filesystem::current_path().append(path.string());
        }
        return std::filesystem::path(TfAbsPath(path.string()));
    }

    std::filesystem::path GetDataFolderLocation() const
    {
        return GetCurrentExecutablePath().parent_path().append("data");
    }

    virtual void SetUp()
    {
        // retrieve the full path of the executable
        auto path = std::filesystem::path(argv0).parent_path();
        if (!path.has_root_path()) {
            path = std::filesystem::current_path().append(path.string());
        }
        // set the executable path as a plugin path (a plugInfo.json to be found)
        // equivalent to setting up PXR_PLUGINPATH_NAME environment variable
        pxr::PlugRegistry::GetInstance().RegisterPlugins(path.string());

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
    virtual void TearDown() { }
};

TEST_F(AdskUsdAssetResolverCachingTestSuite, TestPersistentCaching)
{
    // This is the file path to resolve
    std::string path = GetDataFolderLocation().append("<testToken>.usda").string();
    // This is the real file path that should be resolved
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();
    // Set the environment variable for the token mapping file
    std::string tokenPath = GetDataFolderLocation().append("tokens.usda").string();
    TfSetenv("ADSK_AR_MAPPING_FILE", tokenPath);

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext adskCtx = ResolverContext();

    // Test Get MappingPairs
    const MappingPairs& tokenPairs = adskCtx.GetTokenMappingPairs();
    ASSERT_FALSE(tokenPairs.empty());
    ASSERT_TRUE(tokenPairs.size() == 2);

    ArResolver& underlyingResolver = ArGetUnderlyingResolver();
    Resolver*   adskResolver = dynamic_cast<Resolver*>(&underlyingResolver);

    ASSERT_TRUE(adskResolver != nullptr);
    if (adskResolver != nullptr) {
        // Bind the  context
        pxr::ArResolverContextBinder binder(adskCtx);
        // Enable the resolved path cache
        adskResolver->SetUseResolvedPathCache(true);
        // Ensure the cache is clear
        ASSERT_FALSE(adskResolver->ResolvedPathCacheContains(path));
        // Resolve the path (this should populate the cache)
        std::string resolvedPath = pxr::ArGetResolver().Resolve(path);
        // Verify the resolved path
        ASSERT_TRUE(adskResolver->ResolvedPathCacheContains(path));
        // Clear the cache
        adskResolver->ClearResolvedPathCache();
        // Verify that the resolved patch is no longer in the cache
        ASSERT_FALSE(adskResolver->ResolvedPathCacheContains(path));
    }

    TfUnsetenv("ADSK_AR_MAPPING_FILE");
}

TEST_F(AdskUsdAssetResolverCachingTestSuite, TestImportExportCaching)
{
    // This is the file path to resolve
    std::string path = GetDataFolderLocation().append("<testToken>.usda").string();
    // This is the real file path that should be resolved
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();
    // Set the environment variable for the token mapping file
    std::string tokenPath = GetDataFolderLocation().append("tokens.usda").string();
    TfSetenv("ADSK_AR_MAPPING_FILE", tokenPath);
    // Path to store the cache file
    std::string cachePath = GetDataFolderLocation().append("cache.txt").string();

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext adskCtx = ResolverContext();

    // Test Get MappingPairs
    MappingPairs tokenPairs = adskCtx.GetTokenMappingPairs();
    ASSERT_FALSE(tokenPairs.empty());
    ASSERT_TRUE(tokenPairs.size() == 2);

    ArResolver& underlyingResolver = ArGetUnderlyingResolver();
    Resolver*   adskResolver = dynamic_cast<Resolver*>(&underlyingResolver);

    ASSERT_TRUE(adskResolver != nullptr);
    if (adskResolver != nullptr) {
        // Bind the  context
        pxr::ArResolverContextBinder binder(adskCtx);
        // Enable the resolved path cache
        adskResolver->SetUseResolvedPathCache(true);
        // Resolve the path (this should populate the cache)
        std::string resolvedPath = pxr::ArGetResolver().Resolve(path);
        // Verify the resolved path
        ASSERT_TRUE(adskResolver->ResolvedPathCacheContains(path));
        ASSERT_TRUE(
            Adsk::UsdAssetResolver::AssetCacheUtil::ExportResolvedPathCacheToFile(cachePath, true));
        // Clear the cache
        adskResolver->ClearResolvedPathCache();
        // Verify that the resolved patch is no longer in the cache
        ASSERT_FALSE(adskResolver->ResolvedPathCacheContains(path));
        // Clearing the mapping pairs to ensure the resolver relies solely on the cache file
        tokenPairs.Clear();
        TfUnsetenv("ADSK_AR_MAPPING_FILE");
        Adsk::UsdAssetResolver::AssetCacheUtil::ImportResolvedPathCacheFromFile(cachePath);
        // Verify the resolved path
        ASSERT_TRUE(adskResolver->ResolvedPathCacheContains(path));
        // Resolve the path (this should read from the cache)
        std::string resolvedPathUsingCache = pxr::ArGetResolver().Resolve(path);
        ASSERT_FALSE(resolvedPathUsingCache.empty());
        adskResolver->SetUseResolvedPathCache(false);
    }
}
