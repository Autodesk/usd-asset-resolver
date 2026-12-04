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
#ifndef ADSK_USD_ASSET_RESOLVER_EXTENSIONS_PATH_DIALOG_H
#define ADSK_USD_ASSET_RESOLVER_EXTENSIONS_PATH_DIALOG_H

#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>

#include <QDialog>
#include <functional>
#include <vector>

PXR_NAMESPACE_OPEN_SCOPE
class UsdStage;
template <typename T> class TfRefPtr;
typedef TfRefPtr<UsdStage> UsdStageRefPtr;
PXR_NAMESPACE_CLOSE_SCOPE

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

class ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT AssetPathDialog : public QDialog
{
public:
    enum class Tab
    {
        Paths,
        GlobalSettings
    };

    AssetPathDialog(QWidget* parent = nullptr);
    ~AssetPathDialog() override;

    // Set functors for saving and restoring the dialog state (size and position). These functors
    // will be called when the dialog is closed and opened, respectively, to save and restore the
    // dialog state.
    void setSaveRestoreDialogStateFunctors(
        std::function<void(const QRect&)> saveFunctor,
        std::function<QRect()>            restoreFunctor);

    // Set a functor that returns the current list of USD stages from the DCC host that should be
    // checked for unsaved edits before allowing a full reload. This functor is used by
    // ApplySettings() to determine if any open stages have unsaved edits that would be lost by a
    // full reload, and if so, to present the user with a warning and the option
    // to cancel the operation.
    void setGetStagesPreventingFullReloadFunctor(
        std::function<std::vector<PXR_NS::UsdStageRefPtr>()> functor);

    // Set the current tab for the dialog. This can be used to open the dialog with a specific tab
    // selected. For example, if the caller wants to open the dialog with the global settings tab
    // selected, it can call setCurrentTab(Tab::GlobalSettings) before showing the dialog.
    void setCurrentTab(const Tab& tab);
    // Selects the given stage in the path viewer's stage combo (e.g. before showing the
    // dialog so it opens on a specific stage). Returns false (and changes nothing) when
    // the stage isn't available from the configured stages functor.
    bool setCurrentStage(const PXR_NS::UsdStageRefPtr& stage);

    // Set a functor that returns the current list of USD stages from the DCC host. This functor is
    // stored on the path viewer widget and used by the refresh button and lazy tab-switch refresh.
    // When set with a valid functor, the dialog will immediately populate the stage selector with
    // the functor's result.
    void setGetStagesFunctor(std::function<std::vector<PXR_NS::UsdStageRefPtr>()> getStagesFunctor);

    // Set a functor that will be called when the settings in the dialog are applied.
    // (not exposing this as a Q_SIGNALS for export DLL issues when delayloading the library)
    void setSettingsAppliedFunctor(
        std::function<void(const Settings&)> settingsAppliedFunctor);

    /// Get the options from the dialog UI
    const Settings getSettings() const;

private:
    // triggered when any of the settings in the dialog are changed. This will compare the current
    // settings in the dialog against the settings that were loaded when the dialog was opened to
    // determine if any changes have been made. If changes are detected, the apply buttons will be
    // enabled, allowing the user to apply the changes.
    void onSettingsChanged();

    void showEvent(QShowEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

    // Initialize the global settings tab with the appropriate settings widget. This is called when
    // the dialog is shown to ensure that the settings are up to date with the current state of the
    // Settings singleton.
    void initializeSettingsTab();

protected:
    // Apply the settings from the dialog UI to the Settings singleton
    // \param[in] close_dialog If close_dialog is true, the dialog will be closed after applying the
    // settings, otherwise it will remain open
    void ApplySettings(bool close_dialog);

    // Save and restore the dialog state (size and position) using the provided functors. The actual
    // saving and restoring of the state is handled by the functors, which can be implemented by the
    // caller to save the state in a specific location or format (e.g. using QSettings or a custom
    // solution). If no functors are provided, the dialog will use a default implementation that
    // saves the geometry of the dialog using QSettings.
    void saveDialogState() const;
    void restoreDialogState();

private:
    /// Set the list of stages on the path viewer widget.
    void setStages(const std::vector<PXR_NS::UsdStageRefPtr>& stages);

    const std::unique_ptr<class AssetPathDialogPrivate> d_ptr;
    Q_DECLARE_PRIVATE(AssetPathDialog);

    void markPathViewerForRefresh(bool needsRefresh = true);
    bool doesPathViewerNeedRefresh() const;
    // Refresh the path viewer from the stages functor and clear the pending-refresh flag.
    // Pass `force=true` (or rely on a prior markPathViewerForRefresh()) when intra-stage
    // data may be stale; otherwise the widget no-ops on an unchanged stage set.
    void refreshPathViewer(bool force = false);

    // Returns a list of opened stages that would prevent a full reload due to unsaved edits that
    // would be lost. This is used to warn the user before applying settings that would trigger a
    // full reload.
    // Calls getStagesPreventingFullReload functor if set, otherwise falls back to a
    // default implementation that looks for dirty non-anonymous layers on the stages returned by
    // getStagesFunctor.
    std::vector<pxr::UsdStageRefPtr> GetStagesPreventingFullReload() const;

    std::function<void(const QRect&)>                 m_saveDialogStateFunctor;
    std::function<QRect()>                            m_restoreDialogStateFunctor;
    std::function<void(const Settings&)>              m_settingsAppliedFunctor;
    std::function<std::vector<pxr::UsdStageRefPtr>()> m_getStagesFunctor;
    std::function<std::vector<pxr::UsdStageRefPtr>()> m_getStagesPreventingFullReloadFunctor;

    // Currently applied settings on the stages; as loaded when opening the dialog. This is used to
    // compare against the current settings in the dialog to determine if any changes have been
    // made. Settings that are different from the appliedSettings are considered modified and will
    // enable the apply buttons.
    Settings m_appliedSettings;
};

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_EXTENSIONS_PATH_DIALOG_H
