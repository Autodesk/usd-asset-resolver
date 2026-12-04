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
#include <AdskUsdAssetResolver/ContextDataBuilder.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/iterator.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/usd/ar/defaultResolver.h>
#include <pxr/usd/sdf/layer.h>

#include <gtest/gtest.h>

#include <filesystem>

extern const char* argv0;

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;

class AdskUsdAssetResolverContextDataRegistryTestSuite : public ::testing::Test
{
public:
    AdskUsdAssetResolverContextDataRegistryTestSuite() { }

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

// Asset Resolver Context Data Manager can load
TEST_F(AdskUsdAssetResolverContextDataRegistryTestSuite, TestContextDataRegistryLoadAndReload)
{
    // the approach to register the plugin path
    // is not the best for a unit test since it impact all
    // tests in the same process.

    ASSERT_TRUE(ContextDataRegistry::GetAvailableContextData().size() == 2);

    // commenting out the plugin registration for the build pipeline
    // this test is useful for manual testing

    //     pxr::PlugRegistry::GetInstance().RegisterPlugins(
    //         GetDataFolderLocation().append("ExtendTestPlugin").string());
    //     ContextDataRegistry::GetInstance().LoadDataSets();
    //     auto dataSets = ContextDataRegistry::GetAvailableContextData();
    //     ASSERT_TRUE(dataSets.size() == 3);
    //     ASSERT_TRUE(dataSets[0].first == "DataSet");
    //     auto activeDataSets = ContextDataRegistry::GetAvailableContextData();
    //     ASSERT_TRUE(activeDataSets.size() == 3);
    //
    //     pxr::PlugRegistry::GetInstance().RegisterPlugins(
    //         GetDataFolderLocation().append("ExtendTestPlugin1").string());
    //     LoadDataSets();
    //     dataSets = ContextDataRegistry::GetAvailableContextData();
    //     ASSERT_TRUE(dataSets.size() == 4);
    //     ASSERT_TRUE(dataSets[0].first == "TestDataSet1");
    //     ASSERT_TRUE(dataSets[1].first == "TestDataSet");
    //     activeDataSets = ContextDataRegistry::GetAvailableContextData();
    //     ASSERT_TRUE(activeDataSets.size() == 4);
    //
    //     pxr::PlugRegistry::GetInstance().RegisterPlugins(
    //         GetDataFolderLocation().append("ExtendTestPlugin2").string());
    //     LoadDataSets();
    //     dataSets = ContextDataRegistry::GetAvailableContextData();
    //     ASSERT_TRUE(dataSets.size() == 5);
    //     ASSERT_TRUE(dataSets[0].first == "TestDataSet2");
    //     ASSERT_TRUE(dataSets[1].first == "TestDataSet1");
    //     ASSERT_TRUE(dataSets[2].first == "TestDataSet");
    //     activeDataSets = ContextDataRegistry::GetAvailableContextData();
    //     ASSERT_TRUE(activeDataSets.size() == 5);
}

TEST_F(AdskUsdAssetResolverContextDataRegistryTestSuite, TestContextDataRegistryActivationAndOrdering)
{
    // the approach to register the plugin path
    // is not the best for a unit test since it impact all
    // tests in the same process.
    auto dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 2);
    auto activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 2);

    ContextDataRegistry::RegisterContextData("DataSet1");
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 3);
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 3);
    ContextDataRegistry::RegisterContextData("DataSet2");
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 4);
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 4);
    ContextDataRegistry::RegisterContextData("DataSet3");
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 5);
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 5);
    ASSERT_TRUE(dataSets[0].first == "DataSet3");
    ASSERT_TRUE(dataSets[1].first == "DataSet2");
    ASSERT_TRUE(dataSets[2].first == "DataSet1");
    ASSERT_TRUE(dataSets[3].first == ContextDataRegistry::GetApiMappingContextDataName());
    ASSERT_TRUE(dataSets[4].first == ContextDataRegistry::GetEnvironmentMappingContextDataName());

    ContextDataRegistry::SetActiveContextDataSets({ "DataSet1", "DataSet2" });
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 2);
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 5);
    ASSERT_TRUE(dataSets[0].first == "DataSet1");
    ASSERT_TRUE(dataSets[1].first == "DataSet2");
    ASSERT_TRUE(dataSets[2].first == "DataSet3");
    ASSERT_FALSE(dataSets[2].second);
    ASSERT_TRUE(dataSets[3].first == ContextDataRegistry::GetApiMappingContextDataName());
    ASSERT_FALSE(dataSets[3].second);
    ASSERT_TRUE(dataSets[4].first == ContextDataRegistry::GetEnvironmentMappingContextDataName());
    ASSERT_FALSE(dataSets[4].second);
    ContextDataRegistry::SetActiveContextDataSets({ "DataSet2" });
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 1);
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 5);
    ASSERT_TRUE(dataSets[0].first == "DataSet2");
    ASSERT_FALSE(dataSets[1].second);
    ASSERT_FALSE(dataSets[2].second);
    ASSERT_FALSE(dataSets[3].second);
    ASSERT_FALSE(dataSets[4].second);

    ContextDataRegistry::SetActiveContextDataSets({});
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.empty());
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 5);
    ASSERT_FALSE(dataSets[0].second);
    ASSERT_FALSE(dataSets[1].second);
    ASSERT_FALSE(dataSets[2].second);
    ASSERT_FALSE(dataSets[3].second);
    ASSERT_FALSE(dataSets[4].second);

    ContextDataRegistry::SetActiveContextDataSets(
        { "DataSet3",
          ContextDataRegistry::GetApiMappingContextDataName(),
          ContextDataRegistry::GetEnvironmentMappingContextDataName() });
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 3);
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 5);
    ASSERT_TRUE(dataSets[0].first == "DataSet3");
    ASSERT_TRUE(dataSets[1].first == ContextDataRegistry::GetApiMappingContextDataName());
    ASSERT_TRUE(dataSets[2].first == ContextDataRegistry::GetEnvironmentMappingContextDataName());

    ContextDataRegistry::SetActiveContextDataSets({ "DataSet1", "Banana", "DataSet2", "DataSet3" });
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 3);
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 5);
    ASSERT_TRUE(dataSets[0].first == "DataSet1");
    ASSERT_TRUE(dataSets[1].first == "DataSet2");
    ASSERT_TRUE(dataSets[2].first == "DataSet3");
    ASSERT_TRUE(dataSets[2].second);

    ContextDataRegistry::SetActiveContextDataSets({ "DataSet1", "Banana", "DataSet2", "DataSet2" });
    activeDataSets = ContextDataRegistry::GetActiveContextDataSetNames();
    ASSERT_TRUE(activeDataSets.size() == 2);
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 5);
    ASSERT_TRUE(dataSets[0].first == "DataSet1");
    ASSERT_TRUE(dataSets[1].first == "DataSet2");
    ASSERT_FALSE(dataSets[2].second);

    // put everything back as it was
    ContextDataRegistry::RemoveContextData("DataSet1");
    ContextDataRegistry::RemoveContextData("DataSet2");
    ContextDataRegistry::RemoveContextData("DataSet3");
    ContextDataRegistry::SetActiveContextDataSets(
        { ContextDataRegistry::GetApiMappingContextDataName(),
          ContextDataRegistry::GetEnvironmentMappingContextDataName() });
    dataSets = ContextDataRegistry::GetAvailableContextData();
    ASSERT_TRUE(dataSets.size() == 2);
}
