/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * Author:     LiuMingHang <liuminghang0821@gmail.com>
 *
 * Maintainer: LiuMingHang <liuminghang0821@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "inpagefilepicker.h"
#include "runtime/slideshow.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFrame>
#include <QHash>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QShortcut>
#include <QStandardPaths>
#include <QStyle>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>
#include <QHBoxLayout>


// QRegularExpression::wildcardToRegularExpression 是 Qt 5.12 才有的；Qt 5.11 用等价展开。
static QRegularExpression wildcardRegex(const QString &pattern)
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
    return QRegularExpression(QRegularExpression::wildcardToRegularExpression(pattern),
                              QRegularExpression::CaseInsensitiveOption);
#else
    QString rx = QRegularExpression::escape(pattern);
    rx.replace(QStringLiteral("\\*"), QStringLiteral(".*"));
    rx.replace(QStringLiteral("\\?"), QStringLiteral("."));
    return QRegularExpression(QStringLiteral("\\A") + rx + QStringLiteral("\\z"),
                              QRegularExpression::CaseInsensitiveOption);
#endif
}

namespace {

/** @brief 本次会话中各用途最近一次成功选择的目录 */
QHash<QString, QString> g_lastDirs;

/** @brief 复用 InPageFilePicker 上下文的译文 */
QString pickerTr(const char *text)
{
    return QCoreApplication::translate("InPageFilePicker", text);
}

bool isReadableDir(const QString &path)
{
    if (path.isEmpty()) {
        return false;
    }
    const QFileInfo fi(path);
    return fi.exists() && fi.isDir() && fi.isReadable();
}

QString expandTildePath(const QString &text)
{
    QString p = text.trimmed();
    if (p.startsWith(QLatin1String("file://"))) {
        p = QUrl(p).toLocalFile();
    }
    if (p == QLatin1String("~")) {
        return QDir::homePath();
    }
    if (p.startsWith(QLatin1String("~/"))) {
        return QDir::homePath() + p.mid(1);
    }
    return p;
}

QString fallbackDir()
{
    const QString home = QDir::homePath();
    if (isReadableDir(home)) {
        return home;
    }
    return QStringLiteral("/");
}

/** @brief 未绑定宿主时的原生文件对话框过滤字符串 */
QString nativeFilterString(const InPageUi::FileRequest &req)
{
    QList<InPageUi::FileRequest::FilterGroup> groups;
    if (!req.filters.isEmpty()) {
        groups = req.filters;
    } else if (!req.nameFilters.isEmpty()) {
        groups.append(InPageUi::FileRequest::FilterGroup(QString(), req.nameFilters));
    } else if (req.preset != InPageUi::FileRequest::Preset::Custom) {
        groups = InPageFileCard::presetFilters(req.preset);
    }
    QStringList parts;
    for (int i = 0; i < groups.size(); ++i) {
        const InPageUi::FileRequest::FilterGroup &g = groups.at(i);
        if (g.patterns.isEmpty()) {
            continue;
        }
        QString label = g.label.isEmpty() ? pickerTr("Files") : g.label;
        parts << QStringLiteral("%1 (%2)").arg(label, g.patterns.join(QLatin1Char(' ')));
    }
    return parts.join(QStringLiteral(";;"));
}

QString nativeStartDir(const InPageUi::FileRequest &req)
{
    QString raw = req.startDir;
    if (!raw.isEmpty()) {
        raw = expandTildePath(raw);
        const QFileInfo fi(raw);
        if (isReadableDir(fi.absoluteFilePath())) {
            return fi.absoluteFilePath();
        }
        const QFileInfo parent(QFileInfo(raw).absolutePath());
        if (isReadableDir(parent.absoluteFilePath())) {
            return parent.absoluteFilePath();
        }
    }
    return fallbackDir();
}

} // namespace

/** @brief 文件列表模型：按页内风格输出本地化表头并让数值列右对齐 */
class InPageFileModel : public QFileSystemModel
{
public:
    explicit InPageFileModel(QObject *parent) : QFileSystemModel(parent) {}

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation == Qt::Horizontal) {
            if (role == Qt::DisplayRole) {
                if (section == 0) {
                    return pickerTr("Name");
                }
                if (section == 1) {
                    return pickerTr("Size");
                }
                if (section == 3) {
                    return pickerTr("Modified");
                }
            } else if (role == Qt::TextAlignmentRole) {
                if (section == 1 || section == 3) {
                    return int(Qt::AlignRight | Qt::AlignVCenter);
                }
            }
        }
        return QFileSystemModel::headerData(section, orientation, role);
    }
};

static QStringList videoFilterPatterns()
{
    return QStringList() << QStringLiteral("*.mp4") << QStringLiteral("*.mkv")
                         << QStringLiteral("*.avi") << QStringLiteral("*.mov")
                         << QStringLiteral("*.webm");
}

static QStringList imageFilterPatterns()
{
    QStringList patterns;
    const QStringList suffixes = Slideshow::supportedImageSuffixes();
    for (const QString &suffix : suffixes)
        patterns << QStringLiteral("*.") + suffix;
    return patterns;
}

QString InPageFileCard::presetTitle(InPageUi::FileRequest::Preset preset)
{
    switch (preset) {
    case InPageUi::FileRequest::Preset::WallpaperVideo:
        return pickerTr("Select wallpaper file");
    case InPageUi::FileRequest::Preset::ImportVideos:
        return pickerTr("Import videos");
    case InPageUi::FileRequest::Preset::ThumbnailImage:
        return pickerTr("Select thumbnail");
    case InPageUi::FileRequest::Preset::UploadVideo:
        return pickerTr("Select video file");
    case InPageUi::FileRequest::Preset::SteamDirectory:
        return pickerTr("Select Wallpaper Engine directory");
    case InPageUi::FileRequest::Preset::ApplicationFile:
        return pickerTr("Select application");
    case InPageUi::FileRequest::Preset::Custom:
    default:
        return pickerTr("Select Path");
    }
}

QList<InPageUi::FileRequest::FilterGroup> InPageFileCard::presetFilters(InPageUi::FileRequest::Preset preset)
{
    QList<InPageUi::FileRequest::FilterGroup> groups;
    const InPageUi::FileRequest::FilterGroup allFiles(pickerTr("All files"), QStringList() << QStringLiteral("*"));
    switch (preset) {
    case InPageUi::FileRequest::Preset::WallpaperVideo:
    case InPageUi::FileRequest::Preset::ImportVideos: {
        // 壁纸选择与本地导入同时支持视频与图片/动图；默认分组展示全部壁纸文件，
        // 需要缩小范围时可在下拉框切到「视频」或「图片」。
        QStringList combined = videoFilterPatterns();
        combined += imageFilterPatterns();
        groups.append(InPageUi::FileRequest::FilterGroup(pickerTr("Wallpapers"), combined));
        groups.append(InPageUi::FileRequest::FilterGroup(pickerTr("Videos"), videoFilterPatterns()));
        groups.append(InPageUi::FileRequest::FilterGroup(pickerTr("Images"), imageFilterPatterns()));
        groups.append(allFiles);
        break;
    }
    case InPageUi::FileRequest::Preset::UploadVideo:
        groups.append(InPageUi::FileRequest::FilterGroup(pickerTr("Videos"), videoFilterPatterns()));
        groups.append(allFiles);
        break;
    case InPageUi::FileRequest::Preset::ThumbnailImage:
        groups.append(InPageUi::FileRequest::FilterGroup(pickerTr("Images"), imageFilterPatterns()));
        groups.append(allFiles);
        break;
    case InPageUi::FileRequest::Preset::ApplicationFile:
        groups.append(InPageUi::FileRequest::FilterGroup(
            pickerTr("Applications"), QStringList() << QStringLiteral("*.desktop")));
        break;
    case InPageUi::FileRequest::Preset::SteamDirectory:
    case InPageUi::FileRequest::Preset::Custom:
    default:
        break;
    }
    return groups;
}

InPageUi::FileRequest::Mode InPageFileCard::presetMode(InPageUi::FileRequest::Preset preset)
{
    switch (preset) {
    case InPageUi::FileRequest::Preset::ImportVideos:
        return InPageUi::FileRequest::Mode::OpenFiles;
    case InPageUi::FileRequest::Preset::SteamDirectory:
        return InPageUi::FileRequest::Mode::ExistingDirectory;
    case InPageUi::FileRequest::Preset::WallpaperVideo:
    case InPageUi::FileRequest::Preset::ThumbnailImage:
    case InPageUi::FileRequest::Preset::UploadVideo:
    case InPageUi::FileRequest::Preset::ApplicationFile:
    case InPageUi::FileRequest::Preset::Custom:
    default:
        return InPageUi::FileRequest::Mode::OpenFile;
    }
}

QString InPageFileCard::nativePickFile(QWidget *parent, const InPageUi::FileRequest &req)
{
    const QString title = req.title.isEmpty() ? presetTitle(req.preset) : req.title;
    const bool dirMode = (req.preset == InPageUi::FileRequest::Preset::SteamDirectory)
                         || (req.mode == InPageUi::FileRequest::Mode::ExistingDirectory);
    const QString start = nativeStartDir(req);
    if (dirMode) {
        return QFileDialog::getExistingDirectory(parent, title, start);
    }
    return QFileDialog::getOpenFileName(parent, title, start, nativeFilterString(req));
}

QStringList InPageFileCard::nativePickFiles(QWidget *parent, const InPageUi::FileRequest &req)
{
    const QString title = req.title.isEmpty() ? presetTitle(req.preset) : req.title;
    const bool dirMode = (req.preset == InPageUi::FileRequest::Preset::SteamDirectory)
                         || (req.mode == InPageUi::FileRequest::Mode::ExistingDirectory);
    const QString start = nativeStartDir(req);
    if (dirMode) {
        const QString dir = QFileDialog::getExistingDirectory(parent, title, start);
        return dir.isEmpty() ? QStringList() : QStringList() << dir;
    }
    return QFileDialog::getOpenFileNames(parent, title, start, nativeFilterString(req));
}

InPageFileCard::InPageFileCard(const InPageUi::FileRequest &req, const QSize &availableSize,
                               bool singleResult, std::function<void(const QStringList &)> done)
    : QWidget(nullptr), m_req(req), m_singleResult(singleResult), m_done(std::move(done))
{
    setObjectName("inPageFileCard");
    setAttribute(Qt::WA_StyledBackground, true);
    setFocusPolicy(Qt::StrongFocus);

    // ---- 解析模式 ----
    if (m_req.preset == InPageUi::FileRequest::Preset::Custom) {
        if (m_req.mode == InPageUi::FileRequest::Mode::ExistingDirectory) {
            m_mode = InPageUi::FileRequest::Mode::ExistingDirectory;
        } else if (m_req.mode == InPageUi::FileRequest::Mode::OpenFiles || m_req.multiple) {
            m_mode = InPageUi::FileRequest::Mode::OpenFiles;
        } else {
            m_mode = InPageUi::FileRequest::Mode::OpenFile;
        }
    } else {
        m_mode = presetMode(m_req.preset);
    }
    if (m_singleResult && m_mode == InPageUi::FileRequest::Mode::OpenFiles) {
        m_mode = InPageUi::FileRequest::Mode::OpenFile;
    }

    // ---- 解析过滤分组 ----
    if (!m_req.filters.isEmpty()) {
        m_filterGroups = m_req.filters;
    } else if (!m_req.nameFilters.isEmpty()) {
        m_filterGroups.append(InPageUi::FileRequest::FilterGroup(QString(), m_req.nameFilters));
    } else if (m_req.preset != InPageUi::FileRequest::Preset::Custom) {
        m_filterGroups = presetFilters(m_req.preset);
    }
    if (m_mode == InPageUi::FileRequest::Mode::ExistingDirectory) {
        m_filterGroups.clear();
    }

    // ---- 尺寸：宽 qMin(720, layer-32)，高 qMin(500, layer-32) ----
    int width = 720;
    int height = 500;
    if (availableSize.width() > 32) {
        width = qMin(720, qMax(520, availableSize.width() - 32));
    }
    if (availableSize.height() > 32) {
        height = qMin(500, qMax(360, availableSize.height() - 32));
    }
    setFixedSize(width, height);

    // ---- 起始目录 ----
    m_lastDirKey = QString::number(static_cast<int>(m_req.preset)) + QLatin1Char('|') + m_req.nameFilters.join(QLatin1Char(','));
    m_currentDir = resolveInitialDir(m_req.startDir);

    buildUi();
    applyFilterGroup(0);
    navigateTo(m_currentDir);
    setFocusProxy(m_tree);

    // Esc 等价于取消：关闭文件卡并回到下层（上传面板 / 主界面）
    QShortcut *esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    esc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(esc, &QShortcut::activated, this, &InPageFileCard::cancel);
}

void InPageFileCard::buildUi()
{
    const QString title = m_req.title.isEmpty() ? presetTitle(m_req.preset) : m_req.title;

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- 标题栏 44 ----
    QWidget *head = new QWidget(this);
    head->setObjectName("inPageFileHead");
    head->setAttribute(Qt::WA_StyledBackground, true);
    head->setFixedHeight(44);
    QHBoxLayout *headLayout = new QHBoxLayout(head);
    headLayout->setContentsMargins(20, 0, 10, 0);
    headLayout->setSpacing(6);

    m_title = new QLabel(title, head);
    m_title->setObjectName("inPageFilePathTitle");
    headLayout->addWidget(m_title);
    headLayout->addStretch();

    QPushButton *closeBtn = new QPushButton(head);
    closeBtn->setObjectName("inPageFileClose");
    closeBtn->setIcon(QIcon(QStringLiteral(":/icons/close.svg")));
    closeBtn->setIconSize(QSize(15, 15));
    closeBtn->setFixedSize(28, 28);
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setFocusPolicy(Qt::NoFocus);
    closeBtn->setToolTip(pickerTr("Cancel"));
    connect(closeBtn, &QPushButton::clicked, this, &InPageFileCard::cancel);
    headLayout->addWidget(closeBtn);
    root->addWidget(head);

    // ---- 路径栏 44 ----
    QWidget *pathRow = new QWidget(this);
    pathRow->setObjectName("inPageFilePathRow");
    pathRow->setAttribute(Qt::WA_StyledBackground, true);
    pathRow->setFixedHeight(44);
    QHBoxLayout *pathLayout = new QHBoxLayout(pathRow);
    pathLayout->setContentsMargins(16, 0, 14, 0);
    pathLayout->setSpacing(7);

    const auto makeIconButton = [this, pathRow](const QString &iconPath, const QString &tip) {
        QPushButton *btn = new QPushButton(pathRow);
        btn->setObjectName("inPageFileIconBtn");
        btn->setIcon(QIcon(iconPath));
        btn->setIconSize(QSize(15, 15));
        btn->setFixedSize(30, 30);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setToolTip(tip);
        return btn;
    };

    m_upBtn = makeIconButton(QStringLiteral(":/icons/arrow-up.svg"), pickerTr("Up"));
    connect(m_upBtn, &QPushButton::clicked, this, &InPageFileCard::goUp);
    pathLayout->addWidget(m_upBtn);

    m_homeBtn = makeIconButton(QStringLiteral(":/icons/home.svg"), pickerTr("Home"));
    connect(m_homeBtn, &QPushButton::clicked, this, &InPageFileCard::goHome);
    pathLayout->addWidget(m_homeBtn);

    m_pathEdit = new QLineEdit(pathRow);
    m_pathEdit->setObjectName("inPagePathEdit");
    m_pathEdit->setPlaceholderText(QStringLiteral("/home/..."));
    connect(m_pathEdit, &QLineEdit::returnPressed, this, &InPageFileCard::navigateFromPathEdit);
    connect(m_pathEdit, &QLineEdit::textEdited, this, &InPageFileCard::onPathEditEdited);
    pathLayout->addWidget(m_pathEdit, 1);

    m_refreshBtn = makeIconButton(QStringLiteral(":/icons/refresh.svg"), pickerTr("Refresh"));
    connect(m_refreshBtn, &QPushButton::clicked, this, &InPageFileCard::refreshCurrent);
    pathLayout->addWidget(m_refreshBtn);
    root->addWidget(pathRow);

    // ---- 主体：常用位置 + 文件列表 ----
    QWidget *body = new QWidget(this);
    body->setObjectName("inPageFileBody");
    body->setAttribute(Qt::WA_StyledBackground, true);
    QHBoxLayout *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    m_places = new QListWidget(body);
    m_places->setObjectName("inPagePlaces");
    m_places->setFixedWidth(154);
    m_places->setFrameShape(QFrame::NoFrame);
    m_places->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_places->setSelectionMode(QAbstractItemView::SingleSelection);
    m_places->setFocusPolicy(Qt::NoFocus);
    populatePlaces();
    connect(m_places, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        if (item) {
            navigateTo(item->data(Qt::UserRole).toString());
        }
    });
    bodyLayout->addWidget(m_places);

    m_model = new InPageFileModel(this);
    m_model->setReadOnly(true);
    m_model->setNameFilterDisables(false);
    if (m_mode == InPageUi::FileRequest::Mode::ExistingDirectory) {
        m_model->setFilter(QDir::AllDirs | QDir::NoDotAndDotDot);
    } else {
        m_model->setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
    }

    m_tree = new QTreeView(body);
    m_tree->setObjectName("inPageFileTree");
    m_tree->setModel(m_model);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setRootIsDecorated(false);
    m_tree->setItemsExpandable(false);
    m_tree->setIndentation(0);
    m_tree->setUniformRowHeights(true);
    m_tree->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tree->setSelectionMode(m_mode == InPageUi::FileRequest::Mode::OpenFiles
                                 ? QAbstractItemView::ExtendedSelection
                                 : QAbstractItemView::SingleSelection);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->setSortingEnabled(true);
    m_tree->sortByColumn(0, Qt::AscendingOrder);
    m_tree->setColumnHidden(2, true);
    m_tree->setMouseTracking(true);
    m_tree->setAllColumnsShowFocus(true);
    m_tree->setContextMenuPolicy(Qt::NoContextMenu);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::Fixed);
    m_tree->header()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_tree->header()->resizeSection(1, 86);
    m_tree->header()->resizeSection(3, 132);
    m_tree->installEventFilter(this);
    connect(m_tree, &QTreeView::doubleClicked, this, [this](const QModelIndex &index) {
        if (index.isValid()) {
            onItemDoubleClicked(index.sibling(index.row(), 0));
        }
    });
    if (m_tree->selectionModel()) {
        connect(m_tree->selectionModel(), &QItemSelectionModel::selectionChanged, this,
                [this](const QItemSelection &, const QItemSelection &) {
                    onSelectionChanged();
                });
    }
    bodyLayout->addWidget(m_tree, 1);
    root->addWidget(body, 1);

    // ---- 底栏 52 ----
    QWidget *foot = new QWidget(this);
    foot->setObjectName("inPageFileFoot");
    foot->setAttribute(Qt::WA_StyledBackground, true);
    foot->setFixedHeight(52);
    QHBoxLayout *footLayout = new QHBoxLayout(foot);
    footLayout->setContentsMargins(20, 0, 14, 0);
    footLayout->setSpacing(10);

    m_hint = new QLabel(foot);
    m_hint->setObjectName("inPageFilePathHint");
    m_hint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    footLayout->addWidget(m_hint, 1);

    if (m_mode == InPageUi::FileRequest::Mode::OpenFile) {
        m_nameEdit = new QLineEdit(foot);
        m_nameEdit->setObjectName("inPageFileNameEdit");
        m_nameEdit->setPlaceholderText(pickerTr("File Name"));
        m_nameEdit->setFixedWidth(168);
        connect(m_nameEdit, &QLineEdit::textEdited, this, &InPageFileCard::onNameEditEdited);
        connect(m_nameEdit, &QLineEdit::returnPressed, this, &InPageFileCard::onNameEditReturn);
        footLayout->addWidget(m_nameEdit);
    }

    m_filterCombo = new QComboBox(foot);
    m_filterCombo->setObjectName("inPageFilterCombo");
    for (int i = 0; i < m_filterGroups.size(); ++i) {
        m_filterCombo->addItem(m_filterGroups.at(i).label);
    }
    m_filterCombo->setVisible(m_filterGroups.size() > 1);
    m_filterCombo->setFixedWidth(112);
    connect(m_filterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                applyFilterGroup(index);
            });
    footLayout->addWidget(m_filterCombo);

    m_cancel = new QPushButton(pickerTr("Cancel"), foot);
    m_cancel->setProperty("variant", "ghost");
    m_cancel->setMinimumWidth(76);
    m_cancel->setCursor(Qt::PointingHandCursor);
    connect(m_cancel, &QPushButton::clicked, this, &InPageFileCard::cancel);
    footLayout->addWidget(m_cancel);

    QString acceptText = m_req.acceptText;
    if (acceptText.isEmpty()) {
        switch (m_mode) {
        case InPageUi::FileRequest::Mode::OpenFiles:
            acceptText = pickerTr("Select");
            break;
        case InPageUi::FileRequest::Mode::ExistingDirectory:
            acceptText = pickerTr("Select this folder");
            break;
        case InPageUi::FileRequest::Mode::OpenFile:
        default:
            acceptText = pickerTr("Open");
            break;
        }
    }
    m_accept = new QPushButton(acceptText, foot);
    m_accept->setObjectName("inPageFileAccept");
    m_accept->setProperty("variant", "primary");
    m_accept->setMinimumWidth(92);
    m_accept->setCursor(Qt::PointingHandCursor);
    m_accept->setAutoDefault(false);
    connect(m_accept, &QPushButton::clicked, this, &InPageFileCard::onAcceptClicked);
    footLayout->addWidget(m_accept);

    root->addWidget(foot);
}

void InPageFileCard::populatePlaces()
{
    struct PlaceItem {
        QString label;
        QString path;
        QString icon;
    };
    QList<PlaceItem> items;

    if (m_req.preset == InPageUi::FileRequest::Preset::ApplicationFile) {
        const QString appDir = QStringLiteral("/usr/share/applications");
        if (isReadableDir(appDir)) {
            items.append({pickerTr("Application directory"), appDir, QStringLiteral(":/icons/folder.svg")});
        }
    }
    const QString home = QDir::homePath();
    items.append({pickerTr("Home"), home, QStringLiteral(":/icons/home.svg")});

    QString videos = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    if (!isReadableDir(videos)) {
        videos = home + QStringLiteral("/Videos");
    }
    if (isReadableDir(videos)) {
        items.append({pickerTr("Videos"), videos, QStringLiteral(":/icons/film.svg")});
    }

    QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (!isReadableDir(pictures)) {
        pictures = home + QStringLiteral("/Pictures");
    }
    if (isReadableDir(pictures)) {
        items.append({pickerTr("Images"), pictures, QStringLiteral(":/icons/image.svg")});
    }

    QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (!isReadableDir(downloads)) {
        downloads = home + QStringLiteral("/Downloads");
    }
    if (isReadableDir(downloads)) {
        items.append({pickerTr("Download"), downloads, QStringLiteral(":/icons/download.svg")});
    }

    QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (!isReadableDir(desktop)) {
        desktop = home + QStringLiteral("/Desktop");
    }
    if (isReadableDir(desktop)) {
        items.append({pickerTr("Desktop"), desktop, QStringLiteral(":/icons/nav-local.svg")});
    }

    items.append({pickerTr("Root"), QStringLiteral("/"), QStringLiteral(":/icons/folder.svg")});

    for (int i = 0; i < items.size(); ++i) {
        const PlaceItem &it = items.at(i);
        QListWidgetItem *item = new QListWidgetItem(QIcon(it.icon), it.label);
        item->setData(Qt::UserRole, it.path);
        item->setToolTip(it.path);
        m_places->addItem(item);
    }
}

QString InPageFileCard::resolveInitialDir(const QString &startDir) const
{
    // 1. 显式起始目录（可为文件路径，取其所在目录）
    QString raw = startDir;
    if (!raw.isEmpty()) {
        raw = expandTildePath(raw);
        const QString abs = QDir::cleanPath(raw);
        if (isReadableDir(abs)) {
            return abs;
        }
        const QFileInfo fi(raw);
        const QString parent = fi.absolutePath();
        if (isReadableDir(parent)) {
            return parent;
        }
    }

    // 2. 本次会话该用途上次成功选择的目录
    const QString remembered = g_lastDirs.value(m_lastDirKey);
    if (isReadableDir(remembered)) {
        return remembered;
    }

    // 3. 预设默认目录
    QString preferred;
    switch (m_req.preset) {
    case InPageUi::FileRequest::Preset::ThumbnailImage:
        preferred = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        if (!isReadableDir(preferred)) {
            preferred = QDir::homePath() + QStringLiteral("/Pictures");
        }
        break;
    case InPageUi::FileRequest::Preset::WallpaperVideo:
    case InPageUi::FileRequest::Preset::ImportVideos:
    case InPageUi::FileRequest::Preset::UploadVideo:
        preferred = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
        if (!isReadableDir(preferred)) {
            preferred = QDir::homePath() + QStringLiteral("/Videos");
        }
        break;
    case InPageUi::FileRequest::Preset::ApplicationFile:
        preferred = QStringLiteral("/usr/share/applications");
        break;
    case InPageUi::FileRequest::Preset::SteamDirectory:
    case InPageUi::FileRequest::Preset::Custom:
    default:
        break;
    }
    if (isReadableDir(preferred)) {
        return preferred;
    }
    return fallbackDir();
}

void InPageFileCard::applyFilterGroup(int index)
{
    if (index < 0 || index >= m_filterGroups.size()) {
        return;
    }
    m_filterIndex = index;
    const QStringList patterns = currentPatterns();
    if (m_model) {
        // 含 "*" 或空前缀时清空过滤器，显示全部文件
        if (patterns.isEmpty() || patterns.contains(QStringLiteral("*"))) {
            m_model->setNameFilters(QStringList());
        } else {
            m_model->setNameFilters(patterns);
        }
        m_model->setNameFilterDisables(false);
    }
    m_ignoreSelection = true;
    if (m_tree) {
        m_tree->clearSelection();
    }
    m_ignoreSelection = false;
    updateHint();
    updateAcceptState();
}

QStringList InPageFileCard::currentPatterns() const
{
    if (m_filterIndex >= 0 && m_filterIndex < m_filterGroups.size()) {
        return m_filterGroups.at(m_filterIndex).patterns;
    }
    return QStringList();
}

QString InPageFileCard::expandTilde(const QString &path) const
{
    return expandTildePath(path);
}

QString InPageFileCard::cleanUserPath(const QString &text) const
{
    return expandTildePath(text);
}

bool InPageFileCard::passesFilters(const QString &filePath) const
{
    const QStringList patterns = currentPatterns();
    if (patterns.isEmpty()) {
        return true;
    }
    const QString name = QFileInfo(filePath).fileName();
    for (int i = 0; i < patterns.size(); ++i) {
        const QString &pattern = patterns.at(i);
        if (pattern == QStringLiteral("*")) {
            return true;
        }
        if (QDir::match(pattern, name)) {
            return true;
        }
        // 大小写不敏感兜底（部分文件系统/用户输入习惯）
        const QRegularExpression re = wildcardRegex(pattern);
        if (re.match(name).hasMatch()) {
            return true;
        }
    }
    return false;
}

void InPageFileCard::setHint(const QString &text, bool error)
{
    if (!m_hint) {
        return;
    }
    m_hint->setText(text);
    m_hint->setToolTip(text);
    const QString state = error ? QStringLiteral("error") : QString();
    if (m_hint->property("state").toString() != state) {
        m_hint->setProperty("state", state);
        m_hint->style()->unpolish(m_hint);
        m_hint->style()->polish(m_hint);
    }
}

void InPageFileCard::setPathEditError(bool error)
{
    if (!m_pathEdit) {
        return;
    }
    const QString state = error ? QStringLiteral("error") : QString();
    if (m_pathEdit->property("state").toString() != state) {
        m_pathEdit->setProperty("state", state);
        m_pathEdit->style()->unpolish(m_pathEdit);
        m_pathEdit->style()->polish(m_pathEdit);
    }
}

void InPageFileCard::navigateTo(const QString &rawDir, bool fromPathEdit)
{
    QString text = cleanUserPath(rawDir);
    if (text.isEmpty()) {
        text = m_currentDir;
    }
    QString abs;
    if (QDir::isAbsolutePath(text)) {
        abs = QDir::cleanPath(text);
    } else {
        abs = QDir::cleanPath(QDir(m_currentDir).absoluteFilePath(text));
    }
    const QFileInfo fi(abs);
    if (!fi.exists() || !fi.isDir() || !fi.isReadable()) {
        if (fromPathEdit) {
            setPathEditError(true);
            setHint(pickerTr("Path does not exist or permission denied"), true);
        }
        return;
    }

    m_currentDir = fi.absoluteFilePath();
    setPathEditError(false);
    if (m_pathEdit) {
        m_pathEdit->setText(m_currentDir);
    }
    if (m_nameEdit) {
        m_nameEdit->clear();
    }

    if (m_model) {
        const QModelIndex rootIndex = m_model->setRootPath(m_currentDir);
        if (m_tree) {
            m_tree->setRootIndex(rootIndex);
            m_tree->clearSelection();
            m_tree->scrollToTop();
        }
    }

    // 高亮当前所在常用位置
    if (m_places) {
        int matchedRow = -1;
        for (int i = 0; i < m_places->count(); ++i) {
            const QString path = m_places->item(i)->data(Qt::UserRole).toString();
            if (QDir::cleanPath(path) == m_currentDir) {
                matchedRow = i;
                break;
            }
        }
        if (matchedRow >= 0) {
            m_places->setCurrentRow(matchedRow);
        } else {
            m_places->setCurrentRow(-1);
            m_places->clearSelection();
        }
    }

    updateHint();
    updateAcceptState();
}

void InPageFileCard::navigateFromPathEdit()
{
    navigateTo(m_pathEdit ? m_pathEdit->text() : QString(), true);
}

void InPageFileCard::onPathEditEdited(const QString &)
{
    setPathEditError(false);
}

void InPageFileCard::goUp()
{
    QDir dir(m_currentDir);
    if (dir.isRoot() || !dir.cdUp()) {
        return;
    }
    navigateTo(dir.absolutePath());
}

void InPageFileCard::goHome()
{
    navigateTo(QDir::homePath());
}

void InPageFileCard::refreshCurrent()
{
    if (!m_model || m_currentDir.isEmpty()) {
        return;
    }
    const QString dir = m_currentDir;
    m_model->setRootPath(QStringLiteral("/"));
    const QModelIndex rootIndex = m_model->setRootPath(dir);
    if (m_tree) {
        m_tree->setRootIndex(rootIndex);
    }
}

QString InPageFileCard::selectedDirectory() const
{
    if (m_mode != InPageUi::FileRequest::Mode::ExistingDirectory) {
        return QString();
    }
    if (m_tree && m_tree->selectionModel() && m_model) {
        const QModelIndexList rows = m_tree->selectionModel()->selectedRows();
        if (rows.size() == 1) {
            const QFileInfo fi(m_model->filePath(rows.first()));
            if (fi.isDir() && fi.isReadable()) {
                return fi.absoluteFilePath();
            }
        }
    }
    return m_currentDir;
}

QStringList InPageFileCard::selectedFiles() const
{
    QStringList files;
    if (!m_tree || !m_tree->selectionModel() || !m_model) {
        return files;
    }
    const QModelIndexList rows = m_tree->selectionModel()->selectedRows();
    for (int i = 0; i < rows.size(); ++i) {
        const QFileInfo fi(m_model->filePath(rows.at(i)));
        if (!fi.isFile() || !fi.isReadable()) {
            continue;
        }
        if (!passesFilters(fi.absoluteFilePath())) {
            continue;
        }
        files.append(fi.absoluteFilePath());
    }
    return files;
}

void InPageFileCard::onSelectionChanged()
{
    if (!m_model || !m_tree || m_ignoreSelection) {
        return;
    }
    if (m_mode == InPageUi::FileRequest::Mode::OpenFile && m_nameEdit) {
        const QModelIndexList rows = m_tree->selectionModel()->selectedRows();
        if (rows.size() == 1) {
            const QFileInfo fi(m_model->filePath(rows.first()));
            if (fi.isFile() && fi.isReadable() && passesFilters(fi.absoluteFilePath())) {
                m_nameEdit->setText(fi.fileName());
                setPathEditError(false);
            } else {
                m_nameEdit->clear();
            }
        } else {
            m_nameEdit->clear();
        }
    }
    updateHint();
    updateAcceptState();
}

void InPageFileCard::onItemDoubleClicked(const QModelIndex &index)
{
    if (!m_model || !index.isValid()) {
        return;
    }
    const QFileInfo fi(m_model->filePath(index));
    if (fi.isDir()) {
        navigateTo(fi.absoluteFilePath());
        return;
    }
    if (!fi.isFile() || !fi.isReadable() || !passesFilters(fi.absoluteFilePath())) {
        return;
    }
    if (m_mode == InPageUi::FileRequest::Mode::OpenFile) {
        if (m_nameEdit) {
            m_nameEdit->setText(fi.fileName());
        }
        finish(true, QStringList() << fi.absoluteFilePath());
    } else if (m_mode == InPageUi::FileRequest::Mode::OpenFiles) {
        if (m_tree && m_tree->selectionModel()
            && !m_tree->selectionModel()->isSelected(index)) {
            m_tree->selectionModel()->select(index,
                                            QItemSelectionModel::Select | QItemSelectionModel::Rows);
        }
        QStringList files = selectedFiles();
        if (!files.contains(fi.absoluteFilePath())) {
            files.append(fi.absoluteFilePath());
        }
        finish(true, files);
    }
}

void InPageFileCard::onPlaceClicked(int row)
{
    if (!m_places || row < 0 || row >= m_places->count()) {
        return;
    }
    navigateTo(m_places->item(row)->data(Qt::UserRole).toString());
}

QString InPageFileCard::resolveTypedFile(const QString &text) const
{
    const QString t = cleanUserPath(text);
    if (t.isEmpty()) {
        return QString();
    }
    QString abs;
    if (QDir::isAbsolutePath(t)) {
        abs = QDir::cleanPath(t);
    } else {
        abs = QDir::cleanPath(QDir(m_currentDir).absoluteFilePath(t));
    }
    const QFileInfo fi(abs);
    if (!fi.exists() || !fi.isFile() || !fi.isReadable()) {
        return QString();
    }
    if (!passesFilters(fi.absoluteFilePath())) {
        return QString();
    }
    return fi.absoluteFilePath();
}

void InPageFileCard::onNameEditEdited(const QString &)
{
    updateHint();
    updateAcceptState();
}

void InPageFileCard::onNameEditReturn()
{
    if (!m_nameEdit) {
        return;
    }
    const QString raw = m_nameEdit->text().trimmed();
    const QString path = resolveTypedFile(raw);
    if (path.isEmpty()) {
        const QString t = cleanUserPath(raw);
        const QString abs = QDir::isAbsolutePath(t) ? QDir::cleanPath(t)
                                                    : QDir::cleanPath(QDir(m_currentDir).absoluteFilePath(t));
        const QFileInfo fi(abs);
        if (!t.isEmpty() && (!fi.exists() || !fi.isFile() || !fi.isReadable())) {
            setHint(pickerTr("Path does not exist or permission denied"), true);
        } else {
            setHint(pickerTr("Please select a file"), true);
        }
        return;
    }
    finish(true, QStringList() << path);
}

void InPageFileCard::onAcceptClicked()
{
    if (m_mode == InPageUi::FileRequest::Mode::ExistingDirectory) {
        const QString target = selectedDirectory();
        const QFileInfo fi(target);
        if (target.isEmpty() || !fi.exists() || !fi.isDir() || !fi.isReadable()) {
            setHint(pickerTr("Please select a file"), true);
            return;
        }
        finish(true, QStringList() << fi.absoluteFilePath());
        return;
    }

    if (m_mode == InPageUi::FileRequest::Mode::OpenFiles) {
        const QStringList files = selectedFiles();
        if (files.isEmpty()) {
            setHint(pickerTr("Please select a file"), true);
            return;
        }
        finish(true, files);
        return;
    }

    // OpenFile
    const QString raw = m_nameEdit ? m_nameEdit->text().trimmed() : QString();
    if (raw.isEmpty()) {
        setHint(pickerTr("Please select a file"), true);
        return;
    }
    const QString path = resolveTypedFile(raw);
    if (path.isEmpty()) {
        const QString t = cleanUserPath(raw);
        const QString abs = QDir::isAbsolutePath(t) ? QDir::cleanPath(t)
                                                    : QDir::cleanPath(QDir(m_currentDir).absoluteFilePath(t));
        const QFileInfo fi(abs);
        if (!t.isEmpty() && (!fi.exists() || !fi.isFile() || !fi.isReadable())) {
            setHint(pickerTr("Path does not exist or permission denied"), true);
        } else {
            setHint(pickerTr("Please select a file"), true);
        }
        return;
    }
    finish(true, QStringList() << path);
}

void InPageFileCard::updateHint()
{
    if (!m_hint) {
        return;
    }
    if (m_mode == InPageUi::FileRequest::Mode::ExistingDirectory) {
        QString target = selectedDirectory();
        if (target.isEmpty()) {
            target = m_currentDir;
        }
        setHint(pickerTr("Current selection: %1").arg(target), false);
        return;
    }
    if (m_mode == InPageUi::FileRequest::Mode::OpenFiles) {
        const int count = selectedFiles().count();
        if (count > 0) {
            setHint(pickerTr("Selected %1 files").arg(count), false);
        } else {
            setHint(pickerTr("Please select a file"), false);
        }
        return;
    }
    // OpenFile
    const QString typed = m_nameEdit ? m_nameEdit->text().trimmed() : QString();
    if (typed.isEmpty()) {
        setHint(pickerTr("Please select a file"), false);
        return;
    }
    const QString path = resolveTypedFile(typed);
    if (!path.isEmpty()) {
        setHint(QFileInfo(path).fileName(), false);
    } else {
        setHint(pickerTr("Please select a file"), false);
    }
}

void InPageFileCard::updateAcceptState()
{
    if (!m_accept) {
        return;
    }
    bool enabled = false;
    switch (m_mode) {
    case InPageUi::FileRequest::Mode::ExistingDirectory:
        enabled = !selectedDirectory().isEmpty();
        break;
    case InPageUi::FileRequest::Mode::OpenFiles:
        enabled = !selectedFiles().isEmpty();
        break;
    case InPageUi::FileRequest::Mode::OpenFile:
    default:
        enabled = m_nameEdit && !resolveTypedFile(m_nameEdit->text()).isEmpty();
        break;
    }
    m_accept->setEnabled(enabled);
}

void InPageFileCard::rememberCurrentDir()
{
    if (!m_currentDir.isEmpty()) {
        g_lastDirs.insert(m_lastDirKey, m_currentDir);
    }
}

void InPageFileCard::cancel()
{
    finish(false, QStringList());
}

void InPageFileCard::finish(bool accepted, const QStringList &paths)
{
    if (m_finished) {
        return;
    }
    m_finished = true;
    if (accepted && !paths.isEmpty()) {
        m_result = paths;
        rememberCurrentDir();
    } else {
        m_result.clear();
    }
    std::function<void(const QStringList &)> callback = std::move(m_done);
    m_done = nullptr;
    if (callback) {
        callback(m_result);
    }
}

bool InPageFileCard::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_tree && event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            const QModelIndex index = m_tree->currentIndex();
            if (index.isValid()) {
                onItemDoubleClicked(index.sibling(index.row(), 0));
            } else {
                onAcceptClicked();
            }
            return true;
        }
        if (keyEvent->key() == Qt::Key_Backspace) {
            goUp();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
