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
#ifndef ADSK_USD_ASSET_RESOLVER_SETTINGS_WIDGET_H
#define ADSK_USD_ASSET_RESOLVER_SETTINGS_WIDGET_H

#include <AdskUsdAssetResolverExtensions/AdskUsdAssetResolverExtensions_export.h>
#include <AdskUsdAssetResolverExtensions/Settings/Settings.h>

#include <qwidget.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

class ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT SettingsWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString mappingFilePath READ mappingFilePath WRITE setMappingFilePath NOTIFY
                   mappingFilePathChanged)
    Q_PROPERTY(bool includeProjectTokens READ includeProjectTokens WRITE setIncludeProjectTokens
                   NOTIFY includeProjectTokensChanged)
    Q_PROPERTY(bool userPathsFirst READ userPathsFirst WRITE setUserPathsFirst NOTIFY
                   userPathsFirstChanged)
    Q_PROPERTY(
        bool userPathsOnly READ userPathsOnly WRITE setUserPathsOnly NOTIFY userPathsOnlyChanged)
    Q_PROPERTY(QStringList userPaths READ userPaths WRITE setUserPaths NOTIFY userPathsChanged)

public:
    SettingsWidget(const Settings& settings, QWidget* parent = nullptr);
    ~SettingsWidget();

    Settings getSettings() const;

    // returns the mapping file path from the widget
    // this is the "current" path for the widget and may differ from the settings if the user has
    // made changes that haven't been applied yet
    QString mappingFilePath() const;
    // sets the mapping file path in the widget
    // setting it as the "original" path for change detection and signals
    void setMappingFilePath(const QString& path);

    bool includeProjectTokens() const;
    void setIncludeProjectTokens(bool include);

    bool userPathsFirst() const;
    void setUserPathsFirst(bool userPathsFirst);

    bool userPathsOnly() const;
    void setUserPathsOnly(bool userPathsOnly);

    QStringList userPaths() const;
    void        setUserPaths(const QStringList& paths);

Q_SIGNALS:
    void mappingFilePathChanged(const QString& path);
    void includeProjectTokensChanged(bool include);
    void userPathsFirstChanged(bool userPathsFirst);
    void userPathsOnlyChanged(bool userPathsOnly);
    void userPathsChanged(const QStringList& paths);

protected:
    void showEvent(QShowEvent* event) override;

private:
    void UpdateMappingPanelsWithMappingFileContextData();
    bool ContextDataPanelExists(const std::string& contextDataName, ContextDataType type) const;
    void AddSearchPathsListPanel(
        const std::string&              contextDataName,
        const std::vector<std::string>& paths,
        bool                            replace = false,
        bool                            first = false);

    void AddMappingPairsListPanel(
        const Adsk::UsdAssetResolver::ContextDataType&          type,
        const std::string&                                      contextDataName,
        const std::vector<std::pair<std::string, std::string>>& pairs,
        bool                                                    replace = false,
        bool                                                    first = false);

    const std::unique_ptr<class SettingsWidgetPrivate> d_ptr;
    Q_DECLARE_PRIVATE(SettingsWidget)
};

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_SETTINGS_WIDGET_H