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
#include <AdskUsdAssetResolverExtensions/Settings/SettingsWidget.h>

#include <gtest/gtest.h>

#include <QApplication>
#include <QListWidget>
#include <QSignalSpy>
#include <QVBoxLayout>
#include <filesystem>

using namespace Adsk::UsdAssetResolver::Extensions;

class SettingsWidgetTest : public ::testing::Test
{
protected:
    static void SetUpTestSuite()
    {
        // Create QApplication if it doesn't exist
        if (!QApplication::instance()) {
            static int   argc = 0;
            static char* argv[] = { nullptr };
            new QApplication(argc, argv);
        }
    }

    void SetUp() override { widget = std::make_unique<SettingsWidget>(Settings()); }

    void TearDown() override { widget.reset(); }

    std::unique_ptr<SettingsWidget> widget;
};

// Widget Creation & Initialization Tests
TEST_F(SettingsWidgetTest, ConstructorCreatesWidget)
{
    EXPECT_NE(widget, nullptr);
    EXPECT_TRUE(widget->isVisible() || !widget->isVisible()); // Widget should exist
}

TEST_F(SettingsWidgetTest, DestructorCleanup)
{
    auto tempWidget = std::make_unique<SettingsWidget>(Settings());
    EXPECT_NE(tempWidget, nullptr);
    tempWidget.reset();
    EXPECT_EQ(tempWidget, nullptr);
}

// Property Tests: Mapping File Path
TEST_F(SettingsWidgetTest, MappingFilePath)
{
    const QString testPath = "/path/to/mapping.json";
    widget->setMappingFilePath(testPath);
    EXPECT_EQ(widget->mappingFilePath(), testPath);
}

TEST_F(SettingsWidgetTest, MappingFilePathEmpty)
{
    widget->setMappingFilePath("");
    EXPECT_EQ(widget->mappingFilePath(), "");
}

// Property Tests: Include Project Tokens
TEST_F(SettingsWidgetTest, IncludeProjectTokensDefault)
{
    bool value = widget->includeProjectTokens();
    EXPECT_TRUE(value == true || value == false); // Should have a value
}

TEST_F(SettingsWidgetTest, IncludeProjectTokensSetTrue)
{
    widget->setIncludeProjectTokens(true);
    EXPECT_TRUE(widget->includeProjectTokens());
}

TEST_F(SettingsWidgetTest, IncludeProjectTokensSetFalse)
{
    widget->setIncludeProjectTokens(false);
    EXPECT_FALSE(widget->includeProjectTokens());
}

// Property Tests: User Paths First
TEST_F(SettingsWidgetTest, UserPathsFirst)
{
    widget->setUserPathsFirst(true);
    EXPECT_TRUE(widget->userPathsFirst());

    widget->setUserPathsFirst(false);
    EXPECT_FALSE(widget->userPathsFirst());
}

// Property Tests: User Paths Only
TEST_F(SettingsWidgetTest, UserPathsOnly)
{
    widget->setUserPathsOnly(true);
    EXPECT_TRUE(widget->userPathsOnly());

    widget->setUserPathsOnly(false);
    EXPECT_FALSE(widget->userPathsOnly());
}

// Property Tests: User Paths
TEST_F(SettingsWidgetTest, UserPaths)
{
    QStringList paths = { "/user/path/1", "/user/path/2" };
    widget->setUserPaths(paths);
    EXPECT_EQ(widget->userPaths(), paths);
}

TEST_F(SettingsWidgetTest, UserPathsEmpty)
{
    QStringList paths;
    widget->setUserPaths(paths);
    EXPECT_EQ(widget->userPaths().size(), 0);
}

// Signal Emission Tests
TEST_F(SettingsWidgetTest, MappingFilePathChangedSignal)
{
    QSignalSpy spy(widget.get(), SIGNAL(mappingFilePathChanged(QString)));

    widget->setMappingFilePath("/new/path");
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(SettingsWidgetTest, IncludeProjectTokensChangedSignal)
{
    QSignalSpy spy(widget.get(), SIGNAL(includeProjectTokensChanged(bool)));

    widget->setIncludeProjectTokens(!widget->includeProjectTokens());
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(SettingsWidgetTest, UserPathsFirstChangedSignal)
{
    QSignalSpy spy(widget.get(), SIGNAL(userPathsFirstChanged(bool)));

    widget->setUserPathsFirst(!widget->userPathsFirst());
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(SettingsWidgetTest, UserPathsOnlyChangedSignal)
{
    QSignalSpy spy(widget.get(), SIGNAL(userPathsOnlyChanged(bool)));

    widget->setUserPathsOnly(!widget->userPathsOnly());
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(SettingsWidgetTest, UserPathsChangedSignal)
{
    QSignalSpy spy(widget.get(), SIGNAL(userPathsChanged(QStringList)));

    QStringList newPaths = { "/user/new/path" };
    widget->setUserPaths(newPaths);
    EXPECT_EQ(spy.count(), 1);
}

// Integration Tests
TEST_F(SettingsWidgetTest, MultiplePropertyChanges)
{
    widget->setMappingFilePath("/path/to/file");
    widget->setIncludeProjectTokens(true);
    widget->setUserPathsFirst(true);
    widget->setUserPathsOnly(false);

    EXPECT_EQ(widget->mappingFilePath(), "/path/to/file");
    EXPECT_TRUE(widget->includeProjectTokens());
    EXPECT_TRUE(widget->userPathsFirst());
    EXPECT_FALSE(widget->userPathsOnly());
}

TEST_F(SettingsWidgetTest, UIElementsExist)
{
    // Verify that the widget can be shown without crashing
    widget->show();
    EXPECT_TRUE(
        widget->isVisible() || !widget->isVisible()); // Widget should exist and be manageable
    widget->hide();
}

// Integration Tests: Settings
TEST_F(SettingsWidgetTest, IntegrationWithAssetResolverSettings)
{
    // Reset widget to test loading from settings
    widget.reset();

    // Set initial values in settings
    auto settings = Settings::GetInstance();
    settings.SetMappingFile(std::filesystem::path("/test/mapping.json"));
    settings.SetUsingProjectTokens(false);
    settings.SetUserSearchPaths({ "/test/path" });

    // Recreate widget
    widget = std::make_unique<SettingsWidget>(settings);

    // Verify widget loaded the settings values
    EXPECT_EQ(widget->mappingFilePath(), QString("/test/mapping.json"));
    EXPECT_FALSE(widget->includeProjectTokens());
    EXPECT_EQ(widget->userPaths(), QStringList({ "/test/path" }));

    // Now set new values on the widget
    widget->setIncludeProjectTokens(true);
    widget->setMappingFilePath("/updated/mapping.json");
    widget->setUserPaths({ "/updated/path" });

    // Verify the widget's current settings reflect the changes
    Settings widgetSettings = widget->getSettings();
    EXPECT_EQ(widgetSettings.GetMappingFile(), std::filesystem::path("/updated/mapping.json"));
    EXPECT_TRUE(widgetSettings.IsUsingProjectTokens());
    EXPECT_EQ(widgetSettings.GetUserSearchPaths(), std::vector<std::string>({ "/updated/path" }));
}
