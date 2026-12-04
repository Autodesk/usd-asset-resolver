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
#ifndef ADSK_USD_ASSET_RESOLVER_EXTENSIONS_PATH_VIEWER_WIDGET_H
#define ADSK_USD_ASSET_RESOLVER_EXTENSIONS_PATH_VIEWER_WIDGET_H

#include <AdskUsdAssetResolverExtensions/AdskUsdAssetResolverExtensions_export.h>
#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>

#include <pxr/usd/usd/stage.h>

#include <functional>
#include <string>
#include <vector>

#include <qwidget.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

struct ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT AssetPathEntry
{
    std::string path;
    std::string resolvedPath;
    std::string errorMessage;
    bool        previewActive = false;
    bool        wouldChangeUnderPreview = false;
    // When true, wouldBeUnresolvedUnderPreview is the authoritative "is this row unresolved" signal
    // for the icon; when false, callers fall back to isUnresolved()
    bool wouldBeUnresolvedUnderPreview = false;

    bool isUnresolved() const { return !errorMessage.empty(); }
};

class ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT AssetPathViewerWidget : public QWidget
{
    Q_OBJECT

public:
    AssetPathViewerWidget(QWidget* parent = nullptr);
    ~AssetPathViewerWidget();

    void addListPanel(const std::vector<AssetPathEntry>& entries);
    void clearEntries();
    bool hasEntries() const;
    int  itemSize() const;
    void updateStageSelector(
        const std::vector<pxr::UsdStageRefPtr>& stages,
        bool                                    updateOnlySelected = false);

    void updateStageSelectorIcons();
    // Selects `stage` in the combo and refreshes the row list. Returns false (and does
    // nothing) when `stage` isn't in the combo yet -- callers can use this to detect the
    // "selection requested before the combo was populated" case and retry after a refresh.
    bool                selectStage(const pxr::UsdStageRefPtr& stage);
    void                refreshList(const pxr::UsdStageRefPtr& stage, bool rebuildCache = false);
    pxr::UsdStageRefPtr getSelectedStage() const;

    void setGetStagesFunctor(std::function<std::vector<pxr::UsdStageRefPtr>()> getStagesFunctor);
    // Reconcile the stage selector with the functor's current stage list. No-ops when
    // the stage set is unchanged unless `force` is true (e.g. after settings changes,
    // where intra-stage resolved paths may be stale).
    void refreshStagesFromFunctor(bool force = false);

    void setPreviewSettings(const Settings& previewSettings);
    void clearPreviewSettings();
private Q_SLOTS:
    void onStageSelectorIndexChanged(int index);

private:
    void setInfoBar(const QString& summary, const QString& description, bool hasChanges);
    void setInfoBarVisible(bool visible);

    const std::unique_ptr<class AssetPathViewerWidgetPrivate> d_ptr;
    Q_DECLARE_PRIVATE(AssetPathViewerWidget)
};

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_EXTENSIONS_PATH_VIEWER_WIDGET_H
