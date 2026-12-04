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

#include <AdskUsdAssetResolver/ResolverContext.h>
#include <AdskUsdAssetResolverExtensions/AssetPathViewer/AssetPathViewerWidget.h>
#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsManagement.h>

#include <pxr/base/plug/plugin.h>
#include <pxr/base/plug/registry.h>
#include <pxr/usd/usd/stage.h>

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QToolBar>
#include <QVBoxLayout>
#include <algorithm>
#include <filesystem>

static void registerPlugins()
{
    auto exePath = std::filesystem::path(QCoreApplication::applicationFilePath().toStdString())
                       .parent_path();
    pxr::PlugRegistry::GetInstance().RegisterPlugins(exePath.string());

    for (auto& plug : pxr::PlugRegistry::GetInstance().GetAllPlugins()) {
        if (!plug->IsLoaded()) {
            plug->Load();
        }
    }
}

static std::filesystem::path getDataFolderLocation()
{
#ifdef SANDBOX_DATA_DIR
    return std::filesystem::path(SANDBOX_DATA_DIR);
#else
    return std::filesystem::path(QCoreApplication::applicationFilePath().toStdString())
               .parent_path()
               .parent_path()
        / "data";
#endif
}

class OpenStageDialog : public QDialog
{
public:
    explicit OpenStageDialog(QWidget* parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle("Open USD Stage");
        setMinimumWidth(550);

        auto* layout = new QVBoxLayout(this);

        auto* formLayout = new QFormLayout();

        auto* fileRow = new QHBoxLayout();
        _fileEdit = new QLineEdit();
        _fileEdit->setPlaceholderText("Path to .usd / .usda / .usdc file");
        auto* browseBtn = new QPushButton("Browse...");
        fileRow->addWidget(_fileEdit);
        fileRow->addWidget(browseBtn);
        formLayout->addRow("USD File:", fileRow);

        _searchPathsEdit = new QPlainTextEdit();
        _searchPathsEdit->setPlaceholderText("One search path per line");
        _searchPathsEdit->setMaximumHeight(120);
        formLayout->addRow("Search Paths:", _searchPathsEdit);

        layout->addLayout(formLayout);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);

        connect(browseBtn, &QPushButton::clicked, this, [this]() {
            QString path = QFileDialog::getOpenFileName(
                this,
                "Select USD File",
                _fileEdit->text(),
                "USD Files (*.usd *.usda *.usdc);;All Files (*)");
            if (!path.isEmpty()) {
                _fileEdit->setText(path);
            }
        });
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }

    QString filePath() const { return _fileEdit->text().trimmed(); }

    std::vector<std::string> searchPaths() const
    {
        std::vector<std::string> paths;
        const QStringList lines = _searchPathsEdit->toPlainText().split('\n', Qt::SkipEmptyParts);
        for (const auto& line : lines) {
            QString trimmed = line.trimmed();
            if (!trimmed.isEmpty()) {
                paths.push_back(trimmed.toStdString());
            }
        }
        return paths;
    }

private:
    QLineEdit*      _fileEdit = nullptr;
    QPlainTextEdit* _searchPathsEdit = nullptr;
};

// Newly opened stages append their paths (deduplicated) so multiple stages can coexist;
// resetSandboxUserSearchPaths() wipes them when the user clicks Clear.
static void appendSandboxUserSearchPaths(const std::vector<std::string>& newPaths)
{
    if (newPaths.empty()) {
        return;
    }
    auto& settings = Adsk::UsdAssetResolver::Extensions::Settings::GetInstance();
    auto  current = settings.GetUserSearchPaths();
    for (const auto& sp : newPaths) {
        if (std::find(current.begin(), current.end(), sp) == current.end()) {
            current.push_back(sp);
        }
    }

    Adsk::UsdAssetResolver::Extensions::Settings updated = settings;
    updated.SetUserSearchPaths(current);
    Adsk::UsdAssetResolver::Extensions::SettingsManagement::ApplySettings(settings, updated);
    // ApplySettings only writes into the registry's Session User Paths; it does not
    // sync the Settings singleton.
    settings.SetUserSearchPaths(current);
}

static void resetSandboxUserSearchPaths()
{
    auto& settings = Adsk::UsdAssetResolver::Extensions::Settings::GetInstance();
    if (settings.GetUserSearchPaths().empty()) {
        return;
    }
    Adsk::UsdAssetResolver::Extensions::Settings cleared = settings;
    cleared.SetUserSearchPaths({});
    Adsk::UsdAssetResolver::Extensions::SettingsManagement::ApplySettings(settings, cleared);
    // Mirror the registry write back into the singleton; see appendSandboxUserSearchPaths.
    settings.SetUserSearchPaths({});
}

static pxr::UsdStageRefPtr openCustomStage(QWidget* parent)
{
    OpenStageDialog dlg(parent);
    if (dlg.exec() != QDialog::Accepted) {
        return {};
    }

    QString filePath = dlg.filePath();
    if (filePath.isEmpty()) {
        return {};
    }

    appendSandboxUserSearchPaths(dlg.searchPaths());

    pxr::UsdStageRefPtr stage
        = pxr::UsdStage::Open(filePath.toStdString(), Adsk::UsdAssetResolver::ResolverContext());

    if (!stage) {
        QMessageBox::warning(parent, "Open Failed", "Could not open stage:\n" + filePath);
    }

    return stage;
}

// On open, the text box is pre-filled from the currently-applied user search paths so
// the user can tweak them rather than starting from a blank slate.
class PreviewSettingsDialog : public QDialog
{
public:
    PreviewSettingsDialog(
        Adsk::UsdAssetResolver::Extensions::AssetPathViewerWidget* viewerWidget,
        QWidget*                                                   parent = nullptr)
        : QDialog(parent)
        , _viewerWidget(viewerWidget)
    {
        setWindowTitle("Preview Search Paths (sandbox)");
        setMinimumWidth(550);
        // Modeless so the user can flip between editing and looking at the table.
        setModal(false);

        auto* layout = new QVBoxLayout(this);

        auto* description = new QLabel(
            "Edit the user search paths and click Preview to overlay the result on each\n"
            "stage's resolver context. Changes are NOT written to the global asset\n"
            "resolver settings and are dropped when this dialog is closed.",
            this);
        description->setWordWrap(true);
        layout->addWidget(description);

        auto* form = new QFormLayout();
        _userSearchPathsEdit = new QPlainTextEdit(this);
        _userSearchPathsEdit->setPlaceholderText("One user search path per line");
        _userSearchPathsEdit->setMaximumHeight(160);
        form->addRow("User Search Paths:", _userSearchPathsEdit);
        layout->addLayout(form);

        auto* buttonRow = new QHBoxLayout();
        auto* previewBtn = new QPushButton("Preview", this);
        previewBtn->setDefault(true);
        auto* clearBtn = new QPushButton("Clear Preview", this);
        auto* closeBtn = new QPushButton("Close", this);
        buttonRow->addWidget(previewBtn);
        buttonRow->addWidget(clearBtn);
        buttonRow->addStretch();
        buttonRow->addWidget(closeBtn);
        layout->addLayout(buttonRow);

        // Seed the editor with the currently-applied user search paths so the user is
        // editing the live state instead of an empty box.
        const auto currentPaths
            = Adsk::UsdAssetResolver::Extensions::Settings::GetInstance().GetUserSearchPaths();
        QStringList lines;
        lines.reserve(static_cast<int>(currentPaths.size()));
        for (const auto& p : currentPaths) {
            lines << QString::fromStdString(p);
        }
        _userSearchPathsEdit->setPlainText(lines.join('\n'));

        connect(previewBtn, &QPushButton::clicked, this, &PreviewSettingsDialog::applyPreview);
        connect(clearBtn, &QPushButton::clicked, this, &PreviewSettingsDialog::clearPreview);
        connect(closeBtn, &QPushButton::clicked, this, &QDialog::close);
    }

protected:
    void closeEvent(QCloseEvent* event) override
    {
        // Don't leave a stale preview overlay behind when the dialog goes away.
        clearPreview();
        QDialog::closeEvent(event);
    }

private:
    void refreshViewer()
    {
        if (!_viewerWidget) {
            return;
        }
        // setPreviewSettings()/clearPreviewSettings() only invalidate the cache; we have to
        // re-populate the row list and combo icons ourselves for the change to be visible.
        if (auto stage = _viewerWidget->getSelectedStage()) {
            _viewerWidget->refreshList(stage, /*rebuildCache=*/false);
        }
        _viewerWidget->updateStageSelectorIcons();
    }

    Adsk::UsdAssetResolver::Extensions::Settings buildSettingsFromUi() const
    {
        // Start from the currently-applied settings so the only thing the preview
        // changes is the user search paths edited in the text box. Mirrors the
        // PathDialog flow which feeds setPreviewSettings() the full current settings.
        Adsk::UsdAssetResolver::Extensions::Settings settings
            = Adsk::UsdAssetResolver::Extensions::Settings::GetInstance();

        std::vector<std::string> userPaths;
        const QStringList        lines
            = _userSearchPathsEdit->toPlainText().split('\n', Qt::SkipEmptyParts);
        for (const auto& line : lines) {
            const QString trimmed = line.trimmed();
            if (!trimmed.isEmpty()) {
                userPaths.push_back(trimmed.toStdString());
            }
        }
        settings.SetUserSearchPaths(userPaths);
        return settings;
    }

    void applyPreview()
    {
        if (!_viewerWidget) {
            return;
        }
        _viewerWidget->setPreviewSettings(buildSettingsFromUi());
        refreshViewer();
    }

    void clearPreview()
    {
        if (!_viewerWidget) {
            return;
        }
        _viewerWidget->clearPreviewSettings();
        refreshViewer();
    }

    QPointer<Adsk::UsdAssetResolver::Extensions::AssetPathViewerWidget> _viewerWidget;
    QPlainTextEdit* _userSearchPathsEdit = nullptr;
};

QMainWindow* CreatePathViewerSandboxWindow()
{
    registerPlugins();

    auto* window = new QMainWindow();
    window->setWindowTitle("Asset Resolver Path Viewer - Sandbox");
    window->resize(900, 500);

    auto* widget = new Adsk::UsdAssetResolver::Extensions::AssetPathViewerWidget(window);
    window->setCentralWidget(widget);

    auto openStages = std::make_shared<std::vector<pxr::UsdStageRefPtr>>();

    auto addStage = [widget, openStages](pxr::UsdStageRefPtr stage) {
        if (!stage) {
            return;
        }
        openStages->push_back(stage);
        widget->updateStageSelector(*openStages);
        widget->selectStage(stage);
    };

    auto* toolbar = window->addToolBar("Actions");
    auto* openFileBtn = toolbar->addAction("Open File...");
    toolbar->addSeparator();
    auto* populateBtn = toolbar->addAction("Populate CatBox");
    auto* clearBtn = toolbar->addAction("Clear");
    toolbar->addSeparator();
    auto* previewSettingsBtn = toolbar->addAction("Preview Settings...");

    QObject::connect(openFileBtn, &QAction::triggered, window, [window, addStage]() {
        addStage(openCustomStage(window));
    });

    // Reuse a single modeless dialog instance so repeated clicks don't stack up windows
    // and the user's last-entered preview values stick around between openings.
    auto previewDialog = std::make_shared<QPointer<PreviewSettingsDialog>>();
    QObject::connect(
        previewSettingsBtn, &QAction::triggered, window, [window, widget, previewDialog]() {
            if (!*previewDialog) {
                auto* dlg = new PreviewSettingsDialog(widget, window);
                dlg->setAttribute(Qt::WA_DeleteOnClose);
                *previewDialog = dlg;
            }
            (*previewDialog)->show();
            (*previewDialog)->raise();
            (*previewDialog)->activateWindow();
        });

    QObject::connect(populateBtn, &QAction::triggered, widget, [addStage]() {
        const auto catBoxDir = getDataFolderLocation() / "CatBox";

        // Mapping file stays on the per-stage context (it's a per-stage thing).
        // Search paths are routed through Settings.userSearchPaths so the
        // Preview dialog can replace them cleanly; see appendSandboxUserSearchPaths.
        appendSandboxUserSearchPaths({
            (catBoxDir / "search1").string(),
            (catBoxDir / "search2").string(),
        });

        Adsk::UsdAssetResolver::ResolverContext context((catBoxDir / "mappingFile.usda").string());

        addStage(pxr::UsdStage::Open((catBoxDir / "CatBox.usda").string(), context));
    });

    QObject::connect(clearBtn, &QAction::triggered, widget, [widget, openStages, previewDialog]() {
        // Drop any active preview overlay first so we don't refresh against stale state.
        if (*previewDialog) {
            (*previewDialog)->close();
        }
        openStages->clear();
        widget->clearEntries();
        widget->updateStageSelector(*openStages);
        // Clear the global user search paths the sandbox accumulated so the next
        // open/populate starts from a clean slate (and the preview text box is empty).
        resetSandboxUserSearchPaths();
    });

    return window;
}
