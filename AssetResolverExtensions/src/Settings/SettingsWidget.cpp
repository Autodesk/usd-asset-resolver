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

#include "ui_SettingsWidget.h"

#include <AdskUsdAssetResolver/ContextDataRegistry.h>
#include <AdskUsdAssetResolverExtensions/ApplicationHost.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsManagement.h>
#include <AdskUsdAssetResolverExtensions/Settings/HeaderWidget.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsWidget.h>

#include <filesystem>
#include <functional>

#include <qaction.h>
#include <qapplication.h>
#include <qboxlayout.h>
#include <qcheckbox.h>
#include <qdrag.h>
#include <qevent.h>
#include <qfontmetrics.h>
#include <qheaderview.h>
#include <qlabel.h>
#include <qlineedit.h>
#include <qlistview.h>
#include <qlistwidget.h>
#include <qmimedata.h>
#include <qpainter.h>
#include <qpointer.h>
#include <qscrollarea.h>
#include <qscrollbar.h>
#include <qsplitter.h>
#include <qstackedwidget.h>
#include <qstringlistmodel.h>
#include <qstyleditemdelegate.h>
#include <qstyleoption.h>
#include <qtableview.h>
#include <qtimer.h>
#include <qtoolbutton.h>

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

// Tool button that draws only the icon (via style); no background so the parent row's background
// shows through.
class TransparentIconButton : public QToolButton
{
public:
    using QToolButton::QToolButton;

    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event);
        if (icon().isNull()) {
            return;
        }
        QStyleOptionToolButton opt;
        initStyleOption(&opt);
        opt.state &= ~QStyle::State_MouseOver; // no hover highlight on icon
        QPainter p(this);
        style()->drawControl(QStyle::CE_ToolButtonLabel, &opt, &p, this);
    }
};

class ListPanel : public QWidget
{
public:
    ListPanel(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        const auto& host = ApplicationHost::instance();
        const auto  update_me = [this]() { this->update(); };
        connect(&host, &ApplicationHost::themeColorsChanged, this, update_me);
        connect(&host, &ApplicationHost::uiScaleChanged, this, update_me);
    }

    void paintEvent(QPaintEvent* event) override
    {
        const auto& host = ApplicationHost::instance();
        QPainter    painter(this);
        painter.setPen(host.themeColor(ApplicationHost::ThemeColors::ListBorder));
        QRect     r = rect();
        const int tiny_padding = host.pm(ApplicationHost::PixelMetric::TinyPadding);
        r.adjust(tiny_padding, 0, -(tiny_padding + 1), -1);
        painter.drawRect(r);
    }
};

class SearchPathsListView : public QListView
{
public:
    explicit SearchPathsListView(QWidget* parent = nullptr)
        : QListView(parent)
    {
    }

    void paintEvent(QPaintEvent* e) override
    {
        QListView::paintEvent(e);
        if (model() && model()->rowCount(rootIndex()) > 0) {
            return;
        }
        // The view is empty.
        QPainter p(this->viewport());
        p.drawText(rect(), Qt::AlignCenter, tr("No paths"));
    }
};

class StringListModel : public QStringListModel
{
public:
    StringListModel(QObject* parent = nullptr)
        : QStringListModel(parent)
    {
    }
    StringListModel(const QStringList& strings, QObject* parent = nullptr)
        : QStringListModel(strings, parent)
    {
    }

    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        Qt::ItemFlags f = QStringListModel::flags(index);
        if (index.isValid()) {
            // cannot drop on items - only between them
            f.setFlag(Qt::ItemFlag::ItemIsDropEnabled, false);
        }
        return f;
    }
};

// Single row for the widget-per-row user paths list: gripper, path (label or line edit), browse,
// delete.
class UserPathRowWidget : public QWidget
{
public:
    explicit UserPathRowWidget(const QString& path, QWidget* parent = nullptr)
        : QWidget(parent)
    {
        const auto& host = ApplicationHost::instance();
        const int   itemHeight = host.pm(ApplicationHost::PixelMetric::ItemHeight);
        const int   tinyPadding = host.pm(ApplicationHost::PixelMetric::TinyPadding);
        const int   iconBox = host.pm(ApplicationHost::PixelMetric::IconSize);
        const int   iconSize = iconBox - tinyPadding * 2;

        setFixedHeight(itemHeight);
        setMinimumWidth(0);
        setMouseTracking(true);
        setAutoFillBackground(true);
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, tinyPadding, 0);
        layout->setSpacing(tinyPadding);
        layout->setAlignment(Qt::AlignVCenter);

        // Gripper (drag handle)
        m_gripper = new TransparentIconButton(this);
        m_gripper->setIcon(host.icon(ApplicationHost::IconName::Gripper));
        m_gripper->setIconSize(QSize(iconSize, iconSize));
        m_gripper->setFixedSize(iconBox, iconBox);
        m_gripper->setToolButtonStyle(Qt::ToolButtonIconOnly);
        m_gripper->setFocusPolicy(Qt::NoFocus);
        m_gripper->setCursor(Qt::SizeVerCursor);
        m_gripper->installEventFilter(this);
        layout->addWidget(m_gripper);

        // Path: label when viewing (elided to fit), line edit when editing
        m_fullPath = path;
        m_pathLabel = new QLabel(this);
        m_pathLabel->setMinimumWidth(0);
        m_pathLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        m_pathLabel->setMouseTracking(true);
        m_pathLabel->installEventFilter(this);
        layout->addWidget(m_pathLabel, 1);

        m_pathEdit = new QLineEdit(this);
        m_pathEdit->setObjectName("lineEdit");
        m_pathEdit->setFixedHeight(itemHeight - tinyPadding * 2);
        m_pathEdit->setMinimumWidth(0);
        m_pathEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        m_pathEdit->hide();
        connect(m_pathEdit, &QLineEdit::editingFinished, this, &UserPathRowWidget::commitEdit);
        connect(m_pathEdit, &QLineEdit::returnPressed, this, &UserPathRowWidget::commitEdit);
        layout->addWidget(m_pathEdit, 1);

        // Browse
        m_browseButton = new TransparentIconButton(this);
        m_browseButton->setIcon(host.icon(ApplicationHost::IconName::OpenFile));
        m_browseButton->setIconSize(QSize(iconSize, iconSize));
        m_browseButton->setFixedSize(iconBox, iconBox);
        m_browseButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
        m_browseButton->setFocusPolicy(Qt::NoFocus);
        m_browseButton->setToolTip(tr("Browse for directory"));
        connect(m_browseButton, &QToolButton::clicked, this, &UserPathRowWidget::onBrowse);
        m_browseButton->installEventFilter(this);
        m_browseButton->hide();
        layout->addWidget(m_browseButton);

        // Delete
        m_deleteButton = new TransparentIconButton(this);
        m_deleteButton->setIcon(host.icon(ApplicationHost::IconName::Delete));
        m_deleteButton->setIconSize(QSize(iconSize, iconSize));
        m_deleteButton->setFixedSize(iconBox, iconBox);
        m_deleteButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
        m_deleteButton->setFocusPolicy(Qt::NoFocus);
        m_deleteButton->setToolTip(tr("Remove path"));
        connect(m_deleteButton, &QToolButton::clicked, this, &UserPathRowWidget::onDelete);
        m_deleteButton->hide();
        layout->addWidget(m_deleteButton);

        updateElidedLabel();
    }

    QString path() const { return m_pathEdit->isVisible() ? m_pathEdit->text() : m_fullPath; }

    void setPath(const QString& p)
    {
        m_fullPath = p;
        m_pathEdit->setText(p);
        updateElidedLabel();
    }

    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        updateElidedLabel();
    }

    void startEditing()
    {
        m_pathLabel->hide();
        m_pathEdit->setText(m_fullPath);
        m_pathEdit->selectAll();
        m_pathEdit->show();
        m_pathEdit->setFocus();
        updateActionButtonsVisibility();
    }

    bool isEditing() const { return m_pathEdit->isVisible(); }

    QToolButton* gripperButton() const { return m_gripper; }

    void paintEvent(QPaintEvent* event) override
    {
        QStyleOptionViewItem opt;
        opt.initFrom(this);
        opt.rect = rect();
        opt.state = QStyle::State_Enabled;
        if (underMouse()) {
            opt.state |= QStyle::State_MouseOver;
        }
        QPainter p(this);
        style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, &p, this);
        QWidget::paintEvent(event);
    }

    void enterEvent(QEnterEvent* event) override
    {
        QWidget::enterEvent(event);
        updateActionButtonsVisibility();
        update();
    }

    void leaveEvent(QEvent* event) override
    {
        QWidget::leaveEvent(event);
        updateActionButtonsVisibility();
        update();
    }

    std::function<void(const QString&)>     m_pathChangedCallback;
    std::function<void()>                   m_deleteRequestedCallback;
    std::function<void(UserPathRowWidget*)> m_dragStartedCallback;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == m_pathLabel && event->type() == QEvent::MouseButtonDblClick) {
            startEditing();
            return true;
        }
        // Clicking Browse moves focus off the line edit, which emits editingFinished before
        // onBrowse(). Empty text would otherwise commit as "delete row". Mark the press so
        // commitEdit skips delete when the user intended to open the directory dialog.
        if (watched == m_browseButton && event->type() == QEvent::MouseButtonPress) {
            m_browseMousePressPending = true;
        }
        if (watched == m_gripper) {
            if (event->type() == QEvent::MouseButtonPress) {
                QMouseEvent* me = static_cast<QMouseEvent*>(event);
                m_dragStartPos = me->pos();
                m_dragStarted = false;
            } else if (event->type() == QEvent::MouseMove) {
                QMouseEvent* me = static_cast<QMouseEvent*>(event);
                if (!m_dragStarted && (me->buttons() & Qt::LeftButton)
                    && (me->pos() - m_dragStartPos).manhattanLength()
                        > QApplication::startDragDistance()) {
                    m_dragStarted = true;
                    if (m_dragStartedCallback)
                        m_dragStartedCallback(this);
                }
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private Q_SLOTS:
    void commitEdit()
    {
        if (!m_pathEdit->isVisible()) {
            return;
        }
        QString text = m_pathEdit->text().trimmed();
        if (!text.isEmpty()) {
            m_browseMousePressPending = false;
        }
        m_pathEdit->hide();
        m_fullPath = text;
        m_pathLabel->show();
        updateElidedLabel();
        if (text.isEmpty() && m_deleteRequestedCallback) {
            // Defer delete so MouseButtonPress on Browse (which may arrive after editingFinished)
            // can set m_browseMousePressPending before we remove the row.
            QPointer<UserPathRowWidget> self(this);
            QTimer::singleShot(0, this, [self]() {
                if (!self) {
                    return;
                }
                if (self->m_browseMousePressPending) {
                    self->m_browseMousePressPending = false;
                    return;
                }
                if (self->m_deleteRequestedCallback) {
                    self->m_deleteRequestedCallback();
                }
            });
        } else if (m_pathChangedCallback) {
            m_pathChangedCallback(text);
        }
    }

    void onBrowse()
    {
        m_browseMousePressPending = false;
        QString dir = ApplicationHost::instance().getExistingDirectory(
            this,
            tr("Select Directory"),
            m_fullPath,
            QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
        if (!dir.isEmpty()) {
            m_fullPath = dir;
            m_pathEdit->setText(dir);
            updateElidedLabel();
            if (m_pathChangedCallback)
                m_pathChangedCallback(dir);
        } else {
            // If user cancels, return to editing so the user can type or browse again.
            // Defer until after the dialog has fully closed so focus lands on the line edit.
            QPointer<UserPathRowWidget> self(this);
            QTimer::singleShot(0, this, [self]() {
                if (!self)
                    return;
                self->startEditing();
            });
        }
    }

    void onDelete()
    {
        if (m_deleteRequestedCallback) {
            m_deleteRequestedCallback();
        }
    }

    void updateActionButtonsVisibility()
    {
        const bool show = underMouse() || isEditing();
        m_browseButton->setVisible(show);
        m_deleteButton->setVisible(show);
        if (QLayout* l = layout()) {
            l->activate();
        }
        updateElidedLabel();
    }

    void updateElidedLabel()
    {
        const int w = m_pathLabel->width();
        if (w <= 0 || !m_pathLabel->isVisible()) {
            m_pathLabel->setText(m_fullPath);
            return;
        }
        const QString elided
            = m_pathLabel->fontMetrics().elidedText(m_fullPath, Qt::TextElideMode::ElideMiddle, w);
        m_pathLabel->setText(elided);
    }

    void showEvent(QShowEvent* event) override
    {
        QWidget::showEvent(event);
        updateElidedLabel();
    }

private:
    QToolButton* m_gripper = nullptr;
    QLabel*      m_pathLabel = nullptr;
    QLineEdit*   m_pathEdit = nullptr;
    QToolButton* m_browseButton = nullptr;
    QToolButton* m_deleteButton = nullptr;
    QString      m_fullPath;
    QPoint       m_dragStartPos;
    bool         m_dragStarted = false;
    bool         m_browseMousePressPending = false;
};

// Placeholder shown when there are no paths: fills the area and centers "No paths" (like
// QListView).
class UserPathsEmptyPlaceholder : public QWidget
{
public:
    explicit UserPathsEmptyPlaceholder(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        m_label = new QLabel(tr("No paths"), this);
        m_label->setAlignment(Qt::AlignCenter);
        layout->addStretch(1);
        layout->addWidget(m_label, 0, Qt::AlignCenter);
        layout->addStretch(1);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAutoFillBackground(true);
    }

    void paintEvent(QPaintEvent* event) override
    {
        QStyleOptionViewItem opt;
        opt.initFrom(this);
        opt.rect = rect();
        opt.state = QStyle::State_Enabled;
        QPainter p(this);
        style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &opt, &p, this);
        QWidget::paintEvent(event);
    }

private:
    QLabel* m_label = nullptr;
};

// Container of UserPathRowWidgets with reorder-by-drag; used inside a QScrollArea for the user
// paths list. Uses a QStackedWidget: page 0 = centered "No paths" placeholder (fills viewport),
// page 1 = list of rows (top-aligned).
class UserPathsListContent : public QWidget
{
public:
    explicit UserPathsListContent(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setAcceptDrops(true);
        setMinimumWidth(0);
        auto* mainLayout = new QVBoxLayout(this);
        mainLayout->setContentsMargins(0, 0, 0, 0);
        m_stackedWidget = new QStackedWidget(this);
        m_emptyPlaceholder = new UserPathsEmptyPlaceholder(this);
        m_listPage = new QWidget(this);
        m_listPage->setMinimumWidth(0);
        m_layout = new QVBoxLayout(m_listPage);
        m_layout->setContentsMargins(1, 0, 1, 1);
        m_layout->setSpacing(0);
        m_layout->setAlignment(Qt::AlignTop);
        m_stackedWidget->addWidget(m_emptyPlaceholder);
        m_stackedWidget->addWidget(m_listPage);
        m_stackedWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        mainLayout->addWidget(m_stackedWidget);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setListPalette(const QPalette& pal)
    {
        setPalette(pal);
        if (m_listPage) {
            m_listPage->setAutoFillBackground(true);
            m_listPage->setBackgroundRole(QPalette::Base);
            m_listPage->setPalette(pal);
        }
        if (m_emptyPlaceholder) {
            m_emptyPlaceholder->setPalette(pal);
        }
        for (int i = 0; i < m_layout->count(); ++i) {
            if (auto* row = dynamic_cast<UserPathRowWidget*>(m_layout->itemAt(i)->widget()))
                row->setPalette(pal);
        }
    }

    QStringList paths() const
    {
        QStringList list;
        if (m_layout->count() == 0) {
            return list;
        }
        for (int i = 0; i < m_layout->count(); ++i) {
            QWidget* w = m_layout->itemAt(i)->widget();
            if (auto* row = dynamic_cast<UserPathRowWidget*>(w)) {
                list.append(row->path());
            }
        }
        return list;
    }

    void setPaths(const QStringList& paths)
    {
        clearRows();
        for (const QString& path : paths) {
            appendRow(path, false);
        }
        updateEmptyPlaceholder();
    }

    UserPathRowWidget* appendRow(const QString& path, bool ensureVisible = true)
    {
        auto* row = new UserPathRowWidget(path, m_listPage);
        row->setPalette(palette());
        row->setBackgroundRole(QPalette::Base);
        row->m_pathChangedCallback = [this](const QString&) { emitPathsChanged(); };
        row->m_deleteRequestedCallback = [this, row]() { removeRow(row); };
        row->m_dragStartedCallback = [this](UserPathRowWidget* r) { startDragForRow(r); };
        m_layout->addWidget(row);
        updateEmptyPlaceholder();
        if (ensureVisible) {
            QPointer<UserPathRowWidget> rowGuard(row);
            QTimer::singleShot(0, this, [this, rowGuard]() {
                if (rowGuard) {
                    ensureRowVisible(rowGuard);
                }
            });
        }
        return row;
    }

    void ensureRowVisible(UserPathRowWidget* row)
    {
        if (!row) {
            return;
        }
        QWidget*     vp = parentWidget();
        QScrollArea* scrollArea = vp ? qobject_cast<QScrollArea*>(vp->parentWidget()) : nullptr;
        if (!scrollArea) {
            return;
        }
        QScrollBar* sb = scrollArea->verticalScrollBar();
        if (!sb) {
            return;
        }
        const int idx = indexOfRow(row);
        if (idx < 0) {
            return;
        }
        if (idx == rowCount() - 1) {
            // New row at end: force layout/geometry update so scroll bar range is correct, then
            // scroll to bottom
            updateGeometry();
            if (QLayout* l = m_listPage->layout()) {
                l->activate();
            }
            QApplication::processEvents(QEventLoop::ProcessEventsFlag::ExcludeUserInputEvents);
            sb->setValue(sb->maximum());
            return;
        }
        const int rowH = row->height();
        const int rowY = m_listPage->mapTo(this, QPoint(0, 0)).y() + idx * rowH;
        sb->setValue(qBound(0, rowY, sb->maximum()));
    }

    void removeRow(UserPathRowWidget* row)
    {
        if (indexOfRow(row) < 0) {
            return;
        }
        m_layout->removeWidget(row);
        row->deleteLater();
        updateEmptyPlaceholder();
        emitPathsChanged();
    }

    std::function<void(const QStringList&)> pathsChangedCallback;

    int indexOfRow(UserPathRowWidget* row) const
    {
        if (m_layout->count() == 0) {
            return -1;
        }
        for (int i = 0; i < m_layout->count(); ++i) {
            if (m_layout->itemAt(i)->widget() == row) {
                return i;
            }
        }
        return -1;
    }

    int rowCount() const
    {
        if (m_layout->count() == 0) {
            return 0;
        }
        int n = 0;
        for (int i = 0; i < m_layout->count(); ++i) {
            if (dynamic_cast<UserPathRowWidget*>(m_layout->itemAt(i)->widget())) {
                ++n;
            }
        }
        return n;
    }

    void insertRow(int index, UserPathRowWidget* row)
    {
        m_layout->insertWidget(index, row);
        emitPathsChanged();
    }

protected:
    void dragEnterEvent(QDragEnterEvent* event) override
    {
        if (event->mimeData()->hasFormat(mimeFormat())) {
            event->acceptProposedAction();
        }
    }

    void dragMoveEvent(QDragMoveEvent* event) override
    {
        if (event->mimeData()->hasFormat(mimeFormat())) {
            event->acceptProposedAction();
        }
    }

    void dropEvent(QDropEvent* event) override
    {
        if (!event->mimeData()->hasFormat(mimeFormat())) {
            return;
        }
        event->acceptProposedAction();
        const qulonglong ptr = event->mimeData()->data(mimeFormat()).toULongLong();
        auto*            sourceRow = reinterpret_cast<UserPathRowWidget*>(ptr);
        if (!sourceRow || indexOfRow(sourceRow) < 0) {
            return;
        }
        if (m_layout->count() == 0) {
            return;
        }
        const int from = indexOfRow(sourceRow);
        // event->pos() is in this (content) widget coords; row geometries are in m_listPage coords
        const QPoint posInList = m_listPage->mapFrom(this, event->pos());
        int          to = 0;
        for (int i = 0; i < m_layout->count(); ++i) {
            QWidget* w = m_layout->itemAt(i)->widget();
            if (!w) {
                continue;
            }
            QRect r = w->geometry();
            if (posInList.y() < r.top() + r.height() / 2) {
                to = i;
                break;
            }
            to = i + 1;
        }
        if (to == from || to == from + 1) {
            return;
        }
        m_layout->removeWidget(sourceRow);
        // After removeWidget, indices shift: if to > from, insert at to-1
        const int insertIndex = (to > from) ? to - 1 : to;
        m_layout->insertWidget(insertIndex, sourceRow);
        emitPathsChanged();
    }

private:
    static QString mimeFormat() { return QStringLiteral("application/x-usd-userpath-row"); }

    void clearRows()
    {
        if (m_layout->count() == 0) {
            return;
        }
        for (int i = m_layout->count() - 1; i >= 0; --i) {
            QWidget* w = m_layout->itemAt(i)->widget();
            if (dynamic_cast<UserPathRowWidget*>(w)) {
                m_layout->removeWidget(w);
                w->deleteLater();
            }
        }
    }

    void updateEmptyPlaceholder()
    {
        if (rowCount() == 0) {
            m_stackedWidget->setCurrentIndex(0);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        } else {
            m_stackedWidget->setCurrentIndex(1);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        }
    }

    void startDragForRow(UserPathRowWidget* row)
    {
        auto* drag = new QDrag(this);
        auto* mime = new QMimeData;
        mime->setData(mimeFormat(), QByteArray::number(reinterpret_cast<qulonglong>(row)));
        drag->setMimeData(mime);
        drag->exec(Qt::MoveAction);
    }

    void emitPathsChanged()
    {
        if (pathsChangedCallback) {
            pathsChangedCallback(paths());
        }
    }

    QStackedWidget*            m_stackedWidget = nullptr;
    UserPathsEmptyPlaceholder* m_emptyPlaceholder = nullptr;
    QWidget*                   m_listPage = nullptr;
    QVBoxLayout*               m_layout = nullptr;
};

// Keeps a scroll area's content widget width in sync with the viewport so rows fill the width.
class ViewportWidthSync : public QObject
{
public:
    ViewportWidthSync(QScrollArea* scrollArea, QWidget* content, QObject* parent = nullptr)
        : QObject(parent)
        , m_scrollArea(scrollArea)
        , m_content(content)
    {
        sync();
        if (QWidget* vp = scrollArea->viewport()) {
            vp->installEventFilter(this);
        }
        QTimer::singleShot(0, this, [this]() { sync(); });
    }

    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (event->type() == QEvent::Resize) {
            QTimer::singleShot(0, this, [this]() { sync(); });
        }
        return QObject::eventFilter(obj, event);
    }

private:
    void sync()
    {
        if (!m_scrollArea || !m_content || !m_scrollArea->viewport()) {
            return;
        }
        const int w = m_scrollArea->viewport()->width();
        m_content->setMinimumWidth(w);
        m_content->setMaximumWidth(w);
    }

    QPointer<QScrollArea> m_scrollArea;
    QPointer<QWidget>     m_content;
};

// Read-only delegate for data set's search path lists (consistent row height, default paint).
class ListPanelItemDelegate : public QStyledItemDelegate
{
public:
    explicit ListPanelItemDelegate(QListView* parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(ApplicationHost::instance().pm(ApplicationHost::PixelMetric::ItemHeight));
        return size;
    }
};

// Delegate for mapping pairs table with middle elision on column 1
class MappingPairsItemDelegate : public QStyledItemDelegate
{
public:
    explicit MappingPairsItemDelegate(QTableView* parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        // Apply middle elision to column 1 (Value column)
        if (index.column() == 1) {
            option->textElideMode = Qt::ElideMiddle;
        }
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(ApplicationHost::instance().pm(ApplicationHost::PixelMetric::ItemHeight));
        return size;
    }
};

class MappingPairsTableView : public QTableView
{
public:
    explicit MappingPairsTableView(QWidget* parent = nullptr)
        : QTableView(parent)
    {
    }

    void paintEvent(QPaintEvent* e) override
    {
        QTableView::paintEvent(e);
        if (model() && model()->rowCount(rootIndex()) > 0) {
            return;
        }
        // The view is empty.
        QPainter p(this->viewport());
        p.drawText(rect(), Qt::AlignCenter, tr("No pairs defined"));
    }
};

class MappingPairsTableModel : public QAbstractTableModel
{
public:
    MappingPairsTableModel(
        QObject*               parent = nullptr,
        const ContextDataType& type = ContextDataType::TOKEN)
        : QAbstractTableModel(parent)
        , m_type(type)
    {
    }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        if (parent.isValid()) {
            return 0;
        }
        return static_cast<int>(m_mappingPairs.size());
    }

    int columnCount(const QModelIndex& parent = QModelIndex()) const override
    {
        if (parent.isValid()) {
            return 0;
        }
        return 2; // name, value
    }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role == Qt::DisplayRole && orientation == Qt::Horizontal) {
            switch (section) {
            case 0: {
                switch (m_type) {
                case ContextDataType::TOKEN: return "Token";
                case ContextDataType::REGEX: return "Expression";
                case ContextDataType::REMAPPING: return "Key";
                default: break;
                }
                break;
            }
            case 1: return "Value";
            }
        }
        return QAbstractTableModel::headerData(section, orientation, role);
    }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override
    {
        if (!index.isValid() || index.row() >= static_cast<int>(m_mappingPairs.size())
            || index.column() < 0 || index.column() > 1) {
            return {};
        }
        const auto& pairs = m_mappingPairs[static_cast<size_t>(index.row())];
        if (role == Qt::DisplayRole) {
            QString str = (index.column() == 0) ? QString::fromStdString(pairs.first)
                                                : QString::fromStdString(pairs.second);

            // Replace control characters with visible escape sequences
            QString displayStr;
            displayStr.reserve(str.size() * 2); // Reserve space for potential escaping

            for (int i = 0; i < str.size(); ++i) {
                QChar ch = str[i];
                switch (ch.unicode()) {
                case '\b': displayStr.append("\\b"); break;
                case '\t': displayStr.append("\\t"); break;
                case '\n': displayStr.append("\\n"); break;
                case '\r': displayStr.append("\\r"); break;
                case '\f': displayStr.append("\\f"); break;
                case '\v': displayStr.append("\\v"); break;
                case '\\': displayStr.append("\\\\"); break;
                case '\0': displayStr.append("\\0"); break;
                default:
                    if (ch.unicode() < 32 || ch.unicode() == 127) {
                        // Other control characters as hex
                        displayStr.append(QString("\\x%1").arg(ch.unicode(), 2, 16, QChar('0')));
                    } else {
                        displayStr.append(ch);
                    }
                    break;
                }
            }

            return displayStr;
        }
        return {};
    }

    void setMappingPairs(const std::vector<std::pair<std::string, std::string>>& mappingPairs)
    {
        beginResetModel();
        m_mappingPairs = mappingPairs;
        endResetModel();
    }

    void addRow(const std::string& name, const std::string& value)
    {
        beginInsertRows(QModelIndex(), rowCount(), rowCount());
        m_mappingPairs.emplace_back(name, value);
        endInsertRows();
    }

private:
    std::vector<std::pair<std::string, std::string>> m_mappingPairs;
    ContextDataType                                  m_type;
};

class SettingsWidgetPrivate
{
public:
    SettingsWidgetPrivate(Ui::SettingsWidget* ui)
        : m_ui(ui)
    {
    }

    std::unique_ptr<Ui::SettingsWidget> m_ui = nullptr;

    QString                    m_mappingFilePath;
    std::string                m_originalMappingFilePath;
    std::optional<ContextData> m_mappingFileContextData = std::nullopt;

    QWidget*        m_contextDataTabWidget = nullptr;
    QListWidget*    m_contextDataListWidget = nullptr;
    QStackedWidget* m_contextDataStackedWidget = nullptr;

    QSplitter* m_searchPathsSplitter = nullptr;

    QToolButton* m_userPathsFirstButton = nullptr;
    bool         m_userPathsFirst = true;

    QCheckBox*            m_userPathsOnlyCheckBox = nullptr;
    bool                  m_userPathsOnly = false;
    HeaderWidget*         m_userPathsHeader = nullptr;
    QStringList           m_userPaths;
    UserPathsListContent* m_userPathsListContent = nullptr;

    struct SearchPathsList
    {
        HeaderWidget*     searchPathsHeader = nullptr;
        QWidget*          searchPathsWidget = nullptr;
        QStringList       searchPaths;
        QStringListModel* searchPathsModel = nullptr;
    };
    std::map<std::string, SearchPathsList> m_contextDataSearchPathsListMap;

    QSplitter*              m_tokensSplitter = nullptr;
    HeaderWidget*           m_projectTokensHeader = nullptr;
    QWidget*                m_projectTokensWidget = nullptr;
    MappingPairsTableView*  m_projectTokensTableView = nullptr;
    MappingPairsTableModel* m_projectTokensModel = nullptr;
    QSplitter*              m_pathMappingsSplitter = nullptr;
    QSplitter*              m_regexMappingsSplitter = nullptr;
    struct MappingPairsList
    {
        HeaderWidget*           mappingPairsHeader = nullptr;
        QWidget*                mappingPairsWidget = nullptr;
        MappingPairsTableModel* mappingPairsModel = nullptr;
    };
    std::map<std::string, MappingPairsList> m_contextDataTokensListMap;
    std::map<std::string, MappingPairsList> m_contextDataPathMappingsListMap;
    std::map<std::string, MappingPairsList> m_contextDataRegexMappingsListMap;
};

SettingsWidget::SettingsWidget(const Settings& settings, QWidget* parent)
    : QWidget(parent)
    , d_ptr(new SettingsWidgetPrivate(new Ui::SettingsWidget()))
{
    Q_D(SettingsWidget);

    d->m_ui->setupUi(this);
    const auto& host = ApplicationHost::instance();
    d->m_ui->mainLayout->setColumnMinimumWidth(0, qRound(host.uiScale() * 100.0f));

    // Add a browse action to the mapping file path line edit
    QAction* browseAction
        = new QAction(host.icon(ApplicationHost::IconName::OpenFile), tr("Browse..."), this);
    connect(&host, &ApplicationHost::iconsChanged, this, [browseAction]() {
        browseAction->setIcon(
            ApplicationHost::instance().icon(ApplicationHost::IconName::OpenFile));
    });

    browseAction->setToolTip(tr("Browse to select a mapping file that contains data to be used by "
                                "the resolver, such as search paths and tokens."));
    connect(browseAction, &QAction::triggered, this, [this, d, &host]() {
        QString startDir;
        if (!d->m_mappingFilePath.isEmpty()) {
            QFileInfo fileInfo(d->m_mappingFilePath);
            startDir = fileInfo.absoluteDir().path();
        }

        QString filePath = host.getOpenFileName(
            this, tr("Select Mapping File"), startDir, host.getUsdFileFilters());
        if (!filePath.isEmpty()) {
            if (filePath != d->m_mappingFilePath) {
                d->m_ui->mappingFilePath->setText(filePath);
                d->m_mappingFilePath = filePath;
                UpdateMappingPanelsWithMappingFileContextData();
                Q_EMIT mappingFilePathChanged(filePath);
            }
        }
    });

    connect(d->m_ui->mappingFilePath, &QLineEdit::editingFinished, this, [this, d]() {
        QString text = d->m_ui->mappingFilePath->text();
        if (text != d->m_mappingFilePath) {
            d->m_mappingFilePath = text;
            UpdateMappingPanelsWithMappingFileContextData();
            Q_EMIT mappingFilePathChanged(text);
        }
    });

    d->m_ui->mappingFilePath->addAction(browseAction, QLineEdit::ActionPosition::TrailingPosition);

    const int tiny_padding = host.pm(ApplicationHost::PixelMetric::TinyPadding);

    d->m_contextDataTabWidget = new QWidget(this);
    d->m_contextDataTabWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    QHBoxLayout* contextTabLayout = new QHBoxLayout(d->m_contextDataTabWidget);
    d->m_contextDataListWidget = new QListWidget(d->m_contextDataTabWidget);
    // Side nav: fixed-ish width, fill height; avoid Expanding horizontally so the stack gets space.
    d->m_contextDataListWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    d->m_contextDataListWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    d->m_contextDataListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    d->m_contextDataListWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    d->m_contextDataListWidget->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    d->m_contextDataListWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // add 4 items to the list widget : "search path", "tokens", "path mappings", "regex mappings"
    d->m_contextDataListWidget->addItem(new QListWidgetItem(tr("Tokens")));
    d->m_contextDataListWidget->addItem(new QListWidgetItem(tr("Path Mappings")));
    d->m_contextDataListWidget->addItem(new QListWidgetItem(tr("Regex Mappings")));
    d->m_contextDataListWidget->addItem(new QListWidgetItem(tr("Search Paths")));

    // Side nav width = widest row label + list chrome (fixed so it never steals space from the
    // stack).
    d->m_contextDataListWidget->ensurePolished();
    {
        QListWidget* const navList = d->m_contextDataListWidget;
        int                listNavWidth = navList->sizeHintForColumn(0);
        if (listNavWidth <= 0) {
            QFontMetrics fm(navList->font());
            for (int i = 0; i < navList->count(); ++i) {
                listNavWidth = qMax(listNavWidth, fm.horizontalAdvance(navList->item(i)->text()));
            }
            QStyleOptionViewItem opt;
            opt.initFrom(navList);
            listNavWidth
                += 2 * navList->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, &opt, navList);
        }
        listNavWidth += 2 * tiny_padding;
        listNavWidth += navList->style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, navList);
        navList->setFixedWidth(listNavWidth);
    }

    d->m_contextDataStackedWidget = new QStackedWidget(d->m_contextDataTabWidget);
    d->m_contextDataStackedWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // create widgets for each context data type and add it to the stacked widget
    QWidget* tokensStackedWidget = new QWidget();
    QWidget* pathMappingsStackedWidget = new QWidget();
    QWidget* regexMappingsStackedWidget = new QWidget();
    QWidget* searchPathsStackedWidget = new QWidget();

    // connect list widget selection change to stacked widget page change
    connect(
        d->m_contextDataListWidget,
        &QListWidget::currentRowChanged,
        d->m_contextDataStackedWidget,
        &QStackedWidget::setCurrentIndex);

    // User and System search paths (collapseable section)
    auto user_paths = new ListPanel(this);
    {
        auto layout = new QVBoxLayout(user_paths);
        layout->setContentsMargins(tiny_padding + 1, 0, tiny_padding + 1, 0);
        layout->setSpacing(0);

        d->m_userPathsHeader = new HeaderWidget(tr("User Paths"), user_paths);
        d->m_userPathsHeader->setToolTip(
            tr("Define your own custom search paths for the Asset Resolver."));
        layout->addWidget(d->m_userPathsHeader, 0);
        d->m_userPathsHeader->addTrailingSpacing(tiny_padding);
        auto scrollArea = new QScrollArea(user_paths);
        scrollArea->setWidgetResizable(true);
        scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scrollArea->setFrameShape(QFrame::NoFrame);
        scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

        d->m_userPathsListContent = new UserPathsListContent(user_paths);
        scrollArea->setWidget(d->m_userPathsListContent);
        new ViewportWidthSync(scrollArea, d->m_userPathsListContent, scrollArea);

        // Use the same palette and default height as ListView / ListPanelItemDelegate.
        {
            QListView listViewForPalette(this);
            listViewForPalette.hide();
            listViewForPalette.ensurePolished();
            const QPalette listPalette = listViewForPalette.palette();
            if (QWidget* vp = scrollArea->viewport()) {
                vp->setAutoFillBackground(true);
                vp->setBackgroundRole(QPalette::Base);
                vp->setPalette(listPalette);
            }
            d->m_userPathsListContent->setAutoFillBackground(true);
            d->m_userPathsListContent->setBackgroundRole(QPalette::Base);
            d->m_userPathsListContent->setListPalette(listPalette);
        }

        d->m_userPathsListContent->pathsChangedCallback = [this](const QStringList& paths) {
            Q_D(SettingsWidget);
            if (paths != d->m_userPaths) {
                d->m_userPaths = paths;
                Q_EMIT userPathsChanged(d->m_userPaths);
            }
        };

        auto addButton = new QToolButton(d->m_userPathsHeader);
        addButton->setAutoRaise(true);
        addButton->setToolTip(tr("Adds a new blank row where you can enter a custom search path."));
        addButton->setIcon(ApplicationHost::instance().icon(ApplicationHost::IconName::Add));
        addButton->setIconSize(QSize(
            host.pm(ApplicationHost::PixelMetric::IconSize),
            host.pm(ApplicationHost::PixelMetric::IconSize)));
        connect(addButton, &QToolButton::clicked, this, [this]() {
            Q_D(SettingsWidget);
            UserPathRowWidget* row = d->m_userPathsListContent->appendRow(QString());
            row->startEditing();
        });

        d->m_userPathsHeader->addTrailingWidget(addButton);
        auto addBrowseButton = new QToolButton(d->m_userPathsHeader);
        addBrowseButton->setAutoRaise(true);
        addBrowseButton->setToolTip(
            tr("Opens a file browser to select a directory and add it to the list."));
        addBrowseButton->setIcon(host.icon(ApplicationHost::IconName::AddFolder));
        addBrowseButton->setIconSize(QSize(
            host.pm(ApplicationHost::PixelMetric::IconSize),
            host.pm(ApplicationHost::PixelMetric::IconSize)));
        connect(addBrowseButton, &QToolButton::clicked, this, [this]() {
            Q_D(SettingsWidget);
            QString filePath = ApplicationHost::instance().getExistingDirectory(
                this, tr("Select User Path to Add"));
            if (!filePath.isEmpty()) {
                auto row = d->m_userPathsListContent->appendRow(filePath);
                row->m_pathChangedCallback(filePath);
            }
        });

        d->m_userPathsHeader->addTrailingWidget(addBrowseButton);

        d->m_userPathsFirstButton = new QToolButton(d->m_userPathsHeader);
        d->m_userPathsFirstButton->setAutoRaise(true);
        d->m_userPathsFirstButton->setToolTip(tr("Reorder user-defined paths to control their "
                                                 "search priority relative to registered data sets "
                                                 "and environment variable paths."));
        d->m_userPathsFirstButton->setIcon(ApplicationHost::instance().icon(
            userPathsFirst() ? ApplicationHost::IconName::MoveDown
                             : ApplicationHost::IconName::MoveUp));
        d->m_userPathsFirstButton->setIconSize(QSize(
            host.pm(ApplicationHost::PixelMetric::IconSize),
            host.pm(ApplicationHost::PixelMetric::IconSize)));
        connect(d->m_userPathsFirstButton, &QToolButton::clicked, this, [this]() {
            setUserPathsFirst(!userPathsFirst());
        });
        d->m_userPathsHeader->addTrailingWidget(d->m_userPathsFirstButton);

        auto line = new QFrame(d->m_userPathsHeader);
        line->setFrameShape(QFrame::VLine);
        d->m_userPathsHeader->addTrailingWidget(line);

        d->m_userPathsOnlyCheckBox = new QCheckBox(tr("User Paths Only"), d->m_userPathsHeader);
        d->m_userPathsOnlyCheckBox->setToolTip(tr(
            "Enable this option to restrict the Asset Resolver to search only within user-defined "
            "paths. When on, paths from registered data sets and environment variables are "
            "ignored."));
        connect(d->m_userPathsOnlyCheckBox, &QCheckBox::toggled, this, [this](bool checked) {
            setUserPathsOnly(checked);
        });
        d->m_userPathsHeader->addTrailingWidget(d->m_userPathsOnlyCheckBox);

        layout->addWidget(scrollArea, 1);
    }

    d->m_searchPathsSplitter = new QSplitter(Qt::Orientation::Vertical);
    d->m_searchPathsSplitter->setChildrenCollapsible(false);
    d->m_searchPathsSplitter->setHandleWidth(tiny_padding * 8);

    d->m_searchPathsSplitter->addWidget(user_paths);
    auto searchPathsContainerLayout = new QVBoxLayout(searchPathsStackedWidget);
    searchPathsContainerLayout->setContentsMargins(0, 0, 0, 0);
    searchPathsContainerLayout->setSpacing(0);

    auto resolvesLabel = new QLabel(tr("Resolves from top to bottom"), searchPathsStackedWidget);
    resolvesLabel->setDisabled(true); // disabling lighten the text color
    const int resolvesSpacing = host.pm(ApplicationHost::PixelMetric::ResizableActiveAreaSize);
    searchPathsContainerLayout->addSpacing(resolvesSpacing);
    searchPathsContainerLayout->addWidget(resolvesLabel, 0);
    searchPathsContainerLayout->addSpacing(resolvesSpacing);
    searchPathsContainerLayout->addWidget(d->m_searchPathsSplitter, 1);

    // Stack page order must match contextDataListWidget row order: Tokens, ..., Search Paths
    d->m_contextDataStackedWidget->insertWidget(3, searchPathsStackedWidget);

    d->m_tokensSplitter = new QSplitter(Qt::Orientation::Vertical);
    d->m_tokensSplitter->setChildrenCollapsible(false);
    d->m_tokensSplitter->setHandleWidth(tiny_padding * 8);
    auto tokensContainerLayout = new QVBoxLayout(tokensStackedWidget);
    tokensContainerLayout->setContentsMargins(0, 0, 0, 0);
    auto resolvesTokenLabel = new QLabel(tr("Resolves from top to bottom"), tokensStackedWidget);
    resolvesTokenLabel->setDisabled(true); // disabling lighten the text color
    tokensContainerLayout->addSpacing(resolvesSpacing);
    tokensContainerLayout->addWidget(resolvesTokenLabel, 0);
    tokensContainerLayout->addSpacing(resolvesSpacing);
    tokensContainerLayout->addWidget(d->m_tokensSplitter, 1);
    d->m_contextDataStackedWidget->insertWidget(0, tokensStackedWidget);

    d->m_pathMappingsSplitter = new QSplitter(Qt::Orientation::Vertical);
    d->m_pathMappingsSplitter->setChildrenCollapsible(false);
    d->m_pathMappingsSplitter->setHandleWidth(tiny_padding * 8);
    auto pathMappingsContainerLayout = new QVBoxLayout(pathMappingsStackedWidget);
    pathMappingsContainerLayout->setContentsMargins(0, 0, 0, 0);
    auto resolvesPathMappingLabel
        = new QLabel(tr("Resolves from top to bottom"), pathMappingsStackedWidget);
    resolvesPathMappingLabel->setDisabled(true); // disabling lighten the text color
    pathMappingsContainerLayout->addSpacing(resolvesSpacing);
    pathMappingsContainerLayout->addWidget(resolvesPathMappingLabel, 0);
    pathMappingsContainerLayout->addSpacing(resolvesSpacing);
    pathMappingsContainerLayout->addWidget(d->m_pathMappingsSplitter, 1);
    d->m_contextDataStackedWidget->insertWidget(1, pathMappingsStackedWidget);

    d->m_regexMappingsSplitter = new QSplitter(Qt::Orientation::Vertical);
    d->m_regexMappingsSplitter->setChildrenCollapsible(false);
    d->m_regexMappingsSplitter->setHandleWidth(tiny_padding * 8);
    auto regexMappingsContainerLayout = new QVBoxLayout(regexMappingsStackedWidget);
    regexMappingsContainerLayout->setContentsMargins(0, 0, 0, 0);
    auto resolvesRegexLabel
        = new QLabel(tr("Resolves from top to bottom"), regexMappingsStackedWidget);
    resolvesRegexLabel->setDisabled(true); // disabling lighten the text color
    regexMappingsContainerLayout->addSpacing(resolvesSpacing);
    regexMappingsContainerLayout->addWidget(resolvesRegexLabel, 0);
    regexMappingsContainerLayout->addSpacing(resolvesSpacing);
    regexMappingsContainerLayout->addWidget(d->m_regexMappingsSplitter, 1);
    d->m_contextDataStackedWidget->insertWidget(2, regexMappingsStackedWidget);

    contextTabLayout->setContentsMargins(0, 0, 0, 0);
    contextTabLayout->setSpacing(tiny_padding);
    contextTabLayout->addWidget(d->m_contextDataListWidget, 0);
    contextTabLayout->addWidget(d->m_contextDataStackedWidget, 1);

    d->m_ui->mainLayout->addWidget(d->m_contextDataTabWidget, 2, 0, 1, 2);

    // default to "tokens"
    d->m_contextDataListWidget->setCurrentRow(0);

    // apply given settings so that the widget reflects the current state when opened
    {
        // add the registered data sets' search paths panels based on the current settings
        // add those first for the effects of the others settings to act on them (e.g. user paths
        // first/only)
        for (const auto dataSet : settings.GetDataSetSearchPaths()) {
            AddSearchPathsListPanel(dataSet.first, dataSet.second);
        }
        // adding project tokens
        {
            std::vector<std::pair<std::string, std::string>> projectTokens;
            const auto contextData = ContextDataRegistry::GetContextData(
                SettingsManagement::PROJECT_TOKENS_DATA_SET_NAME);
            if (contextData.has_value()) {
                projectTokens = contextData.value().get().GetPairsAsString(ContextDataType::TOKEN);
            }
            d->m_projectTokensWidget = new ListPanel(this);
            {
                auto layout = new QVBoxLayout(d->m_projectTokensWidget);
                layout->setContentsMargins(tiny_padding + 1, 0, tiny_padding + 1, 0);
                layout->setSpacing(0);
                d->m_projectTokensHeader = new HeaderWidget(
                    SettingsManagement::PROJECT_TOKENS_DATA_SET_NAME.c_str(),
                    d->m_projectTokensWidget);
                d->m_projectTokensHeader->setShowLockIcon(true);
                d->m_projectTokensHeader->setShowToggleSwitch(true);
                d->m_projectTokensHeader->setToggleSwitchChecked(settings.IsUsingProjectTokens());
                QObject::connect(
                    d->m_projectTokensHeader,
                    &HeaderWidget::toggleSwitchToggled,
                    this,
                    [this](bool include) {
                        Q_D(SettingsWidget);
                        d->m_projectTokensHeader->setSectionEnabled(include);
                        d->m_projectTokensTableView->setDisabled(!include);
                        Q_EMIT includeProjectTokensChanged(include);
                    });
                d->m_projectTokensHeader->setToolTip(
                    tr("Pairs are added automatically for `%1` data set. These "
                       "entries are read-only, but you can copy them for reference.")
                        .arg(SettingsManagement::PROJECT_TOKENS_DATA_SET_NAME.c_str()));
                layout->addWidget(d->m_projectTokensHeader, 0);
                MappingPairsTableView* tableView
                    = new MappingPairsTableView(d->m_projectTokensWidget);
                tableView->setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
                tableView->setVerticalScrollMode(QListView::ScrollMode::ScrollPerPixel);
                tableView->setTextElideMode(Qt::TextElideMode::ElideMiddle);
                tableView->setContentsMargins(1, 0, 1, 1);
                // no editing
                tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
                tableView->setSelectionMode(QAbstractItemView::NoSelection);
                d->m_projectTokensModel = new MappingPairsTableModel(this, ContextDataType::TOKEN);
                d->m_projectTokensModel->setMappingPairs(projectTokens);
                tableView->setModel(d->m_projectTokensModel);
                tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
                tableView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
                tableView->horizontalHeader()->setDefaultSectionSize(200);
                tableView->verticalHeader()->setVisible(false);
                tableView->setItemDelegate(new MappingPairsItemDelegate(tableView));
                layout->addWidget(tableView, 1);
                d->m_projectTokensTableView = tableView;
            }
            d->m_tokensSplitter->addWidget(d->m_projectTokensWidget);
        }

        for (const auto& mappingPair : settings.GetDataSetMappingPairs(ContextDataType::TOKEN)) {
            AddMappingPairsListPanel(ContextDataType::TOKEN, mappingPair.first, mappingPair.second);
        }
        for (const auto& mappingPair : settings.GetDataSetMappingPairs(ContextDataType::REGEX)) {
            AddMappingPairsListPanel(ContextDataType::REGEX, mappingPair.first, mappingPair.second);
        }
        for (const auto& mappingPair :
             settings.GetDataSetMappingPairs(ContextDataType::REMAPPING)) {
            AddMappingPairsListPanel(
                ContextDataType::REMAPPING, mappingPair.first, mappingPair.second);
        }

        setIncludeProjectTokens(settings.IsUsingProjectTokens());
        setMappingFilePath(QString::fromStdString(settings.GetMappingFile().string()));
        setUserPathsFirst(settings.IsUsingUserSearchPathsFirst());
        setUserPathsOnly(settings.IsUsingUserSearchPathsOnly());
        QStringList qUserPaths;
        for (const auto& path : settings.GetUserSearchPaths()) {
            qUserPaths.append(QString::fromStdString(path));
        }
        setUserPaths(qUserPaths);
    }
}

SettingsWidget::~SettingsWidget() = default;

void SettingsWidget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    Q_D(SettingsWidget);
    if (!d->m_searchPathsSplitter || d->m_searchPathsSplitter->count() == 0) {
        return;
    }
    const int count = d->m_searchPathsSplitter->count();
    const int totalH = d->m_searchPathsSplitter->height();
    if (totalH <= 0)
        return;
    QList<int> sizes(count, totalH / count);
    d->m_searchPathsSplitter->setSizes(sizes);
    // Scroll user paths list to top when opening (setPaths no longer triggers ensureRowVisible, so
    // this sticks)
    if (d->m_userPathsListContent) {
        QWidget*     vp = d->m_userPathsListContent->parentWidget();
        QScrollArea* sa = vp ? qobject_cast<QScrollArea*>(vp->parentWidget()) : nullptr;
        if (sa && sa->verticalScrollBar()) {
            QTimer::singleShot(0, this, [sa]() {
                if (QScrollBar* sb = sa->verticalScrollBar())
                    sb->setValue(0);
            });
        }
    }
}

Settings SettingsWidget::getSettings() const
{
    Settings settings;
    settings.SetUsingProjectTokens(includeProjectTokens());
    settings.SetMappingFile(mappingFilePath().toStdString());

    std::vector<std::string> userPaths;
    for (auto qPath : this->userPaths()) {
        userPaths.push_back(qPath.toStdString());
    }
    settings.SetUserSearchPaths(userPaths);
    settings.SetUsingUserSearchPathsFirst(userPathsFirst());
    settings.SetUsingUserSearchPathsOnly(userPathsOnly());

    return settings;
}

void SettingsWidget::UpdateMappingPanelsWithMappingFileContextData()
{
    Q_D(SettingsWidget);
    const std::string contextDataName = SettingsManagement::SETTINGS_MAPPING_FILE_DATA_SET_NAME;

    // make sure the original mapping file path is captured so we can revert to original context
    // data if the user re-selects the original file after selecting a different one
    if (std::filesystem::path(d->m_originalMappingFilePath)
        == std::filesystem::path(d->m_mappingFilePath.toStdString())) {
        // If the user re-selects the original file, revert to the original context data
        d->m_mappingFileContextData = ContextDataRegistry::GetContextData(contextDataName);
    } else {
        d->m_mappingFileContextData = GetContextDataFromFile(d->m_mappingFilePath.toStdString());
    }

    // if there's no context data from the mapping file, remove any panels that were added for it
    if (!d->m_mappingFileContextData.has_value()) {
        auto searchPathsIter = d->m_contextDataSearchPathsListMap.find(contextDataName);
        if (searchPathsIter != d->m_contextDataSearchPathsListMap.end()) {
            searchPathsIter->second.searchPathsWidget->setParent(nullptr);
            searchPathsIter->second.searchPathsWidget->deleteLater();
        }
        d->m_contextDataSearchPathsListMap.erase(contextDataName);
        auto tokensIter = d->m_contextDataTokensListMap.find(contextDataName);
        if (tokensIter != d->m_contextDataTokensListMap.end()) {
            tokensIter->second.mappingPairsWidget->setParent(nullptr);
            tokensIter->second.mappingPairsWidget->deleteLater();
        }
        d->m_contextDataTokensListMap.erase(contextDataName);
        auto regexIter = d->m_contextDataRegexMappingsListMap.find(contextDataName);
        if (regexIter != d->m_contextDataRegexMappingsListMap.end()) {
            regexIter->second.mappingPairsWidget->setParent(nullptr);
            regexIter->second.mappingPairsWidget->deleteLater();
        }
        d->m_contextDataRegexMappingsListMap.erase(contextDataName);
        auto remappingIter = d->m_contextDataPathMappingsListMap.find(contextDataName);
        if (remappingIter != d->m_contextDataPathMappingsListMap.end()) {
            remappingIter->second.mappingPairsWidget->setParent(nullptr);
            remappingIter->second.mappingPairsWidget->deleteLater();
        }
        d->m_contextDataPathMappingsListMap.erase(contextDataName);
        return;
    }
    const auto& contextData = d->m_mappingFileContextData.value();
    AddSearchPathsListPanel(contextDataName, contextData.searchPaths, true, true);
    AddMappingPairsListPanel(
        ContextDataType::TOKEN,
        contextDataName,
        contextData.GetPairsAsString(ContextDataType::TOKEN),
        true,
        true);
    AddMappingPairsListPanel(
        ContextDataType::REGEX,
        contextDataName,
        contextData.GetPairsAsString(ContextDataType::REGEX),
        true,
        true);
    AddMappingPairsListPanel(
        ContextDataType::REMAPPING,
        contextDataName,
        contextData.GetPairsAsString(ContextDataType::REMAPPING),
        true,
        true);
}

bool SettingsWidget::ContextDataPanelExists(
    const std::string& contextDataName,
    ContextDataType    type) const
{
    Q_D(const SettingsWidget);
    switch (type) {
    case ContextDataType::TOKEN:
        return d->m_contextDataTokensListMap.find(contextDataName)
            != d->m_contextDataTokensListMap.end();
    case ContextDataType::REGEX:
        return d->m_contextDataRegexMappingsListMap.find(contextDataName)
            != d->m_contextDataRegexMappingsListMap.end();
    case ContextDataType::REMAPPING:
        return d->m_contextDataPathMappingsListMap.find(contextDataName)
            != d->m_contextDataPathMappingsListMap.end();
    case ContextDataType::SEARCHPATH:
        return d->m_contextDataSearchPathsListMap.find(contextDataName)
            != d->m_contextDataSearchPathsListMap.end();
    default:
        Q_ASSERT_X(false, "ContextDataPanelExists", "unexpected ContextDataType");
        return false;
    }
}

void SettingsWidget::AddSearchPathsListPanel(
    const std::string&              contextDataName,
    const std::vector<std::string>& paths,
    bool                            replace,
    bool                            first)
{
    Q_D(SettingsWidget);

    if (ContextDataPanelExists(contextDataName, ContextDataType::SEARCHPATH)) {
        if (replace) {
            auto&       searchPathList = d->m_contextDataSearchPathsListMap[contextDataName];
            QStringList qPaths;
            for (const auto& path : paths) {
                qPaths.append(QString::fromStdString(path));
            }
            searchPathList.searchPathsModel->setStringList(qPaths);
            return;
        } else {
            return;
        }
    }

    const auto& host = ApplicationHost::instance();
    const int   tiny_padding = host.pm(ApplicationHost::PixelMetric::TinyPadding);

    auto& searchPathList = d->m_contextDataSearchPathsListMap[contextDataName];
    searchPathList.searchPathsWidget = new ListPanel(this);
    {
        auto layout = new QVBoxLayout(searchPathList.searchPathsWidget);
        layout->setContentsMargins(tiny_padding + 1, 0, tiny_padding + 1, 0);
        layout->setSpacing(0);
        searchPathList.searchPathsHeader
            = new HeaderWidget(contextDataName.c_str(), searchPathList.searchPathsWidget);
        searchPathList.searchPathsHeader->setShowLockIcon(true);
        searchPathList.searchPathsHeader->setToolTip(
            tr("Lists paths added automatically for `%1` data set. These "
               "entries are read-only and cannot be reordered, but you can copy them for "
               "reference.")
                .arg(contextDataName.c_str()));
        layout->addWidget(searchPathList.searchPathsHeader, 0);

        auto listview = new SearchPathsListView(searchPathList.searchPathsWidget);
        layout->addWidget(listview, 1);
        listview->setUniformItemSizes(true);
        listview->setItemDelegate(new ListPanelItemDelegate(listview));
        listview->setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
        listview->setVerticalScrollMode(QListView::ScrollMode::ScrollPerPixel);
        listview->setTextElideMode(Qt::TextElideMode::ElideMiddle);
        listview->setContentsMargins(1, 0, 1, 1);
        // no editing
        listview->setEditTriggers(QAbstractItemView::NoEditTriggers);
        listview->setSelectionMode(QAbstractItemView::NoSelection);
        searchPathList.searchPathsModel = new QStringListModel(searchPathList.searchPaths, this);
        QStringList qPaths;
        for (const auto& path : paths) {
            qPaths.append(QString::fromStdString(path));
        }
        searchPathList.searchPathsModel->setStringList(qPaths);
        listview->setModel(searchPathList.searchPathsModel);
    }
    if (first) {
        d->m_searchPathsSplitter->insertWidget(0, searchPathList.searchPathsWidget);
    } else {
        d->m_searchPathsSplitter->addWidget(searchPathList.searchPathsWidget);
    }
}

void SettingsWidget::AddMappingPairsListPanel(
    const ContextDataType&                                  type,
    const std::string&                                      contextDataName,
    const std::vector<std::pair<std::string, std::string>>& pairs,
    bool                                                    replace,
    bool                                                    first)
{
    Q_D(SettingsWidget);
    Q_ASSERT_X(
        type == ContextDataType::TOKEN || type == ContextDataType::REGEX
            || type == ContextDataType::REMAPPING,
        "AddMappingPairsListPanel",
        "unexpected ContextDataType");

    // verify the panel doesn't already exist for this context data name and type
    if (ContextDataPanelExists(contextDataName, type)) {
        if (replace) {
            auto& mappingsList = type == ContextDataType::TOKEN
                ? d->m_contextDataTokensListMap[contextDataName]
                : type == ContextDataType::REGEX
                ? d->m_contextDataRegexMappingsListMap[contextDataName]
                : d->m_contextDataPathMappingsListMap[contextDataName];
            mappingsList.mappingPairsModel->setMappingPairs(pairs);
            return;
        } else {
            return;
        }
    }

    const auto& host = ApplicationHost::instance();
    const int   tiny_padding = host.pm(ApplicationHost::PixelMetric::TinyPadding);

    auto& mappingsList = type == ContextDataType::TOKEN
        ? d->m_contextDataTokensListMap[contextDataName]
        : type == ContextDataType::REGEX ? d->m_contextDataRegexMappingsListMap[contextDataName]
                                         : d->m_contextDataPathMappingsListMap[contextDataName];
    mappingsList.mappingPairsWidget = new ListPanel(this);
    {
        auto layout = new QVBoxLayout(mappingsList.mappingPairsWidget);
        layout->setContentsMargins(tiny_padding + 1, 0, tiny_padding + 1, 0);
        layout->setSpacing(0);
        mappingsList.mappingPairsHeader
            = new HeaderWidget(contextDataName.c_str(), mappingsList.mappingPairsWidget);
        mappingsList.mappingPairsHeader->setShowLockIcon(true);
        mappingsList.mappingPairsHeader->setToolTip(
            tr("Pairs are added automatically for `%1` data set. These "
               "entries are read-only, but you can copy them for reference.")
                .arg(contextDataName.c_str()));
        layout->addWidget(mappingsList.mappingPairsHeader, 0);

        MappingPairsTableView* tableView
            = new MappingPairsTableView(mappingsList.mappingPairsWidget);
        tableView->setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
        tableView->setVerticalScrollMode(QListView::ScrollMode::ScrollPerPixel);
        tableView->setTextElideMode(Qt::TextElideMode::ElideMiddle);
        tableView->setContentsMargins(1, 0, 1, 1);
        // no editing
        tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tableView->setSelectionMode(QAbstractItemView::NoSelection);
        mappingsList.mappingPairsModel = new MappingPairsTableModel(this, type);
        mappingsList.mappingPairsModel->setMappingPairs(pairs);
        tableView->setModel(mappingsList.mappingPairsModel);
        tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        tableView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
        tableView->horizontalHeader()->setDefaultSectionSize(200);
        tableView->verticalHeader()->setVisible(false);
        tableView->setItemDelegate(new MappingPairsItemDelegate(tableView));
        layout->addWidget(tableView, 1);
    }

    QSplitter* splitter = type == ContextDataType::TOKEN ? d->m_tokensSplitter
        : type == ContextDataType::REGEX                 ? d->m_regexMappingsSplitter
                                                         : d->m_pathMappingsSplitter;
    if (first) {
        splitter->insertWidget(0, mappingsList.mappingPairsWidget);
    } else {
        splitter->addWidget(mappingsList.mappingPairsWidget);
    }
}

QString SettingsWidget::mappingFilePath() const
{
    Q_D(const SettingsWidget);
    return d->m_mappingFilePath;
}

void SettingsWidget::setMappingFilePath(const QString& path)
{
    Q_D(SettingsWidget);

    // sets the original mapping file path so that we can determine whether to revert
    // to the original context data or get new context data from the newly selected file
    d->m_originalMappingFilePath = path.toStdString();

    if (path != d->m_mappingFilePath) {
        d->m_mappingFilePath = path;

        UpdateMappingPanelsWithMappingFileContextData();

        d->m_ui->mappingFilePath->setText(path);
        Q_EMIT mappingFilePathChanged(path);
    }
}

bool SettingsWidget::includeProjectTokens() const
{
    Q_D(const SettingsWidget);
    return d->m_projectTokensHeader->toggleSwitchChecked();
}

void SettingsWidget::setIncludeProjectTokens(bool include)
{
    Q_D(SettingsWidget);
    if (include != d->m_projectTokensHeader->toggleSwitchChecked()) {
        d->m_projectTokensHeader->setToggleSwitchChecked(include);
        return;
    }

    // Toggle already matches \a include; refresh section/table without NOTIFY (no value change).
    d->m_projectTokensHeader->setSectionEnabled(include);
    d->m_projectTokensTableView->setDisabled(!include);
}

bool SettingsWidget::userPathsFirst() const
{
    Q_D(const SettingsWidget);
    return d->m_userPathsFirst;
}

void SettingsWidget::setUserPathsFirst(bool userPathsFirst)
{
    Q_D(SettingsWidget);
    if (userPathsFirst != d->m_userPathsFirst) {
        d->m_userPathsFirst = userPathsFirst;
        d->m_userPathsFirstButton->setIcon(ApplicationHost::instance().icon(
            userPathsFirst ? ApplicationHost::IconName::MoveDown
                           : ApplicationHost::IconName::MoveUp));
        // swap items in the layout
        if (userPathsFirst) {
            d->m_searchPathsSplitter->insertWidget(
                d->m_contextDataSearchPathsListMap.find(
                    SettingsManagement::SETTINGS_MAPPING_FILE_DATA_SET_NAME)
                        == d->m_contextDataSearchPathsListMap.end()
                    ? 0
                    : 1,
                d->m_userPathsHeader->parentWidget());
        } else {
            d->m_searchPathsSplitter->addWidget(d->m_userPathsHeader->parentWidget());
        }
        Q_EMIT userPathsFirstChanged(userPathsFirst);
    }
}

bool SettingsWidget::userPathsOnly() const
{
    Q_D(const SettingsWidget);
    return d->m_userPathsOnly;
}

void SettingsWidget::setUserPathsOnly(bool userPathsOnly)
{
    Q_D(SettingsWidget);
    if (userPathsOnly != d->m_userPathsOnly) {
        d->m_userPathsOnly = userPathsOnly;
        d->m_userPathsOnlyCheckBox->setChecked(userPathsOnly);
        for (auto& contextData : d->m_contextDataSearchPathsListMap) {
            contextData.second.searchPathsWidget->setDisabled(userPathsOnly);
        }
        for (auto& contextData : d->m_contextDataTokensListMap) {
            contextData.second.mappingPairsWidget->setDisabled(userPathsOnly);
        }
        for (auto& contextData : d->m_contextDataRegexMappingsListMap) {
            contextData.second.mappingPairsWidget->setDisabled(userPathsOnly);
        }
        for (auto& contextData : d->m_contextDataPathMappingsListMap) {
            contextData.second.mappingPairsWidget->setDisabled(userPathsOnly);
        }
        Q_EMIT userPathsOnlyChanged(userPathsOnly);
    }
}

QStringList SettingsWidget::userPaths() const
{
    Q_D(const SettingsWidget);
    if (d->m_userPathsListContent) {
        return d->m_userPathsListContent->paths();
    }
    return d->m_userPaths;
}

void SettingsWidget::setUserPaths(const QStringList& paths)
{
    Q_D(SettingsWidget);
    if (paths != d->m_userPaths) {
        d->m_userPaths = paths;
        if (d->m_userPathsListContent) {
            d->m_userPathsListContent->setPaths(paths);
        }
        Q_EMIT userPathsChanged(paths);
    }
}

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk
