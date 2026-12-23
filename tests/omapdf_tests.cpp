#include <QtTest>

#include "ai_client.hpp"
#include "i18n.hpp"
#include "mainwindow.hpp"
#include "pdf_ops.hpp"
#include "theme.hpp"
#include "theme_live.hpp"

#include <QDir>
#include <QFile>
#include <QPainter>
#include <QPdfWriter>
#include <QTemporaryDir>

class OmaPdfTests : public QObject {
    Q_OBJECT

private slots:
    void themeReadsOmarchyAccentAndContrast() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString themeDir = dir.path() + QStringLiteral("/theme");
        QDir().mkpath(themeDir);
        const QString colorsPath = themeDir + QStringLiteral("/colors.toml");
        QFile f(colorsPath);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write("background = \"#0b1015\"\naccent = \"#38bdf8\" # sky cyan\n");
        f.close();

        omapdf::ThemeLive live(dir.path());
        QCOMPARE(live.accent(), QStringLiteral("#38bdf8"));
        QCOMPARE(live.accentForeground(), QStringLiteral("#000000"));
        const QString qss = omapdf::omaStudioStyleSheet(live.accent(), live.accentForeground(), 8);
        QVERIFY(qss.contains(QStringLiteral("#38bdf8")));
    }

    void pdfOperationsMergeExtractSplitRotateCropCompressSearchWork() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString pdfPath = dir.filePath(QStringLiteral("test.pdf"));

        {
            QPdfWriter w(pdfPath);
            w.setPageSize(QPageSize(QPageSize::A4));
            w.setResolution(150);
            QPainter p(&w);
            p.fillRect(p.viewport(), Qt::white);
            p.setPen(Qt::black);
            p.drawText(QRect(80, 80, 900, 120), Qt::TextWordWrap, QStringLiteral("Factura Test OmaPDF Romania"));
            w.newPage();
            p.fillRect(p.viewport(), Qt::white);
            p.drawText(QRect(80, 80, 900, 120), Qt::TextWordWrap, QStringLiteral("Pagina doi contract"));
        }

        const auto hits = omapdf::PdfOps::searchDocument(pdfPath, QStringLiteral("Factura"));
        QVERIFY(!hits.isEmpty());
        QCOMPARE(hits.first().page, 0);

        QString err;
        const QString merged = dir.filePath(QStringLiteral("merged.pdf"));
        QVERIFY2(omapdf::PdfOps::mergePdfs({pdfPath, pdfPath}, merged, err), qPrintable(err));

        QStringList splitFiles;
        const QString splitDir = dir.filePath(QStringLiteral("splits"));
        QVERIFY2(omapdf::PdfOps::splitPdfToFolder(merged, 2, splitDir, splitFiles, err), qPrintable(err));
        QCOMPARE(splitFiles.size(), 2);

        const QString rotPdf = dir.filePath(QStringLiteral("rot.pdf"));
        QVERIFY2(omapdf::PdfOps::rotatePage(pdfPath, 0, 2, 90, rotPdf, err), qPrintable(err));
        QVERIFY(QFileInfo(rotPdf).size() > 0);

        const QString cropPdf = dir.filePath(QStringLiteral("crop.pdf"));
        QVERIFY2(omapdf::PdfOps::cropPage(pdfPath, 0, QRectF(0.1, 0.1, 0.8, 0.8), cropPdf, err), qPrintable(err));
        QVERIFY(QFileInfo(cropPdf).size() > 0);

        const QString compPdf = dir.filePath(QStringLiteral("comp.pdf"));
        QVERIFY2(omapdf::PdfOps::compressPdf(merged, compPdf, err), qPrintable(err));
        QVERIFY(QFileInfo(compPdf).size() > 0);
    }

    void opencvAiCleanUpscaleNightAndBilingualUiWork() {
        QImage img(240, 160, QImage::Format_RGB888);
        img.fill(Qt::white);
        QImage mask(240, 160, QImage::Format_Grayscale8);
        mask.fill(0);
        QPainter mp(&mask);
        mp.fillRect(30, 30, 60, 25, Qt::white);
        mp.end();

        const QImage clean = omapdf::PdfOps::aiCleanInpaint(img, mask);
        QCOMPARE(clean.size(), QSize(240, 160));
        const QImage up = omapdf::PdfOps::aiUpscaleAndEnhance(clean, 2);
        QCOMPARE(up.size(), QSize(480, 320));
        const QImage night = omapdf::PdfOps::applyNightInversion(clean);
        QCOMPARE(night.size(), QSize(240, 160));

        omapdf::currentLang() = omapdf::Lang::RO;
        QCOMPARE(omapdf::i18n("Găsește", "Find"), QStringLiteral("Găsește"));
        omapdf::currentLang() = omapdf::Lang::EN;
        QCOMPARE(omapdf::i18n("Găsește", "Find"), QStringLiteral("Find"));
        omapdf::currentLang() = omapdf::Lang::RO;

        omapdf::MainWindow win;
        QVERIFY(!win.windowTitle().isEmpty());
    }
};

QTEST_MAIN(OmaPdfTests)
#include "omapdf_tests.moc"
