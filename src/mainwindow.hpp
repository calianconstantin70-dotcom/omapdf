#pragma once

#include "ai_client.hpp"
#include "canvas_widget.hpp"
#include "theme_live.hpp"

#include <QAction>
#include <QButtonGroup>
#include <QComboBox>
#include <QDockWidget>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QPdfBookmarkModel>
#include <QPdfDocument>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>

#include <memory>

namespace omapdf {

struct OpenPdfTab {
    QString filePath;
    std::unique_ptr<QPdfDocument> doc;
    std::unique_ptr<QPdfBookmarkModel> bookmarkModel;
    QScrollArea *scroll = nullptr;
    PdfCanvasWidget *canvas = nullptr;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const QStringList &initialFiles = {}, QWidget *parent = nullptr);
    ~MainWindow() override = default;

protected:
    void dragEnterEvent(QDragEnterEvent *ev) override;
    void dropEvent(QDropEvent *ev) override;
    void closeEvent(QCloseEvent *ev) override;

public slots:
    void openPdfDialog();
    bool openPdfFile(const QString &path);
    void toggleLanguage();

private slots:
    void saveCurrentPdf();
    void saveCurrentPdfAs();
    void openAiSetup();
    void mergePdfsAction();
    void extractPagesAction();
    void splitPdfAction();
    void compressPdfAction();
    void exportImagesAction();
    void runOcrPdfAction();
    void printPdfAction();
    void rotateCurrentPage(int deg);
    void deleteCurrentPage();
    void applyThumbnailReorder();
    void executeSearch();
    void runAiAssistantAction(const QString &mode);

private:
    void buildUi();
    void buildMenus();
    void buildContextOptionsBar(QWidget *parentLayoutHost);
    void buildLeftToolbar();
    void buildNavigationDock();
    void buildRightStudioDock();
    void retranslateUi();
    void refreshLeftPanels();
    void refreshRightStatus();
    void syncContextToolInfo();
    void reloadTabDocument(OpenPdfTab *tab);
    OpenPdfTab *currentTab() const;
    QIcon svgIcon(const QString &name, const QString &hex) const;

    void applyLiveTheme();

    AiClient *m_ai = nullptr;
    ThemeLive *m_theme = nullptr;
    QList<OpenPdfTab *> m_tabs;

    // Unified OmaImage-style AppTitleBar (logo + menus + workspace tabs + actions)
    QMenuBar *m_menuBar = nullptr;
    QMenu *m_mFile = nullptr;
    QMenu *m_mEdit = nullptr;
    QMenu *m_mDoc = nullptr;
    QMenu *m_mView = nullptr;
    QMenu *m_mAi = nullptr;
    QMenu *m_mHelp = nullptr;

    QPushButton *m_wsRead = nullptr;
    QPushButton *m_wsAnnotate = nullptr;
    QPushButton *m_wsOrganize = nullptr;
    QPushButton *m_wsAi = nullptr;
    QButtonGroup *m_wsGroup = nullptr;
    QPushButton *m_btnLang = nullptr;
    QPushButton *m_btnAiSetup = nullptr;

    // OmaImage ContextOptionsBar (tool readout + quick width/opacity + page nav + zoom)
    QWidget *m_optionsBar = nullptr;
    QLabel *m_ctxToolIcon = nullptr;
    QLabel *m_ctxToolName = nullptr;
    QLabel *m_ctxWidthLbl = nullptr;
    QSpinBox *m_ctxWidthSpin = nullptr;
    QPushButton *m_ctxPrevPg = nullptr;
    QPushButton *m_ctxNextPg = nullptr;
    QPushButton *m_ctxRotL = nullptr;
    QPushButton *m_ctxRotR = nullptr;
    QPushButton *m_ctxFit = nullptr;
    QPushButton *m_ctx100 = nullptr;
    QComboBox *m_zoomBox = nullptr;

    // Center pasteboard stack (EmptyState <-> Document tabs)
    QStackedWidget *m_centerStack = nullptr;
    QWidget *m_emptyState = nullptr;
    QLabel *m_emptyTitle = nullptr;
    QLabel *m_emptyDesc = nullptr;
    QPushButton *m_emptyOpenBtn = nullptr;
    QPushButton *m_emptyMergeBtn = nullptr;
    QPushButton *m_emptyAiBtn = nullptr;
    QTabWidget *m_docTabs = nullptr;

    // Left vertical ToolDock + swatch indicator
    QToolBar *m_leftBar = nullptr;
    QButtonGroup *m_toolGroup = nullptr;
    QVector<QToolButton *> m_toolButtons;
    QPushButton *m_dockSwatchBtn = nullptr;
    QColor m_activeStrokeColor{QStringLiteral("#22c55e")};

    // Left detachable dock (Miniaturi / Cuprins / Găsire)
    QDockWidget *m_navDock = nullptr;
    QTabWidget *m_navTabs = nullptr;
    QListWidget *m_thumbList = nullptr;
    QTreeView *m_bookmarkView = nullptr;
    QLineEdit *m_searchInput = nullptr;
    QListWidget *m_searchResults = nullptr;
    QPushButton *m_btnSearchGo = nullptr;

    // Right studio inspector (Proprietăți & AI Studio)
    QDockWidget *m_studioDock = nullptr;
    QGroupBox *m_grpProps = nullptr;
    QGroupBox *m_grpView = nullptr;
    QGroupBox *m_grpAiVisual = nullptr;
    QGroupBox *m_grpAiDoc = nullptr;
    QLabel *m_lblWidth = nullptr;
    QLabel *m_lblOpacity = nullptr;
    QSlider *m_sldWidth = nullptr;
    QSlider *m_sldOpacity = nullptr;
    QPushButton *m_btnColorCustom = nullptr;
    QPushButton *m_btnViewSingle = nullptr;
    QPushButton *m_btnViewDouble = nullptr;
    QPushButton *m_btnViewCont = nullptr;
    QPushButton *m_btnNightMode = nullptr;

    QPushButton *m_btnApplyAiClean = nullptr;
    QPushButton *m_btnClearAiMask = nullptr;
    QPushButton *m_btnAiUpscale = nullptr;
    QPushButton *m_btnOcrPage = nullptr;
    QLineEdit *m_aiPromptInput = nullptr;
    QPushButton *m_btnAiTranslate = nullptr;
    QPushButton *m_btnAiSummary = nullptr;
    QPushButton *m_btnAiRewrite = nullptr;
    QPushButton *m_btnAiAsk = nullptr;
    QPlainTextEdit *m_aiOutput = nullptr;
    QPushButton *m_btnCopyAi = nullptr;

    // Bottom status bar labels (DocumentStatusBar.qml match)
    QLabel *m_stZoom = nullptr;
    QPushButton *m_stFitBtn = nullptr;
    QPushButton *m_st100Btn = nullptr;
    QLabel *m_stPage = nullptr;
    QLabel *m_stSize = nullptr;
    QLabel *m_stMsg = nullptr;
};

} // namespace omapdf
