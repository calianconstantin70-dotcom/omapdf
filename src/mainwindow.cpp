#include "mainwindow.hpp"
#include "ai_setup_dialog.hpp"
#include "i18n.hpp"
#include "pdf_ops.hpp"
#include "signature_dialog.hpp"
#include "theme.hpp"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QColorDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>
#include <QSettings>
#include <QShortcut>
#include <QStatusBar>
#include <QSvgRenderer>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrent>

namespace omapdf {

MainWindow::MainWindow(const QStringList &initialFiles, QWidget *parent)
    : QMainWindow(parent), m_ai(new AiClient(this)), m_theme(new ThemeLive({}, this)) {
    setAcceptDrops(true);
    resize(1460, 900);
    applyLiveTheme();
    connect(m_theme, &ThemeLive::changed, this, &MainWindow::applyLiveTheme);

    QSettings st(QStringLiteral("OmaTools"), QStringLiteral("OmaPDF"));
    const QString savedLang = st.value(QStringLiteral("ui/lang"), QStringLiteral("ro")).toString();
    currentLang() = (savedLang == QStringLiteral("en")) ? Lang::EN : Lang::RO;

    buildUi();
    retranslateUi();

    connect(m_ai, &AiClient::responseReady, this, [this](const QString &res) {
        m_aiOutput->setPlainText(res);
        m_stMsg->setText(omapdf::i18n("AI Studio • Răspuns gata", "AI Studio • Response ready"));
    });
    connect(m_ai, &AiClient::requestFailed, this, [this](const QString &err) {
        m_aiOutput->setPlainText(err);
        m_stMsg->setText(omapdf::i18n("AI Studio • Eroare conexiune", "AI Studio • Connection notice"));
    });

    new QShortcut(QKeySequence(QStringLiteral("Ctrl+O")), this, SLOT(openPdfDialog()));
    new QShortcut(QKeySequence(QStringLiteral("Ctrl+S")), this, SLOT(saveCurrentPdf()));
    new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")), this, SLOT(saveCurrentPdfAs()));
    new QShortcut(QKeySequence(QStringLiteral("Ctrl+F")), this, [this]() {
        m_navDock->show();
        m_navTabs->setCurrentIndex(2);
        m_searchInput->setFocus();
        m_searchInput->selectAll();
    });
    new QShortcut(QKeySequence(QStringLiteral("Ctrl+Z")), this, [this]() {
        if (auto *t = currentTab()) t->canvas->undo();
    });
    new QShortcut(QKeySequence(QStringLiteral("Ctrl+Y")), this, [this]() {
        if (auto *t = currentTab()) t->canvas->redo();
    });

    for (const QString &f : initialFiles) {
        if (QFileInfo::exists(f)) openPdfFile(f);
    }
}

QIcon MainWindow::svgIcon(const QString &name, const QString &hex) const {
    const QByteArray svg = toolIconSvg(name, hex).toUtf8();
    QSvgRenderer r(svg);
    QPixmap pm(22, 22);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    r.render(&p);
    return QIcon(pm);
}

void MainWindow::buildUi() {
    m_menuBar = menuBar();
    buildMenus();
    buildLeftToolbar();
    buildNavigationDock();
    buildRightStudioDock();

    auto *central = new QWidget(this);
    auto *vbox = new QVBoxLayout(central);
    vbox->setContentsMargins(0, 0, 0, 0);
    vbox->setSpacing(0);

    // Top studio bar (identică cu OmaImage header bar)
    auto *topBar = new QWidget(this);
    topBar->setObjectName(QStringLiteral("topStudioBar"));
    topBar->setFixedHeight(42);
    auto *th = new QHBoxLayout(topBar);
    th->setContentsMargins(10, 0, 10, 0);
    th->setSpacing(6);

    auto *brandLbl = new QLabel(QStringLiteral("<b style='color:#22c55e'>●</b> <b>OmaPDF</b>"));
    brandLbl->setStyleSheet(QStringLiteral("font-size:13px; letter-spacing:0.3px;"));
    th->addWidget(brandLbl);
    th->addStretch(1);

    m_wsGroup = new QButtonGroup(this);
    auto makeWsBtn = [this](const QString &name) {
        auto *b = new QPushButton(name);
        b->setObjectName(QStringLiteral("wsTab"));
        b->setCheckable(true);
        m_wsGroup->addButton(b);
        return b;
    };
    m_wsRead = makeWsBtn(QStringLiteral("CITIRE"));
    m_wsAnnotate = makeWsBtn(QStringLiteral("ADNOTARE"));
    m_wsOrganize = makeWsBtn(QStringLiteral("ORGANIZARE"));
    m_wsAi = makeWsBtn(QStringLiteral("AI STUDIO"));
    m_wsRead->setChecked(true);
    th->addWidget(m_wsRead);
    th->addWidget(m_wsAnnotate);
    th->addWidget(m_wsOrganize);
    th->addWidget(m_wsAi);
    th->addStretch(1);

    m_zoomBox = new QComboBox(this);
    m_zoomBox->addItems({QStringLiteral("50%"), QStringLiteral("75%"), QStringLiteral("100%"), QStringLiteral("125%"), QStringLiteral("150%"), QStringLiteral("200%"), QStringLiteral("Fit")});
    m_zoomBox->setCurrentText(QStringLiteral("100%"));
    m_zoomBox->setFixedWidth(84);

    m_btnLang = new QPushButton(QStringLiteral("RO / EN"));
    m_btnLang->setObjectName(QStringLiteral("accentGreen"));
    m_btnAiSetup = new QPushButton(QStringLiteral("AI Config"));
    m_btnAiSetup->setObjectName(QStringLiteral("accentBlue"));

    th->addWidget(m_zoomBox);
    th->addWidget(m_btnAiSetup);
    th->addWidget(m_btnLang);
    vbox->addWidget(topBar);

    m_docTabs = new QTabWidget(this);
    m_docTabs->setTabsClosable(true);
    m_docTabs->setMovable(true);
    vbox->addWidget(m_docTabs, 1);
    setCentralWidget(central);

    // Status bar jos (identică cu DocumentStatusBar.qml din OmaImage)
    m_stZoom = new QLabel(QStringLiteral("100%"));
    m_stPage = new QLabel(QStringLiteral("0 / 0"));
    m_stSize = new QLabel(QStringLiteral("—"));
    m_stMsg = new QLabel(QStringLiteral("Pregătit"));
    statusBar()->addWidget(m_stZoom);
    statusBar()->addWidget(m_stPage);
    statusBar()->addWidget(m_stSize);
    statusBar()->addPermanentWidget(m_stMsg);

    connect(m_btnLang, &QPushButton::clicked, this, &MainWindow::toggleLanguage);
    connect(m_btnAiSetup, &QPushButton::clicked, this, &MainWindow::openAiSetup);
    connect(m_zoomBox, &QComboBox::currentTextChanged, this, [this](const QString &txt) {
        auto *tab = currentTab();
        if (!tab) return;
        if (txt == QStringLiteral("Fit")) {
            const QSizeF pts = tab->doc->pagePointSize(tab->canvas->currentPage());
            if (pts.width() > 0) {
                const qreal avail = std::max(300, tab->scroll->viewport()->width() - 48);
                tab->canvas->setZoomFactor(avail / (pts.width() * 96.0 / 72.0));
            }
        } else {
            QString clean = txt;
            clean.remove('%');
            bool ok = false;
            const qreal v = clean.toDouble(&ok);
            if (ok && v >= 20) tab->canvas->setZoomFactor(v / 100.0);
        }
    });

    connect(m_docTabs, &QTabWidget::tabCloseRequested, this, [this](int idx) {
        if (idx < 0 || idx >= m_tabs.size()) return;
        OpenPdfTab *t = m_tabs.takeAt(idx);
        m_docTabs->removeTab(idx);
        delete t;
        refreshLeftPanels();
        refreshRightStatus();
    });
    connect(m_docTabs, &QTabWidget::currentChanged, this, [this](int) {
        refreshLeftPanels();
        refreshRightStatus();
    });

    connect(m_wsRead, &QPushButton::clicked, this, [this]() {
        if (auto *t = currentTab()) t->canvas->setToolMode(ToolMode::SelectText);
        if (!m_toolButtons.isEmpty()) m_toolButtons[0]->setChecked(true);
    });
    connect(m_wsAnnotate, &QPushButton::clicked, this, [this]() {
        if (auto *t = currentTab()) t->canvas->setToolMode(ToolMode::Highlight);
        if (m_toolButtons.size() > 2) m_toolButtons[2]->setChecked(true);
    });
    connect(m_wsOrganize, &QPushButton::clicked, this, [this]() {
        m_navDock->show();
        m_navTabs->setCurrentIndex(0);
    });
    connect(m_wsAi, &QPushButton::clicked, this, [this]() {
        m_studioDock->show();
        if (auto *t = currentTab()) t->canvas->setToolMode(ToolMode::AiErase);
        if (m_toolButtons.size() > 9) m_toolButtons[9]->setChecked(true);
    });
}

void MainWindow::buildMenus() {
    m_mFile = m_menuBar->addMenu(QStringLiteral("Fișier"));
    m_mEdit = m_menuBar->addMenu(QStringLiteral("Editare"));
    m_mDoc = m_menuBar->addMenu(QStringLiteral("Document"));
    m_mView = m_menuBar->addMenu(QStringLiteral("Vizualizare"));
    m_mAi = m_menuBar->addMenu(QStringLiteral("AI Studio"));
    m_mHelp = m_menuBar->addMenu(QStringLiteral("Ajutor"));
}

void MainWindow::buildLeftToolbar() {
    m_leftBar = new QToolBar(this);
    m_leftBar->setObjectName(QStringLiteral("leftTools"));
    m_leftBar->setMovable(false);
    m_leftBar->setIconSize(QSize(20, 20));
    addToolBar(Qt::LeftToolBarArea, m_leftBar);

    m_toolGroup = new QButtonGroup(this);
    const QStringList names = {
        QStringLiteral("select"), QStringLiteral("hand"), QStringLiteral("highlight"), QStringLiteral("underline"),
        QStringLiteral("pen"), QStringLiteral("text"), QStringLiteral("note"), QStringLiteral("signature"),
        QStringLiteral("crop"), QStringLiteral("aierase")
    };

    for (int i = 0; i < names.size(); ++i) {
        auto *btn = new QToolButton(this);
        btn->setCheckable(true);
        btn->setIcon(svgIcon(names[i], QStringLiteral("#cbd5e1")));
        if (i == 0) btn->setChecked(true);
        m_toolGroup->addButton(btn, i);
        m_leftBar->addWidget(btn);
        m_toolButtons.push_back(btn);
        if (i == 1 || i == 7) m_leftBar->addSeparator();
    }

    connect(m_toolGroup, &QButtonGroup::idClicked, this, [this](int id) {
        if (auto *t = currentTab()) {
            t->canvas->setToolMode(static_cast<ToolMode>(id));
        } else if (id == static_cast<int>(ToolMode::Signature)) {
            SignatureDialog dlg(this);
            dlg.exec();
        }
    });
}

void MainWindow::buildNavigationDock() {
    m_navDock = new QDockWidget(this);
    m_navDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_navDock->setMinimumWidth(240);
    auto *wrap = new QWidget(this);
    wrap->setObjectName(QStringLiteral("panelSurface"));
    auto *vb = new QVBoxLayout(wrap);
    vb->setContentsMargins(6, 6, 6, 6);

    m_navTabs = new QTabWidget(this);
    // 1. Thumbnails (drag & drop reorderable)
    auto *thumbPage = new QWidget(this);
    auto *tl = new QVBoxLayout(thumbPage);
    tl->setContentsMargins(4, 4, 4, 4);
    m_thumbList = new QListWidget(this);
    m_thumbList->setViewMode(QListView::IconMode);
    m_thumbList->setIconSize(QSize(145, 195));
    m_thumbList->setResizeMode(QListView::Adjust);
    m_thumbList->setMovement(QListView::Snap);
    m_thumbList->setDragDropMode(QAbstractItemView::InternalMove);
    m_thumbList->setDefaultDropAction(Qt::MoveAction);
    m_thumbList->setSpacing(8);
    m_thumbList->setContextMenuPolicy(Qt::CustomContextMenu);
    tl->addWidget(m_thumbList, 1);

    auto *thumbBtns = new QHBoxLayout();
    auto *btnRotR = new QPushButton(QStringLiteral("↻ 90°"));
    auto *btnDelPg = new QPushButton(QStringLiteral("🗑"));
    auto *btnApplyOrder = new QPushButton(QStringLiteral("✓"));
    thumbBtns->addWidget(btnRotR);
    thumbBtns->addWidget(btnDelPg);
    thumbBtns->addWidget(btnApplyOrder);
    tl->addLayout(thumbBtns);

    connect(btnRotR, &QPushButton::clicked, this, [this]() { rotateCurrentPage(90); });
    connect(btnDelPg, &QPushButton::clicked, this, &MainWindow::deleteCurrentPage);
    connect(btnApplyOrder, &QPushButton::clicked, this, &MainWindow::applyThumbnailReorder);
    connect(m_thumbList, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        if (auto *t = currentTab()) {
            const int pg = it->data(Qt::UserRole).toInt();
            t->canvas->setCurrentPage(pg);
        }
    });

    // 2. Bookmarks
    m_bookmarkView = new QTreeView(this);
    m_bookmarkView->setHeaderHidden(true);
    connect(m_bookmarkView, &QTreeView::clicked, this, [this](const QModelIndex &idx) {
        auto *t = currentTab();
        if (!t || !idx.isValid()) return;
        const int pg = idx.data(static_cast<int>(QPdfBookmarkModel::Role::Page)).toInt();
        t->canvas->setCurrentPage(pg);
    });

    // 3. Search Ctrl+F
    auto *searchPage = new QWidget(this);
    auto *sl = new QVBoxLayout(searchPage);
    sl->setContentsMargins(4, 4, 4, 4);
    auto *srow = new QHBoxLayout();
    m_searchInput = new QLineEdit(this);
    m_btnSearchGo = new QPushButton(QStringLiteral("🔍"));
    srow->addWidget(m_searchInput, 1);
    srow->addWidget(m_btnSearchGo);
    m_searchResults = new QListWidget(this);
    sl->addLayout(srow);
    sl->addWidget(m_searchResults, 1);

    connect(m_searchInput, &QLineEdit::returnPressed, this, &MainWindow::executeSearch);
    connect(m_btnSearchGo, &QPushButton::clicked, this, &MainWindow::executeSearch);
    connect(m_searchResults, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        if (auto *t = currentTab()) t->canvas->setCurrentPage(it->data(Qt::UserRole).toInt());
    });

    m_navTabs->addTab(thumbPage, QStringLiteral("Miniaturi"));
    m_navTabs->addTab(m_bookmarkView, QStringLiteral("Cuprins"));
    m_navTabs->addTab(searchPage, QStringLiteral("Găsire"));
    vb->addWidget(m_navTabs);

    m_navDock->setWidget(wrap);
    addDockWidget(Qt::LeftDockWidgetArea, m_navDock);
}

void MainWindow::buildRightStudioDock() {
    m_studioDock = new QDockWidget(this);
    m_studioDock->setAllowedAreas(Qt::RightDockWidgetArea | Qt::LeftDockWidgetArea);
    m_studioDock->setMinimumWidth(315);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *wrap = new QWidget(this);
    wrap->setObjectName(QStringLiteral("panelSurface"));
    auto *vb = new QVBoxLayout(wrap);
    vb->setContentsMargins(10, 8, 10, 10);
    vb->setSpacing(10);

    // 1. Proprietăți Unelte & Culori
    m_grpProps = new QGroupBox(this);
    auto *pl = new QVBoxLayout(m_grpProps);
    auto *swRow = new QHBoxLayout();
    const QList<QColor> presets = {
        QColor(QStringLiteral("#22c55e")), QColor(QStringLiteral("#facc15")),
        QColor(QStringLiteral("#3b82f6")), QColor(QStringLiteral("#ef4444")),
        QColor(QStringLiteral("#0f172a")), QColor(QStringLiteral("#ffffff"))
    };
    for (const QColor &c : presets) {
        auto *b = new QPushButton();
        b->setFixedSize(24, 24);
        b->setStyleSheet(QStringLiteral("background:%1; border:1px solid #475569; border-radius:4px;").arg(c.name()));
        connect(b, &QPushButton::clicked, this, [this, c]() {
            if (auto *t = currentTab()) t->canvas->setStrokeColor(c);
        });
        swRow->addWidget(b);
    }
    m_btnColorCustom = new QPushButton(QStringLiteral("…"));
    m_btnColorCustom->setFixedSize(28, 24);
    connect(m_btnColorCustom, &QPushButton::clicked, this, [this]() {
        const QColor c = QColorDialog::getColor(QColor(QStringLiteral("#22c55e")), this);
        if (c.isValid()) {
            if (auto *t = currentTab()) t->canvas->setStrokeColor(c);
        }
    });
    swRow->addWidget(m_btnColorCustom);
    swRow->addStretch();
    pl->addLayout(swRow);

    m_lblWidth = new QLabel();
    m_sldWidth = new QSlider(Qt::Horizontal);
    m_sldWidth->setRange(1, 32);
    m_sldWidth->setValue(4);
    pl->addWidget(m_lblWidth);
    pl->addWidget(m_sldWidth);

    m_lblOpacity = new QLabel();
    m_sldOpacity = new QSlider(Qt::Horizontal);
    m_sldOpacity->setRange(10, 100);
    m_sldOpacity->setValue(85);
    pl->addWidget(m_lblOpacity);
    pl->addWidget(m_sldOpacity);
    vb->addWidget(m_grpProps);

    connect(m_sldWidth, &QSlider::valueChanged, this, [this](int v) {
        if (auto *t = currentTab()) t->canvas->setStrokeWidth(v);
    });
    connect(m_sldOpacity, &QSlider::valueChanged, this, [this](int v) {
        if (auto *t = currentTab()) t->canvas->setStrokeOpacity(v / 100.0);
    });

    // 2. Mod Vizualizare & Mod Noapte
    m_grpView = new QGroupBox(this);
    auto *vl = new QGridLayout(m_grpView);
    m_btnViewSingle = new QPushButton();
    m_btnViewDouble = new QPushButton();
    m_btnViewCont = new QPushButton();
    m_btnNightMode = new QPushButton();
    for (auto *b : {m_btnViewSingle, m_btnViewDouble, m_btnViewCont, m_btnNightMode}) {
        b->setObjectName(QStringLiteral("togglePill"));
        b->setCheckable(true);
    }
    m_btnViewCont->setChecked(true);
    vl->addWidget(m_btnViewSingle, 0, 0);
    vl->addWidget(m_btnViewDouble, 0, 1);
    vl->addWidget(m_btnViewCont, 1, 0);
    vl->addWidget(m_btnNightMode, 1, 1);
    vb->addWidget(m_grpView);

    auto setLayoutFn = [this](ViewLayoutMode m, QPushButton *activeBtn) {
        m_btnViewSingle->setChecked(activeBtn == m_btnViewSingle);
        m_btnViewDouble->setChecked(activeBtn == m_btnViewDouble);
        m_btnViewCont->setChecked(activeBtn == m_btnViewCont);
        if (auto *t = currentTab()) t->canvas->setViewLayoutMode(m);
    };
    connect(m_btnViewSingle, &QPushButton::clicked, this, [this, setLayoutFn]() { setLayoutFn(ViewLayoutMode::SinglePage, m_btnViewSingle); });
    connect(m_btnViewDouble, &QPushButton::clicked, this, [this, setLayoutFn]() { setLayoutFn(ViewLayoutMode::DoublePage, m_btnViewDouble); });
    connect(m_btnViewCont, &QPushButton::clicked, this, [this, setLayoutFn]() { setLayoutFn(ViewLayoutMode::Continuous, m_btnViewCont); });
    connect(m_btnNightMode, &QPushButton::toggled, this, [this](bool on) {
        if (auto *t = currentTab()) t->canvas->setNightMode(on);
    });

    // 3. AI Studio Vizual (Radieră AI, Upscale & Denoise, OCR)
    m_grpAiVisual = new QGroupBox(this);
    auto *avl = new QGridLayout(m_grpAiVisual);
    m_btnApplyAiClean = new QPushButton();
    m_btnApplyAiClean->setObjectName(QStringLiteral("accentBlue"));
    m_btnClearAiMask = new QPushButton();
    m_btnAiUpscale = new QPushButton();
    m_btnOcrPage = new QPushButton();
    avl->addWidget(m_btnApplyAiClean, 0, 0);
    avl->addWidget(m_btnClearAiMask, 0, 1);
    avl->addWidget(m_btnAiUpscale, 1, 0);
    avl->addWidget(m_btnOcrPage, 1, 1);
    vb->addWidget(m_grpAiVisual);

    connect(m_btnApplyAiClean, &QPushButton::clicked, this, [this]() {
        if (auto *t = currentTab()) t->canvas->applyAiCleanMask();
    });
    connect(m_btnClearAiMask, &QPushButton::clicked, this, [this]() {
        if (auto *t = currentTab()) t->canvas->clearAiMask();
    });
    connect(m_btnAiUpscale, &QPushButton::clicked, this, [this]() {
        if (auto *t = currentTab()) t->canvas->applyAiUpscalePage(t->canvas->currentPage(), 2);
    });
    connect(m_btnOcrPage, &QPushButton::clicked, this, [this]() {
        auto *t = currentTab();
        if (!t) return;
        const QSizeF pts = t->doc->pagePointSize(t->canvas->currentPage());
        const QImage img = t->canvas->renderPageBase(t->canvas->currentPage(), qRound(pts.width() * 2.5), qRound(pts.height() * 2.5));
        QString txt, err;
        if (PdfOps::runOcrPageText(img, txt, err)) {
            m_aiOutput->setPlainText(txt);
            m_stMsg->setText(omapdf::i18n("OCR finalizat pe pagina curentă.", "OCR finished on current page."));
        } else {
            m_aiOutput->setPlainText(err);
        }
    });

    // 4. Asistent AI Document (Traducere, Rezumat, Rescriere, Întreabă PDF)
    m_grpAiDoc = new QGroupBox(this);
    auto *adl = new QVBoxLayout(m_grpAiDoc);
    m_aiPromptInput = new QLineEdit(this);
    adl->addWidget(m_aiPromptInput);

    auto *ag = new QGridLayout();
    m_btnAiTranslate = new QPushButton();
    m_btnAiSummary = new QPushButton();
    m_btnAiRewrite = new QPushButton();
    m_btnAiAsk = new QPushButton();
    m_btnAiAsk->setObjectName(QStringLiteral("accentGreen"));
    ag->addWidget(m_btnAiTranslate, 0, 0);
    ag->addWidget(m_btnAiSummary, 0, 1);
    ag->addWidget(m_btnAiRewrite, 1, 0);
    ag->addWidget(m_btnAiAsk, 1, 1);
    adl->addLayout(ag);

    m_aiOutput = new QPlainTextEdit(this);
    m_aiOutput->setReadOnly(true);
    m_aiOutput->setMinimumHeight(180);
    adl->addWidget(m_aiOutput, 1);

    m_btnCopyAi = new QPushButton();
    adl->addWidget(m_btnCopyAi);
    vb->addWidget(m_grpAiDoc, 1);

    connect(m_btnAiTranslate, &QPushButton::clicked, this, [this]() { runAiAssistantAction(QStringLiteral("translate")); });
    connect(m_btnAiSummary, &QPushButton::clicked, this, [this]() { runAiAssistantAction(QStringLiteral("summary")); });
    connect(m_btnAiRewrite, &QPushButton::clicked, this, [this]() { runAiAssistantAction(QStringLiteral("rewrite")); });
    connect(m_btnAiAsk, &QPushButton::clicked, this, [this]() { runAiAssistantAction(QStringLiteral("ask")); });
    connect(m_btnCopyAi, &QPushButton::clicked, this, [this]() {
        QApplication::clipboard()->setText(m_aiOutput->toPlainText());
        m_stMsg->setText(omapdf::i18n("Text AI copiat în clipboard.", "AI text copied."));
    });

    scroll->setWidget(wrap);
    m_studioDock->setWidget(scroll);
    addDockWidget(Qt::RightDockWidgetArea, m_studioDock);
}

void MainWindow::retranslateUi() {
    setWindowTitle(omapdf::i18n("OmaPDF — Studio PDF Profesional & AI", "OmaPDF — Pro PDF Studio & AI"));

    m_menuBar->clear();
    m_mFile = m_menuBar->addMenu(omapdf::i18n("Fișier", "File"));
    m_mFile->addAction(omapdf::i18n("Deschide PDF… (Ctrl+O)", "Open PDF… (Ctrl+O)"), this, &MainWindow::openPdfDialog);
    m_mFile->addAction(omapdf::i18n("Salvează (Ctrl+S)", "Save (Ctrl+S)"), this, &MainWindow::saveCurrentPdf);
    m_mFile->addAction(omapdf::i18n("Salvează ca…", "Save As…"), this, &MainWindow::saveCurrentPdfAs);
    m_mFile->addSeparator();
    m_mFile->addAction(omapdf::i18n("Exportă pagini (PNG / WebP / JPEG 300 DPI)…", "Export Pages (300 DPI)…"), this, &MainWindow::exportImagesAction);
    m_mFile->addAction(omapdf::i18n("Tipărește…", "Print…"), this, &MainWindow::printPdfAction);
    m_mFile->addSeparator();
    m_mFile->addAction(omapdf::i18n("Ieșire", "Quit"), this, &QWidget::close);

    m_mEdit = m_menuBar->addMenu(omapdf::i18n("Editare", "Edit"));
    m_mEdit->addAction(omapdf::i18n("Anulează (Ctrl+Z)", "Undo (Ctrl+Z)"), [this]() { if (auto *t = currentTab()) t->canvas->undo(); });
    m_mEdit->addAction(omapdf::i18n("Refă (Ctrl+Y)", "Redo (Ctrl+Y)"), [this]() { if (auto *t = currentTab()) t->canvas->redo(); });
    m_mEdit->addAction(omapdf::i18n("Găsește text (Ctrl+F)", "Find Text (Ctrl+F)"), [this]() { m_navDock->show(); m_navTabs->setCurrentIndex(2); m_searchInput->setFocus(); });
    m_mEdit->addAction(omapdf::i18n("Creează Semnătură…", "Create Signature…"), [this]() {
        SignatureDialog dlg(this);
        if (dlg.exec() == QDialog::Accepted) {
            if (auto *t = currentTab()) t->canvas->setPendingSignature(dlg.selectedSignature());
            if (m_toolButtons.size() > 7) { m_toolButtons[7]->setChecked(true); }
            if (auto *t = currentTab()) t->canvas->setToolMode(ToolMode::Signature);
        }
    });

    m_mDoc = m_menuBar->addMenu(omapdf::i18n("Document și Pagini", "Document and Pages"));
    m_mDoc->addAction(omapdf::i18n("Unește PDF-uri (Merge)…", "Merge PDFs…"), this, &MainWindow::mergePdfsAction);
    m_mDoc->addAction(omapdf::i18n("Extrage interval de pagini…", "Extract Page Range…"), this, &MainWindow::extractPagesAction);
    m_mDoc->addAction(omapdf::i18n("Împarte PDF în fișiere (Split)…", "Split PDF to Files…"), this, &MainWindow::splitPdfAction);
    m_mDoc->addAction(omapdf::i18n("Comprimă PDF (Fără pierdere)…", "Compress PDF…"), this, &MainWindow::compressPdfAction);
    m_mDoc->addSeparator();
    m_mDoc->addAction(omapdf::i18n("Rotește pagina +90°", "Rotate Page +90°"), [this]() { rotateCurrentPage(90); });
    m_mDoc->addAction(omapdf::i18n("Șterge pagina curentă", "Delete Current Page"), this, &MainWindow::deleteCurrentPage);
    m_mDoc->addAction(omapdf::i18n("OCR Complet → PDF Căutabil…", "Full OCR → Searchable PDF…"), this, &MainWindow::runOcrPdfAction);

    m_mView = m_menuBar->addMenu(omapdf::i18n("Vizualizare", "View"));
    m_mView->addAction(omapdf::i18n("Panou Stânga (Miniaturi / Cuprins)", "Left Panel (Thumbnails)"), [this]() { m_navDock->setVisible(!m_navDock->isVisible()); });
    m_mView->addAction(omapdf::i18n("Panou Dreapta (Proprietăți & AI)", "Right Panel (Studio & AI)"), [this]() { m_studioDock->setVisible(!m_studioDock->isVisible()); });
    m_mView->addAction(omapdf::i18n("Mod Noapte / Inversare citit", "Night Mode / Smart Invert"), [this]() { m_btnNightMode->toggle(); });

    m_mAi = m_menuBar->addMenu(QStringLiteral("AI Studio"));
    m_mAi->addAction(omapdf::i18n("Configurare AI (Ollama / Gemini 4)…", "AI Studio Setup…"), this, &MainWindow::openAiSetup);
    m_mAi->addAction(omapdf::i18n("Tradu pagina / documentul", "Translate Page / Document"), [this]() { runAiAssistantAction(QStringLiteral("translate")); });
    m_mAi->addAction(omapdf::i18n("Rezumat inteligent", "Smart Summary"), [this]() { runAiAssistantAction(QStringLiteral("summary")); });

    m_mHelp = m_menuBar->addMenu(omapdf::i18n("Ajutor", "Help"));
    m_mHelp->addAction(omapdf::i18n("Despre OmaPDF", "About OmaPDF"), [this]() {
        QMessageBox::about(this, QStringLiteral("OmaPDF v1.0.0"),
            omapdf::i18n("OmaPDF v1.0.0 — Editor, Organizator & Studio AI PDF nativ (C++20 + Qt6 + qpdf + Poppler + OpenCV + Ollama/Gemini).\nConstruit la nivel OmaTools.",
               "OmaPDF v1.0.0 — Native C++20 + Qt6 + qpdf + Poppler + OpenCV + AI PDF Studio."));
    });

    m_wsRead->setText(omapdf::i18n("CITIRE", "READ"));
    m_wsAnnotate->setText(omapdf::i18n("ADNOTARE", "ANNOTATE"));
    m_wsOrganize->setText(omapdf::i18n("ORGANIZARE", "ORGANIZE"));
    m_wsAi->setText(QStringLiteral("AI STUDIO"));
    m_btnLang->setText(currentLang() == Lang::RO ? QStringLiteral("RO ✓ | EN") : QStringLiteral("EN ✓ | RO"));
    m_btnAiSetup->setText(omapdf::i18n("Configurare AI", "AI Setup"));

    const QStringList tips = {
        omapdf::i18n("Selectare Text", "Select Text"),
        omapdf::i18n("Mână / Panoramare", "Hand / Pan"),
        omapdf::i18n("Evidențiere (Highlight)", "Highlight"),
        omapdf::i18n("Subliniere", "Underline"),
        omapdf::i18n("Creion / Desen liber", "Pen / Draw"),
        omapdf::i18n("Adaugă Text", "Add Text"),
        omapdf::i18n("Notiță / Comentariu", "Sticky Note"),
        omapdf::i18n("Semnătură (Desen / PNG)", "Signature"),
        omapdf::i18n("Decupare pagină (Crop)", "Crop Page"),
        omapdf::i18n("Radieră AI (Curățare fundal)", "AI Erase / Clean")
    };
    for (int i = 0; i < m_toolButtons.size() && i < tips.size(); ++i) {
        m_toolButtons[i]->setToolTip(tips[i]);
    }

    m_navDock->setWindowTitle(omapdf::i18n("Navigare și Pagini", "Navigation and Pages"));
    m_navTabs->setTabText(0, omapdf::i18n("Miniaturi", "Thumbnails"));
    m_navTabs->setTabText(1, omapdf::i18n("Cuprins", "Bookmarks"));
    m_navTabs->setTabText(2, omapdf::i18n("Găsire", "Find"));
    m_searchInput->setPlaceholderText(omapdf::i18n("Găsește text în PDF (Enter)...", "Find text in PDF (Enter)..."));

    m_studioDock->setWindowTitle(omapdf::i18n("Proprietăți și AI Studio", "Properties and AI Studio"));
    m_grpProps->setTitle(omapdf::i18n("PROPRIETĂȚI UNELTĂ", "TOOL PROPERTIES"));
    m_lblWidth->setText(omapdf::i18n("Grosime trăsătură / text:", "Stroke / Text size:"));
    m_lblOpacity->setText(omapdf::i18n("Opacitate:", "Opacity:"));

    m_grpView->setTitle(omapdf::i18n("MOD VIZUALIZARE", "VIEW MODE"));
    m_btnViewSingle->setText(omapdf::i18n("Pagină simplă", "Single Page"));
    m_btnViewDouble->setText(omapdf::i18n("Pagină dublă", "Double Page"));
    m_btnViewCont->setText(omapdf::i18n("Derulare continuă", "Continuous"));
    m_btnNightMode->setText(omapdf::i18n("Mod Noapte", "Night Mode"));

    m_grpAiVisual->setTitle(omapdf::i18n("AI VIZUAL (LOCAL OFFLINE)", "VISUAL AI (OFFLINE)"));
    m_btnApplyAiClean->setText(omapdf::i18n("Aplică Radieră AI", "Apply AI Clean"));
    m_btnClearAiMask->setText(omapdf::i18n("Golește mască", "Clear Mask"));
    m_btnAiUpscale->setText(omapdf::i18n("Clarifică Scan (AI)", "AI Upscale + Denoise"));
    m_btnOcrPage->setText(omapdf::i18n("OCR Pagină Curentă", "OCR Current Page"));
    m_stMsg->setText(omapdf::i18n("Pregătit", "Ready"));

    m_grpAiDoc->setTitle(omapdf::i18n("ASISTENT AI DOCUMENTE", "AI DOCUMENT ASSISTANT"));
    m_aiPromptInput->setPlaceholderText(omapdf::i18n("Scrie o întrebare despre document...", "Ask anything about this PDF..."));
    m_btnAiTranslate->setText(omapdf::i18n("Tradu RO ↔ EN", "Translate RO ↔ EN"));
    m_btnAiSummary->setText(omapdf::i18n("Rezumat Inteligent", "Smart Summary"));
    m_btnAiRewrite->setText(omapdf::i18n("Rescrie / Corectează", "Rewrite / Fix"));
    m_btnAiAsk->setText(omapdf::i18n("Întreabă PDF", "Ask PDF"));
    m_btnCopyAi->setText(omapdf::i18n("Copiază Răspunsul AI", "Copy AI Output"));

    refreshRightStatus();
}

void MainWindow::toggleLanguage() {
    currentLang() = (currentLang() == Lang::RO) ? Lang::EN : Lang::RO;
    QSettings st(QStringLiteral("OmaTools"), QStringLiteral("OmaPDF"));
    st.setValue(QStringLiteral("ui/lang"), currentLang() == Lang::RO ? QStringLiteral("ro") : QStringLiteral("en"));
    retranslateUi();
}

void MainWindow::openAiSetup() {
    AiSetupDialog dlg(m_ai, this);
    dlg.exec();
}

OpenPdfTab *MainWindow::currentTab() const {
    const int idx = m_docTabs->currentIndex();
    if (idx < 0 || idx >= m_tabs.size()) return nullptr;
    return m_tabs.at(idx);
}

void MainWindow::openPdfDialog() {
    const QStringList files = QFileDialog::getOpenFileNames(this, omapdf::i18n("Deschide PDF", "Open PDF"), QString(), QStringLiteral("PDF (*.pdf)"));
    for (const QString &f : files) openPdfFile(f);
}

bool MainWindow::openPdfFile(const QString &path) {
    auto doc = std::make_unique<QPdfDocument>();
    if (doc->load(path) != QPdfDocument::Error::None) {
        QMessageBox::warning(this, omapdf::i18n("Eroare deschidere PDF", "Error Opening PDF"),
                             omapdf::i18n("Nu am putut deschide fișierul:\n%1", "Could not open file:\n%1").arg(path));
        return false;
    }

    auto *tab = new OpenPdfTab();
    tab->filePath = path;
    tab->doc = std::move(doc);
    tab->bookmarkModel = std::make_unique<QPdfBookmarkModel>(tab->doc.get());
    tab->bookmarkModel->setDocument(tab->doc.get());

    tab->scroll = new QScrollArea(this);
    tab->scroll->setWidgetResizable(true);
    tab->scroll->setFrameShape(QFrame::NoFrame);
    tab->canvas = new PdfCanvasWidget(tab->scroll);
    tab->canvas->setDocument(tab->doc.get(), path);
    tab->scroll->setWidget(tab->canvas);

    connect(tab->canvas, &PdfCanvasWidget::currentPageChanged, this, [this](int) { refreshRightStatus(); });
    connect(tab->canvas, &PdfCanvasWidget::zoomChanged, this, [this](qreal z) {
        m_stZoom->setText(QStringLiteral("%1%").arg(qRound(z * 100)));
    });
    connect(tab->canvas, &PdfCanvasWidget::statusInfoChanged, m_stMsg, &QLabel::setText);
    connect(tab->canvas, &PdfCanvasWidget::signatureNeeded, this, [this, tab]() {
        SignatureDialog dlg(this);
        if (dlg.exec() == QDialog::Accepted) tab->canvas->setPendingSignature(dlg.selectedSignature());
    });
    connect(tab->canvas, &PdfCanvasWidget::cropRequested, this, [this, tab](int pg, const QRectF &nr) {
        QString err;
        if (PdfOps::cropPage(tab->filePath, pg, nr, tab->filePath, err)) {
            reloadTabDocument(tab);
            m_stMsg->setText(omapdf::i18n("Pagina a fost decupată cu succes.", "Page cropped successfully."));
        } else {
            QMessageBox::warning(this, omapdf::i18n("Eroare decupare", "Crop Error"), err);
        }
    });

    m_tabs.push_back(tab);
    const int idx = m_docTabs->addTab(tab->scroll, QFileInfo(path).fileName());
    m_docTabs->setCurrentIndex(idx);
    refreshLeftPanels();
    refreshRightStatus();
    return true;
}

void MainWindow::reloadTabDocument(OpenPdfTab *tab) {
    if (!tab) return;
    const int prevPg = tab->canvas->currentPage();
    tab->doc->close();
    tab->doc->load(tab->filePath);
    tab->canvas->setDocument(tab->doc.get(), tab->filePath);
    tab->canvas->setCurrentPage(std::min(prevPg, std::max(0, tab->doc->pageCount() - 1)));
    refreshLeftPanels();
    refreshRightStatus();
}

void MainWindow::refreshLeftPanels() {
    m_thumbList->clear();
    m_searchResults->clear();
    auto *t = currentTab();
    if (!t || !t->doc) {
        m_bookmarkView->setModel(nullptr);
        return;
    }
    m_bookmarkView->setModel(t->bookmarkModel.get());

    const int n = std::min(t->doc->pageCount(), 120);
    for (int i = 0; i < n; ++i) {
        const QImage thumb = t->doc->render(i, QSize(136, 185));
        auto *it = new QListWidgetItem(QIcon(QPixmap::fromImage(thumb)), QString::number(i + 1));
        it->setData(Qt::UserRole, i);
        m_thumbList->addItem(it);
    }
}

void MainWindow::refreshRightStatus() {
    auto *t = currentTab();
    if (!t || !t->doc || t->doc->pageCount() <= 0) {
        m_stZoom->setText(QStringLiteral("100%"));
        m_stPage->setText(QStringLiteral("0 / 0"));
        m_stSize->setText(QStringLiteral("—"));
        return;
    }
    const int pg = t->canvas->currentPage();
    const QSizeF pts = t->doc->pagePointSize(pg);
    m_stZoom->setText(QStringLiteral("%1%").arg(qRound(t->canvas->zoomFactor() * 100)));
    m_stPage->setText(omapdf::i18n("Pagina %1 / %2", "Page %1 / %2").arg(pg + 1).arg(t->doc->pageCount()));
    m_stSize->setText(QStringLiteral("%1 × %2 pt").arg(qRound(pts.width())).arg(qRound(pts.height())));
}

void MainWindow::saveCurrentPdf() {
    auto *t = currentTab();
    if (!t) return;
    if (!t->canvas->hasModifiedRastersOrAnnotations()) {
        m_stMsg->setText(omapdf::i18n("Documentul este deja salvat.", "Document is already up to date."));
        return;
    }
    QString err;
    if (t->canvas->saveAnnotatedPdf(t->filePath, err)) {
        reloadTabDocument(t);
        m_stMsg->setText(omapdf::i18n("Salvat cu succes.", "Saved successfully."));
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare salvare", "Save Error"), err);
    }
}

void MainWindow::saveCurrentPdfAs() {
    auto *t = currentTab();
    if (!t) return;
    const QString dst = QFileDialog::getSaveFileName(this, omapdf::i18n("Salvează PDF ca", "Save PDF As"), t->filePath, QStringLiteral("PDF (*.pdf)"));
    if (dst.isEmpty()) return;
    QString err;
    if (t->canvas->saveAnnotatedPdf(dst, err)) {
        m_stMsg->setText(omapdf::i18n("Exportat în %1", "Saved to %1").arg(dst));
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare salvare", "Save Error"), err);
    }
}

void MainWindow::mergePdfsAction() {
    const QStringList files = QFileDialog::getOpenFileNames(this, omapdf::i18n("Alege PDF-uri de unit", "Select PDFs to Merge"), QString(), QStringLiteral("PDF (*.pdf)"));
    if (files.size() < 2) return;
    const QString out = QFileDialog::getSaveFileName(this, omapdf::i18n("Salvează PDF unit", "Save Merged PDF"), QStringLiteral("unit.pdf"), QStringLiteral("PDF (*.pdf)"));
    if (out.isEmpty()) return;
    QString err;
    if (PdfOps::mergePdfs(files, out, err)) {
        openPdfFile(out);
        m_stMsg->setText(omapdf::i18n("PDF-uri unite cu succes.", "PDFs merged successfully."));
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare unire", "Merge Error"), err);
    }
}

void MainWindow::extractPagesAction() {
    auto *t = currentTab();
    if (!t) return;
    bool ok = false;
    const int from = QInputDialog::getInt(this, omapdf::i18n("Extragere / Împărțire", "Extract / Split"),
                                          omapdf::i18n("De la pagina:", "From page:"), t->canvas->currentPage() + 1, 1, t->doc->pageCount(), 1, &ok);
    if (!ok) return;
    const int to = QInputDialog::getInt(this, omapdf::i18n("Extragere / Împărțire", "Extract / Split"),
                                        omapdf::i18n("Până la pagina:", "To page:"), t->doc->pageCount(), from, t->doc->pageCount(), 1, &ok);
    if (!ok) return;
    const QString out = QFileDialog::getSaveFileName(this, omapdf::i18n("Salvează paginile extrase", "Save Extracted Pages"), QStringLiteral("extras.pdf"), QStringLiteral("PDF (*.pdf)"));
    if (out.isEmpty()) return;
    QString err;
    if (PdfOps::extractPages(t->filePath, from, to, out, err)) openPdfFile(out);
    else QMessageBox::warning(this, omapdf::i18n("Eroare extragere", "Extract Error"), err);
}

void MainWindow::splitPdfAction() {
    auto *t = currentTab();
    if (!t || !t->doc) return;
    bool ok = false;
    const int chunk = QInputDialog::getInt(
        this,
        omapdf::i18n("Împarte PDF în fișiere (Split)", "Split PDF into Files"),
        omapdf::i18n("Câte pagini pe fișier (1 = câte o pagină în fiecare PDF):", "Pages per output PDF (1 = one page per file):"),
        1, 1, std::max(1, t->doc->pageCount()), 1, &ok);
    if (!ok) return;
    const QString outDir = QFileDialog::getExistingDirectory(
        this, omapdf::i18n("Alege folderul pentru fișierele împărțite", "Select Output Folder for Split PDFs"));
    if (outDir.isEmpty()) return;
    QStringList created;
    QString err;
    if (PdfOps::splitPdfToFolder(t->filePath, chunk, outDir, created, err)) {
        m_stMsg->setText(omapdf::i18n("Împărțit în %1 fișiere PDF în %2.", "Split into %1 PDF files in %2.")
                             .arg(created.size()).arg(outDir));
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare împărțire PDF", "Split PDF Error"), err);
    }
}

void MainWindow::compressPdfAction() {
    auto *t = currentTab();
    if (!t) return;
    const QString out = QFileDialog::getSaveFileName(this, omapdf::i18n("Salvează PDF comprimat", "Save Compressed PDF"), t->filePath, QStringLiteral("PDF (*.pdf)"));
    if (out.isEmpty()) return;
    QString err;
    if (PdfOps::compressPdf(t->filePath, out, err)) {
        if (out == t->filePath) reloadTabDocument(t);
        m_stMsg->setText(omapdf::i18n("Comprimare PDF finalizată.", "PDF compressed cleanly."));
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare comprimare", "Compress Error"), err);
    }
}

void MainWindow::exportImagesAction() {
    auto *t = currentTab();
    if (!t) return;
    const QString dir = QFileDialog::getExistingDirectory(this, omapdf::i18n("Alege folder export (300 DPI)", "Choose Export Folder (300 DPI)"));
    if (dir.isEmpty()) return;
    const QStringList fmts = {QStringLiteral("png"), QStringLiteral("webp"), QStringLiteral("jpeg")};
    bool ok = false;
    const QString fmt = QInputDialog::getItem(this, omapdf::i18n("Format Export Imagini", "Image Export Format"),
                                              omapdf::i18n("Format (300 DPI):", "Format (300 DPI):"), fmts, 0, false, &ok);
    if (!ok) return;
    QString err;
    if (PdfOps::exportPagesAsImages(t->filePath, dir, fmt, 300, err)) {
        m_stMsg->setText(omapdf::i18n("Paginile au fost exportate 300 DPI în %1", "Pages exported at 300 DPI to %1").arg(dir));
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare export", "Export Error"), err);
    }
}

void MainWindow::runOcrPdfAction() {
    auto *t = currentTab();
    if (!t) return;
    const QString out = QFileDialog::getSaveFileName(this, omapdf::i18n("Salvează PDF OCR căutabil", "Save Searchable OCR PDF"), QStringLiteral("ocr_cautabil.pdf"), QStringLiteral("PDF (*.pdf)"));
    if (out.isEmpty()) return;
    m_stMsg->setText(omapdf::i18n("Se rulează OCR (tesseract)...", "Running OCR (tesseract)..."));
    QApplication::processEvents();
    QString err;
    if (PdfOps::runOcrToSearchablePdf(t->filePath, out, err)) {
        openPdfFile(out);
        m_stMsg->setText(omapdf::i18n("PDF OCR căutabil creat!", "Searchable OCR PDF created!"));
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare OCR", "OCR Error"), err);
    }
}

void MainWindow::printPdfAction() {
    auto *t = currentTab();
    if (!t) return;
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dlg(&printer, this);
    if (dlg.exec() != QDialog::Accepted) return;
    QPainter p(&printer);
    for (int i = 0; i < t->doc->pageCount(); ++i) {
        if (i > 0) printer.newPage();
        const QRect r = p.viewport();
        p.drawImage(r, t->canvas->renderPageBase(i, r.width(), r.height()));
    }
}

void MainWindow::rotateCurrentPage(int deg) {
    auto *t = currentTab();
    if (!t) return;
    QString err;
    if (PdfOps::rotatePage(t->filePath, t->canvas->currentPage(), t->doc->pageCount(), deg, t->filePath, err)) {
        reloadTabDocument(t);
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare rotire", "Rotate Error"), err);
    }
}

void MainWindow::deleteCurrentPage() {
    auto *t = currentTab();
    if (!t) return;
    QString err;
    if (PdfOps::deletePage(t->filePath, t->canvas->currentPage(), t->doc->pageCount(), t->filePath, err)) {
        reloadTabDocument(t);
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare ștergere", "Delete Error"), err);
    }
}

void MainWindow::applyThumbnailReorder() {
    auto *t = currentTab();
    if (!t || m_thumbList->count() <= 0) return;
    QVector<int> order, rots;
    for (int i = 0; i < m_thumbList->count(); ++i) {
        order.push_back(m_thumbList->item(i)->data(Qt::UserRole).toInt());
        rots.push_back(0);
    }
    QString err;
    if (PdfOps::reorderAndTransformPages(t->filePath, order, rots, t->filePath, err)) {
        reloadTabDocument(t);
        m_stMsg->setText(omapdf::i18n("Ordinea paginilor a fost salvată.", "Page order saved."));
    } else {
        QMessageBox::warning(this, omapdf::i18n("Eroare reordonare", "Reorder Error"), err);
    }
}

void MainWindow::executeSearch() {
    m_searchResults->clear();
    auto *t = currentTab();
    if (!t) return;
    const auto matches = PdfOps::searchDocument(t->filePath, m_searchInput->text());
    for (const auto &m : matches) {
        auto *it = new QListWidgetItem(QStringLiteral("[%1] %2").arg(m.page + 1).arg(m.snippet));
        it->setData(Qt::UserRole, m.page);
        m_searchResults->addItem(it);
    }
    if (!matches.isEmpty()) t->canvas->setCurrentPage(matches.first().page);
}

void MainWindow::runAiAssistantAction(const QString &mode) {
    auto *t = currentTab();
    if (!t) {
        m_aiOutput->setPlainText(omapdf::i18n("Deschide mai întâi un document PDF.", "Open a PDF document first."));
        return;
    }
    const QString pageTxt = PdfOps::extractPageText(t->filePath, t->canvas->currentPage());
    const QString ctx = pageTxt.isEmpty() ? PdfOps::extractFullText(t->filePath, 10) : pageTxt;
    if (ctx.trimmed().isEmpty()) {
        m_aiOutput->setPlainText(omapdf::i18n("Pagina nu conține text selectabil. Apasă «OCR Pagină Curentă» întâi!",
                                    "Page has no text layer. Click OCR Current Page first."));
        return;
    }

    const bool targetRo = (currentLang() == Lang::RO);
    QString sysPrompt = QStringLiteral("Ești asistentul profesional OmaPDF integrat pentru analiza documentelor.");
    QString userPrompt;
    if (mode == QStringLiteral("translate")) {
        userPrompt = targetRo
            ? QStringLiteral("Tradu complet și fidel textul paginii curente în limba română (sau engleză dacă textul este deja în română).")
            : QStringLiteral("Translate the document text accurately into English.");
    } else if (mode == QStringLiteral("summary")) {
        userPrompt = targetRo
            ? QStringLiteral("Fă un rezumat clar, structurat pe puncte cheie al acestui conținut.")
            : QStringLiteral("Provide a concise bullet-point summary of this document.");
    } else if (mode == QStringLiteral("rewrite")) {
        userPrompt = targetRo
            ? QStringLiteral("Rescrie și corectează gramatical și stilistic textul pentru o prezentare profesională.")
            : QStringLiteral("Rewrite and proofread the text professionally.");
    } else {
        userPrompt = m_aiPromptInput->text().trimmed();
        if (userPrompt.isEmpty()) userPrompt = omapdf::i18n("Explică pe scurt despre ce este vorba în acest document.", "Summarize this document.");
    }

    m_stMsg->setText(omapdf::i18n("AI Studio • Se procesează...", "AI Studio • Thinking..."));
    m_aiOutput->setPlainText(omapdf::i18n("Se trimite către motorul AI...", "Sending request to AI engine..."));
    m_ai->askDocument(AiConfig::load(), sysPrompt, userPrompt, ctx, targetRo);
}

void MainWindow::applyLiveTheme() {
    if (!m_theme) return;
    setStyleSheet(omaStudioStyleSheet(m_theme->accent(), m_theme->accentForeground(), m_theme->radius()));
}

void MainWindow::closeEvent(QCloseEvent *ev) {
    bool dirty = false;
    for (OpenPdfTab *t : m_tabs) {
        if (t && t->canvas && t->canvas->hasModifiedRastersOrAnnotations()) {
            dirty = true;
            break;
        }
    }
    if (!dirty) {
        ev->accept();
        return;
    }
    const auto ans = QMessageBox::question(
        this,
        omapdf::i18n("Modificări nesalvate", "Unsaved Changes"),
        omapdf::i18n("Există adnotări sau curățări AI nesalvate. Vrei să salvezi documentul activ înainte de închidere?",
                     "You have unsaved annotations or AI edits. Save the current document before closing?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);
    if (ans == QMessageBox::Cancel) {
        ev->ignore();
        return;
    }
    if (ans == QMessageBox::Save) {
        saveCurrentPdf();
    }
    ev->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *ev) {
    if (ev->mimeData()->hasUrls()) ev->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *ev) {
    for (const QUrl &u : ev->mimeData()->urls()) {
        if (u.toLocalFile().endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive)) {
            openPdfFile(u.toLocalFile());
        }
    }
}

} // namespace omapdf
