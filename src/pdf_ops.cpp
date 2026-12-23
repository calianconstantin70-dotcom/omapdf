#include "pdf_ops.hpp"

#include <QDir>
#include <QFile>
#include <QImageWriter>
#include <QPainter>
#include <QPdfDocument>
#include <QProcess>
#include <QTemporaryDir>

#include <poppler/cpp/poppler-document.h>
#include <poppler/cpp/poppler-page.h>

#include <qpdf/QPDF.hh>
#include <qpdf/QPDFObjectHandle.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFPageObjectHelper.hh>
#include <qpdf/QPDFWriter.hh>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/photo.hpp>

#include <algorithm>
#include <memory>

namespace omapdf {

namespace {
QImage toRgb32(const QImage &src) {
    return src.format() == QImage::Format_RGB32 ? src : src.convertToFormat(QImage::Format_RGB32);
}

QString qpdfSafeOutPath(const QString &inPdf, const QString &outPdf, QString &tmpBackup) {
    if (QFileInfo(inPdf).absoluteFilePath() == QFileInfo(outPdf).absoluteFilePath()) {
        tmpBackup = outPdf + ".omapdf_tmp.pdf";
        return tmpBackup;
    }
    return outPdf;
}
} // namespace

QString PdfOps::extractPageText(const QString &pdfPath, int pageIndex) {
    std::unique_ptr<poppler::document> doc(poppler::document::load_from_file(pdfPath.toStdString()));
    if (!doc || doc->is_locked()) return {};
    if (pageIndex < 0 || pageIndex >= doc->pages()) return {};
    std::unique_ptr<poppler::page> pg(doc->create_page(pageIndex));
    if (!pg) return {};
    const auto u8 = pg->text().to_utf8();
    return QString::fromUtf8(u8.data(), static_cast<qsizetype>(u8.size())).trimmed();
}

QString PdfOps::extractFullText(const QString &pdfPath, int maxPages) {
    std::unique_ptr<poppler::document> doc(poppler::document::load_from_file(pdfPath.toStdString()));
    if (!doc || doc->is_locked()) return {};
    const int n = std::min(doc->pages(), maxPages);
    QStringList parts;
    for (int i = 0; i < n; ++i) {
        std::unique_ptr<poppler::page> pg(doc->create_page(i));
        if (!pg) continue;
        const auto u8 = pg->text().to_utf8();
        const QString t = QString::fromUtf8(u8.data(), static_cast<qsizetype>(u8.size())).trimmed();
        if (!t.isEmpty()) {
            parts << QStringLiteral("[Pagina %1]\n%2").arg(i + 1).arg(t);
        }
    }
    return parts.join(QStringLiteral("\n\n"));
}

QVector<SearchMatch> PdfOps::searchDocument(const QString &pdfPath, const QString &query) {
    QVector<SearchMatch> results;
    const QString needle = query.trimmed();
    if (needle.isEmpty()) return results;
    std::unique_ptr<poppler::document> doc(poppler::document::load_from_file(pdfPath.toStdString()));
    if (!doc || doc->is_locked()) return results;
    const int n = doc->pages();
    for (int i = 0; i < n; ++i) {
        std::unique_ptr<poppler::page> pg(doc->create_page(i));
        if (!pg) continue;
        const auto u8 = pg->text().to_utf8();
        const QString txt = QString::fromUtf8(u8.data(), static_cast<qsizetype>(u8.size()));
        const qsizetype pos = txt.indexOf(needle, 0, Qt::CaseInsensitive);
        if (pos >= 0) {
            const qsizetype start = std::max<qsizetype>(0, pos - 28);
            const qsizetype len = std::min<qsizetype>(96, txt.size() - start);
            QString snip = txt.mid(start, len).simplified();
            results.push_back({i, snip});
        }
    }
    return results;
}

bool PdfOps::mergePdfs(const QStringList &inputs, const QString &outPdf, QString &err) {
    if (inputs.isEmpty()) {
        err = QStringLiteral("Niciun fișier de unit.");
        return false;
    }
    try {
        QPDF out;
        out.emptyPDF();
        QPDFPageDocumentHelper outHelper(out);
        std::vector<std::unique_ptr<QPDF>> holders;
        for (const QString &p : inputs) {
            auto src = std::make_unique<QPDF>();
            src->processFile(p.toUtf8().constData());
            QPDFPageDocumentHelper srcHelper(*src);
            for (auto &pg : srcHelper.getAllPages()) {
                outHelper.addPage(pg, false);
            }
            holders.push_back(std::move(src));
        }
        QString tmp;
        const QString target = qpdfSafeOutPath(inputs.first(), outPdf, tmp);
        QPDFWriter writer(out, target.toUtf8().constData());
        writer.setObjectStreamMode(qpdf_o_generate);
        writer.setCompressStreams(true);
        writer.write();
        if (!tmp.isEmpty()) {
            QFile::remove(outPdf);
            QFile::rename(tmp, outPdf);
        }
        return true;
    } catch (const std::exception &e) {
        err = QString::fromUtf8(e.what());
        return false;
    }
}

bool PdfOps::splitPdfToFolder(const QString &inPdf, int pagesPerChunk, const QString &outDir, QStringList &createdFiles, QString &err) {
    createdFiles.clear();
    try {
        QPDF src;
        src.processFile(inPdf.toUtf8().constData());
        QPDFPageDocumentHelper srcHelper(src);
        const auto pages = srcHelper.getAllPages();
        const int total = static_cast<int>(pages.size());
        if (total <= 0) {
            err = QStringLiteral("PDF-ul nu conține pagini.");
            return false;
        }
        const int chunk = std::clamp(pagesPerChunk, 1, total);
        QDir().mkpath(outDir);
        const QString baseName = QFileInfo(inPdf).completeBaseName();

        int part = 1;
        for (int start = 0; start < total; start += chunk) {
            const int end = std::min(total - 1, start + chunk - 1);
            QPDF out;
            out.emptyPDF();
            QPDFPageDocumentHelper outHelper(out);
            for (int i = start; i <= end; ++i) {
                outHelper.addPage(pages[static_cast<size_t>(i)], false);
            }
            const QString outFile = QStringLiteral("%1/%2_partea_%3.pdf").arg(outDir, baseName).arg(part, 3, 10, QLatin1Char('0'));
            QPDFWriter writer(out, outFile.toUtf8().constData());
            writer.setObjectStreamMode(qpdf_o_generate);
            writer.write();
            createdFiles << outFile;
            ++part;
        }
        return true;
    } catch (const std::exception &e) {
        err = QString::fromUtf8(e.what());
        return false;
    }
}

bool PdfOps::extractPages(const QString &inPdf, int from1Based, int to1Based, const QString &outPdf, QString &err) {
    try {
        QPDF src;
        src.processFile(inPdf.toUtf8().constData());
        QPDFPageDocumentHelper srcHelper(src);
        const auto pages = srcHelper.getAllPages();
        const int total = static_cast<int>(pages.size());
        const int a = std::clamp(from1Based, 1, total) - 1;
        const int b = std::clamp(to1Based, 1, total) - 1;
        QPDF out;
        out.emptyPDF();
        QPDFPageDocumentHelper outHelper(out);
        for (int i = std::min(a, b); i <= std::max(a, b); ++i) {
            outHelper.addPage(pages[static_cast<size_t>(i)], false);
        }
        QString tmp;
        const QString target = qpdfSafeOutPath(inPdf, outPdf, tmp);
        QPDFWriter writer(out, target.toUtf8().constData());
        writer.setObjectStreamMode(qpdf_o_generate);
        writer.write();
        if (!tmp.isEmpty()) {
            QFile::remove(outPdf);
            QFile::rename(tmp, outPdf);
        }
        return true;
    } catch (const std::exception &e) {
        err = QString::fromUtf8(e.what());
        return false;
    }
}

bool PdfOps::reorderAndTransformPages(const QString &inPdf, const QVector<int> &pageOrder0Based,
                                      const QVector<int> &pageRotationsDeg, const QString &outPdf, QString &err) {
    try {
        QPDF src;
        src.processFile(inPdf.toUtf8().constData());
        QPDFPageDocumentHelper srcHelper(src);
        const auto pages = srcHelper.getAllPages();
        QPDF out;
        out.emptyPDF();
        QPDFPageDocumentHelper outHelper(out);
        for (int idx = 0; idx < pageOrder0Based.size(); ++idx) {
            const int orig = pageOrder0Based[idx];
            if (orig < 0 || orig >= static_cast<int>(pages.size())) continue;
            auto pg = pages[static_cast<size_t>(orig)];
            if (idx < pageRotationsDeg.size() && pageRotationsDeg[idx] != 0) {
                pg.rotatePage(pageRotationsDeg[idx], true);
            }
            outHelper.addPage(pg, false);
        }
        QString tmp;
        const QString target = qpdfSafeOutPath(inPdf, outPdf, tmp);
        QPDFWriter writer(out, target.toUtf8().constData());
        writer.setObjectStreamMode(qpdf_o_generate);
        writer.write();
        if (!tmp.isEmpty()) {
            QFile::remove(outPdf);
            QFile::rename(tmp, outPdf);
        }
        return true;
    } catch (const std::exception &e) {
        err = QString::fromUtf8(e.what());
        return false;
    }
}

bool PdfOps::deletePage(const QString &inPdf, int pageIndex0Based, int totalPages, const QString &outPdf, QString &err) {
    if (totalPages <= 1) {
        err = QStringLiteral("Documentul trebuie să aibă cel puțin o pagină.");
        return false;
    }
    QVector<int> order;
    QVector<int> rots;
    for (int i = 0; i < totalPages; ++i) {
        if (i != pageIndex0Based) {
            order.push_back(i);
            rots.push_back(0);
        }
    }
    return reorderAndTransformPages(inPdf, order, rots, outPdf, err);
}

bool PdfOps::rotatePage(const QString &inPdf, int pageIndex0Based, int totalPages, int deltaDeg, const QString &outPdf, QString &err) {
    QVector<int> order;
    QVector<int> rots;
    for (int i = 0; i < totalPages; ++i) {
        order.push_back(i);
        rots.push_back(i == pageIndex0Based ? deltaDeg : 0);
    }
    return reorderAndTransformPages(inPdf, order, rots, outPdf, err);
}

bool PdfOps::cropPage(const QString &inPdf, int pageIndex0Based, const QRectF &normRect, const QString &outPdf, QString &err) {
    try {
        QPDF pdf;
        pdf.processFile(inPdf.toUtf8().constData());
        QPDFPageDocumentHelper dh(pdf);
        auto pages = dh.getAllPages();
        if (pageIndex0Based < 0 || pageIndex0Based >= static_cast<int>(pages.size())) {
            err = QStringLiteral("Index pagină invalid.");
            return false;
        }
        auto &pg = pages[static_cast<size_t>(pageIndex0Based)];
        QPDFObjectHandle mb = pg.getMediaBox();
        auto r = mb.getArrayAsRectangle();
        const double w = r.urx - r.llx;
        const double h = r.ury - r.lly;
        // În PDF coordonatele Y pornesc de jos în sus
        const double nx0 = std::clamp(normRect.left(), 0.0, 0.98);
        const double nx1 = std::clamp(normRect.right(), nx0 + 0.02, 1.0);
        const double ny0 = std::clamp(1.0 - normRect.bottom(), 0.0, 0.98);
        const double ny1 = std::clamp(1.0 - normRect.top(), ny0 + 0.02, 1.0);
        QPDFObjectHandle::Rectangle cropped(
            r.llx + nx0 * w,
            r.lly + ny0 * h,
            r.llx + nx1 * w,
            r.lly + ny1 * h
        );
        pg.getObjectHandle().replaceKey("/CropBox", QPDFObjectHandle::newFromRectangle(cropped));
        QString tmp;
        const QString target = qpdfSafeOutPath(inPdf, outPdf, tmp);
        QPDFWriter writer(pdf, target.toUtf8().constData());
        writer.setObjectStreamMode(qpdf_o_generate);
        writer.write();
        if (!tmp.isEmpty()) {
            QFile::remove(outPdf);
            QFile::rename(tmp, outPdf);
        }
        return true;
    } catch (const std::exception &e) {
        err = QString::fromUtf8(e.what());
        return false;
    }
}

bool PdfOps::compressPdf(const QString &inPdf, const QString &outPdf, QString &err) {
    try {
        QPDF pdf;
        pdf.processFile(inPdf.toUtf8().constData());
        QString tmp;
        const QString target = qpdfSafeOutPath(inPdf, outPdf, tmp);
        QPDFWriter writer(pdf, target.toUtf8().constData());
        writer.setCompressStreams(true);
        writer.setRecompressFlate(true);
        writer.setObjectStreamMode(qpdf_o_generate);
        writer.setLinearization(true);
        writer.write();
        if (!tmp.isEmpty()) {
            QFile::remove(outPdf);
            QFile::rename(tmp, outPdf);
        }
        return true;
    } catch (const std::exception &e) {
        err = QString::fromUtf8(e.what());
        return false;
    }
}

bool PdfOps::exportPagesAsImages(const QString &inPdf, const QString &outDir, const QString &format, int dpi, QString &err) {
    QPdfDocument doc;
    if (doc.load(inPdf) != QPdfDocument::Error::None) {
        err = QStringLiteral("Nu am putut deschide documentul PDF.");
        return false;
    }
    QDir().mkpath(outDir);
    const QString ext = format.toLower();
    const qreal scale = static_cast<qreal>(dpi) / 72.0;
    for (int i = 0; i < doc.pageCount(); ++i) {
        const QSizeF pts = doc.pagePointSize(i);
        const QSize px(qMax(1, qRound(pts.width() * scale)), qMax(1, qRound(pts.height() * scale)));
        QImage img = doc.render(i, px);
        if (img.isNull()) continue;
        const QString outFile = QStringLiteral("%1/pagina_%2.%3")
            .arg(outDir)
            .arg(i + 1, 3, 10, QLatin1Char('0'))
            .arg(ext);
        QImageWriter writer(outFile, ext.toUtf8());
        writer.setQuality(92);
        if (!writer.write(img)) {
            err = writer.errorString();
            return false;
        }
    }
    return true;
}

bool PdfOps::runOcrPageText(const QImage &pageImg, QString &outText, QString &err) {
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        err = QStringLiteral("Eroare creare director temporar OCR.");
        return false;
    }
    const QString imgPath = tmp.filePath(QStringLiteral("ocr_page.png"));
    if (!pageImg.save(imgPath, "PNG")) {
        err = QStringLiteral("Nu s-a putut salva pagina pentru OCR.");
        return false;
    }
    // Folosește ron+eng dacă pachetul tesseract-data-ron este instalat, altfel fallback la eng
    QString lang = QFile::exists(QStringLiteral("/usr/share/tessdata/ron.traineddata"))
        ? QStringLiteral("ron+eng")
        : QStringLiteral("eng");

    QProcess proc;
    proc.start(QStringLiteral("tesseract"), {imgPath, QStringLiteral("stdout"), QStringLiteral("-l"), lang});
    if (!proc.waitForFinished(60000) || proc.exitCode() != 0) {
        err = QString::fromUtf8(proc.readAllStandardError());
        return false;
    }
    outText = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
    return true;
}

bool PdfOps::runOcrToSearchablePdf(const QString &inPdf, const QString &outPdf, QString &err) {
    QPdfDocument doc;
    if (doc.load(inPdf) != QPdfDocument::Error::None) {
        err = QStringLiteral("Nu am putut încărca PDF-ul pentru OCR.");
        return false;
    }
    QTemporaryDir tmp;
    if (!tmp.isValid()) {
        err = QStringLiteral("Eroare director temporar OCR.");
        return false;
    }
    const QString lang = QFile::exists(QStringLiteral("/usr/share/tessdata/ron.traineddata"))
        ? QStringLiteral("ron+eng")
        : QStringLiteral("eng");

    QStringList singlePdfs;
    for (int i = 0; i < doc.pageCount(); ++i) {
        const QSizeF pts = doc.pagePointSize(i);
        const qreal scale = 200.0 / 72.0;
        const QImage img = doc.render(i, QSize(qRound(pts.width() * scale), qRound(pts.height() * scale)));
        const QString pngPath = tmp.filePath(QStringLiteral("p_%1.png").arg(i));
        const QString pdfBase = tmp.filePath(QStringLiteral("p_%1").arg(i));
        img.save(pngPath, "PNG");
        QProcess proc;
        proc.start(QStringLiteral("tesseract"), {pngPath, pdfBase, QStringLiteral("-l"), lang, QStringLiteral("pdf")});
        if (!proc.waitForFinished(90000) || proc.exitCode() != 0) {
            err = QString::fromUtf8(proc.readAllStandardError());
            return false;
        }
        singlePdfs << (pdfBase + QStringLiteral(".pdf"));
    }
    return mergePdfs(singlePdfs, outPdf, err);
}

QImage PdfOps::aiCleanInpaint(const QImage &source, const QImage &maskGray) {
    if (source.isNull() || maskGray.isNull()) return source;
    QImage src = source.convertToFormat(QImage::Format_RGB888);
    QImage msk = maskGray.convertToFormat(QImage::Format_Grayscale8).scaled(src.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    cv::Mat cvSrc(src.height(), src.width(), CV_8UC3, src.bits(), src.bytesPerLine());
    cv::Mat cvMask(msk.height(), msk.width(), CV_8UC1, msk.bits(), msk.bytesPerLine());
    cv::Mat binMask;
    cv::threshold(cvMask, binMask, 20, 255, cv::THRESH_BINARY);
    // Dilatăm ușor masca ca să prindă halo-ul watermarkului
    cv::dilate(binMask, binMask, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5)));

    cv::Mat out;
    cv::inpaint(cvSrc, binMask, out, 5.0, cv::INPAINT_NS);
    return QImage(out.data, out.cols, out.rows, static_cast<int>(out.step), QImage::Format_RGB888).copy();
}

QImage PdfOps::aiUpscaleAndEnhance(const QImage &source, int scaleFactor) {
    if (source.isNull()) return source;
    QImage src = source.convertToFormat(QImage::Format_RGB888);
    cv::Mat mat(src.height(), src.width(), CV_8UC3, src.bits(), src.bytesPerLine());

    // 1. Denoise păstrând marginile crisp ale textului
    cv::Mat denoised;
    cv::bilateralFilter(mat, denoised, 5, 35, 35);

    // 2. Super-rezoluție Lanczos4
    cv::Mat up;
    const int k = std::clamp(scaleFactor, 1, 4);
    if (k > 1) {
        cv::resize(denoised, up, cv::Size(mat.cols * k, mat.rows * k), 0, 0, cv::INTER_LANCZOS4);
    } else {
        up = denoised;
    }

    // 3. Contrast local adaptiv (CLAHE pe canalul L*) + Unsharp Mask pentru text cristal
    cv::Mat lab;
    cv::cvtColor(up, lab, cv::COLOR_RGB2Lab);
    std::vector<cv::Mat> ch;
    cv::split(lab, ch);
    auto clahe = cv::createCLAHE(1.8, cv::Size(8, 8));
    clahe->apply(ch[0], ch[0]);
    cv::merge(ch, lab);
    cv::Mat enhanced;
    cv::cvtColor(lab, enhanced, cv::COLOR_Lab2RGB);

    cv::Mat blurred, sharp;
    cv::GaussianBlur(enhanced, blurred, cv::Size(0, 0), 1.4);
    cv::addWeighted(enhanced, 1.45, blurred, -0.45, 0, sharp);

    return QImage(sharp.data, sharp.cols, sharp.rows, static_cast<int>(sharp.step), QImage::Format_RGB888).copy();
}

QImage PdfOps::applyNightInversion(const QImage &source) {
    if (source.isNull()) return source;
    QImage rgb = toRgb32(source).copy();
    // Inversare inteligentă stil cititor de studio (fond #0d1218, text #e6edf5)
    for (int y = 0; y < rgb.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(rgb.scanLine(y));
        for (int x = 0; x < rgb.width(); ++x) {
            const QRgb c = line[x];
            const int r = 255 - qRed(c);
            const int g = 255 - qGreen(c);
            const int b = 255 - qBlue(c);
            // Ridicăm ușor nivelul de negru la obsidian #0d1218 ca să nu obosească ochii
            const int nr = qBound(0, static_cast<int>(r * 0.88 + 13), 240);
            const int ng = qBound(0, static_cast<int>(g * 0.89 + 18), 242);
            const int nb = qBound(0, static_cast<int>(b * 0.91 + 24), 245);
            line[x] = qRgba(nr, ng, nb, qAlpha(c));
        }
    }
    return rgb;
}

} // namespace omapdf
