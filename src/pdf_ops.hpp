#pragma once

#include <QImage>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QVector>

namespace omapdf {

struct SearchMatch {
    int page = 0;
    QString snippet;
};

class PdfOps {
public:
    // Text & Search via poppler-cpp
    static QString extractPageText(const QString &pdfPath, int pageIndex);
    static QString extractFullText(const QString &pdfPath, int maxPages = 30);
    static QVector<SearchMatch> searchDocument(const QString &pdfPath, const QString &query);

    // Native qpdf structural operations
    static bool mergePdfs(const QStringList &inputs, const QString &outPdf, QString &err);
    static bool extractPages(const QString &inPdf, int from1Based, int to1Based, const QString &outPdf, QString &err);
    static bool splitPdfToFolder(const QString &inPdf, int pagesPerChunk, const QString &outDir, QStringList &createdFiles, QString &err);
    static bool reorderAndTransformPages(const QString &inPdf, const QVector<int> &pageOrder0Based,
                                         const QVector<int> &pageRotationsDeg, const QString &outPdf, QString &err);
    static bool deletePage(const QString &inPdf, int pageIndex0Based, int totalPages, const QString &outPdf, QString &err);
    static bool rotatePage(const QString &inPdf, int pageIndex0Based, int totalPages, int deltaDeg, const QString &outPdf, QString &err);
    static bool cropPage(const QString &inPdf, int pageIndex0Based, const QRectF &normRect, const QString &outPdf, QString &err);
    static bool compressPdf(const QString &inPdf, const QString &outPdf, QString &err);

    // Rasterize modified pages / export images / OCR
    static bool exportPagesAsImages(const QString &inPdf, const QString &outDir, const QString &format, int dpi, QString &err);
    static bool runOcrToSearchablePdf(const QString &inPdf, const QString &outPdf, QString &err);
    static bool runOcrPageText(const QImage &pageImg, QString &outText, QString &err);

    // OpenCV AI Image Studio engines (AI Clean/Inpaint + Upscale/Denoise + Night Mode)
    static QImage aiCleanInpaint(const QImage &source, const QImage &maskGray);
    static QImage aiUpscaleAndEnhance(const QImage &source, int scaleFactor = 2);
    static QImage applyNightInversion(const QImage &source);
};

} // namespace omapdf
