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

#include <AdskUsdAssetResolverExtensions/ApplicationHost.h>
#include <AdskUsdAssetResolverExtensions/AssetPathViewer/ToggleSwitch.h>

#include <qfontmetrics.h>
#include <qpainter.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

ToggleSwitch::ToggleSwitch(QWidget* parent)
    : QAbstractButton(parent)
{
    init();
}

ToggleSwitch::ToggleSwitch(const QString& text, QWidget* parent)
    : QAbstractButton(parent)
{
    setText(text);
    init();
}

void ToggleSwitch::init()
{
    setCheckable(true);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    const auto& host = ApplicationHost::instance();
    m_offIcon = host.icon(ApplicationHost::IconName::ToggleOff);
    m_onIcon = host.icon(ApplicationHost::IconName::ToggleOn);
}

QSize ToggleSwitch::sizeHint() const
{
    int w = m_iconSize.width();
    int h = m_iconSize.height();

    if (!text().isEmpty()) {
        QFontMetrics fm(font());
        w += kTextSpacing + fm.horizontalAdvance(text());
        h = qMax(h, fm.height());
    }

    return { w, h };
}

void ToggleSwitch::setIcons(const QIcon& onIcon, const QIcon& offIcon)
{
    m_onIcon = onIcon;
    m_offIcon = offIcon;
    update();
}

void ToggleSwitch::setIconSize(const QSize& size)
{
    m_iconSize = size;
    updateGeometry();
    update();
}

void ToggleSwitch::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    const QIcon&      activeIcon = isChecked() ? m_onIcon : m_offIcon;
    const QIcon::Mode mode = isEnabled() ? QIcon::Normal : QIcon::Disabled;

    const int iconY = (height() - m_iconSize.height()) / 2;
    activeIcon.paint(&p, 0, iconY, m_iconSize.width(), m_iconSize.height(), Qt::AlignCenter, mode);
    if (!text().isEmpty()) {
        const auto group = isEnabled() ? QPalette::Normal : QPalette::Disabled;
        p.setPen(palette().color(group, QPalette::WindowText));
        QRect textRect(
            m_iconSize.width() + kTextSpacing,
            0,
            width() - m_iconSize.width() - kTextSpacing,
            height());
        p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text());
    }
}

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk
