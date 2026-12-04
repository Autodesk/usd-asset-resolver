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
#include <pxr/base/tf/fileUtils.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/setenv.h>
#include <pxr/base/tf/stringUtils.h>
#include <pxr/usd/ar/resolverContextBinder.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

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

class AdskUsdAssetResolverRemapTestSuite : public ::testing::Test
{
public:
    AdskUsdAssetResolverRemapTestSuite() { }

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

TEST_F(AdskUsdAssetResolverRemapTestSuite, TestRemapAPI)
{
    std::string mappingFilePath = GetDataFolderLocation().append("mappingFile.usda").string();
    TfSetenv("ADSK_AR_MAPPING_FILE", mappingFilePath);

    std::string path = std::string("D:/replace/this/path/file");
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext newCtx = ResolverContext();

    // Check if the path remapping is loaded from the mapping file
    auto remappingPaths = newCtx.GetRemappingPaths();
    ASSERT_TRUE(remappingPaths.size() == 1);
    TfUnsetenv("ADSK_AR_MAPPING_FILE");
    ContextDataRegistry::ReloadEnvironmentMappings();
    newCtx = ResolverContext();

    newCtx.AddRemappingPath("D:/replace/this/path", GetDataFolderLocation().string());
    newCtx.AddRemappingPath("file", "mappingFile.usda");
    remappingPaths = newCtx.GetRemappingPaths();
    ASSERT_TRUE(remappingPaths.size() == 2);

    pxr::ArResolverContextBinder binder(newCtx);
    std::string                  resolvedPath = pxr::ArGetResolver().Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

#ifdef _WIN32
    // Remove with different separator style should work as well (Windows only).
    ASSERT_TRUE(newCtx.RemoveRemappingPath("D:\\replace/this/path"));
    remappingPaths = newCtx.GetRemappingPaths();
    ASSERT_TRUE(remappingPaths.Find("D:\\replace\\this\\path") == remappingPaths.end());
    ASSERT_FALSE(newCtx.RemoveRemappingPath("D:\\replace\\this\\path"));

    ASSERT_TRUE(
        newCtx.AddRemappingPath("D:\\replace\\this\\path", GetDataFolderLocation().string()));
#else
    ASSERT_TRUE(newCtx.RemoveRemappingPath("D:/replace/this/path"));
    remappingPaths = newCtx.GetRemappingPaths();
    ASSERT_TRUE(remappingPaths.Find("D:/replace/this/path") == remappingPaths.end());
    ASSERT_FALSE(newCtx.RemoveRemappingPath("D:/replace/this/path"));

    ASSERT_TRUE(newCtx.AddRemappingPath("D:/replace/this/path", GetDataFolderLocation().string()));
#endif
    ASSERT_TRUE(newCtx.GetRemappingPaths().size() == 2);
    ASSERT_TRUE(newCtx.ClearRemappingPath());
    // Check if the remapping is cleared
    remappingPaths = newCtx.GetRemappingPaths();
    ASSERT_TRUE(remappingPaths.empty());
}

TEST_F(AdskUsdAssetResolverRemapTestSuite, TestRemapPaths)
{
    std::string path = std::string("D:/replace/this/path/file");
    std::string realPath = GetDataFolderLocation().append("mappingFile.usda").string();
    std::unique_ptr<ArResolver> subresolver = ArCreateResolver(TfType::Find<Resolver>());
    Resolver*                   adskResolver = dynamic_cast<Resolver*>(subresolver.get());
    ASSERT_TRUE(adskResolver != nullptr);
    ResolverContext newCtx = ResolverContext();

    newCtx.AddRemappingPath("D:/replace/this/path", GetDataFolderLocation().string());
    newCtx.AddRemappingPath("file", "mappingFile.usda");
    pxr::ArResolverContextBinder binder(newCtx);
    std::string                  resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

#ifdef _WIN32
    // Mixed separator remapping (Windows only; backslash is not a separator on POSIX).
    path = std::string("D:/replace/temp/..\\this\\path/file");
    ResolverContext newCtx2 = ResolverContext();
    newCtx2.AddRemappingPath(
        "D:/replace/temp/temp2/../..\\this\\path", GetDataFolderLocation().string());
    newCtx2.AddRemappingPath("file", "mappingFile.usda");
    pxr::ArResolverContextBinder binder2(newCtx2);
    resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    path = std::string("D:/replace/./././././this\\path/file");
    resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    path = std::string("D:\\replace\\tmp\\../.\\this\\path/.\\file");
    resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);
#else
    path = std::string("D:/replace/temp/../this/path/file");
    ResolverContext newCtx2 = ResolverContext();
    newCtx2.AddRemappingPath(
        "D:/replace/temp/temp2/../../this/path", GetDataFolderLocation().string());
    newCtx2.AddRemappingPath("file", "mappingFile.usda");
    pxr::ArResolverContextBinder binder2(newCtx2);
    resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    path = std::string("D:/replace/./././././this/path/file");
    resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    path = std::string("D:/replace/tmp/.././this/path/./file");
    resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);
#endif

    // Test with multiple occurrences of the remapping path
    std::filesystem::path tempDir = std::filesystem::temp_directory_path();
    std::string           uniqueTestPrefix
        = "AdskAssetResolverRemapTest_" + std::to_string(CurrentProcessId());
    std::filesystem::path testTempDir = tempDir / uniqueTestPrefix;
    std::filesystem::path dummyPath
        = testTempDir / std::filesystem::path("temp") / std::filesystem::path("temp");

    std::filesystem::create_directories(dummyPath);

    std::filesystem::path dummyFilePath = dummyPath / "temp.usda";
    std::ofstream         dummyFile(dummyFilePath.string());
    dummyFile << "Dummy content for file 1." << std::endl;
    dummyFile.close();

    path = testTempDir.string() + "/replaceName" + "/replaceName" + "/replaceName.usda";

    ResolverContext newCtx3 = ResolverContext();
    newCtx3.AddRemappingPath("replaceName", "temp");
    pxr::ArResolverContextBinder binder3(newCtx3);

    resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, dummyFilePath.string());
}

// Remap replacement values may contain ".." (e.g. "../mappingFile.usda"). After substitution the
// path can look like ".../replace/../mappingFile.usda". Resolve() only returns a path when
// TfPathExists succeeds on the post-remap string; on Linux the literal ".." form often does not
// exist even when the normalized path does. _ResolveRemap ends with TfNormPath so Resolve() can
// find the file. This test is the pipeline check for that behavior (especially on Linux).
TEST_F(AdskUsdAssetResolverRemapTestSuite, TestRemapReplacementWithParentDirectorySegment)
{
    const std::filesystem::path mappingFile = GetDataFolderLocation() / "mappingFile.usda";
    const std::string           realPath = TfAbsPath(mappingFile.string());
    ASSERT_TRUE(std::filesystem::exists(mappingFile)) << realPath;

    const std::string inputPath
        = (GetDataFolderLocation() / "replace" / "this" / "toFilePath").string();

    const std::string remappedBeforeFinalNorm = TfStringReplace(
        TfNormPath(inputPath), "this/toFilePath", "../mappingFile.usda");

#ifndef _WIN32
    EXPECT_FALSE(TfPathExists(remappedBeforeFinalNorm))
        << "On POSIX, TfPathExists often fails on remapped paths that still contain '..': "
        << remappedBeforeFinalNorm;
    EXPECT_TRUE(TfPathExists(TfNormPath(remappedBeforeFinalNorm)))
        << "Normalized remapped path should exist: " << TfNormPath(remappedBeforeFinalNorm);
#endif

    std::unique_ptr<ArResolver> subresolver = ArCreateResolver(TfType::Find<Resolver>());
    Resolver*                   adskResolver = dynamic_cast<Resolver*>(subresolver.get());
    ASSERT_NE(adskResolver, nullptr);

    ResolverContext ctx;
    ASSERT_TRUE(ctx.AddRemappingPath("this/toFilePath", "../mappingFile.usda"));
    pxr::ArResolverContext arCtx(ctx);
    pxr::ArResolverContextBinder binder(arCtx);

    const std::string viaResolve = adskResolver->Resolve(inputPath);
    EXPECT_EQ(viaResolve, realPath)
        << "Resolve() should find mappingFile.usda after remap (post-remap TfNormPath)";

    ResolveDetailsInfo details;
    const ArResolvedPath viaDetails = adskResolver->ResolveWithDetails(inputPath, arCtx, details);
    EXPECT_EQ(viaDetails.GetPathString(), realPath);
    EXPECT_TRUE(details.resolvedPathExists);
}

TEST_F(AdskUsdAssetResolverRemapTestSuite, TestRegexRemapPaths)
{
    std::string path = GetDataFolderLocation()
                           .append("AdskAssetResolverRemapTest")
                           .append("wheel_v001.usd")
                           .string();
    std::string realPath = GetDataFolderLocation()
                               .append("AdskAssetResolverRemapTest")
                               .append("wheel_v002.usd")
                               .string();

    std::unique_ptr<ArResolver> subresolver = ArCreateResolver(TfType::Find<Resolver>());

    Resolver* adskResolver = dynamic_cast<Resolver*>(subresolver.get());
    ASSERT_TRUE(adskResolver != nullptr);

    ResolverContext newCtx = ResolverContext();

    // Add a regex remapping
    newCtx.AddRemappingRegex("v\\d\\d\\d", "v002");

    pxr::ArResolverContextBinder binder(newCtx);
    std::string                  resolvedPath = adskResolver->Resolve(path);
    ASSERT_EQ(resolvedPath, realPath);

    // multiple regex remappings
    ASSERT_TRUE(newCtx.AddRemappingRegex("Honda_[A-Za-z0-9]+", "Honda_NSX"));
    pxr::ArResolverContextBinder binder2(newCtx);

    std::string anotherPath = GetDataFolderLocation()
                                  .append("AdskAssetResolverRemapTest")
                                  .append("Honda_Civic_v001.usd")
                                  .string();
    std::string anotherRealPath = GetDataFolderLocation()
                                      .append("AdskAssetResolverRemapTest")
                                      .append("Honda_NSX_v002.usd")
                                      .string();
    resolvedPath = adskResolver->Resolve(anotherPath);
    ASSERT_EQ(resolvedPath, anotherRealPath);

    // Test match full string
    newCtx.ClearRemappingRegex();
    newCtx.AddRemappingRegex("^[A-Za-z0-9_./:-]+$", anotherRealPath);
    pxr::ArResolverContextBinder binder3(newCtx);

    resolvedPath = adskResolver->Resolve(anotherPath);
    ASSERT_EQ(resolvedPath, anotherRealPath);
}

TEST_F(AdskUsdAssetResolverRemapTestSuite, TestRegexRemapAPI)
{
    std::string mappingFilePath = GetDataFolderLocation().append("mappingFile.usda").string();
    TfSetenv("ADSK_AR_MAPPING_FILE", mappingFilePath);

    std::unique_ptr<ArResolver> subresolver = ArCreateResolver(TfType::Find<Resolver>());
    Resolver*                   adskResolver = dynamic_cast<Resolver*>(subresolver.get());
    ASSERT_TRUE(adskResolver != nullptr);

    ContextDataRegistry::ReloadEnvironmentMappings();
    ResolverContext newCtx = ResolverContext();

    // Check if the regex remapping is loaded from the mapping file
    auto remappingPaths = newCtx.GetRemappingRegex();
    ASSERT_TRUE(remappingPaths.Find("\b[a-z]{4}\b") != remappingPaths.end());
    TfUnsetenv("ADSK_AR_MAPPING_FILE");
    // refresh the context
    ContextDataRegistry::ReloadEnvironmentMappings();
    newCtx = ResolverContext();

    // Test adding regex
    ASSERT_TRUE(newCtx.AddRemappingRegex("v\\d\\d\\d", "v002"));
    remappingPaths = newCtx.GetRemappingRegex();
    ASSERT_TRUE(remappingPaths.Find("v\\d\\d\\d") != remappingPaths.end());

    // Try add an invalid regex remapping
    ASSERT_FALSE(newCtx.AddRemappingRegex("", "shouldFail"));
    ASSERT_FALSE(newCtx.AddRemappingRegex("in}valid[regex", "shouldFail"));
    // Test removal of a regex remapping
    ASSERT_TRUE(newCtx.RemoveRemappingRegex("v\\d\\d\\d"));
    // Check if the remapping is removed
    remappingPaths = newCtx.GetRemappingRegex();
    ASSERT_TRUE(remappingPaths.Find("v\\d\\d\\d") == remappingPaths.end());

    // Test clearing regex remappings
    ASSERT_TRUE(newCtx.AddRemappingRegex("Honda_[A-Za-z0-9]+", "Honda_NSX"));
    ASSERT_TRUE(newCtx.ClearRemappingRegex());
    remappingPaths = newCtx.GetRemappingRegex();
    ASSERT_TRUE(remappingPaths.empty());

    ASSERT_TRUE(newCtx.AddRemappingRegex("compat_[0-9]+", "compat"));
    const auto compat = newCtx.GetRemappingRegexs();
    ASSERT_TRUE(compat.Find("compat_[0-9]+") != compat.end());

    pxr::ArResolverContextBinder binder(newCtx);
}
