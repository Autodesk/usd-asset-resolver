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
#include <AdskUsdAssetResolver/ContextData.h>

#include <pxr/base/tf/pathUtils.h>

#include <gtest/gtest.h>

#include <filesystem>

extern const char* argv0;

PXR_NAMESPACE_USING_DIRECTIVE
using namespace Adsk::UsdAssetResolver;

class AdskUsdAssetResolverContextDataTestSuite : public ::testing::Test
{
public:
    std::filesystem::path GetCurrentExecutablePath() const
    {
        auto path = std::filesystem::path(argv0).parent_path();
        if (!path.has_root_path()) {
            path = std::filesystem::current_path() / path;
        }
        return std::filesystem::path(TfAbsPath(path.string()));
    }

    std::filesystem::path GetDataFolderLocation() const
    {
        return GetCurrentExecutablePath().parent_path() / "data";
    }
};

// --- GetContextDataFromFile ---

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetContextDataFromFile_LoadsValidMappingFile)
{
    const auto path = GetDataFolderLocation().append("mappingFile.usda").string();
    const auto data = GetContextDataFromFile(path);
    ASSERT_TRUE(data.has_value());

    const auto& searchPaths = static_cast<const std::vector<std::string>&>(data->searchPaths);
    ASSERT_EQ(searchPaths.size(), 2u);
    EXPECT_EQ(searchPaths[0], "/volume/film/scene/v1");
    EXPECT_EQ(searchPaths[1], "/volume/film/scene/v2");

    EXPECT_EQ(data->tokenPairs.size(), 1u);
    EXPECT_EQ(data->remappingPaths.size(), 1u);
    EXPECT_EQ(data->remappingRegex.size(), 1u);
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetContextDataFromFile_EmptyPathReturnsNullopt)
{
    EXPECT_FALSE(GetContextDataFromFile("").has_value());
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetContextDataFromFile_NonUsdExtensionReturnsNullopt)
{
    EXPECT_FALSE(GetContextDataFromFile("mapping.json").has_value());
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetContextDataFromFile_MissingFileReturnsNullopt)
{
    const auto path = GetDataFolderLocation().append("does_not_exist.usda").string();
    EXPECT_FALSE(GetContextDataFromFile(path).has_value());
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetContextDataFromFile_OddTokenPairCountReturnsNullopt)
{
    const auto path
        = GetDataFolderLocation().append("mappingFile_invalid_tokens.usda").string();
    EXPECT_FALSE(GetContextDataFromFile(path).has_value());
}

// --- GetPairsAsString ---

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetPairsAsString_ReturnsTokenRegexAndRemappingPairs)
{
    const auto path = GetDataFolderLocation().append("mappingFile.usda").string();
    const auto data = GetContextDataFromFile(path);
    ASSERT_TRUE(data.has_value());

    const auto tokens = data->GetPairsAsString(ContextDataType::TOKEN);
    ASSERT_EQ(tokens.size(), 1u);
    EXPECT_EQ(tokens[0], std::make_pair(std::string("version"), std::string("v002")));

    const auto remapping = data->GetPairsAsString(ContextDataType::REMAPPING);
    ASSERT_EQ(remapping.size(), 1u);
    EXPECT_EQ(remapping[0].first, TfNormPath("assetA/assetA.usd"));
    EXPECT_EQ(remapping[0].second, TfNormPath("assetA/assetA_v002.usd"));

    const auto regex = data->GetPairsAsString(ContextDataType::REGEX);
    ASSERT_EQ(regex.size(), 1u);
    EXPECT_EQ(regex[0].first, "\b[a-z]{4}\b");
    EXPECT_EQ(regex[0].second, TfNormPath("path"));
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetPairsAsString_DynamicEvaluatorReturnsPlaceholder)
{
    ContextData data;
    ASSERT_TRUE(data.tokenPairs.AddMappingPair("dyn", DYNAMIC_TOKEN_VALUE([]() {
        return "live";
    })));

    const auto pairs = data.GetPairsAsString(ContextDataType::TOKEN);
    ASSERT_EQ(pairs.size(), 1u);
    EXPECT_EQ(pairs[0].first, "dyn");
    EXPECT_EQ(pairs[0].second, "</dynamic>");
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetPairsAsString_UnsupportedSearchPathReturnsEmpty)
{
    ContextData data;
    EXPECT_TRUE(data.GetPairsAsString(ContextDataType::SEARCHPATH).empty());
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, GetPairsAsString_UnsupportedAllReturnsEmpty)
{
    ContextData data;
    EXPECT_TRUE(data.GetPairsAsString(ContextDataType::ALL).empty());
}

// --- PathArray ---

TEST_F(AdskUsdAssetResolverContextDataTestSuite, PathArray_AddPath_Deduplicates)
{
    PathArray paths;
    EXPECT_TRUE(paths.AddPath("/first/path"));
    EXPECT_FALSE(paths.AddPath("/first/path"));
    const auto& asVector = static_cast<const std::vector<std::string>&>(paths);
    ASSERT_EQ(asVector.size(), 1u);
    EXPECT_EQ(asVector[0], "/first/path");
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, PathArray_AddPath_NormalizesBackslashes)
{
    PathArray paths;
    EXPECT_TRUE(paths.AddPath(R"(C:\scene\assets)"));
    const auto& asVector = static_cast<const std::vector<std::string>&>(paths);
    ASSERT_EQ(asVector.size(), 1u);
    EXPECT_EQ(asVector[0], "C:/scene/assets");
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, PathArray_RemovePath)
{
    PathArray paths;
    paths.AddPath("/keep");
    paths.AddPath("/remove");
    EXPECT_TRUE(paths.RemovePath("/remove"));
    EXPECT_FALSE(paths.RemovePath("/missing"));
    const auto& asVector = static_cast<const std::vector<std::string>&>(paths);
    ASSERT_EQ(asVector.size(), 1u);
    EXPECT_EQ(asVector[0], "/keep");
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, PathArray_AssignCopiesPaths)
{
    PathArray source;
    source.AddPath("/a");
    source.AddPath("/b");

    PathArray copy;
    copy = source;
    const auto& asVector = static_cast<const std::vector<std::string>&>(copy);
    ASSERT_EQ(asVector.size(), 2u);
    EXPECT_EQ(asVector[0], "/a");
    EXPECT_EQ(asVector[1], "/b");
}

// --- MappingPairs ---

TEST_F(AdskUsdAssetResolverContextDataTestSuite, TokenMappingPairs_AddUpdateRemove)
{
    TokenMappingPairs pairs;
    EXPECT_TRUE(pairs.AddMappingPair("key", "value1"));
    EXPECT_TRUE(pairs.AddMappingPair("key", "value2"));
    EXPECT_EQ(pairs.Find("key")->second->operator()(), "value2");
    EXPECT_FALSE(pairs.AddMappingPair("key", "value3", /*update=*/false));
    EXPECT_TRUE(pairs.RemoveMappingByKey("key"));
    EXPECT_TRUE(pairs.empty());
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, PathMappingPairs_NormalizesPathsOnAdd)
{
    PathMappingPairs pairs;
    EXPECT_TRUE(pairs.AddMappingPair("assetA/assetA.usd", "assetA/assetA_v002.usd"));
    const auto it = pairs.Find(TfNormPath("assetA/assetA.usd"));
    ASSERT_NE(it, pairs.end());
    EXPECT_EQ(it->second->operator()(), TfNormPath("assetA/assetA_v002.usd"));
}

TEST_F(AdskUsdAssetResolverContextDataTestSuite, RegexMappingPairs_RejectsInvalidRegex)
{
    RegexMappingPairs pairs;
    EXPECT_FALSE(pairs.AddMappingPair("[", "replacement/path"));
}

// --- AssetResolverContextData ---

TEST_F(AdskUsdAssetResolverContextDataTestSuite, AssetResolverContextData_AssignCopiesGetPairsAsString)
{
    const auto path = GetDataFolderLocation().append("mappingFile.usda").string();
    const auto loaded = GetContextDataFromFile(path);
    ASSERT_TRUE(loaded.has_value());

    ContextData copy;
    copy = loaded.value();

    EXPECT_EQ(
        copy.GetPairsAsString(ContextDataType::TOKEN),
        loaded->GetPairsAsString(ContextDataType::TOKEN));
    EXPECT_EQ(
        copy.GetPairsAsString(ContextDataType::REMAPPING),
        loaded->GetPairsAsString(ContextDataType::REMAPPING));
    EXPECT_EQ(
        copy.GetPairsAsString(ContextDataType::REGEX),
        loaded->GetPairsAsString(ContextDataType::REGEX));
}
