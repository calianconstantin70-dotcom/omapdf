#pragma once

#include <QColor>
#include <QImage>
#include <QMap>
#include <QPainterPath>
#include <QPdfDocument>
#include <QPointF>
#include <QRectF>
#include <QUndoStack>
#include <QVector>
#include <QWidget>

namespace omapdf {

enum class ToolMode {
    SelectText,
    HandPan,
    Highlight,
    Underline,
    Pen,
    AddText,
    Note,
    Signature,
    Crop,
    AiErase
};

enum class ViewLayoutMode {
    SinglePage,
    DoublePage,
    Continuous
};

struct PageAnnotation {
    enum class Type { Stroke, HighlightRect, Underline, Text, Note, SignatureImg };
    int page = 0;
    Type type = Type::Stroke;
    QColor color = Qt::yellow;
    qreal strokeWidth = 3.0; // normalized-friendly screen stroke ref at 100%
    qreal opacity = 1.0;
    QVector<QPointF> normPoints; // [0..1]
    QRectF normRect;             // [0..1]
    QString text;
    QImage image;
};

class PdfCanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit PdfCanvasWidget(QWidget *parent = nullptr);

    void setDocument(QPdfDocument *doc, const QString &filePath);
    QPdfDocument *document() const { return m_doc; }
    QString filePath() const { return m_path; }

    void setCurrentPage(int page);
    int currentPage() const { return m_currentPage; }

    void setToolMode(ToolMode mode);
    ToolMode toolMode() const { return m_tool; }

    void setViewLayoutMode(ViewLayoutMode mode);
    ViewLayoutMode viewLayoutMode() const { return m_layoutMode; }

    void setZoomFactor(qreal zoom);
    qreal zoomFactor() const { return m_zoom; }

    void setNightMode(bool on);
    bool nightMode() const { return m_nightMode; }

    void setStrokeColor(const QColor &c) { m_color = c; }
    QColor strokeColor() const { return m_color; }
    void setStrokeWidth(qreal w) { m_strokeWidth = w; }
    void setStrokeOpacity(qreal a) { m_opacity = a; }

    void setPendingSignature(const QImage &sig);
    QImage renderPageBase(int page, int targetW, int targetH) const;

    // AI Clean / Upscale per-page raster override + Undo
    void applyAiCleanMask();
    void clearAiMask();
    void applyAiUpscalePage(int page, int factor = 2);
    void undo();
    void redo();
    void invalidateCache();

    bool saveAnnotatedPdf(const QString &outPdf, QString &err) const;
    bool hasModifiedRastersOrAnnotations() const;
    const QVector<PageAnnotation> &annotations() const { return m_annotations; }

signals:
    void currentPageChanged(int page);
    void zoomChanged(qreal zoom);
    void statusInfoChanged(const QString &msg);
    void textSelected(const QString &txt);
    void cropRequested(int page, const QRectF &normRect);
    void signatureNeeded();
    void annotationsChanged();

protected:
    void paintEvent(QPaintEvent *ev) override;
    void mousePressEvent(QMouseEvent *ev) override;
    void mouseMoveEvent(QMouseEvent *ev) override;
    void mouseReleaseEvent(QMouseEvent *ev) override;
    void wheelEvent(QWheelEvent *ev) override;

private:
    struct PageBox {
        int page = 0;
        QRectF widgetRect;
    };

    QVector<PageBox> computeLayout() const;
    int hitTestPage(const QPointF &pos, QPointF *outNorm = nullptr, QRectF *outBox = nullptr) const;
    QImage cachedPageImage(int page, const QSize &pixelSize) const;
    void updateWidgetMinimumSize();

    QPdfDocument *m_doc = nullptr;
    QString m_path;
    int m_currentPage = 0;
    ToolMode m_tool = ToolMode::SelectText;
    ViewLayoutMode m_layoutMode = ViewLayoutMode::Continuous;
    qreal m_zoom = 1.0;
    bool m_nightMode = false;

    QColor m_color = QColor(QStringLiteral("#22c55e"));
    qreal m_strokeWidth = 4.0;
    qreal m_opacity = 0.85;

    QVector<PageAnnotation> m_annotations;
    QVector<PageAnnotation> m_redoStack;
    QMap<int, QImage> m_aiCleanedPages; // high-res override per page
    mutable QMap<QString, QImage> m_renderCache;

    // Active interaction
    bool m_dragging = false;
    int m_dragPage = -1;
    QPointF m_lastMouse;
    QPointF m_normStart;
    QPointF m_normEnd;
    QVector<QPointF> m_activeStroke;
    QRectF m_selectRectNorm;
    QImage m_pendingSignature;

    // AI Erase mask accumulated on a single page before Apply
    int m_aiMaskPage = -1;
    QImage m_aiMaskGray;
};

} // namespace omapdf
