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

#include <AdskUsdAssetResolverExtensions/Settings/HeaderWidget.h>

#include <AdskUsdAssetResolverExtensions/ApplicationHost.h>
#include <AdskUsdAssetResolverExtensions/AssetPathViewer/ToggleSwitch.h>

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QLabel>
#include <QPaintEvent>
#include <QStyle>
#include <QStyleOptionHeader>
#include <QStylePainter>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

class HeaderWidgetPrivate
{
public:
    HeaderWidgetPrivate(HeaderWidget* header, const QString& title)
    {
        const auto& host = ApplicationHost::instance();
        const int   tinyPadding = host.pm(ApplicationHost::PixelMetric::TinyPadding);
        const int   iconSize = host.pm(ApplicationHost::PixelMetric::IconSize);

        rowLayout = new QHBoxLayout(header);
        rowLayout->setContentsMargins(tinyPadding, 0, tinyPadding, 0);
        rowLayout->setSpacing(tinyPadding);

        toggleSwitch = new ToggleSwitch(header);
        toggleSwitch->setVisible(false);
        toggleSwitch->setIconSize(QSize(iconSize, iconSize));

        lockIconLabel = new QLabel(header);
        lockIconLabel->setVisible(false);
        lockIconLabel->setAlignment(Qt::AlignCenter);
        lockIconLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        refreshLockPixmap();

        titleLabel = new QLabel(title, header);
        titleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        titleLabel->setAutoFillBackground(false);
        titleLabel->setForegroundRole(QPalette::WindowText);
        titleLabel->setVisible(!title.isEmpty());

        trailingStrip = new QWidget(header);
        trailingLayout = new QHBoxLayout(trailingStrip);
        trailingLayout->setContentsMargins(0, 0, 0, 0);
        trailingLayout->setSpacing(tinyPadding);

        rowLayout->addWidget(toggleSwitch, 0, Qt::AlignVCenter);
        rowLayout->addWidget(lockIconLabel, 0, Qt::AlignVCenter);
        rowLayout->addWidget(titleLabel, 1);
        rowLayout->addWidget(trailingStrip, 0);

        applySectionEnabled();
    }

    void refreshLockPixmap();
    void applySectionEnabled();

    bool          sectionEnabled = true;
    QHBoxLayout*  rowLayout = nullptr;
    QWidget*      trailingStrip = nullptr;
    QHBoxLayout*  trailingLayout = nullptr;
    QLabel*       titleLabel = nullptr;
    ToggleSwitch* toggleSwitch = nullptr;
    QLabel*       lockIconLabel = nullptr;
};

void HeaderWidgetPrivate::refreshLockPixmap()
{
    const auto&   host = ApplicationHost::instance();
    const int     iconSize = host.pm(ApplicationHost::PixelMetric::IconSize);
    const QPixmap pm = host.icon(ApplicationHost::IconName::Lock).pixmap(iconSize, iconSize);
    lockIconLabel->setPixmap(pm);
}

void HeaderWidgetPrivate::applySectionEnabled()
{
    const bool on = sectionEnabled;
    titleLabel->setEnabled(on);
    lockIconLabel->setEnabled(on);
    trailingStrip->setEnabled(on);
    toggleSwitch->setEnabled(true);
}

HeaderWidget::HeaderWidget(const QString& title, QWidget* parent)
    : QWidget(parent)
    , d_ptr(new HeaderWidgetPrivate(this, title))
{
    Q_D(HeaderWidget);
    setMinimumHeight(ApplicationHost::instance().pm(ApplicationHost::PixelMetric::HeaderHeight));
    setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);

    QObject::connect(d->toggleSwitch, &QAbstractButton::toggled, this, [this](bool checked) {
        Q_EMIT toggleSwitchToggled(checked);
    });

    QObject::connect(&ApplicationHost::instance(), &ApplicationHost::iconsChanged, this, [this]() {
        Q_D(HeaderWidget);
        d->refreshLockPixmap();
    });
    QObject::connect(
        &ApplicationHost::instance(), &ApplicationHost::uiScaleChanged, this, [this]() {
            Q_D(HeaderWidget);
            const int iconSize
                = ApplicationHost::instance().pm(ApplicationHost::PixelMetric::IconSize);
            d->toggleSwitch->setIconSize(QSize(iconSize, iconSize));
            d->refreshLockPixmap();
            setMinimumHeight(
                ApplicationHost::instance().pm(ApplicationHost::PixelMetric::HeaderHeight));
        });
}

HeaderWidget::~HeaderWidget() = default;

QString HeaderWidget::title() const
{
    Q_D(const HeaderWidget);
    return d->titleLabel->text();
}

void HeaderWidget::setTitle(const QString& title)
{
    Q_D(HeaderWidget);
    if (d->titleLabel->text() == title) {
        return;
    }
    d->titleLabel->setText(title);
    d->titleLabel->setVisible(!title.isEmpty());
}

void HeaderWidget::setShowToggleSwitch(bool show)
{
    Q_D(HeaderWidget);
    d->toggleSwitch->setVisible(show);
    d->toggleSwitch->setEnabled(true);
    d->applySectionEnabled();
}

bool HeaderWidget::showToggleSwitch() const
{
    Q_D(const HeaderWidget);
    return d->toggleSwitch->isVisible();
}

bool HeaderWidget::toggleSwitchChecked() const
{
    Q_D(const HeaderWidget);
    return d->toggleSwitch->isChecked();
}

void HeaderWidget::setToggleSwitchChecked(bool checked)
{
    Q_D(HeaderWidget);
    d->toggleSwitch->setChecked(checked);
}

void HeaderWidget::setShowLockIcon(bool show)
{
    Q_D(HeaderWidget);
    d->lockIconLabel->setVisible(show);
    d->applySectionEnabled();
}

bool HeaderWidget::showLockIcon() const
{
    Q_D(const HeaderWidget);
    return d->lockIconLabel->isVisible();
}

void HeaderWidget::addTrailingWidget(QWidget* widget, int stretch, Qt::Alignment alignment)
{
    Q_D(HeaderWidget);
    d->trailingLayout->addWidget(widget, stretch, alignment);
}

void HeaderWidget::addTrailingSpacing(int size)
{
    Q_D(HeaderWidget);
    d->trailingLayout->addSpacing(size);
}

void HeaderWidget::setSectionEnabled(bool enabled)
{
    Q_D(HeaderWidget);
    if (d->sectionEnabled == enabled) {
        return;
    }
    d->sectionEnabled = enabled;
    d->applySectionEnabled();
    update();
}

bool HeaderWidget::isSectionEnabled() const
{
    Q_D(const HeaderWidget);
    return d->sectionEnabled;
}

void HeaderWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QStylePainter painter(this);

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    using HeaderOpt = QStyleOptionHeaderV2;
#else
    using HeaderOpt = QStyleOptionHeader;
#endif
    HeaderOpt opt;
    opt.initFrom(this);

    Q_D(const HeaderWidget);

    opt.position = HeaderOpt::SectionPosition::Middle;
    opt.orientation = Qt::Horizontal;
    opt.state = QStyle::State_None | QStyle::State_Raised | QStyle::State_Horizontal;
    opt.section = 0;

    // adjust the rect to not draw the right border
    opt.rect.adjust(-1, 0, 1, 0);

    if (isEnabled() && d->sectionEnabled) {
        opt.state |= QStyle::State_Enabled;
        if (isActiveWindow()) {
            opt.state |= QStyle::State_Active;
        }
    }

    // Panel chrome only; title text comes from \c titleLabel so we do not duplicate it here.
    opt.text.clear();
    opt.textAlignment = Qt::AlignLeft | Qt::AlignVCenter;
    painter.drawControl(QStyle::CE_Header, opt);
}

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk
