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
#include <AdskUsdAssetResolver/Resolver.h>

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/fileUtils.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/usd/ar/resolverContextBinder.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/sdf/layerUtils.h>
#include <pxr/usd/usd/stage.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <memory>

extern const char* argv0;

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;

class CollectAssetPathsFromStageTestSuite : public ::testing::Test
{
public:
    CollectAssetPathsFromStageTestSuite() { }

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

TEST_F(CollectAssetPathsFromStageTestSuite, TestUsdUtilsCollectAssetPathsFromStage)
{
    ResolverContext mycontext;
    UsdStageRefPtr  stage = UsdStage::Open(
        TfAbsPath(GetDataFolderLocation().append("CatBox").append("CatBox.usda").string()),
        ArResolverContext(mycontext));

    auto assetPathsDetails = UsdUtilsCollectAssetPathsFromStage(stage);
    ASSERT_GE(assetPathsDetails.size(), 4u) << "Expected at least 4 asset paths in CatBox stage";

    auto details = assetPathsDetails[0];
    EXPECT_EQ(details.originalPath, "images/Opacity.png");
    ASSERT_TRUE(details.resolved);
    auto resolvedPath = details.resolvedPath;
    std::replace(resolvedPath.begin(), resolvedPath.end(), '\\', '/');
    EXPECT_EQ(
        resolvedPath,
        GetDataFolderLocation().append("CatBox").append("images").append("Opacity.png"));
    ASSERT_TRUE(details.resolutionDetails.resolvedPathExists);

    details = assetPathsDetails[3];
#if !defined(PXR_VERSION) || PXR_VERSION < 2511
    EXPECT_EQ(details.originalPath, "Cat<version>.jpg");
#else
    EXPECT_EQ(details.evaluatedPath, "Cat<version>.jpg");
#endif
    ASSERT_FALSE(details.resolved);
    ASSERT_FALSE(details.resolutionDetails.resolvedPathExists);
    ASSERT_EQ(details.resolutionDetails.tokens.size(), 1);
    auto tokenInfo = details.resolutionDetails.tokens[0];
    EXPECT_EQ(tokenInfo.type, ResolveDetailsInfo::TokenInfo::Type::Regular);
    EXPECT_EQ(tokenInfo.token, "version");
    EXPECT_EQ(tokenInfo.value, "");
}

// CatBox uses @Cat.jpg@ (search-path asset). Unresolved collect + search-path preview are covered
// in AssetResolverSettingsManagementTestSuite.TestUsdUtilsCollectAssetPathsFromStageWithPreviewContext.
TEST_F(CollectAssetPathsFromStageTestSuite, TestFileRelativeVsSearchPathCatJpgResolution)
{
    const std::filesystem::path catBoxDir = GetDataFolderLocation() / "CatBox";
    const std::string           realCatPath
        = TfAbsPath((catBoxDir / "search1" / "Cat.jpg").string());
    ASSERT_TRUE(std::filesystem::exists(realCatPath)) << realCatPath;

    std::unique_ptr<ArResolver> subresolver = ArCreateResolver(TfType::Find<Resolver>());
    Resolver*                   resolver = dynamic_cast<Resolver*>(subresolver.get());
    ASSERT_NE(resolver, nullptr);

    ResolverContext   emptyCtx;
    ArResolverContext arEmpty(emptyCtx);

    const std::string fileRelativeAsset = "./search1/Cat.jpg";
    {
        ArResolverContextBinder binder(arEmpty);
        EXPECT_TRUE(resolver->Resolve(fileRelativeAsset).empty())
            << "File-relative paths are not search paths; CTest cwd is the build root, not CatBox";
    }

    const SdfLayerRefPtr layer
        = SdfLayer::FindOrOpen(TfAbsPath((catBoxDir / "CatBox.usda").string()));
    ASSERT_TRUE(layer);
    const std::string layerAnchored
        = SdfComputeAssetPathRelativeToLayer(layer, fileRelativeAsset);
    ASSERT_FALSE(layerAnchored.empty());
    const bool layerExistsInUsdContext = TfPathExists(layerAnchored);
    EXPECT_TRUE(layerExistsInUsdContext) << layerAnchored;
    {
        ArResolverContextBinder binder(arEmpty);
        EXPECT_EQ(resolver->Resolve(layerAnchored), realCatPath);
    }

    const std::string parentAnchored = SdfComputeAssetPathRelativeToLayer(
        layer, "../search1/Cat.jpg");
    if (!parentAnchored.empty()) {
        const bool parentExistsInUsdContext = TfPathExists(parentAnchored);
        EXPECT_FALSE(parentExistsInUsdContext)
            << "Expected missing file for ../search1 from CatBox layer: " << parentAnchored;
    }
}
