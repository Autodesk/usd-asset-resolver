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

#include "ui_AssetPathDialog.h"

#include <AdskUsdAssetResolverExtensions/ApplicationHost.h>
#include <AdskUsdAssetResolverExtensions/AssetPathDialog/AssetPathDialog.h>
#include <AdskUsdAssetResolverExtensions/AssetPathViewer/AssetPathViewerWidget.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsManagement.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsWidget.h>

#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

static void initResources() { Q_INIT_RESOURCE(AdskUsdAssetResolver); }

namespace {
const QString kSettingsGroup = QStringLiteral("AdskUsdAssetResolverSettings");
const QString kGeometryKey = QStringLiteral("geometry");
} // namespace

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

class AssetPathDialogPrivate
{
public:
    AssetPathDialogPrivate(Ui::AssetPathDialog* ui)
        : m_ui(ui)
    {
    }

    std::unique_ptr<Ui::AssetPathDialog> m_ui = nullptr;

    QVBoxLayout*           m_globalSettingsLayout { nullptr };
    SettingsWidget*        m_globalSettingsWidget { nullptr };
    AssetPathViewerWidget* m_pathViewerWidget { nullptr };
    bool                   m_pathViewerNeedsRefresh { false };
};

AssetPathDialog::AssetPathDialog(QWidget* parent)
    : QDialog(parent)
    , d_ptr(new AssetPathDialogPrivate(new Ui::AssetPathDialog()))
{
    initResources();
    Q_D(AssetPathDialog);

    d->m_ui->setupUi(this);

    const auto& host = ApplicationHost::instance();
    auto        margin = host.pm(ApplicationHost::PixelMetric::ResizableActiveAreaSize);
    d->m_ui->dialogLayout->setContentsMargins(margin, margin * 3, margin, margin);
    auto* menuBar = new QMenuBar(this);
    menuBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* helpMenu = menuBar->addMenu(tr("&Help"));
    auto* helpAction = helpMenu->addAction(tr("Help on USD Path Editor"));
    QObject::connect(helpAction, &QAction::triggered, this, [this]() {
        ApplicationHost::instance().showHelp(this);
    });
    d->m_ui->dialogLayout->setMenuBar(menuBar);
    menuBar->adjustSize();

    d->m_pathViewerWidget = new AssetPathViewerWidget(this);
    auto* layoutViewer = new QVBoxLayout(d->m_ui->paths);
    layoutViewer->addWidget(d->m_pathViewerWidget);

    d->m_globalSettingsLayout = new QVBoxLayout(d->m_ui->global_settings);
    // the settings tab is initialized when the dialog is shown

    // Connect only the action signals (save and close)
    QObject::connect(d->m_ui->applyCloseButton, &QPushButton::clicked, this, [=]() {
        this->ApplySettings(true /* close_dialog */);
    });
    QObject::connect(d->m_ui->applyButton, &QPushButton::clicked, this, [=]() {
        this->ApplySettings(false /* close_dialog */);
    });
    QObject::connect(d->m_ui->closeButton, &QPushButton::clicked, this, [=]() {
        saveDialogState();
        reject();
    });

    const int pathsTabIndex = d->m_ui->tabWidget->indexOf(d->m_ui->paths);
    QObject::connect(
        d->m_ui->tabWidget, &QTabWidget::currentChanged, this, [this, pathsTabIndex](int index) {
            if (index == pathsTabIndex) {
                refreshPathViewer();
            }
        });
}

AssetPathDialog::~AssetPathDialog() = default;

void AssetPathDialog::showEvent(QShowEvent* event)
{
    initializeSettingsTab();
    restoreDialogState();
    refreshPathViewer();

    QDialog::showEvent(event);
}

void AssetPathDialog::closeEvent(QCloseEvent* event)
{
    saveDialogState();
    QDialog::closeEvent(event);
}

void AssetPathDialog::initializeSettingsTab()
{
    Q_D(AssetPathDialog);

    if (d->m_globalSettingsWidget) {
        d->m_globalSettingsLayout->removeWidget(d->m_globalSettingsWidget);
        delete d->m_globalSettingsWidget;
        d->m_globalSettingsWidget = nullptr;
    }

    // initialize the settings widget with the current settings from the Settings
    // singleton. This ensures that the settings widget is in sync with the current settings when
    // the dialog is opened.
    m_appliedSettings = Settings::GetInstance();
    d->m_globalSettingsWidget
        = new SettingsWidget(SettingsManagement::FillSettingsWithAvailableDataSets(), this);
    d->m_globalSettingsLayout->addWidget(d->m_globalSettingsWidget);

    QObject::connect(
        d->m_globalSettingsWidget,
        &SettingsWidget::userPathsChanged,
        this,
        &AssetPathDialog::onSettingsChanged);
    QObject::connect(
        d->m_globalSettingsWidget,
        &SettingsWidget::includeProjectTokensChanged,
        this,
        &AssetPathDialog::onSettingsChanged);
    QObject::connect(
        d->m_globalSettingsWidget,
        &SettingsWidget::userPathsFirstChanged,
        this,
        &AssetPathDialog::onSettingsChanged);
    QObject::connect(
        d->m_globalSettingsWidget,
        &SettingsWidget::userPathsOnlyChanged,
        this,
        &AssetPathDialog::onSettingsChanged);
    QObject::connect(
        d->m_globalSettingsWidget,
        &SettingsWidget::mappingFilePathChanged,
        this,
        &AssetPathDialog::onSettingsChanged);
}

void AssetPathDialog::saveDialogState() const
{
    if (m_saveDialogStateFunctor) {
        m_saveDialogStateFunctor(geometry());
        return;
    }
    // default implementation saves the geometry of the dialog using QSettings. If a
    // saveStateFunctor is provided, it will be called instead, allowing the caller to handle saving
    // the state as needed (e.g. saving to a different location or with a different format)
    QSettings settings;
    settings.beginGroup(kSettingsGroup);
    settings.setValue(kGeometryKey, saveGeometry());
    settings.endGroup();
}

void AssetPathDialog::restoreDialogState()
{
    if (m_restoreDialogStateFunctor) {
        setGeometry(m_restoreDialogStateFunctor());
        return;
    }
    // default implementation restores the geometry of the dialog using QSettings. If a
    // restoreStateFunctor is provided, it will be called instead, allowing the caller to handle
    // restoring the state as needed (e.g. restoring from a different location or with a different
    // format)
    QSettings settings;
    settings.beginGroup(kSettingsGroup);
    const QByteArray geometry = settings.value(kGeometryKey).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
    settings.endGroup();
}

void AssetPathDialog::setSaveRestoreDialogStateFunctors(
    std::function<void(const QRect&)> saveFunctor,
    std::function<QRect()>            restoreFunctor)
{
    m_saveDialogStateFunctor = saveFunctor;
    m_restoreDialogStateFunctor = restoreFunctor;
}

void AssetPathDialog::setGetStagesPreventingFullReloadFunctor(
    std::function<std::vector<pxr::UsdStageRefPtr>()> functor)
{
    m_getStagesPreventingFullReloadFunctor = functor;
}

void AssetPathDialog::setSettingsAppliedFunctor(std::function<void(const Settings&)> functor)
{
    m_settingsAppliedFunctor = functor;
}

void AssetPathDialog::setCurrentTab(const Tab& tab)
{
    Q_D(AssetPathDialog);
    int index = 0;
    switch (tab) {
    case Tab::Paths: index = 0; break;
    case Tab::GlobalSettings: index = 1; break;
    }
    d->m_ui->tabWidget->setCurrentIndex(index);
}

bool AssetPathDialog::setCurrentStage(const pxr::UsdStageRefPtr& stage)
{
    Q_D(AssetPathDialog);
    if (d->m_pathViewerWidget->selectStage(stage)) {
        return true;
    }
    // Stage missed (e.g. setCurrentStage called before show()). Force a full refresh
    // rather than the stage-set fast path so we don't rely on combo/cache being in sync.
    d->m_pathViewerWidget->refreshStagesFromFunctor(/*force=*/true);
    return d->m_pathViewerWidget->selectStage(stage);
}

void AssetPathDialog::onSettingsChanged()
{
    Q_D(const AssetPathDialog);

    // Check the applied/original settings against the current settings to determine if they have
    // actually been modified. This is needed to prevent enabling the apply buttons when there are
    // no actual changes to apply.
    const auto currentSettings = getSettings();
    const bool modified = currentSettings != m_appliedSettings;
    d->m_ui->applyButton->setEnabled(modified);
    d->m_ui->applyCloseButton->setEnabled(modified);

    // Push un-applied settings to the path viewer so its preview cache and
    // indicators reflect the current edits. When the user reverts back to the applied state
    // the preview is cleared so the Paths tab returns to its baseline view.
    // setPreviewSettings/clearPreviewSettings only update the preview state and invalidate the
    // cache.
    if (modified) {
        d->m_pathViewerWidget->setPreviewSettings(currentSettings);
    } else {
        d->m_pathViewerWidget->clearPreviewSettings();
    }
    markPathViewerForRefresh();
}

void AssetPathDialog::ApplySettings(bool closeDialog)
{
    Q_D(const AssetPathDialog);

    auto stagesPreventingFullReload = GetStagesPreventingFullReload();
    if (!stagesPreventingFullReload.empty()) {
        QMessageBox msgBox(this);
        msgBox.setWindowTitle(QObject::tr("Discard Edits"));
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setText(
            QObject::tr("Applying these changes will discard edits and reload stage(s)."));
        msgBox.setInformativeText(QObject::tr("Discard edits on the following stage(s)?"));

        // Create a list widget with the stages
        auto* stageListWidget = new QListWidget(&msgBox);
        stageListWidget->setSelectionMode(QAbstractItemView::NoSelection);
        stageListWidget->setMinimumWidth(100);

        for (const auto& stage : stagesPreventingFullReload) {
            QString stageName = QString::fromStdString(stage->GetRootLayer()->GetDisplayName());
            QListWidgetItem* item = new QListWidgetItem(stageName, stageListWidget);
            item->setFlags(item->flags() & ~Qt::ItemIsSelectable);
        }

        msgBox.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel);
        msgBox.setDefaultButton(QMessageBox::Cancel);
        msgBox.button(QMessageBox::Ok)->setText(QObject::tr("Discard Edits"));
        msgBox.button(QMessageBox::Cancel)->setText(QObject::tr("Cancel"));

        // Add the list widget to the message box layout and move the buttons to the bottom
        auto* layout = qobject_cast<QGridLayout*>(msgBox.layout());
        if (layout) {
            // Add the list widget to the message box layout
            layout->addWidget(stageListWidget, 2, 2, 1, 2); // Span across all columns
            // Move the dialog buttons to the bottom of the dialog
            auto buttonBox = msgBox.findChild<QDialogButtonBox*>();
            if (buttonBox) {
                layout->addWidget(buttonBox, 3, 1, 1, 2); // Span across both columns
            }
        }

        // Adjust size after the layout is complete
        QTimer::singleShot(0, [stageListWidget]() {
            int itemCount = stageListWidget->count();
            if (itemCount > 0) {
                int itemHeight = stageListWidget->sizeHintForRow(0);
                int maxVisibleItems = 5; // Maximum items to show before scrolling
                int visibleItems = qMin(itemCount, maxVisibleItems);
                int listHeight = visibleItems * itemHeight + 2 * stageListWidget->frameWidth();
                stageListWidget->setFixedHeight(listHeight);
            }
        });

        if (msgBox.exec() != QMessageBox::Ok) {
            return;
        }
    }

    const auto& options = getSettings();
    SettingsManagement::ApplySettings(Settings::GetInstance(), options);

    m_appliedSettings = options;
    if (m_settingsAppliedFunctor) {
        m_settingsAppliedFunctor(options);
    }

    d->m_pathViewerWidget->clearPreviewSettings();

    if (closeDialog) {
        saveDialogState();
        accept();
    } else {
        // After applying the settings, disable the apply buttons until another change is made
        d->m_ui->applyButton->setEnabled(false);
        d->m_ui->applyCloseButton->setEnabled(false);

        // reinitialize the mapping file path to an "original path"
        d->m_globalSettingsWidget->setMappingFilePath(d->m_globalSettingsWidget->mappingFilePath());

        const int pathsTabIndex = d->m_ui->tabWidget->indexOf(d->m_ui->paths);
        if (d->m_ui->tabWidget->currentIndex() == pathsTabIndex) {
            // Settings just changed -- per-stage resolved paths can differ even though
            // the stage set didn't, so bypass the widget's stage-set fast path.
            refreshPathViewer(/*force=*/true);
        } else {
            markPathViewerForRefresh();
        }
    }
}

const Settings AssetPathDialog::getSettings() const
{
    Q_D(const AssetPathDialog);
    if (!d->m_globalSettingsWidget) {
        return Settings::GetInstance();
    }
    return d->m_globalSettingsWidget->getSettings();
}

void AssetPathDialog::setGetStagesFunctor(
    std::function<std::vector<PXR_NS::UsdStageRefPtr>()> getStagesFunctor)
{
    Q_D(AssetPathDialog);

    // used by the ApplySettings button to confirm settings can be applied
    this->m_getStagesFunctor = getStagesFunctor;

    // used by the path viewer widget to populate its stage selector
    d->m_pathViewerWidget->setGetStagesFunctor(getStagesFunctor);
    markPathViewerForRefresh();
}

void AssetPathDialog::setStages(const std::vector<PXR_NS::UsdStageRefPtr>& stages)
{
    Q_D(AssetPathDialog);
    d->m_pathViewerWidget->updateStageSelector(stages);
    if (!stages.empty()) {
        d->m_pathViewerWidget->selectStage(stages[0]);
    }
}

void AssetPathDialog::markPathViewerForRefresh(bool needsRefresh /*= true*/)
{
    Q_D(AssetPathDialog);
    d->m_pathViewerNeedsRefresh = needsRefresh;
}

bool AssetPathDialog::doesPathViewerNeedRefresh() const
{
    Q_D(const AssetPathDialog);
    return d->m_pathViewerNeedsRefresh;
}

void AssetPathDialog::refreshPathViewer(bool force /*= false*/)
{
    Q_D(AssetPathDialog);
    const bool effectiveForce = force || doesPathViewerNeedRefresh();
    markPathViewerForRefresh(false);
    d->m_pathViewerWidget->refreshStagesFromFunctor(effectiveForce);
}

std::vector<pxr::UsdStageRefPtr> AssetPathDialog::GetStagesPreventingFullReload() const
{
    if (m_getStagesPreventingFullReloadFunctor) {
        return m_getStagesPreventingFullReloadFunctor();
    }

    // if no functor is provided, fall back to a default implementation that looks for stages with
    // unsaved edits that would be lost on reload. This is a best-effort heuristic and may not be
    // accurate in all cases, but it provides a reasonable safeguard against accidental data loss
    // when the dialog is used without an application-provided functor.
    if (!m_getStagesFunctor) {
        return {};
    }
    auto stages = m_getStagesFunctor();
    if (stages.empty()) {
        return {};
    }

    std::vector<pxr::UsdStageRefPtr> stagesPreventingFullReload;
    for (const auto& stage : stages) {
        if (!stage) {
            continue;
        }
        // If any changes could be lost by the reload operation, warn the user.
        // Stage reloading ignores the session layer and its sublayers. Look for dirty layers
        // and, skip anonymous layers (that are cleared on reload) and skip session layers.
        // The session layer and its sublayers are found before the root layer in the layer stack.
        const auto localLayers = stage->GetLayerStack();
        const auto rootIt
            = std::find(localLayers.begin(), localLayers.end(), stage->GetRootLayer());
        std::set<pxr::SdfLayerHandle> sessionLayers;
        for (auto it = localLayers.begin(); it < rootIt; ++it) {
            sessionLayers.insert(*it);
        }

        const auto allLayers = stage->GetUsedLayers(true);
        for (const auto& layer : allLayers) {
            if (sessionLayers.find(layer) != sessionLayers.end()) {
                continue;
            }

            // Edits will be discarded on anonymous layers
            if (layer->IsDirty() && !layer->IsAnonymous()) {
                stagesPreventingFullReload.push_back(stage);
                break;
            }
        }
    }
    return stagesPreventingFullReload;
}

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk
