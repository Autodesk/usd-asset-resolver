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
//

#include <AdskUsdAssetResolverExtensions/ApplicationHost.h>

#include <qapplication.h>
#include <qboxlayout.h>
#include <qfiledialog.h>
#include <qgroupbox.h>
#include <qmessagebox.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

ApplicationHost* instancePtr = nullptr;

ApplicationHost::ApplicationHost(QObject* parent)
    : QObject(parent)
{
}

ApplicationHost::~ApplicationHost()
{
    if (instancePtr == this) {
        instancePtr = nullptr;
    }
}

ApplicationHost& ApplicationHost::instance()
{
    if (!instancePtr) {
        instancePtr = new ApplicationHost(qApp);
    }
    return *instancePtr;
}

void ApplicationHost::injectInstance(ApplicationHost* host)
{
    if (instancePtr) {
        delete instancePtr;
    }
    instancePtr = host;
}

float ApplicationHost::uiScale() const
{
    return 1.0f; // Default implementation
}

QIcon ApplicationHost::icon(const IconName& name) const
{
    switch (name) {
    case IconName::Add: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/add");
        icon.addFile(":/AdskUsdAssetResolver/add_150");
        icon.addFile(":/AdskUsdAssetResolver/add_200");
        return icon;
    }
    case IconName::AddFolder: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/addFolder");
        icon.addFile(":/AdskUsdAssetResolver/addFolder_150");
        icon.addFile(":/AdskUsdAssetResolver/addFolder_200");
        return icon;
    }
    case IconName::OpenFile: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/browse");
        icon.addFile(":/AdskUsdAssetResolver/browse_150");
        icon.addFile(":/AdskUsdAssetResolver/browse_200");
        return icon;
    }
    case IconName::Delete: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/trash");
        icon.addFile(":/AdskUsdAssetResolver/trash_150");
        icon.addFile(":/AdskUsdAssetResolver/trash_200");
        return icon;
    }
    case IconName::MoveUp: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/moveUp");
        icon.addFile(":/AdskUsdAssetResolver/moveUp_150");
        icon.addFile(":/AdskUsdAssetResolver/moveUp_200");
        return icon;
    }
    case IconName::MoveDown: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/moveDown");
        icon.addFile(":/AdskUsdAssetResolver/moveDown_150");
        icon.addFile(":/AdskUsdAssetResolver/moveDown_200");
        return icon;
    }
    case IconName::Gripper: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/gripper");
        icon.addFile(":/AdskUsdAssetResolver/gripper_150");
        icon.addFile(":/AdskUsdAssetResolver/gripper_200");
        return icon;
    }
    case IconName::GripperActive: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/gripper_active");
        icon.addFile(":/AdskUsdAssetResolver/gripper_active_150");
        icon.addFile(":/AdskUsdAssetResolver/gripper_active_200");
        return icon;
    }
    case IconName::Lock: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/lock");
        icon.addFile(":/AdskUsdAssetResolver/lock_150");
        icon.addFile(":/AdskUsdAssetResolver/lock_200");
        return icon;
    }
    case IconName::Unresolved: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/unresolved");
        icon.addFile(":/AdskUsdAssetResolver/unresolved_150");
        icon.addFile(":/AdskUsdAssetResolver/unresolved_200");
        return icon;
    }
    case IconName::Resolved: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/resolved");
        icon.addFile(":/AdskUsdAssetResolver/resolved_150");
        icon.addFile(":/AdskUsdAssetResolver/resolved_200");
        return icon;
    }
    case IconName::UnresolvedPreview: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/unresolvedPreview");
        icon.addFile(":/AdskUsdAssetResolver/unresolvedPreview_150");
        icon.addFile(":/AdskUsdAssetResolver/unresolvedPreview_200");
        return icon;
    }
    case IconName::ResolvedPreview: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/resolvedPreview");
        icon.addFile(":/AdskUsdAssetResolver/resolvedPreview_150");
        icon.addFile(":/AdskUsdAssetResolver/resolvedPreview_200");
        return icon;
    }
    case IconName::ToggleOff: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/toggle_off");
        icon.addFile(":/AdskUsdAssetResolver/toggle_off_150");
        icon.addFile(":/AdskUsdAssetResolver/toggle_off_200");
        return icon;
    }
    case IconName::ToggleOn: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/toggle_on");
        icon.addFile(":/AdskUsdAssetResolver/toggle_on_150");
        icon.addFile(":/AdskUsdAssetResolver/toggle_on_200");
        return icon;
    }
    case IconName::Refresh: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/refresh");
        icon.addFile(":/AdskUsdAssetResolver/refresh_150");
        icon.addFile(":/AdskUsdAssetResolver/refresh_200");
        return icon;
    }
    case IconName::RefreshHover: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/refresh_hover");
        icon.addFile(":/AdskUsdAssetResolver/refresh_hover_150");
        icon.addFile(":/AdskUsdAssetResolver/refresh_hover_200");
        return icon;
    }
    case IconName::ClearText: {
        QIcon icon;
        icon.addFile(":/AdskUsdAssetResolver/clearText");
        icon.addFile(":/AdskUsdAssetResolver/clearText_150");
        icon.addFile(":/AdskUsdAssetResolver/clearText_200");
        return icon;
    }
    default: return QIcon();
    }
}

QColor ApplicationHost::themeColor(const ThemeColors& color) const
{
    switch (color) {
    case ThemeColors::ListBorder: return QColor(Qt::GlobalColor::black); // Default implementation
    case ThemeColors::InfoBarAccentWithChange: return QColor(231, 144, 72); // #E79048, Orange
    case ThemeColors::InfoBarAccentNoChange: return QColor(128, 128, 128);  // Grey
    default: return QColor();
    }
}

int ApplicationHost::pm(const PixelMetric& metric) const
{
    // in a real implementation, these would be scaled by uiScale()
    switch (metric) {
    case PixelMetric::TinyPadding: return 2;             // Default implementation
    case PixelMetric::ResizableActiveAreaSize: return 8; // Default implementation
    case PixelMetric::ResizableContentMargin: return 4;  // Default implementation
    case PixelMetric::IconSize: return 20;               // Default implementation
    case PixelMetric::ItemHeight: return 24;             // Default implementation
    case PixelMetric::HeaderHeight: return 28;           // Default implementation
    default: return 0;
    }
};

QWidget*
ApplicationHost::wrapWithCollapseable(const QString& title, QWidget* content, bool open) const
{
    Q_UNUSED(open);

    QGroupBox*   groupBox = new QGroupBox(title);
    QVBoxLayout* layout = new QVBoxLayout(groupBox);
    layout->addWidget(content);
    groupBox->setLayout(layout);
    return groupBox;
}

QVariant ApplicationHost::loadPersistentData(const QString& group, const QString& key) const
{
    Q_UNUSED(group);
    Q_UNUSED(key);
    return QVariant();
}

void ApplicationHost::savePersistentData(
    const QString&  group,
    const QString&  key,
    const QVariant& value) const
{
    Q_UNUSED(group);
    Q_UNUSED(key);
    Q_UNUSED(value);
    // Default implementation does nothing
}

QString ApplicationHost::getUsdFileFilters() const
{
    // Default implementation returns a filter for USD files
    return tr("All USD Files (*.usd *.usda *.usdc);;All Files (*.*)");
}

QString ApplicationHost::getOpenFileName(
    QWidget*       parent,
    const QString& caption,
    const QString& dir,
    const QString& filter) const
{
    // A default implementation using QFileDialog
    QString filePath = QFileDialog::getOpenFileName(parent, caption, dir, filter);
    return filePath;
}

QString ApplicationHost::getExistingDirectory(
    QWidget*             parent,
    const QString&       caption,
    const QString&       dir,
    QFileDialog::Options options) const
{
    // A default implementation using QFileDialog
    QString pickedDir = QFileDialog::getExistingDirectory(parent, caption, dir, options);
    return pickedDir;
}

void ApplicationHost::showHelp(QWidget* parent) const
{
    QMessageBox::information(
        parent,
        tr("Help on USD Path Editor"),
        tr("USD Path Editor\n\n"
           "This dialog allows you to view resolved asset paths and edit global settings for "
           "the USD Asset Resolver."));
}

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk
