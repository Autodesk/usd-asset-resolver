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
#ifndef ADSK_USD_ASSET_RESOLVER_EXTENSIONS_APPLICATION_HOST_H
#define ADSK_USD_ASSET_RESOLVER_EXTENSIONS_APPLICATION_HOST_H

#include <AdskUsdAssetResolverExtensions/AdskUsdAssetResolverExtensions_export.h>

#include <qfiledialog.h>
#include <qicon.h>
#include <qobject.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

class ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT ApplicationHost : public QObject
{
    Q_OBJECT

public:
    ApplicationHost(QObject* parent = nullptr);
    ~ApplicationHost();

    virtual float uiScale() const;

    enum class IconName
    {
        Add,
        AddFolder,
        OpenFile,
        Delete,
        MoveUp,
        MoveDown,
        Gripper,
        GripperActive,
        Lock,
        Unresolved,
        Resolved,
        UnresolvedPreview,
        ResolvedPreview,
        ToggleOff,
        ToggleOn,
        Refresh,
        RefreshHover,
        ClearText
    };
    virtual QIcon icon(const IconName& name) const;

    enum class PixelMetric
    {
        TinyPadding,             // 2 px at 1.0 scale
        ResizableActiveAreaSize, // 8 px at 1.0 scale
        ResizableContentMargin,  // 4 px at 1.0 scale
        IconSize,                // 20 px at 1.0 scale
        ItemHeight,              // 24 px at 1.0 scale
        HeaderHeight             // 28 px at 1.0 scale
    };
    /** Gets a requested pixel metric value. These are already scaled by the
     * uiScale factor. */
    virtual int pm(const PixelMetric& metric) const;

    enum class ThemeColors
    {
        ListBorder,
        InfoBarAccentWithChange,
        InfoBarAccentNoChange
    };
    virtual QColor themeColor(const ThemeColors& color) const;

    virtual QWidget*
    wrapWithCollapseable(const QString& title, QWidget* content, bool open = true) const;

    virtual QVariant loadPersistentData(const QString& group, const QString& key) const;
    virtual void
    savePersistentData(const QString& group, const QString& key, const QVariant& value) const;

    // Getter for USD file dialog filters.
    virtual QString getUsdFileFilters() const;
    // Getters for file dialogs. These are virtual so that the host application can provide its own
    // implementation if needed.
    virtual QString getOpenFileName(
        QWidget*       parent = nullptr,
        const QString& caption = QString(),
        const QString& dir = QString(),
        const QString& filter = QString()) const;

    virtual QString getExistingDirectory(
        QWidget*             parent = nullptr,
        const QString&       caption = QString(),
        const QString&       dir = QString(),
        QFileDialog::Options options = QFileDialog::ShowDirsOnly) const;

    // Show help for the USD Path Editor. The default implementation shows a simple informational
    // message box. Host applications can override this to open their own documentation (e.g. a
    // help URL or in-product help browser).
    virtual void showHelp(QWidget* parent = nullptr) const;

    static ApplicationHost& instance();

protected:
    static void injectInstance(ApplicationHost* host);

Q_SIGNALS:
    void uiScaleChanged(float scale);
    void iconsChanged();
    void themeColorsChanged();
};

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_EXTENSIONS_APPLICATION_HOST_H
