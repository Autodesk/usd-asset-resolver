//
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

#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>

#include <gtest/gtest.h>

#include <filesystem>

TEST(AssetResolverSettingsTest, AssignmentCopiesCoreOptionsAndIgnoresExtensions)
{
    Adsk::UsdAssetResolver::Extensions::Settings source;
    source.SetUsingProjectTokens(false);
    source.SetMappingFile(std::filesystem::path("C:/tmp/test_mapping.json"));
    source.SetUserSearchPaths({ "C:/tmp/path_a", "C:/tmp/path_b" });
    source.SetUsingUserSearchPathsFirst(false);
    source.SetUsingUserSearchPathsOnly(true);
    source.SetDataSets({ "DataSetA", "DataSetB" });

    Adsk::UsdAssetResolver::Extensions::Settings copy;
    copy = source;

    EXPECT_TRUE(copy == source);
    EXPECT_FALSE(copy.IsUsingProjectTokens());
    EXPECT_EQ(copy.GetMappingFile(), std::filesystem::path("C:/tmp/test_mapping.json"));
    EXPECT_EQ(
        copy.GetUserSearchPaths(), std::vector<std::string>({ "C:/tmp/path_a", "C:/tmp/path_b" }));
    EXPECT_FALSE(copy.IsUsingUserSearchPathsFirst());
    EXPECT_TRUE(copy.IsUsingUserSearchPathsOnly());

    // Data sets are intentionally excluded from assignment/equality checks.
    copy.SetDataSets({ "DifferentDataSet" });
    EXPECT_TRUE(copy == source);
}
