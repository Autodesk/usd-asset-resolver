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
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

unsigned long CurrentProcessId()
{
#ifdef _WIN32
    return ::GetCurrentProcessId();
#else
    return static_cast<unsigned long>(::getpid());
#endif
}

} // namespace

extern const char* argv0;

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;

class AdskUsdAssetResolverSearchPathTestSuite : public ::testing::Test
{
public:
    AdskUsdAssetResolverSearchPathTestSuite() { }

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

TEST_F(AdskUsdAssetResolverSearchPathTestSuite, TestMappingFile)
{
    std::string path = std::string("mappingFile.usda");
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();
    std::string searchPaths = GetDataFolderLocation().string();
    std::string testMappingFile = GetDataFolderLocation().append("testMappingFile.usda").string();
    // add a fake path to test search path looping
    std::string fakeSearchPath = GetDataFolderLocation().append("fakePath").string();

    std::unique_ptr<ArResolver> subresolver = ArCreateResolver(TfType::Find<Resolver>());

    Resolver* adskResolver = dynamic_cast<Resolver*>(subresolver.get());
    ASSERT_TRUE(adskResolver != nullptr);

    // Create a mapping file with search paths
    SdfLayerRefPtr       layer = SdfLayer::CreateNew(testMappingFile);
    VtArray<std::string> searchPathsToWrite = { searchPaths };
    VtDictionary         customData;
    customData["adsk_ar_search_paths"] = VtValue(searchPathsToWrite);

    // Set the customLayerData
    layer->SetCustomLayerData(customData);

    // Save the layer to file
    layer->Save();

    TfSetenv(
        "ADSK_AR_MAPPING_FILE", GetDataFolderLocation().append("testMappingFile.usda").string());

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext              ctx = ResolverContext();
    pxr::ArResolverContextBinder arbind(ctx);

    std::string resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    TfUnsetenv("ADSK_AR_MAPPING_FILE");
}

TEST_F(AdskUsdAssetResolverSearchPathTestSuite, TestEnvVar)
{
    std::string path = std::string("mappingFile.usda");
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();
    std::string searchPaths = GetDataFolderLocation().string();
    // add a fake path to test search path looping
    std::string fakeSearchPath = GetDataFolderLocation().append("fakePath").string();

    // Load using envvar
    std::string combinedSearchPaths = fakeSearchPath + ARCH_PATH_LIST_SEP + searchPaths;
    TfSetenv("ADSK_AR_SEARCH_PATH", combinedSearchPaths);

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext              ctx = ResolverContext();
    pxr::ArResolverContextBinder arbind(&pxr::ArGetResolver(), ctx);

    std::string resolvedPath = pxr::ArGetResolver().Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    ctx.ClearSearchPath();
    TfUnsetenv("ADSK_AR_SEARCH_PATH");

    // PXR_AR_DEFAULT_SEARCH_PATH is also supported
    TfSetenv("PXR_AR_DEFAULT_SEARCH_PATH", combinedSearchPaths);

    ContextDataRegistry::ReloadEnvironmentMappings();
    ctx = ResolverContext();
    pxr::ArResolverContextBinder arbind2(&pxr::ArGetResolver(), ctx);

    resolvedPath = pxr::ArGetResolver().Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    ctx.ClearSearchPath();
    TfUnsetenv("PXR_AR_DEFAULT_SEARCH_PATH");
}

TEST_F(AdskUsdAssetResolverSearchPathTestSuite, TestAPI)
{
    std::string path = std::string("mappingFile.usda");
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();
    std::string searchPaths = GetDataFolderLocation().string();
    std::string testMappingFile = GetDataFolderLocation().append("testMappingFile.usda").string();
    // add a fake path to test search path looping
    std::string fakeSearchPath = GetDataFolderLocation().append("fakePath").string();

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext newCtx = ResolverContext();

    ASSERT_TRUE(newCtx.AddSearchPath(fakeSearchPath));
    auto searchPathVec = newCtx.GetSearchPaths();
    // Check if the search path is added
    std::string expectedSearchPath
        = fakeSearchPath; // because the paths are stored with forward-slashes
    std::replace(expectedSearchPath.begin(), expectedSearchPath.end(), '\\', '/');
    ASSERT_TRUE(
        std::find(searchPathVec.begin(), searchPathVec.end(), expectedSearchPath)
        != searchPathVec.end());

    std::string invalidPath = "";
    ASSERT_FALSE(newCtx.AddSearchPath(invalidPath));

    ASSERT_TRUE(newCtx.RemoveSearchPath(fakeSearchPath));
    // Check if the search path is removed
    searchPathVec = newCtx.GetSearchPaths();
    ASSERT_TRUE(
        std::find(searchPathVec.begin(), searchPathVec.end(), fakeSearchPath)
        == searchPathVec.end());
    std::string fakeRemovePath = GetDataFolderLocation().append("fakeRemovePath").string();
    ASSERT_FALSE(newCtx.RemoveSearchPath(fakeRemovePath));
    ASSERT_TRUE(newCtx.AddSearchPath(fakeSearchPath));
    ASSERT_TRUE(newCtx.ClearSearchPath());
    ASSERT_EQ(newCtx.GetSearchPaths().size(), 0);

    ASSERT_TRUE(newCtx.AddSearchPath(searchPaths));
    pxr::ArResolverContextBinder arbind(newCtx);

    std::string resolvedPath = pxr::ArGetResolver().Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);
}

TEST_F(AdskUsdAssetResolverSearchPathTestSuite, TestPriority)
{
    // Test the priority of search paths
    // should be API > mappingFile > envvar
    std::string path = std::string("mappingFile.usda");
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();
    std::string searchPaths = GetDataFolderLocation().string();

    // Create two dummy files
    std::filesystem::path tempDir = std::filesystem::temp_directory_path();
    std::string           uniqueTestPrefix
        = "AdskAssetResolverTestPriority_" + std::to_string(CurrentProcessId());
    std::filesystem::path testTempDir = tempDir / uniqueTestPrefix;
    std::filesystem::path dummy1Path
        = tempDir / uniqueTestPrefix / std::filesystem::path("dummyFolder1");
    std::filesystem::path dummy2Path
        = tempDir / uniqueTestPrefix / std::filesystem::path("dummyFolder2");

    std::filesystem::create_directories(dummy1Path);
    std::filesystem::create_directories(dummy2Path);

    std::ofstream dummyFile1(dummy1Path / "mappingFile.usda");
    dummyFile1 << "Dummy content for file 1." << std::endl;
    dummyFile1.close();

    std::filesystem::path testMappingFile = dummy2Path / "mappingFile.usda";

    SdfLayerRefPtr       layer = SdfLayer::CreateNew(testMappingFile.string());
    VtArray<std::string> searchPathsToWrite = { dummy2Path.string() };
    VtDictionary         customData;
    customData["adsk_ar_search_paths"] = VtValue(searchPathsToWrite);

    // Set the customLayerData
    layer->SetCustomLayerData(customData);
    // Save the layer to file
    layer->Save();

    // First add by envvar
    TfSetenv("ADSK_AR_SEARCH_PATH", dummy1Path.string());
    // Now load using mappingFile
    TfSetenv("ADSK_AR_MAPPING_FILE", testMappingFile.string());

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext priorityCtx = ResolverContext();

    // Add search path using API call
    ASSERT_TRUE(priorityCtx.AddSearchPath(searchPaths));
    pxr::ArResolverContextBinder binder(priorityCtx);

    // Resolver should use the added search path
    std::string resolvedPath = pxr::ArGetResolver().Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);
    TfUnsetenv("ADSK_AR_MAPPING_FILE");
    TfUnsetenv("ADSK_AR_SEARCH_PATH");

    // clean the temporary directory
    std::filesystem::remove_all(testTempDir);
}