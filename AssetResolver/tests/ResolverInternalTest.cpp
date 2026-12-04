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
#include "../src/Internal.h" // for ResolverContext private methods

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/getenv.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/setenv.h>

#include <gtest/gtest.h>

#include <filesystem>

extern const char* argv0;

PXR_NAMESPACE_USING_DIRECTIVE

class AdskUsdAssetResolverInternalTokenTestSuite : public ::testing::Test
{
public:
    AdskUsdAssetResolverInternalTokenTestSuite() { }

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

    // small helper to call the internal static method
    Adsk::UsdAssetResolver::TokenValue EnvVarEvaluator
        = [](const std::string& token) -> std::string { return TfGetenv(token); };
    Adsk::UsdAssetResolver::TokenValue CustomEvaluator
        = [](const std::string& token) -> std::string { return "Custom"; };
    std::string ResolveToken(const std::string& phrase)
    {
        static auto tokensRegex = std::regex(Adsk::UsdAssetResolver::TOKENS_REGEX);
        return Adsk::UsdAssetResolver::_ResolveToken(
            phrase, tokensRegex, CustomEvaluator, EnvVarEvaluator);
    }
};

TEST_F(AdskUsdAssetResolverInternalTokenTestSuite, TestLessGreaterDelimiter)
{
    TfSetenv("A", "mapping");

    ASSERT_EQ("<A", ResolveToken("<A"));
    ASSERT_EQ("A>", ResolveToken("A>"));
    ASSERT_EQ("<>A", ResolveToken("<>A"));
    ASSERT_EQ("<>.A", ResolveToken("<>.A"));
    ASSERT_EQ("<>/A", ResolveToken("<>/A"));
    ASSERT_EQ("<>\\A", ResolveToken("<>\\A"));

    ASSERT_EQ("Custom", ResolveToken("<A>"));
    ASSERT_EQ("Custom.", ResolveToken("<A>."));
    ASSERT_EQ("Custom\\", ResolveToken("<A>\\"));
    ASSERT_EQ("Custom/", ResolveToken("<A>/"));
    ASSERT_EQ("Custom ", ResolveToken("<A> "));

    ASSERT_EQ("CustomCustom", ResolveToken("<A><B>"));
    ASSERT_EQ("Custom.Custom", ResolveToken("<A>.<B>"));
    ASSERT_EQ("Custom Custom", ResolveToken("<A> <B>"));
    ASSERT_EQ("Custom/Custom", ResolveToken("<A>/<B>"));
    ASSERT_EQ("Custom\\Custom", ResolveToken("<A>\\<B>"));

    ASSERT_EQ("$Custom", ResolveToken("$<A>"));
    ASSERT_EQ("mappingCustom", ResolveToken("$A<B>"));

    TfUnsetenv("A");
}

TEST_F(AdskUsdAssetResolverInternalTokenTestSuite, TestDollarDelimiter)
{
    TfSetenv("A", "mapping");
    TfSetenv("B", "File");

    ASSERT_EQ("$ A", ResolveToken("$ A"));
    ASSERT_EQ("$.A", ResolveToken("$.A"));
    ASSERT_EQ("$/A", ResolveToken("$/A"));
    ASSERT_EQ("$\\A", ResolveToken("$\\A"));

    ASSERT_EQ("mapping", ResolveToken("$A"));
    ASSERT_EQ("mapping.", ResolveToken("$A."));
    ASSERT_EQ("mapping\\", ResolveToken("$A\\"));
    ASSERT_EQ("mapping/", ResolveToken("$A/"));
    ASSERT_EQ("mapping ", ResolveToken("$A "));

    ASSERT_EQ("mappingFile", ResolveToken("$A$B"));
    ASSERT_EQ("mapping.File", ResolveToken("$A.$B"));
    ASSERT_EQ("mapping File", ResolveToken("$A $B"));
    ASSERT_EQ("mapping/File", ResolveToken("$A/$B"));
    ASSERT_EQ("mapping\\File", ResolveToken("$A\\$B"));

    TfUnsetenv("A");
    TfUnsetenv("B");
}

TEST_F(AdskUsdAssetResolverInternalTokenTestSuite, TestCurlyBraketDelimiter)
{
    TfSetenv("A", "mapping");
    TfSetenv("B", "File");

    ASSERT_EQ("{A", ResolveToken("{A"));
    ASSERT_EQ("A}", ResolveToken("A}"));
    ASSERT_EQ("{}A", ResolveToken("{}A"));
    ASSERT_EQ("{}.A", ResolveToken("{}.A"));
    ASSERT_EQ("{}/A", ResolveToken("{}/A"));
    ASSERT_EQ("{}\\A", ResolveToken("{}\\A"));

    ASSERT_EQ("mapping", ResolveToken("{A}"));
    ASSERT_EQ("mapping.", ResolveToken("{A}."));
    ASSERT_EQ("mapping\\", ResolveToken("{A}\\"));
    ASSERT_EQ("mapping/", ResolveToken("{A}/"));
    ASSERT_EQ("mapping ", ResolveToken("{A} "));

    ASSERT_EQ("mappingFile", ResolveToken("{A}{B}"));
    ASSERT_EQ("mapping.File", ResolveToken("{A}.{B}"));
    ASSERT_EQ("mapping File", ResolveToken("{A} {B}"));
    ASSERT_EQ("mapping/File", ResolveToken("{A}/{B}"));
    ASSERT_EQ("mapping\\File", ResolveToken("{A}\\{B}"));

    ASSERT_EQ("$mapping", ResolveToken("${A}"));
    ASSERT_EQ("mappingFile", ResolveToken("$A{B}"));

    TfUnsetenv("A");
    TfUnsetenv("B");
}

TEST_F(AdskUsdAssetResolverInternalTokenTestSuite, TestPercentDelimiter)
{
    TfSetenv("A", "mapping");
    TfSetenv("B", "File");

    ASSERT_EQ("%A", ResolveToken("%A"));
    ASSERT_EQ("A%", ResolveToken("A%"));
    ASSERT_EQ("%%A", ResolveToken("%%A"));
    ASSERT_EQ("%%.A", ResolveToken("%%.A"));
    ASSERT_EQ("%%/A", ResolveToken("%%/A"));
    ASSERT_EQ("%%\\A", ResolveToken("%%\\A"));

    ASSERT_EQ("mapping", ResolveToken("%A%"));
    ASSERT_EQ("mapping.", ResolveToken("%A%."));
    ASSERT_EQ("mapping\\", ResolveToken("%A%\\"));
    ASSERT_EQ("mapping/", ResolveToken("%A%/"));
    ASSERT_EQ("mapping ", ResolveToken("%A% "));

    ASSERT_EQ("mappingFile", ResolveToken("%A%%B%"));
    ASSERT_EQ("mapping.File", ResolveToken("%A%.%B%"));
    ASSERT_EQ("mapping File", ResolveToken("%A% %B%"));
    ASSERT_EQ("mapping/File", ResolveToken("%A%/%B%"));
    ASSERT_EQ("mapping\\File", ResolveToken("%A%\\%B%"));

    ASSERT_EQ("$mapping", ResolveToken("$%A%"));
    ASSERT_EQ("mappingFile", ResolveToken("$A{B}"));

    TfUnsetenv("A");
    TfUnsetenv("B");
}