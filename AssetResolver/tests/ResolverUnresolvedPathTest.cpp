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
#include <AdskUsdAssetResolver/ContextDataRegistry.h>

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/setenv.h>
#include <pxr/usd/ar/resolverContextBinder.h>
#include <pxr/usd/sdf/layer.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

extern const char* argv0;

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;

class AdskUsdAssetResolverUnresolvedPathTestSuite : public ::testing::Test
{
public:
    AdskUsdAssetResolverUnresolvedPathTestSuite() { }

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

TEST_F(AdskUsdAssetResolverUnresolvedPathTestSuite, TestResolveCompute)
{
    // This is the file path to resolve
    std::string path = GetDataFolderLocation().append("<testToken>.usda").string();
    // This is the path that should fail the resolution due to the unresolved token
    std::string badpath = GetDataFolderLocation().append("<testMissingToken>.usda").string();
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
        // Resolve the path
        std::string resolvedPath = pxr::ArGetResolver().Resolve(path);
        // Verify the resolved path
        ASSERT_FALSE(resolvedPath.empty());
        // Resolve the bad path with missing token
        std::string resolvedBadPath = pxr::ArGetResolver().Resolve(badpath);
        // Verify that the bad path resolution fails and returns an empty string
        ASSERT_TRUE(resolvedBadPath.empty());
        ResolveDetailsInfo resolveInfo;
        // Checking the unresolved path with the ResolveCompute method to get the error message
        resolvedBadPath = adskResolver->ResolveWithDetails(badpath, adskCtx, resolveInfo);
        // Verify that the unresolved path contains the expected token name
        ASSERT_EQ(resolvedBadPath, badpath);
        ASSERT_TRUE(resolveInfo.to_str().find("testMissingToken") != std::string::npos);
    }

    TfUnsetenv("ADSK_AR_MAPPING_FILE");
}
