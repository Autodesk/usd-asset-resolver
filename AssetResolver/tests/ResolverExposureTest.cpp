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

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/setenv.h>
#include <pxr/usd/ar/defaultResolver.h>
#include <pxr/usd/ar/resolverContextBinder.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdUtils/dependencies.h>

#include <gtest/gtest.h>

#include <filesystem>

extern const char* argv0;

PXR_NAMESPACE_USING_DIRECTIVE

class AdskUsdAssetResolverExposureTestSuite : public ::testing::Test
{
public:
    AdskUsdAssetResolverExposureTestSuite() { }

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
    void SetUp() override
    {
        // retrieve the full path of the executable
        auto path = GetCurrentExecutablePath();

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
    void TearDown() override { }
};

TEST_F(AdskUsdAssetResolverExposureTestSuite, TestPluginLoaded)
{
    const TfType     type = TfType::Find<ArResolver>();
    std::set<TfType> types;
    type.GetAllDerivedTypes(&types);

    ASSERT_TRUE(types.find(TfType::FindByName("Adsk::UsdAssetResolver::Resolver")) != types.end());
}

TEST_F(AdskUsdAssetResolverExposureTestSuite, TestResolverAvailable)
{
    const std::vector<TfType> resolvers = ArGetAvailableResolvers();
    // Adsk::UsdAssetResolver::Resolver should be available
    ASSERT_TRUE(
        std::find(
            resolvers.begin(), resolvers.end(), TfType::Find<Adsk::UsdAssetResolver::Resolver>())
        != resolvers.end());

    // ArDefaultResolver should always be the last element
    // in the available resolvers list.
    ASSERT_TRUE(resolvers.back() == TfType::Find<ArDefaultResolver>());

    std::unique_ptr<ArResolver> subresolver
        = ArCreateResolver(TfType::Find<Adsk::UsdAssetResolver::Resolver>());
    ASSERT_NE(nullptr, dynamic_cast<Adsk::UsdAssetResolver::Resolver*>(subresolver.get()));
}

TEST_F(AdskUsdAssetResolverExposureTestSuite, TestResolverVersion)
{
    std::string result = Adsk::UsdAssetResolver::VersionInfo();
    EXPECT_TRUE(result.find("USD") != std::string::npos);
}

// to be worked on - this is not a proper test (used to solve setup issues)
TEST_F(AdskUsdAssetResolverExposureTestSuite, TestResolverResolution)
{
    pxr::ArResolver& resolver = pxr::ArGetResolver();
    ASSERT_TRUE(resolver.Resolve("whatever_path_this_is").IsEmpty());
}

TEST_F(AdskUsdAssetResolverExposureTestSuite, TestResolveValidatedTestData)
{
    std::string mappingFilePath = GetCurrentExecutablePath()
                                      .parent_path()
                                      .append("data")
                                      .append("mappingFile.usda")
                                      .string();
    ASSERT_TRUE(std::filesystem::exists(mappingFilePath));
    ASSERT_NE(nullptr, pxr::SdfLayer::FindOrOpen(pxr::TfAbsPath(mappingFilePath)));
}

// This test is not valid at the moment
// TEST_F(AdskUsdAssetResolverExposureTestSuite, TestURIResolverResolution)
// {
//     //ASSERT_TRUE(pxr::ArGetResolver().Resolve("myfolder://<MyARExtention>.usd").IsEmpty());
//     Adsk::UsdAssetResolver::ResolverContext    mycontext;
//     pxr::ArResolverContextBinder arbind(&pxr::ArGetResolver(), mycontext);
//     ASSERT_TRUE(pxr::ArGetResolver().Resolve("myfolder://<MyARExtention>.usd") == "");
// }

// #define CONVERT_STRING(string) #string
// #define DEFINE_STRING(string)  CONVERT_STRING(string)
// TEST_F(AdskAssetResolverExposureTestSuite, TestResolveWithContext)
// {
//     // std::string mappingFilePath = GetCurrentExecutablePath()
//     //                                   .parent_path()
//     //                                   .append("data")
//     //                                   .append("mappingFile.usda")
//     //                                   .string();
//     // pxr::TfSetenv(DEFINE_STRING(ADSK_AR_MAPPING_FILE), mappingFilePath);
//
//     // Verify that the context object is getting bound in the _TestURIResolver.
//     // The test resolver simply appends the string in the context object
//     // to the end of the given path when resolving.
//     // Adsk:::UsdAssetResolver::ResolverContext ctx;
//     // ASSERT_TRUE(ctx.GetMappingFilePath() == mappingFilePath);
//     //
//     ASSERT_TRUE(ctx.GetTokenMappingPairs(Adsk::UsdAssetResolver::ResolverContext::ContextDataType::TOKEN).size()
//     == 1);
//
//     Adsk::UsdAssetResolver::ResolverContext mycontext(
//         GetDataFolderLocation().append("mappingFile.usda").string());
//     mycontext.AddSearchPath(GetDataFolderLocation().append("CatBox").append("search1").string());
//     mycontext.AddSearchPath(GetDataFolderLocation().append("CatBox").append("search2").string());
//     pxr::ArResolverContextBinder arbind(&pxr::ArGetResolver(), mycontext);
//     pxr::UsdStageRefPtr          stage
//         = pxr::UsdStage::Open(pxr::TfAbsPath(GetDataFolderLocation()
//                                                  .append("CatBox")
//                                                  .append("CatBox.usda")
//                                                  .string())); //,  ArResolverContext(mycontext));
//     auto node = stage->GetPseudoRoot();
//     node.GetAllChildren();
//     std::vector<pxr::SdfLayerRefPtr> layers;
//     std::vector<std::string>         assets;
//     std::vector<std::string>         unresolvedPaths;
//     pxr::UsdUtilsComputeAllDependencies(
//         pxr::SdfAssetPath(stage->GetRootLayer()->GetIdentifier()),
//         &layers,
//         &assets,
//         &unresolvedPaths);
//
//     ASSERT_TRUE(unresolvedPaths.empty());
//     // pxr::TfUnsetenv(DEFINE_STRING(ADSK_AR_MAPPING_FILE));
//}