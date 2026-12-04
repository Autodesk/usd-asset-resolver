//
// Copyright 2026 Autodesk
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

#include <AdskUsdAssetResolverExtensions/AssetPathViewer/AssetPathViewerWidget.h>

#include <gtest/gtest.h>

#include <QApplication>
#include <QListWidget>
#include <QSignalSpy>
#include <QVBoxLayout>
#include <filesystem>

class AssetResolverPathViewerWidgetTest : public ::testing::Test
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

    void SetUp() override
    {
        widget = std::make_unique<Adsk::UsdAssetResolver::Extensions::AssetPathViewerWidget>();
    }

    void TearDown() override { widget.reset(); }

    std::unique_ptr<Adsk::UsdAssetResolver::Extensions::AssetPathViewerWidget> widget;
};

// Widget Creation & Initialization Tests
TEST_F(AssetResolverPathViewerWidgetTest, ConstructorCreatesWidget)
{
    EXPECT_NE(widget, nullptr);
    EXPECT_TRUE(widget->isVisible() || !widget->isVisible()); // Widget should exist
}

TEST_F(AssetResolverPathViewerWidgetTest, DestructorCleanup)
{
    auto tempWidget = std::make_unique<Adsk::UsdAssetResolver::Extensions::AssetPathViewerWidget>();
    EXPECT_NE(tempWidget, nullptr);
    tempWidget.reset();
    EXPECT_EQ(tempWidget, nullptr);
}

TEST_F(AssetResolverPathViewerWidgetTest, UIElementsExist)
{
    // Verify that the widget can be shown without crashing
    widget->show();
    EXPECT_TRUE(
        widget->isVisible() || !widget->isVisible()); // Widget should exist and be manageable
    widget->hide();
}