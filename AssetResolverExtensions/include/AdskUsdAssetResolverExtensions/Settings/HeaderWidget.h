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
#ifndef ADSK_USD_ASSET_RESOLVER_EXTENSIONS_HEADER_WIDGET_H
#define ADSK_USD_ASSET_RESOLVER_EXTENSIONS_HEADER_WIDGET_H

#include <AdskUsdAssetResolverExtensions/AdskUsdAssetResolverExtensions_export.h>

#include <qwidget.h>

class QPaintEvent;

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

class ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT HeaderWidget : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle);

public:
    HeaderWidget(const QString& title = "", QWidget* parent = nullptr);
    ~HeaderWidget();

    QString title() const;
    void    setTitle(const QString& title);

    /// Optional controls to the left of the title (in order): toggle switch, lock icon.
    void setShowToggleSwitch(bool show);
    bool showToggleSwitch() const;

    /// State of the built-in toggle (when enabled). Mirrors \c QAbstractButton::isChecked().
    bool toggleSwitchChecked() const;
    void setToggleSwitchChecked(bool checked);

    void setShowLockIcon(bool show);
    bool showLockIcon() const;

    /// Lay out widgets to the right of the title (inside the header row).
    void
    addTrailingWidget(QWidget* widget, int stretch = 0, Qt::Alignment alignment = Qt::AlignVCenter);
    void addTrailingSpacing(int size);

    /// Enables or disables title, lock icon, and trailing widgets. When \ref setShowToggleSwitch
    /// is true, the toggle stays enabled so the section can be turned back on without disabling the
    /// whole parent container (Qt disables all descendants when an ancestor is disabled).
    void setSectionEnabled(bool enabled);
    bool isSectionEnabled() const;

Q_SIGNALS:
    /// Emitted when the switch is toggled (\c QAbstractButton::toggled).
    void toggleSwitchToggled(bool checked);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    const std::unique_ptr<class HeaderWidgetPrivate> d_ptr;
    Q_DECLARE_PRIVATE(HeaderWidget);
};

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_EXTENSIONS_HEADER_WIDGET_H
