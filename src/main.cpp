#include "mainwindow.hpp"
#include "ai_client.hpp"
#include "ai_setup_dialog.hpp"
#include "pdf_ops.hpp"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QPdfWriter>
#include <QSettings>

#include <cstdio>

static int runSelfTest(const QString &outDir) {
    QDir().mkpath(outDir);
    const QString samplePdf = outDir + QStringLiteral("/demo.pdf");
    {
        QPdfWriter w(samplePdf);
        w.setPageSize(QPageSize(QPageSize::A4));
        w.setResolution(150);
        QPainter p(&w);
        p.fillRect(p.viewport(), Qt::white);
        p.setPen(QColor(QStringLiteral("#0f172a")));
        QFont f = p.font();
        f.setPointSize(20);
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRect(60, 80, 1050, 140), Qt::TextWordWrap, QStringLiteral("OmaPDF Studio Test — Pagina 1 (Romana / English)"));
        f.setPointSize(13);
        f.setBold(false);
        p.setFont(f);
        p.drawText(QRect(60, 240, 1050, 220), Qt::TextWordWrap,
                   QStringLiteral("Document demo cu cautare Poppler, organizare qpdf, AI Clean OpenCV si export 300 DPI."));
        w.newPage();
        p.fillRect(p.viewport(), Qt::white);
        f.setPointSize(20);
        p.setFont(f);
        p.drawText(QRect(60, 80, 1050, 140), Qt::AlignLeft, QStringLiteral("OmaPDF — Pagina 2 (Watermark Test)"));
        p.fillRect(QRect(100, 320, 560, 160), QColor(239, 68, 68));
    }

    QString err;
    const auto matches = omapdf::PdfOps::searchDocument(samplePdf, QStringLiteral("Poppler"));
    if (matches.isEmpty()) {
        std::fprintf(stderr, "SELF_TEST_FAIL: searchDocument empty\n");
        return 2;
    }

    const QString mergedPdf = outDir + QStringLiteral("/merged.pdf");
    if (!omapdf::PdfOps::mergePdfs({samplePdf, samplePdf}, mergedPdf, err)) {
        std::fprintf(stderr, "SELF_TEST_FAIL: mergePdfs: %s\n", err.toUtf8().constData());
        return 3;
    }
    const QString compPdf = outDir + QStringLiteral("/compressed.pdf");
    if (!omapdf::PdfOps::compressPdf(mergedPdf, compPdf, err)) {
        std::fprintf(stderr, "SELF_TEST_FAIL: compressPdf: %s\n", err.toUtf8().constData());
        return 4;
    }
    QStringList splitOut;
    if (!omapdf::PdfOps::splitPdfToFolder(mergedPdf, 2, outDir + QStringLiteral("/split_out"), splitOut, err) || splitOut.size() != 2) {
        std::fprintf(stderr, "SELF_TEST_FAIL: splitPdfToFolder: %s\n", err.toUtf8().constData());
        return 7;
    }
    if (!omapdf::PdfOps::exportPagesAsImages(samplePdf, outDir + QStringLiteral("/export_webp"), QStringLiteral("webp"), 150, err)) {
        std::fprintf(stderr, "SELF_TEST_FAIL: exportPagesAsImages: %s\n", err.toUtf8().constData());
        return 5;
    }

    // Test OpenCV AI Clean & Upscale
    QImage dummy(320, 200, QImage::Format_RGB888);
    dummy.fill(Qt::white);
    QImage mask(320, 200, QImage::Format_Grayscale8);
    mask.fill(0);
    {
        QPainter mp(&mask);
        mp.fillRect(40, 40, 80, 40, Qt::white);
    }
    const QImage cleaned = omapdf::PdfOps::aiCleanInpaint(dummy, mask);
    const QImage up = omapdf::PdfOps::aiUpscaleAndEnhance(cleaned, 2);
    if (up.width() != 640 || up.height() != 400) {
        std::fprintf(stderr, "SELF_TEST_FAIL: upscale mismatch\n");
        return 6;
    }

    QElapsedTimer t;
    t.start();
    omapdf::MainWindow emptyWin;
    emptyWin.show();
    QApplication::processEvents();
    emptyWin.grab().save(outDir + QStringLiteral("/shot_welcome.png"));

    omapdf::MainWindow win({samplePdf});
    win.show();
    QApplication::processEvents();
    const qint64 bootMs = t.elapsed();
    win.grab().save(outDir + QStringLiteral("/shot_ro.png"));

    win.toggleLanguage();
    QApplication::processEvents();
    win.grab().save(outDir + QStringLiteral("/shot_en.png"));

    // Reset back to default RO
    win.toggleLanguage();

    std::printf("OMAPDF_SELF_TEST_OK boot_ms=%lld search_hits=%lld merged=%lld compressed=%lld\n",
                static_cast<long long>(bootMs),
                static_cast<long long>(matches.size()),
                static_cast<long long>(QFileInfo(mergedPdf).size()),
                static_cast<long long>(QFileInfo(compPdf).size()));
    return 0;
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("OmaPDF"));
    app.setOrganizationName(QStringLiteral("OmaTools"));
    app.setApplicationVersion(QStringLiteral("1.2.0"));
    app.setDesktopFileName(QStringLiteral("omapdf"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("omapdf")));

    QStringList files;
    bool openSetup = false;
    QString selfTestDir;
    for (int i = 1; i < argc; ++i) {
        const QString a = QString::fromLocal8Bit(argv[i]);
        if (a == QStringLiteral("--setup-ai")) openSetup = true;
        else if (a == QStringLiteral("--self-test") && i + 1 < argc) selfTestDir = QString::fromLocal8Bit(argv[++i]);
        else if (!a.startsWith('-')) files << a;
    }

    if (!selfTestDir.isEmpty()) {
        return runSelfTest(selfTestDir);
    }

    omapdf::MainWindow win(files);
    win.show();

    if (openSetup) {
        omapdf::AiClient client;
        omapdf::AiSetupDialog dlg(&client, &win);
        dlg.exec();
    }
    return app.exec();
}
