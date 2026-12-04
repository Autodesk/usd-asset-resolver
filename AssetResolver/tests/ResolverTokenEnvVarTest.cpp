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

namespace {

#ifdef _WIN32
constexpr char kPathSep[] = "\\";
#else
constexpr char kPathSep[] = "/";
#endif

} // namespace

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;

class AdskUsdAssetResolverTokenEnvVarTestSuite : public ::testing::Test
{
public:
    AdskUsdAssetResolverTokenEnvVarTestSuite() { }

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
    void TearDown() override { }
};

TEST_F(AdskUsdAssetResolverTokenEnvVarTestSuite, TestTokenMappingFile)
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

    // Bind the  context
    pxr::ArResolverContextBinder binder(adskCtx);

    std::string resolvedPath = pxr::ArGetResolver().Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    TfUnsetenv("ADSK_AR_MAPPING_FILE");
}

TEST_F(AdskUsdAssetResolverTokenEnvVarTestSuite, TestTokenAPI)
{
    // This is the file path to resolve
    std::string path = GetDataFolderLocation().append("<testToken>.usda").string();
    // This is the real file path that should be resolved
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();
    // Set the environment variable for the token mapping file
    std::string tokenPath = GetDataFolderLocation().append("tokens.usda").string();

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext newCtx = ResolverContext();

    ASSERT_TRUE(newCtx.AddTokenMappingPair("testToken", "mappingFile"));
    ASSERT_TRUE(newCtx.AddTokenMappingPair("newToken", "newValue"));
    auto tokenPairs = newCtx.GetTokenMappingPairs();
    ASSERT_EQ(tokenPairs.size(), 2);
    ASSERT_TRUE(tokenPairs.Find("testToken") != tokenPairs.end());
    ASSERT_TRUE(tokenPairs.Find("newToken") != tokenPairs.end());
    ASSERT_TRUE(newCtx.RemoveTokenMappingByKey("newToken"));
    // Make sure if the token has been removed
    tokenPairs = newCtx.GetTokenMappingPairs();
    ASSERT_TRUE(tokenPairs.Find("newToken") == tokenPairs.end());

    // Bind the new context
    pxr::ArResolverContextBinder binder(newCtx);

    std::string resolvedPath = pxr::ArGetResolver().Resolve(path);

    ASSERT_EQ(resolvedPath, realPath);
}

class MyDynamicTokenEvaluator : public TokenValueEvaluator
{
public:
    MyDynamicTokenEvaluator()
    {
        // there are no special initialization steps needed
        // for this simple evaluator, but we might want to
        // register for change notifications in a more complex case
    }
    const std::string Evaluate() override { return std::to_string(callCount); }

    void IncrementCallCount()
    {
        ++callCount;
        ChangeNotification();
    }

private:
    int callCount { 1 };
};

// A dynamic token value function that increments a counter each time it's called
std::string MyDynamicTokenValueFunction()
{
    static int callCount = 0;
    return std::to_string(++callCount);
}

TEST_F(AdskUsdAssetResolverTokenEnvVarTestSuite, TestResolveDynamicToken)
{
    std::string path = (GetDataFolderLocation() / "CatBox" / "search<testToken>").string();
    std::string pathResult1 = (GetDataFolderLocation() / "CatBox" / "search1").string();
    std::string pathResult2 = (GetDataFolderLocation() / "CatBox" / "search2").string();

    ResolverContext ctx = ResolverContext();
    ASSERT_TRUE(ctx.AddTokenMappingPair("testToken", MyDynamicTokenValueFunction));
    auto evaluator = std::make_shared<MyDynamicTokenEvaluator>();
    ctx.AddTokenMappingPair("mydyn", evaluator);
    pxr::ArResolverContextBinder binder(ctx);
    // Each call to Resolve should yield a different result
    ASSERT_EQ(pxr::ArGetResolver().Resolve(path).GetPathString(), pathResult1);
    ASSERT_EQ(pxr::ArGetResolver().Resolve(path).GetPathString(), pathResult2);

    // MyDynamicTokenEvaluator evaluator;
    auto tokens = ctx.GetTokenMappingPairs();
    for (auto& pair : tokens) {
        if (pair.first == "mydyn") {
            ASSERT_EQ(pair.second->operator()(), "1");
        }
    }
    std::string path2 = (GetDataFolderLocation() / "CatBox" / "search<mydyn>").string();
    ASSERT_EQ(pxr::ArGetResolver().Resolve(path2).GetPathString(), pathResult1);
    evaluator->IncrementCallCount();
    tokens = ctx.GetTokenMappingPairs();
    for (auto& pair : tokens) {
        if (pair.first == "mydyn") {
            ASSERT_EQ(pair.second->operator()(), "2");
        }
    }
}

TEST_F(AdskUsdAssetResolverTokenEnvVarTestSuite, TestResolveEnvVar)
{
    std::string path = std::string("{DATAFOLDER}") + kPathSep + "mappingFile.usda";
    std::string realPath = (GetDataFolderLocation() / "mappingFile.usda").string();
    std::string envVar = GetDataFolderLocation().string();
    TfSetenv("DATAFOLDER", envVar);

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext              ctx = ResolverContext();
    pxr::ArResolverContextBinder binder(ctx);

    std::string resolvedPath = pxr::ArGetResolver().Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    // Test Multiple environment variables in one path
    TfSetenv("DATAFOLDER", envVar);
    TfSetenv("FILENAME", "mappingFile");
    std::string multiEnvPath = std::string("{DATAFOLDER}") + kPathSep + "{FILENAME}.usda";
    std::string resolvedMulti = pxr::ArGetResolver().Resolve(multiEnvPath);
    ASSERT_EQ(resolvedMulti, realPath);
    multiEnvPath = std::string("%DATAFOLDER%") + kPathSep + "%FILENAME%.usda";
    resolvedMulti = pxr::ArGetResolver().Resolve(multiEnvPath);
    ASSERT_EQ(resolvedMulti, realPath);
    multiEnvPath = std::string("$DATAFOLDER") + kPathSep + "$FILENAME.usda";
    resolvedMulti = pxr::ArGetResolver().Resolve(multiEnvPath);
    ASSERT_EQ(resolvedMulti, realPath);
    multiEnvPath = std::string("%DATAFOLDER%") + kPathSep + "{FILENAME}.usda"; // mixed syntax
    resolvedMulti = pxr::ArGetResolver().Resolve(multiEnvPath);
    ASSERT_EQ(resolvedMulti, realPath);

    // Test Nested/adjacent environment variables
    TfSetenv("A", "mapping");
    TfSetenv("B", "File");
    std::string nestedEnvPath = std::string("{DATAFOLDER}/{A}{B}.usda");
    std::string resolvedNested = pxr::ArGetResolver().Resolve(nestedEnvPath);
    ASSERT_EQ(resolvedNested, realPath);
    nestedEnvPath = std::string("%DATAFOLDER%") + kPathSep + "%A%%B%.usda";
    resolvedNested = pxr::ArGetResolver().Resolve(nestedEnvPath);
    ASSERT_EQ(resolvedNested, realPath);
    nestedEnvPath = std::string("$DATAFOLDER") + kPathSep + "$A$B.usda";
    resolvedNested = pxr::ArGetResolver().Resolve(nestedEnvPath);
    ASSERT_EQ(resolvedNested, realPath);
    nestedEnvPath = std::string("{DATAFOLDER}") + kPathSep + "%A%$B.usda"; // mixed syntax
    resolvedNested = pxr::ArGetResolver().Resolve(nestedEnvPath);
    ASSERT_EQ(resolvedNested, realPath);

    // Test path with both token and envvar
    ResolverContext newCtx = ResolverContext();
    ASSERT_TRUE(newCtx.AddTokenMappingPair("testToken", "mappingFile"));
    pxr::ArResolverContextBinder binder2(newCtx);
    std::string                  tokenAndEnvPath = std::string("{DATAFOLDER}/<testToken>.usda");
    std::string resolvedTokenAndEnv = pxr::ArGetResolver().Resolve(tokenAndEnvPath);
    ASSERT_EQ(resolvedTokenAndEnv, realPath);

    // Test path with empty token
    std::string emptyTokenPath = std::string("{DATAFOLDER}") + kPathSep + "{}.usda";
    ASSERT_TRUE(pxr::ArGetResolver().Resolve(emptyTokenPath).IsEmpty());
    emptyTokenPath = std::string("%DATAFOLDER%") + kPathSep + "%%.usda";
    ASSERT_TRUE(pxr::ArGetResolver().Resolve(emptyTokenPath).IsEmpty());

    // Test path with invalid environment variable
    std::string invalidEnvPath = std::string("{DATAFOLDER}") + kPathSep + "{INVALID}.usda";
    ASSERT_TRUE(pxr::ArGetResolver().Resolve(invalidEnvPath).IsEmpty());
    invalidEnvPath = std::string("%DATAFOLDER%") + kPathSep + "%INVALID%.usda";
    ASSERT_TRUE(pxr::ArGetResolver().Resolve(invalidEnvPath).IsEmpty());

    // Clean up
    TfUnsetenv("DATAFOLDER");
    TfUnsetenv("FILENAME");
    TfUnsetenv("A");
    TfUnsetenv("B");
    TfUnsetenv("EMPTYVAR");
}
