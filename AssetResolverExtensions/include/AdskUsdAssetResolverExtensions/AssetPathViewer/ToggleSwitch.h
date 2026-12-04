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
#ifndef ADSK_USD_ASSET_RESOLVER_EXTENSIONS_TOGGLE_SWITCH_H
#define ADSK_USD_ASSET_RESOLVER_EXTENSIONS_TOGGLE_SWITCH_H

#include <AdskUsdAssetResolverExtensions/AdskUsdAssetResolverExtensions_export.h>

#include <qabstractbutton.h>
#include <qicon.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

class ADSKUSDASSETRESOLVEREXTENSIONS_EXPORT ToggleSwitch : public QAbstractButton
{
    Q_OBJECT

public:
    explicit ToggleSwitch(QWidget* parent = nullptr);
    explicit ToggleSwitch(const QString& text, QWidget* parent = nullptr);

    QSize sizeHint() const override;

    void setIcons(const QIcon& onIcon, const QIcon& offIcon);
    void setIconSize(const QSize& size);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void init();

    static constexpr int kDefaultIconSize = 20;
    static constexpr int kTextSpacing = 6;

    QIcon m_onIcon;
    QIcon m_offIcon;
    QSize m_iconSize { kDefaultIconSize, kDefaultIconSize };
};

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk

#endif // ADSK_USD_ASSET_RESOLVER_EXTENSIONS_TOGGLE_SWITCH_H
