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

#include "ui_AssetPathViewerWidget.h"

#include <AdskUsdAssetResolver/AssetPathInfoCache.h>
#include <AdskUsdAssetResolver/CollectAssetPathsFromStage.h>
#include <AdskUsdAssetResolver/ContextDataRegistry.h>
#include <AdskUsdAssetResolver/Notice.h>
#include <AdskUsdAssetResolver/Resolver.h>
#include <AdskUsdAssetResolver/ResolverContext.h>
#include <AdskUsdAssetResolverExtensions/ApplicationHost.h>
#include <AdskUsdAssetResolverExtensions/AssetPathViewer/AssetPathViewerWidget.h>
#include <AdskUsdAssetResolverExtensions/AssetPathViewer/ToggleSwitch.h>
#include <AdskUsdAssetResolverExtensions/Settings/SettingsManagement.h>

#include <pxr/pxr.h>
#include <pxr/usd/ar/resolver.h>

#include <array>
#include <unordered_set>

#include <qabstractitemmodel.h>
#include <qaction.h>
#include <qapplication.h>
#include <qboxlayout.h>
#include <qcombobox.h>
#include <qevent.h>
#include <qframe.h>
#include <qgraphicseffect.h>
#include <qheaderview.h>
#include <qlabel.h>
#include <qlineedit.h>
#include <qlistview.h>
#include <qpainter.h>
#include <qpointer.h>
#include <qproxystyle.h>
#include <qsortfilterproxymodel.h>
#include <qsplitter.h>
#include <qstringlistmodel.h>
#include <qstyleditemdelegate.h>
#include <qstyleoption.h>
#include <qtableview.h>
#include <qtimer.h>
#include <qtoolbutton.h>

namespace {
const QString kAdskResolverPathViewerSettingsGroup = QStringLiteral("AdskResolverPathViewer");
const QString kUnresolvedOnlyToggleSwitch = QStringLiteral("showUnresolvedOnly");

class ViewportResizeFilter : public QObject
{
public:
    explicit ViewportResizeFilter(QLabel* label, QObject* parent)
        : QObject(parent)
        , _label(label)
    {
    }

    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (event->type() == QEvent::Resize && _label) {
            if (auto* widget = qobject_cast<QWidget*>(obj))
                _label->setGeometry(0, 0, widget->width(), widget->height());
        }
        return false;
    }

private:
    QPointer<QLabel> _label;
};

} // namespace

namespace Adsk {
namespace UsdAssetResolver {
namespace Extensions {

class PathTableModel : public QAbstractTableModel
{
public:
    enum Column
    {
        StateIcon = 0,
        Path,
        ResolvedPath,
        Error,
        ColumnCount
    };

    explicit PathTableModel(QObject* parent = nullptr)
        : QAbstractTableModel(parent)
    {
    }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(_rows.size());
    }

    int columnCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : ColumnCount;
    }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override
    {
        if (!index.isValid() || index.row() >= static_cast<int>(_rows.size()))
            return {};

        const auto& row = _rows[index.row()];
        switch (index.column()) {
        case StateIcon:
            if (role == Qt::DecorationRole) {
                const int idx = row.errorSortValue;
                if (idx >= 0 && idx < static_cast<int>(_stateIcons.size()))
                    return _stateIcons[idx];
                return QIcon();
            }
            if (role == Qt::ToolTipRole && !row.errorMessage.isEmpty())
                return row.errorMessage;
            if (role == Qt::UserRole)
                return row.errorSortValue;
            break;
        case Path:
            if (role == Qt::DisplayRole || role == Qt::ToolTipRole)
                return row.path;
            break;
        case ResolvedPath:
            if (role == Qt::DisplayRole || role == Qt::ToolTipRole)
                return row.resolvedPath;
            break;
        case Error:
            if (role == Qt::DisplayRole)
                return row.errorMessage;
            if (role == Qt::ToolTipRole && !row.errorMessage.isEmpty())
                return row.errorMessage;
            break;
        }
        return {};
    }

    QVariant
    headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override
    {
        if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
            return {};
        switch (section) {
        case StateIcon: return {};
        case Path: return tr("Path");
        case ResolvedPath: return tr("Resolved Path");
        case Error: return tr("Error");
        }
        return {};
    }

    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        if (!index.isValid())
            return Qt::NoItemFlags;
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    }

    struct Row
    {
        int     errorSortValue = 0;
        QString path;
        QString resolvedPath;
        QString errorMessage;
    };

    // The decoration icon for the Error column is resolved here from the cached state
    // icons (indexed by Row::errorSortValue) so addListPanel doesn't have to construct a
    // QIcon per row. The four entries map 1:1 to AssetPathViewerWidgetPrivate::
    // sortValueFor(): 0=UnresolvedPreview, 1=Unresolved, 2=ResolvedPreview, 3=Resolved.
    void setStateIcons(std::array<QIcon, 4> icons) { _stateIcons = std::move(icons); }

    void addRows(std::vector<Row> newRows)
    {
        if (newRows.empty())
            return;
        const int first = static_cast<int>(_rows.size());
        const int last = first + static_cast<int>(newRows.size()) - 1;
        beginInsertRows(QModelIndex(), first, last);
        _rows.insert(
            _rows.end(),
            std::make_move_iterator(newRows.begin()),
            std::make_move_iterator(newRows.end()));
        endInsertRows();
    }

    void clear()
    {
        if (_rows.empty())
            return;
        beginResetModel();
        _rows.clear();
        endResetModel();
    }

private:
    std::vector<Row>     _rows;
    std::array<QIcon, 4> _stateIcons;
};

class CenteredIconDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index)
        const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        const QWidget* widget = opt.widget;
        QStyle*        style = widget ? widget->style() : QApplication::style();

        // Draw background and selection without the icon
        QIcon savedIcon = opt.icon;
        opt.icon = QIcon();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

        // Draw the icon centered in the cell
        if (!savedIcon.isNull()) {
            const QSize iconSize = opt.decorationSize;
            const int   x = option.rect.x() + (option.rect.width() - iconSize.width()) / 2;
            const int   y = option.rect.y() + (option.rect.height() - iconSize.height()) / 2;
            savedIcon.paint(painter, x, y, iconSize.width(), iconSize.height());
        }
    }
};

class MiddleElideDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index)
        const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        const QString  fullText = index.data(Qt::DisplayRole).toString();
        const QWidget* widget = opt.widget;
        QStyle*        style = widget ? widget->style() : QApplication::style();

        // Let the style draw background / selection / focus, but with no text
        opt.text.clear();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

        // Compute the text rect from the style, then elide & draw ourselves
        const QRect   textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, widget);
        const int     margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, &opt, widget) + 1;
        const QRect   adjusted = textRect.adjusted(margin, 0, -margin, 0);
        const QString elided
            = opt.fontMetrics.elidedText(fullText, Qt::ElideMiddle, adjusted.width());

        painter->save();
        painter->setFont(opt.font);
        painter->setPen(opt.palette.color(
            (opt.state & QStyle::State_Selected) ? QPalette::HighlightedText : QPalette::Text));
        painter->drawText(adjusted, Qt::AlignVCenter | Qt::AlignLeft, elided);
        painter->restore();
    }
};

class PathSortProxyModel : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setShowUnresolvedOnly(bool enabled)
    {
        showUnresolvedOnly = enabled;
        invalidateFilter();
    }

    void setFilterText(const QString& text)
    {
        // Lowercasing here normalizes the query for the dedup check below (so "Foo" and
        // "foo" don't re-trigger filtering); matching itself is case-insensitive via
        // Qt::CaseInsensitive in filterAcceptsRow, since the source cell text isn't lowercased.
        const QString trimmed = text.trimmed().toLower();
        if (trimmed == filterText) {
            return;
        }
        filterText = trimmed;
        invalidateFilter();
    }

    bool hasActiveFilter() const { return !filterText.isEmpty(); }

protected:
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override
    {
        if (left.column() == PathTableModel::StateIcon) {
            return left.data(Qt::UserRole).toInt() < right.data(Qt::UserRole).toInt();
        }
        return QSortFilterProxyModel::lessThan(left, right);
    }

    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override
    {
        if (showUnresolvedOnly) {
            const QModelIndex idx
                = sourceModel()->index(sourceRow, PathTableModel::StateIcon, sourceParent);
            // Sort/priority values 0..3:
            //   0 = UnresolvedPreview
            //   1 = Unresolved
            //   2 = ResolvedPreview
            //   3 = Resolved
            // "Show errors only" keeps both unresolved buckets.
            if (idx.data(Qt::UserRole).toInt() > 1) {
                return false;
            }
        }

        if (!filterText.isEmpty()) {
            // Match the search text against the text-bearing columns; StateIcon has no
            // text. A row passes if any column contains the substring (case-insensitive).
            static constexpr std::array<int, 3> textColumns = {
                PathTableModel::Path,
                PathTableModel::ResolvedPath,
                PathTableModel::Error,
            };
            for (const int column : textColumns) {
                const QModelIndex idx = sourceModel()->index(sourceRow, column, sourceParent);
                if (idx.data(Qt::DisplayRole)
                        .toString()
                        .contains(filterText, Qt::CaseInsensitive)) {
                    return true;
                }
            }
            return false;
        }

        return true;
    }

private:
    bool    showUnresolvedOnly = false;
    QString filterText;
};

// A QStyle wrapper that forwards all calls to a base style but doesn't take
// ownership of it - opposite of QProxyStyle. This allows us to wrap the combo
// box's existing style without accidentally deleting it when the wrapper is
// destroyed.
class NonOwningWrappingStyle : public QStyle
{
public:
    NonOwningWrappingStyle(QStyle* baseStyle)
        : mBaseStyle(baseStyle)
    {
    }

    void polish(QWidget* widget) override
    {
        if (mBaseStyle)
            mBaseStyle->polish(widget);
    }
    void unpolish(QWidget* widget) override
    {
        if (mBaseStyle)
            mBaseStyle->unpolish(widget);
    }

    void polish(QApplication* application) override
    {
        if (mBaseStyle)
            mBaseStyle->polish(application);
    }

    void unpolish(QApplication* application) override
    {
        if (mBaseStyle)
            mBaseStyle->unpolish(application);
    }

    void polish(QPalette& palette) override
    {
        if (mBaseStyle)
            mBaseStyle->polish(palette);
    }

    QRect itemTextRect(
        const QFontMetrics& fm,
        const QRect&        r,
        int                 flags,
        bool                enabled,
        const QString&      text) const override
    {
        if (mBaseStyle)
            return mBaseStyle->itemTextRect(fm, r, flags, enabled, text);
        return {};
    }

    QRect itemPixmapRect(const QRect& r, int flags, const QPixmap& pixmap) const override
    {
        if (mBaseStyle)
            return mBaseStyle->itemPixmapRect(r, flags, pixmap);
        return {};
    }

    void drawItemText(
        QPainter*           painter,
        const QRect&        rect,
        int                 flags,
        const QPalette&     pal,
        bool                enabled,
        const QString&      text,
        QPalette::ColorRole textRole = QPalette::NoRole) const override
    {
        if (mBaseStyle)
            mBaseStyle->drawItemText(painter, rect, flags, pal, enabled, text, textRole);
    }

    void drawItemPixmap(QPainter* painter, const QRect& rect, int alignment, const QPixmap& pixmap)
        const override
    {
        if (mBaseStyle)
            mBaseStyle->drawItemPixmap(painter, rect, alignment, pixmap);
    }

    QPalette standardPalette() const override
    {
        if (mBaseStyle)
            return mBaseStyle->standardPalette();
        return {};
    }

    void drawPrimitive(
        PrimitiveElement    pe,
        const QStyleOption* opt,
        QPainter*           p,
        const QWidget*      w = nullptr) const override
    {
        if (mBaseStyle)
            mBaseStyle->drawPrimitive(pe, opt, p, w);
    }

    void drawControl(
        ControlElement      element,
        const QStyleOption* opt,
        QPainter*           p,
        const QWidget*      w = nullptr) const override
    {
        if (mBaseStyle)
            mBaseStyle->drawControl(element, opt, p, w);
    }

    QRect subElementRect(
        SubElement          subElement,
        const QStyleOption* option,
        const QWidget*      widget = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->subElementRect(subElement, option, widget);
        return {};
    }

    void drawComplexControl(
        ComplexControl             cc,
        const QStyleOptionComplex* opt,
        QPainter*                  p,
        const QWidget*             widget = nullptr) const override
    {
        if (mBaseStyle)
            mBaseStyle->drawComplexControl(cc, opt, p, widget);
    }

    SubControl hitTestComplexControl(
        ComplexControl             cc,
        const QStyleOptionComplex* opt,
        const QPoint&              pt,
        const QWidget*             widget = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->hitTestComplexControl(cc, opt, pt, widget);
        return {};
    }

    QRect subControlRect(
        ComplexControl             cc,
        const QStyleOptionComplex* opt,
        SubControl                 sc,
        const QWidget*             widget = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->subControlRect(cc, opt, sc, widget);
        return {};
    }

    int pixelMetric(
        PixelMetric         metric,
        const QStyleOption* option = nullptr,
        const QWidget*      widget = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->pixelMetric(metric, option, widget);
        return {};
    }

    QSize sizeFromContents(
        ContentsType        ct,
        const QStyleOption* opt,
        const QSize&        contentsSize,
        const QWidget*      w = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->sizeFromContents(ct, opt, contentsSize, w);
        return {};
    }

    int styleHint(
        StyleHint           stylehint,
        const QStyleOption* opt = nullptr,
        const QWidget*      widget = nullptr,
        QStyleHintReturn*   returnData = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->styleHint(stylehint, opt, widget, returnData);
        return {};
    }

    QPixmap standardPixmap(
        StandardPixmap      standardPixmap,
        const QStyleOption* opt = nullptr,
        const QWidget*      widget = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->standardPixmap(standardPixmap, opt, widget);
        return {};
    }

    QIcon standardIcon(
        StandardPixmap      standardIcon,
        const QStyleOption* option = nullptr,
        const QWidget*      widget = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->standardIcon(standardIcon, option, widget);
        return {};
    }

    QPixmap generatedIconPixmap(
        QIcon::Mode         iconMode,
        const QPixmap&      pixmap,
        const QStyleOption* opt) const override
    {
        if (mBaseStyle)
            return mBaseStyle->generatedIconPixmap(iconMode, pixmap, opt);
        return {};
    }

    int layoutSpacing(
        QSizePolicy::ControlType control1,
        QSizePolicy::ControlType control2,
        Qt::Orientation          orientation,
        const QStyleOption*      option = nullptr,
        const QWidget*           widget = nullptr) const override
    {
        if (mBaseStyle)
            return mBaseStyle->layoutSpacing(control1, control2, orientation, option, widget);
        return {};
    }

protected:
    QPointer<QStyle> mBaseStyle = nullptr;
    Q_DISABLE_COPY(NonOwningWrappingStyle);
};

class IconAfterTextComboStyle : public NonOwningWrappingStyle
{
public:
    explicit IconAfterTextComboStyle(QStyle* baseStyle)
        : NonOwningWrappingStyle(baseStyle)
    {
    }

    void drawControl(
        ControlElement      element,
        const QStyleOption* option,
        QPainter*           painter,
        const QWidget*      widget) const override
    {
        if (element == CE_ComboBoxLabel) {
            if (auto* opt = qstyleoption_cast<const QStyleOptionComboBox*>(option)) {
                if (!opt->currentIcon.isNull()) {
                    QStyleOptionComboBox noIconOpt = *opt;
                    QIcon                savedIcon = noIconOpt.currentIcon;
                    noIconOpt.currentIcon = QIcon();
                    NonOwningWrappingStyle::drawControl(element, &noIconOpt, painter, widget);

                    const QRect editRect
                        = subControlRect(CC_ComboBox, opt, SC_ComboBoxEditField, widget);
                    const int   textWidth = opt->fontMetrics.horizontalAdvance(opt->currentText);
                    const QSize iconSz = opt->iconSize;
                    const int   spacing = 4;
                    const int   iconX = editRect.left() + textWidth + spacing;
                    const int   iconY = editRect.top() + (editRect.height() - iconSz.height()) / 2;

                    savedIcon.paint(painter, iconX, iconY, iconSz.width(), iconSz.height());
                    return;
                }
            }
        }
        NonOwningWrappingStyle::drawControl(element, option, painter, widget);
    }
};

class IconAfterTextDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index)
        const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        QIcon savedIcon = opt.icon;
        opt.icon = QIcon();
        opt.features &= ~QStyleOptionViewItem::HasDecoration;

        const QWidget* widget = opt.widget;
        QStyle*        style = widget ? widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, widget);

        if (!savedIcon.isNull()) {
            const QRect textRect = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, widget);
            const int   margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, &opt, widget) + 1;
            const QRect adjusted = textRect.adjusted(margin, 0, -margin, 0);

            const int   textWidth = opt.fontMetrics.horizontalAdvance(opt.text);
            const QSize iconSz = opt.decorationSize;
            const int   spacing = 4;
            const int   iconX = adjusted.left() + textWidth + spacing;
            const int   iconY = adjusted.top() + (adjusted.height() - iconSz.height()) / 2;

            savedIcon.paint(painter, iconX, iconY, iconSz.width(), iconSz.height());
        }
    }
};

// Cached preview computation for a single stage. Recomputed lazily when previewSettings
// change and consumed by both row icons and the stage-selector combo. Indices of
// changedMask, unresolvedMask, previewedResolvedPaths and previewedErrorMessages match
// AssetPathInfoCache::GetAssetInfoForStage(stage).
//
// unresolvedMask captures whether each row would be *unresolved* if the preview settings
// were applied, so callers can drive icons from the previewed state instead of the
// currently-applied cache state.
struct PreviewStageResult
{
    bool                     valid = false;
    int                      changedCount = 0;
    int                      unresolvedCount = 0;
    std::vector<bool>        changedMask;
    std::vector<bool>        unresolvedMask;
    std::vector<std::string> previewedResolvedPaths;
    std::vector<std::string> previewedErrorMessages;
};

class AssetPathViewerWidgetPrivate
{
public:
    AssetPathViewerWidgetPrivate(Ui::AssetPathViewerWidget* ui)
        : ui(ui)
    {
    }

    void updateNotFoundLabel()
    {
        if (!notFoundLabel || !proxyModel || !unresolvedOnlyToggleSwitch)
            return;

        if (proxyModel->rowCount() == 0) {
            const bool searchActive = proxyModel->hasActiveFilter();
            QString    message;
            if (searchActive) {
                message = QObject::tr("No results found");
            } else {
                message = unresolvedOnlyToggleSwitch->isChecked() ? QObject::tr("No errors found")
                                                                  : QObject::tr("No paths found");
            }
            notFoundLabel->setText(message);
            notFoundLabel->setVisible(true);
            if (auto* viewport = notFoundLabel->parentWidget())
                notFoundLabel->setGeometry(0, 0, viewport->width(), viewport->height());
        } else {
            notFoundLabel->setVisible(false);
        }
    }

    // Pick the icon for the (unresolved, changed) pair using the cached state icons.
    // Returns an empty QIcon for the resolved + unchanged case so the stage-selector
    // combo can leave that entry undecorated. Row icons are resolved directly inside
    // PathTableModel::data() from its own cached array.
    QIcon iconForStageState(bool unresolved, bool changed) const
    {
        if (unresolved) {
            return changed ? unresolvedPreviewIcon : unresolvedIcon;
        }
        if (changed) {
            return resolvedPreviewIcon;
        }
        return QIcon();
    }

    // Sort priority for the Error column (read by PathSortProxyModel::lessThan and
    // filterAcceptsRow). Lower values sort first; values 0/1 are kept by "Show errors only".
    static int sortValueFor(bool unresolved, bool changed)
    {
        if (unresolved) {
            return changed ? 0 : 1;
        }
        return changed ? 2 : 3;
    }

    // Returns the "unresolved" flag that should drive the stage-selector icon. When a
    // preview is active and ensurePreviewFor produced a per-row unresolvedMask, the
    // *previewed* state wins so the icon reflects what would happen on Apply. Otherwise (preview
    // off, or preview skipped because there are no infos / no Adsk resolver) we fall back to the
    // currently-applied cache state.
    bool stageHasUnresolvedForIcon(const pxr::UsdStageRefPtr& stage)
    {
        if (previewActive) {
            const PreviewStageResult& preview = ensurePreviewFor(stage);
            if (preview.valid && !preview.unresolvedMask.empty()) {
                return preview.unresolvedCount > 0;
            }
        }
        return assetPathInfoCache.HasUnresolvedPaths(stage);
    }

    // Lazily compute (or return the cached) preview for the given stage. If preview is not
    // active or the stage has no cached asset path infos, returns an entry with valid=true
    // and changedCount=0 so callers don't need to special-case those paths.
    const PreviewStageResult& ensurePreviewFor(const pxr::UsdStageRefPtr& stage)
    {
        if (!stage) {
            static const PreviewStageResult kEmpty = []() {
                PreviewStageResult r;
                r.valid = true;
                return r;
            }();
            return kEmpty;
        }
        auto& slot = previewByStage[stage];
        if (slot.valid) {
            return slot;
        }

        slot.changedCount = 0;
        slot.unresolvedCount = 0;
        slot.changedMask.clear();
        slot.unresolvedMask.clear();
        slot.previewedResolvedPaths.clear();
        slot.previewedErrorMessages.clear();

        const auto& infos = assetPathInfoCache.GetAssetInfoForStage(stage);
        if (!previewActive || infos.empty()) {
            slot.valid = true;
            return slot;
        }

        PreventContextDataChangedNotification blockContextDataNotifications;

        // Build the preview resolver context by layering the preview settings on top of the
        // stage's existing resolver context, so the preview reflects the new settings in the
        // context of the stage's current resolution behavior.
        const pxr::ArResolverContext arBaseContext = stage->GetPathResolverContext();
        const ResolverContext*       adskBase = arBaseContext.Get<ResolverContext>();
        const ResolverContext        baseContext = adskBase ? *adskBase : ResolverContext();

        const ResolverContext previewContext
            = SettingsManagement::GetResolverContextFromSettings(baseContext, previewSettings);

        pxr::ArResolver* underlying = &pxr::ArGetUnderlyingResolver();
        Resolver*        adskResolver = dynamic_cast<Resolver*>(underlying);
        if (!adskResolver) {
            slot.valid = true;
            return slot;
        }

        // Keeps track of how many rows would be different under the preview settings, and whether
        // each row would be unresolved, so the UI can show per-row preview icons and flip the
        // stage-selector icon between ResolvedPreview and UnresolvedPreview when the previewed
        // state would actually change.
        slot.changedMask.assign(infos.size(), false);
        slot.unresolvedMask.assign(infos.size(), false);
        slot.previewedResolvedPaths.assign(infos.size(), std::string {});
        slot.previewedErrorMessages.assign(infos.size(), std::string {});
        for (size_t i = 0; i < infos.size(); ++i) {
            ResolveDetailsInfo newDetails;
            // Use evaluatedPath to match what the cache fill hands to the resolver;
            // ResolveWithDetails doesn't evaluate ${VAR} itself, so falling back to
            // originalPath would diverge from info.resolvedPath and mark every
            // expression-bearing row as "changed".
            //
            // Known limitation: evaluatedPath is post-${VAR} but NOT layer-anchored.
            // Rows USD resolved by anchoring to the source layer (e.g. "./geo/foo.usd"
            // or bare-relative paths like "images/Cat3.jpg" present at <layerDir>/...)
            // can falsely flip to changed/unresolved-under-preview. Real fix belongs
            // in CollectAssetPathsFromStage -- capture the anchored input on the cache
            // row so the preview can compare like-for-like. TODO.
            const std::string& inputPath
                = infos[i].evaluatedPath.empty() ? infos[i].originalPath : infos[i].evaluatedPath;
            const auto newResolved
                = adskResolver->ResolveWithDetails(inputPath, previewContext, newDetails);
            const std::string& newResolvedStr = newResolved.GetPathString();

            // A row is "changed" only when the preview settings actually produce a
            // different resolved path string than what the cached resolution produced.
            // Filesystem existence (resolvedPathExists) is intentionally NOT part of
            // this check: it reflects on-disk state, not resolver behavior, and would
            // otherwise mark rows as changed when only the file's presence flickered
            // between the cache fill and the preview pass.
            const bool changed = (infos[i].resolvedPath != newResolvedStr);

            // Drives the Unresolved <-> ResolvedPreview icon flip. Use
            // resolvedPathExists, not newResolvedStr.empty(): ResolveWithDetails echoes
            // the input back on failure (e.g. "./cards/Tank_Gleft.png") and signals the
            // miss via resolvedPathExists=false, so an empty-string check would
            // mis-flag those rows as resolved.
            const bool unresolvedUnderPreview = !newDetails.resolvedPathExists;

            slot.changedMask[i] = changed;
            slot.unresolvedMask[i] = unresolvedUnderPreview;
            if (changed) {
                ++slot.changedCount;
            }
            if (unresolvedUnderPreview) {
                ++slot.unresolvedCount;
            }

            if (unresolvedUnderPreview) {
                UsdUtilsAssetPathInfo previewInfo;
                previewInfo.originalPath = infos[i].originalPath;
                previewInfo.evaluatedPath = infos[i].evaluatedPath;
                // Pass the echoed-back path so the "resolved up to this path '...'"
                // suffix in to_str() carries useful debug info even though resolution
                // failed.
                previewInfo.resolvedPath = newResolvedStr;
                previewInfo.resolved = false;
                previewInfo.resolutionDetails = newDetails;
                std::string msg = previewInfo.to_str();
                if (msg.empty()) {
                    msg = "Path could not be resolved";
                }
                slot.previewedErrorMessages[i] = std::move(msg);
            } else {
                slot.previewedResolvedPaths[i] = newResolvedStr;
            }
        }
        slot.valid = true;
        return slot;
    }

    void invalidatePreviewCache() { previewByStage.clear(); }

    // Returns true when `stages` matches the set of stages currently held by
    // assetPathInfoCache (compared by UsdStageRefPtr identity, not by root layer
    // identifier -- a brand-new stage with the same identifier must still count as a
    // change so the per-stage cache gets rebuilt). Used by refreshStagesFromFunctor()
    // to skip the heavy per-stage rescan when nothing has changed.
    bool stageSetMatchesCache(const std::vector<pxr::UsdStageRefPtr>& stages) const
    {
        const auto cached = assetPathInfoCache.GetStages();
        if (cached.size() != stages.size()) {
            return false;
        }
        std::unordered_set<pxr::UsdStageWeakPtr, pxr::TfHash> cachedSet;
        cachedSet.reserve(cached.size());
        for (const auto& w : cached) {
            cachedSet.insert(w);
        }
        for (const auto& s : stages) {
            // Null inputs are intentionally treated as a cache miss so callers force a
            // refresh rather than getting a false "match" against expired weak pointers
            // that GetStages() may surface as null-equivalent entries.
            if (!s || cachedSet.find(pxr::UsdStageWeakPtr(s)) == cachedSet.end()) {
                return false;
            }
        }
        return true;
    }

    std::unique_ptr<Ui::AssetPathViewerWidget> ui = nullptr;
    PathTableModel*                            pathTableModel = nullptr;
    PathSortProxyModel*                        proxyModel = nullptr;
    ToggleSwitch*                              unresolvedOnlyToggleSwitch = nullptr;
    QLabel*                                    notFoundLabel = nullptr;
    // Debounces search input so the proxy filter is only re-evaluated after the user
    // pauses typing, rather than on every keystroke.
    QTimer*            searchDebounceTimer = nullptr;
    AssetPathInfoCache assetPathInfoCache;

    // Cached row/stage state icons. Built once in the widget ctor so iconForStageState()
    // and PathTableModel::data() don't pay the cost of constructing a fresh QIcon (with
    // three addFile() calls) for every row or every combo update.
    QIcon unresolvedPreviewIcon;
    QIcon unresolvedIcon;
    QIcon resolvedPreviewIcon;
    QIcon resolvedIcon;

    std::function<std::vector<pxr::UsdStageRefPtr>()> getStagesFunctor;

    // Preview state. previewActive flips when the dialog detects unapplied edits. The cache
    // is keyed by UsdStageWeakPtr so entries drop naturally when stages disappear.
    Settings                                                                  previewSettings;
    bool                                                                      previewActive = false;
    std::unordered_map<pxr::UsdStageWeakPtr, PreviewStageResult, pxr::TfHash> previewByStage;
};

AssetPathViewerWidget::AssetPathViewerWidget(QWidget* parent)
    : QWidget(parent)
    , d_ptr(new AssetPathViewerWidgetPrivate(new Ui::AssetPathViewerWidget()))
{
    Q_D(AssetPathViewerWidget);

    d->ui->setupUi(this);
    const auto& host = ApplicationHost::instance();

    connect(
        d->ui->stageSelectorWidget,
        &QComboBox::currentIndexChanged,
        this,
        &AssetPathViewerWidget::onStageSelectorIndexChanged);

    auto* comboStyle = new IconAfterTextComboStyle(d->ui->stageSelectorWidget->style());

    d->ui->stageSelectorWidget->setStyle(comboStyle);
    // According to the Qt documentation, setStyle doesn't take ownership of the
    // passed-in style. To be safe, we set the parent ourselves explicitly
    // (afterwards) to ensure proper cleanup.
    comboStyle->setParent(d->ui->stageSelectorWidget);

    d->ui->stageSelectorWidget->setItemDelegate(
        new IconAfterTextDelegate(d->ui->stageSelectorWidget));

    d->unresolvedOnlyToggleSwitch = new ToggleSwitch(tr("Show errors only"), this);
    d->ui->stageSelectorLayout->addWidget(d->unresolvedOnlyToggleSwitch);

    auto* separator = new QFrame(this);
    separator->setFrameShape(QFrame::VLine);
    separator->setFrameShadow(QFrame::Sunken);
    d->ui->stageSelectorLayout->addWidget(separator);

    auto*     refreshButton = new QToolButton(this);
    const int iconSize = host.pm(ApplicationHost::PixelMetric::IconSize);
    refreshButton->setAutoRaise(true);
    refreshButton->setToolTip(tr("Refresh"));
    refreshButton->setIconSize(QSize(iconSize, iconSize));
    QIcon refreshIcon = host.icon(ApplicationHost::IconName::Refresh);
    QIcon refreshHoverIcon = host.icon(ApplicationHost::IconName::RefreshHover);
    refreshIcon.addPixmap(refreshHoverIcon.pixmap(QSize(iconSize, iconSize)), QIcon::Active);
    refreshButton->setIcon(refreshIcon);
    d->ui->stageSelectorLayout->addWidget(refreshButton);

    QObject::connect(refreshButton, &QToolButton::clicked, this, [this]() {
        // Manual refresh must bypass the stage-set fast path and rescan unconditionally.
        refreshStagesFromFunctor(/*force=*/true);
    });

    d->ui->infoBarFrame->setFixedHeight(host.pm(ApplicationHost::PixelMetric::ItemHeight));

    d->ui->infoBarLayout->setSpacing(host.pm(ApplicationHost::PixelMetric::ResizableContentMargin));

    const bool savedToggleState
        = host.loadPersistentData(kAdskResolverPathViewerSettingsGroup, kUnresolvedOnlyToggleSwitch)
              .toBool();
    d->unresolvedOnlyToggleSwitch->setChecked(savedToggleState);

    d->pathTableModel = new PathTableModel(this);

    d->unresolvedPreviewIcon = host.icon(ApplicationHost::IconName::UnresolvedPreview);
    d->unresolvedIcon = host.icon(ApplicationHost::IconName::Unresolved);
    d->resolvedPreviewIcon = host.icon(ApplicationHost::IconName::ResolvedPreview);
    d->resolvedIcon = host.icon(ApplicationHost::IconName::Resolved);

    // Order must match AssetPathViewerWidgetPrivate::sortValueFor():
    // 0=UnresolvedPreview, 1=Unresolved, 2=ResolvedPreview, 3=Resolved.
    d->pathTableModel->setStateIcons({
        d->unresolvedPreviewIcon,
        d->unresolvedIcon,
        d->resolvedPreviewIcon,
        d->resolvedIcon,
    });

    d->proxyModel = new PathSortProxyModel(this);
    d->proxyModel->setSourceModel(d->pathTableModel);
    d->proxyModel->setShowUnresolvedOnly(savedToggleState);
    d->ui->pathTableView->setModel(d->proxyModel);

    connect(d->unresolvedOnlyToggleSwitch, &QAbstractButton::toggled, this, [this](bool checked) {
        Q_D(AssetPathViewerWidget);
        d->proxyModel->setShowUnresolvedOnly(checked);
        ApplicationHost::instance().savePersistentData(
            kAdskResolverPathViewerSettingsGroup, kUnresolvedOnlyToggleSwitch, checked);
        d->updateNotFoundLabel();
    });

    d->ui->searchLineEdit->setPlaceholderText(tr("Search"));
    d->ui->searchLineEdit->setMaximumWidth(200);

    auto* clearAction = d->ui->searchLineEdit->addAction(
        host.icon(ApplicationHost::IconName::ClearText), QLineEdit::TrailingPosition);
    clearAction->setVisible(false);
    connect(clearAction, &QAction::triggered, d->ui->searchLineEdit, &QLineEdit::clear);
    d->searchDebounceTimer = new QTimer(this);
    d->searchDebounceTimer->setSingleShot(true);
    d->searchDebounceTimer->setInterval(250);

    connect(
        d->ui->searchLineEdit,
        &QLineEdit::textChanged,
        this,
        [this, clearAction](const QString& text) {
            Q_D(AssetPathViewerWidget);
            clearAction->setVisible(!text.isEmpty());
            d->searchDebounceTimer->start();
        });

    connect(d->searchDebounceTimer, &QTimer::timeout, this, [this]() {
        Q_D(AssetPathViewerWidget);
        d->proxyModel->setFilterText(d->ui->searchLineEdit->text());
        d->updateNotFoundLabel();
    });

    d->ui->pathTableView->setItemDelegateForColumn(
        PathTableModel::StateIcon, new CenteredIconDelegate(this));

    auto* middleElideDelegate = new MiddleElideDelegate(this);
    d->ui->pathTableView->setItemDelegateForColumn(PathTableModel::Path, middleElideDelegate);
    d->ui->pathTableView->setItemDelegateForColumn(
        PathTableModel::ResolvedPath, middleElideDelegate);
    d->ui->pathTableView->setItemDelegateForColumn(PathTableModel::Error, middleElideDelegate);
    d->ui->pathTableView->setTextElideMode(Qt::ElideNone);

    auto*     header = d->ui->pathTableView->horizontalHeader();
    const int errorIconColumnWidth = qRound(host.uiScale() * 25.0f);
    header->setSectionResizeMode(PathTableModel::StateIcon, QHeaderView::Fixed);
    header->resizeSection(PathTableModel::StateIcon, errorIconColumnWidth);
    header->setSectionResizeMode(PathTableModel::Path, QHeaderView::Interactive);
    header->setSectionResizeMode(PathTableModel::ResolvedPath, QHeaderView::Interactive);
    header->setSectionResizeMode(PathTableModel::Error, QHeaderView::Interactive);
    header->setStretchLastSection(true);

    d->ui->pathTableView->verticalHeader()->hide();
    d->ui->pathTableView->setSortingEnabled(true);
    d->ui->pathTableView->sortByColumn(PathTableModel::StateIcon, Qt::AscendingOrder);

    d->notFoundLabel = new QLabel(d->ui->pathTableView->viewport());
    d->notFoundLabel->setAlignment(Qt::AlignCenter);
    d->notFoundLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto* opacityEffect = new QGraphicsOpacityEffect(d->notFoundLabel);
    opacityEffect->setOpacity(0.5);
    d->notFoundLabel->setGraphicsEffect(opacityEffect);
    d->notFoundLabel->setVisible(false);

    auto* resizeFilter
        = new ViewportResizeFilter(d->notFoundLabel, d->ui->pathTableView->viewport());
    d->ui->pathTableView->viewport()->installEventFilter(resizeFilter);

    d->updateNotFoundLabel();

    connect(&host, &ApplicationHost::uiScaleChanged, this, [this]() {
        Q_D(AssetPathViewerWidget);
        const auto& h = ApplicationHost::instance();
        auto*       hdr = d->ui->pathTableView->horizontalHeader();
        hdr->resizeSection(PathTableModel::StateIcon, qRound(h.uiScale() * 25.0f));
    });
}

void AssetPathViewerWidget::addListPanel(const std::vector<AssetPathEntry>& entries)
{
    Q_D(AssetPathViewerWidget);

    std::vector<PathTableModel::Row> newRows;
    newRows.reserve(entries.size());
    for (const auto& entry : entries) {
        // When a preview is active for this entry, trust the previewed resolution status
        // so the row icon agrees with the stage-selector icon (both driven by
        // ensurePreviewFor's unresolvedMask).
        const bool unresolved
            = entry.previewActive ? entry.wouldBeUnresolvedUnderPreview : entry.isUnresolved();
        const bool changed = entry.wouldChangeUnderPreview;

        PathTableModel::Row row;
        row.path = QString::fromStdString(entry.path);
        row.resolvedPath = QString::fromStdString(entry.resolvedPath);
        // Flatten newlines so multi-line resolver errors don't expand the Error column's
        // row height; a one-shot replace at construction keeps paint/sort/filter free of
        // any per-call cost. Tooltip uses the same string -- acceptable trade-off.
        row.errorMessage = QString::fromStdString(entry.errorMessage)
                               .replace(QLatin1Char('\n'), QLatin1Char(' '))
                               .replace(QLatin1Char('\r'), QLatin1Char(' '));
        row.errorSortValue = AssetPathViewerWidgetPrivate::sortValueFor(unresolved, changed);
        newRows.push_back(std::move(row));
    }
    d->pathTableModel->addRows(std::move(newRows));
    d->updateNotFoundLabel();
}

void AssetPathViewerWidget::clearEntries()
{
    Q_D(AssetPathViewerWidget);
    d->pathTableModel->clear();
    d->updateNotFoundLabel();
}

bool AssetPathViewerWidget::hasEntries() const
{
    Q_D(const AssetPathViewerWidget);
    return d->pathTableModel->rowCount() > 0;
}

int AssetPathViewerWidget::itemSize() const
{
    Q_D(const AssetPathViewerWidget);
    return d->pathTableModel->rowCount();
}

void AssetPathViewerWidget::updateStageSelector(
    const std::vector<pxr::UsdStageRefPtr>& stages,
    bool                                    updateOnlySelected /* = false */)
{
    Q_D(AssetPathViewerWidget);

    if (!updateOnlySelected) {
        d->ui->stageSelectorWidget->clear();
        d->assetPathInfoCache.Clear();
        // Asset path info cache was cleared so all preview entries are stale.
        d->invalidatePreviewCache();
    }

    const bool wasBlocked = d->ui->stageSelectorWidget->blockSignals(true);

    for (const auto& stage : stages) {
        if (!stage) {
            continue;
        }

        pxr::SdfLayerHandle rootLayer = stage->GetRootLayer();
        if (!rootLayer) {
            continue;
        }

        const QString  displayName = QString::fromStdString(rootLayer->GetDisplayName());
        const QVariant identifier
            = QVariant::fromValue(QString::fromStdString(rootLayer->GetIdentifier()));

        // Rebuild the cache entry for this stage.
        d->assetPathInfoCache.RemoveStage(stage);
        d->assetPathInfoCache.AddStage(stage);
        // Stage's asset info just got rebuilt; drop any preview entry for it so the next
        // ensurePreviewFor() call recomputes against the fresh asset info indices.
        d->previewByStage.erase(stage);

        const bool  hasUnresolved = d->stageHasUnresolvedForIcon(stage);
        const bool  hasChanges = d->previewActive && d->ensurePreviewFor(stage).changedCount > 0;
        const QIcon stageIcon = d->iconForStageState(hasUnresolved, hasChanges);

        if (updateOnlySelected) {
            int existingIndex = d->ui->stageSelectorWidget->findData(identifier);
            if (existingIndex >= 0) {
                d->ui->stageSelectorWidget->setItemText(existingIndex, displayName);
                d->ui->stageSelectorWidget->setItemIcon(existingIndex, stageIcon);
                continue;
            }
        }

        d->ui->stageSelectorWidget->addItem(stageIcon, displayName, identifier);
    }

    d->ui->stageSelectorWidget->blockSignals(wasBlocked);
}

void AssetPathViewerWidget::updateStageSelectorIcons()
{
    Q_D(AssetPathViewerWidget);

    auto*      combo = d->ui->stageSelectorWidget;
    const auto stages = d->assetPathInfoCache.GetStages();
    for (int i = 0; i < combo->count(); ++i) {
        const QString     identifier = combo->itemData(i).toString();
        const std::string identifierStr = identifier.toStdString();

        pxr::UsdStageRefPtr matchedStage;
        for (const auto& weak : stages) {
            const pxr::UsdStageRefPtr stage = weak;
            if (!stage) {
                continue;
            }
            const auto rootLayer = stage->GetRootLayer();
            if (rootLayer && rootLayer->GetIdentifier() == identifierStr) {
                matchedStage = stage;
                break;
            }
        }
        if (!matchedStage) {
            continue;
        }

        const bool hasUnresolved = d->stageHasUnresolvedForIcon(matchedStage);
        const bool hasChanges
            = d->previewActive && d->ensurePreviewFor(matchedStage).changedCount > 0;
        combo->setItemIcon(i, d->iconForStageState(hasUnresolved, hasChanges));
    }
}

bool AssetPathViewerWidget::selectStage(const pxr::UsdStageRefPtr& stage)
{
    Q_D(AssetPathViewerWidget);
    if (!stage) {
        return false;
    }
    pxr::SdfLayerHandle rootLayer = stage->GetRootLayer();
    if (!rootLayer) {
        return false;
    }
    const QVariant identifier
        = QVariant::fromValue(QString::fromStdString(rootLayer->GetIdentifier()));
    int index = d->ui->stageSelectorWidget->findData(identifier);
    if (index < 0) {
        return false;
    }
    const bool wasBlocked = d->ui->stageSelectorWidget->blockSignals(true);
    d->ui->stageSelectorWidget->setCurrentIndex(index);
    d->ui->stageSelectorWidget->blockSignals(wasBlocked);
    refreshList(stage, false);
    return true;
}

void AssetPathViewerWidget::refreshList(
    const pxr::UsdStageRefPtr& stage,
    bool                       rebuildCache /* = false */)
{
    Q_D(AssetPathViewerWidget);

    clearEntries();

    if (!stage) {
        return;
    }

    if (rebuildCache) {
        d->assetPathInfoCache.AddStage(stage, /*force=*/true);
        // Cached preview rows are indexed against the previous infos vector, so they must
        // be invalidated whenever the underlying cache for this stage is rebuilt.
        d->previewByStage.erase(stage);
    }

    const auto&               assetPathInfos = d->assetPathInfoCache.GetAssetInfoForStage(stage);
    const PreviewStageResult& preview = d->ensurePreviewFor(stage);

    std::vector<AssetPathEntry> entries;
    entries.reserve(assetPathInfos.size());
    for (size_t i = 0; i < assetPathInfos.size(); ++i) {
        const auto&        info = assetPathInfos[i];
        const std::string& path
            = info.evaluatedPath.empty() ? info.originalPath : info.evaluatedPath;
        AssetPathEntry entry;
        if (info.resolved) {
            entry = { path, info.resolvedPath, "", false };
        } else {
            std::string errorMessage = info.to_str();
            if (errorMessage.empty()) {
                errorMessage = "Path could not be resolved";
            }
            entry = { path, "", errorMessage, false };
        }
        entry.wouldChangeUnderPreview
            = preview.valid && i < preview.changedMask.size() && preview.changedMask[i];
        // Tells addListPanel to use wouldBeUnresolvedUnderPreview instead of
        // isUnresolved() for the row icon, so a row the preview would resolve flips to
        // ResolvedPreview even though the cached errorMessage is still non-empty.
        entry.previewActive = d->previewActive && preview.valid && !preview.unresolvedMask.empty();
        entry.wouldBeUnresolvedUnderPreview
            = entry.previewActive && i < preview.unresolvedMask.size() && preview.unresolvedMask[i];

        // While preview is active, override the Resolved Path column and Error tooltip
        // with the strings ensurePreviewFor stashed for the preview settings. Exactly
        // one of resolved path / error message is set per row (resolved/unresolved
        // branches), mirroring the cache path above.
        const bool previewRowValid = preview.valid && !preview.previewedResolvedPaths.empty()
            && i < preview.previewedResolvedPaths.size();
        if (previewRowValid) {
            const std::string& prevError = preview.previewedErrorMessages[i];
            if (!prevError.empty()) {
                entry.resolvedPath = "";
                entry.errorMessage = prevError;
            } else {
                entry.resolvedPath = preview.previewedResolvedPaths[i];
                entry.errorMessage = "";
            }
        }

        entries.push_back(std::move(entry));
    }

    addListPanel(entries);

    // Keep the info bar in sync with the just-rendered stage's preview state. The bar is
    // shown whenever a preview is active; the accent color and summary differentiate the
    // "paths will change" case from the "settings changed but resolution is identical" case.
    if (d->previewActive && preview.valid) {
        const int     totalCount = static_cast<int>(preview.changedMask.size());
        const bool    hasChanges = preview.changedCount > 0;
        const QString summary = hasChanges
            // %n is the plural-aware *changed* count; %1 is the total number of paths in
            // the preview (changed + unchanged), so the summary reads "X/Y path(s) will change".
            ? tr("%n/%1 path(s) will change", "", preview.changedCount).arg(totalCount)
            : tr("No paths will change");
        const QString description = tr("Path resolution preview with un-applied settings.");
        setInfoBar(summary, description, hasChanges);
        setInfoBarVisible(true);
    } else {
        setInfoBarVisible(false);
    }
}

pxr::UsdStageRefPtr AssetPathViewerWidget::getSelectedStage() const
{
    Q_D(const AssetPathViewerWidget);
    QString layerIdentifier = d->ui->stageSelectorWidget->currentData().toString();
    if (layerIdentifier.isEmpty()) {
        return {};
    }

    auto allStages = d->assetPathInfoCache.GetStages();

    for (const auto& s : allStages) {
        if (!s) {
            continue;
        }
        PXR_NS::SdfLayerHandle rootLayer = s->GetRootLayer();
        if (rootLayer && rootLayer->GetIdentifier() == layerIdentifier.toStdString()) {
            return s;
        }
    }
    return {};
}

void AssetPathViewerWidget::onStageSelectorIndexChanged(int index)
{
    Q_UNUSED(index);
    pxr::UsdStageRefPtr stage = getSelectedStage();
    if (!stage) {
        return;
    }
    refreshList(stage, false);
}

void AssetPathViewerWidget::setGetStagesFunctor(
    std::function<std::vector<pxr::UsdStageRefPtr>()> getStagesFunctor)
{
    Q_D(AssetPathViewerWidget);
    d->getStagesFunctor = getStagesFunctor;
}

void AssetPathViewerWidget::refreshStagesFromFunctor(bool force /* = false */)
{
    Q_D(AssetPathViewerWidget);
    if (!d->getStagesFunctor) {
        return;
    }

    auto stages = d->getStagesFunctor();

    // Skip the per-stage rescan when the stage set is unchanged; cache, combo box and
    // current rows are all still consistent. force=true bypasses this fast path.
    if (!force && d->stageSetMatchesCache(stages)) {
        return;
    }

    auto previousStage = getSelectedStage();
    updateStageSelector(stages);

    if (previousStage) {
        auto prevLayer = previousStage->GetRootLayer();
        if (prevLayer) {
            for (const auto& stage : stages) {
                if (stage && stage->GetRootLayer()
                    && stage->GetRootLayer()->GetIdentifier() == prevLayer->GetIdentifier()) {
                    selectStage(stage);
                    return;
                }
            }
        }
    }

    if (!stages.empty()) {
        selectStage(stages[0]);
    }
}

void AssetPathViewerWidget::setInfoBar(
    const QString& summary,
    const QString& description,
    bool           hasChanges)
{
    Q_D(AssetPathViewerWidget);
    d->ui->infoBarSummaryLabel->setText(summary);
    d->ui->infoBarDescriptionLabel->setText(description);

    const auto&  host = ApplicationHost::instance();
    const QColor accentColor = host.themeColor(
        hasChanges ? ApplicationHost::ThemeColors::InfoBarAccentWithChange
                   : ApplicationHost::ThemeColors::InfoBarAccentNoChange);

    QPalette stripPal = d->ui->infoBarAccentStrip->palette();
    stripPal.setColor(QPalette::Window, accentColor);
    d->ui->infoBarAccentStrip->setPalette(stripPal);
}

void AssetPathViewerWidget::setInfoBarVisible(bool visible)
{
    Q_D(AssetPathViewerWidget);
    d->ui->infoBarFrame->setVisible(visible);
}

AssetPathViewerWidget::~AssetPathViewerWidget() = default;

void AssetPathViewerWidget::setPreviewSettings(const Settings& previewSettings)
{
    Q_D(AssetPathViewerWidget);
    d->previewSettings = previewSettings;
    d->previewActive = true;
    d->invalidatePreviewCache();
}

void AssetPathViewerWidget::clearPreviewSettings()
{
    Q_D(AssetPathViewerWidget);
    if (!d->previewActive && d->previewByStage.empty()) {
        setInfoBarVisible(false);
        return;
    }
    d->previewActive = false;
    d->previewSettings = Settings();
    setInfoBarVisible(false);
    d->invalidatePreviewCache();
}

} // namespace Extensions
} // namespace UsdAssetResolver
} // namespace Adsk
