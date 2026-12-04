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

#include "SandboxApps.h"

#include <AdskUsdAssetResolver/ContextDataRegistry.h>
#include <AdskUsdAssetResolver/ResolverContext.h>
#include <AdskUsdAssetResolverExtensions/AssetPathDialog/AssetPathDialog.h>
#include <AdskUsdAssetResolverExtensions/AssetPathViewer/AssetPathViewerWidget.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsWidget.h>

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/usd/usd/stage.h>

#include <QApplication>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>
#include <iostream>

using namespace Adsk::UsdAssetResolver::Extensions;

int main(int argc, char* argv[])
{
#ifdef SANDBOX_QT_PLUGIN_PATH
    QCoreApplication::addLibraryPath(SANDBOX_QT_PLUGIN_PATH);
#endif
    QApplication app(argc, argv);
    app.setOrganizationName("Autodesk");
    app.setApplicationName("AssetResolverExtensions Sandbox Launcher");

    auto* window = new QMainWindow();
    window->setWindowTitle("Asset Resolver - Sandbox");
    window->resize(300, 200);

    auto* layout = new QVBoxLayout();

    auto* openPathDialogContainer = new QWidget();
    auto* buttonsLayout = new QHBoxLayout(openPathDialogContainer);
    buttonsLayout->setContentsMargins(0, 0, 0, 0);

    auto* radioButtonsContainer = new QWidget(openPathDialogContainer);
    auto* radioButtonsLayout = new QVBoxLayout(radioButtonsContainer);
    radioButtonsLayout->setContentsMargins(0, 0, 0, 0);

    auto* settingsRadioButton = new QRadioButton("Settings", radioButtonsContainer);
    settingsRadioButton->setChecked(true);
    radioButtonsLayout->addWidget(settingsRadioButton);

    auto* pathsRadioButton = new QRadioButton("Path Viewer", radioButtonsContainer);
    radioButtonsLayout->addWidget(pathsRadioButton);

    auto* openDialogBtn = new QPushButton("Open Path Dialog", openPathDialogContainer);

    buttonsLayout->addWidget(radioButtonsContainer);
    buttonsLayout->addWidget(openDialogBtn);
    buttonsLayout->addStretch();

    layout->addWidget(openPathDialogContainer);

    auto saveGeom = [=](const QRect& geom) {
        std::cout << "saving geometry: " << geom.x() << ", " << geom.y() << ", " << geom.width()
                  << ", " << geom.height() << std::endl;
    };
    auto restoreGeom = [=]() -> QRect {
        std::cout << "restoring geometry" << std::endl;
        return QRect(100, 100, 800, 600);
    };
    QObject::connect(
        openDialogBtn,
        &QPushButton::clicked,
        window,
        [window, settingsRadioButton, pathsRadioButton, saveGeom, restoreGeom]() {
            auto* pathDialog = new AssetPathDialog(window);
            // pathDialog->setSaveRestoreStateFunctors(saveGeom, restoreGeom);
            if (pathsRadioButton->isChecked()) {
                pathDialog->setCurrentTab(AssetPathDialog::Tab::Paths);
            } else {
                pathDialog->setCurrentTab(AssetPathDialog::Tab::GlobalSettings);
            }

            pathDialog->setSettingsAppliedFunctor([](const Settings& settings) {
                std::cout << "Settings applied: " << std::endl;
                std::cout << "  useProjectTokens: " << settings.IsUsingProjectTokens() << std::endl;
                std::cout << "  mappingFile: " << settings.GetMappingFile() << std::endl;
                std::cout << "  userSearchPaths: " << std::endl;
                for (const auto& path : settings.GetUserSearchPaths()) {
                    std::cout << "    " << path << std::endl;
                }
                std::cout << "  userSearchPathsFirst: " << settings.IsUsingUserSearchPathsFirst()
                          << std::endl;
                std::cout << "  userSearchPathsOnly: " << settings.IsUsingUserSearchPathsOnly()
                          << std::endl;
            });

            pathDialog->show();
        });

    auto* openSettingsBtn = new QPushButton("Open Settings Sandbox");
    layout->addWidget(openSettingsBtn);
    QObject::connect(openSettingsBtn, &QPushButton::clicked, window, [window]() {
        auto* settingsWindow = CreateSettingsSandboxWindow();
        settingsWindow->show();
    });

    auto* openViewerBtn = new QPushButton("Open Path Viewer Sandbox");
    layout->addWidget(openViewerBtn);
    QObject::connect(openViewerBtn, &QPushButton::clicked, window, [window]() {
        auto* pathViewerWindow = CreatePathViewerSandboxWindow();
        pathViewerWindow->show();
    });

    QWidget* centralWidget = new QWidget();
    centralWidget->setLayout(layout);
    window->setCentralWidget(centralWidget);

    window->show();

    return app.exec();
}
