#include "canvas_widget.hpp"
#include "i18n.hpp"
#include "pdf_ops.hpp"

#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QInputDialog>
#include <QMouseEvent>
#include <QPainter>
#include <QPdfSelection>
#include <QPdfWriter>
#include <QScrollArea>
#include <QScrollBar>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace omapdf {

PdfCanvasWidget::PdfCanvasWidget(QWidget *parent) : QWidget(parent) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

void PdfCanvasWidget::setDocument(QPdfDocument *doc, const QString &filePath) {
    m_doc = doc;
    m_path = filePath;
    m_currentPage = 0;
    m_annotations.clear();
    m_redoStack.clear();
    m_aiCleanedPages.clear();
    m_renderCache.clear();
    m_aiMaskPage = -1;
    m_aiMaskGray = QImage();
    updateWidgetMinimumSize();
    update();
}

void PdfCanvasWidget::setCurrentPage(int page) {
    if (!m_doc || m_doc->pageCount() <= 0) return;
    const int clamped = std::clamp(page, 0, m_doc->pageCount() - 1);
    if (clamped != m_currentPage) {
        m_currentPage = clamped;
        emit currentPageChanged(m_currentPage);
    }
    updateWidgetMinimumSize();
    update();
}

void PdfCanvasWidget::setToolMode(ToolMode mode) {
    m_tool = mode;
    if (mode == ToolMode::HandPan) {
        setCursor(Qt::OpenHandCursor);
    } else if (mode == ToolMode::SelectText) {
        setCursor(Qt::IBeamCursor);
    } else {
        setCursor(Qt::CrossCursor);
    }
    if (mode == ToolMode::Signature && m_pendingSignature.isNull()) {
        emit signatureNeeded();
    }
    update();
}

void PdfCanvasWidget::setViewLayoutMode(ViewLayoutMode mode) {
    m_layoutMode = mode;
    m_renderCache.clear();
    updateWidgetMinimumSize();
    update();
}

void PdfCanvasWidget::setZoomFactor(qreal zoom) {
    m_zoom = std::clamp(zoom, 0.25, 4.0);
    m_renderCache.clear();
    updateWidgetMinimumSize();
    emit zoomChanged(m_zoom);
    update();
}

void PdfCanvasWidget::setNightMode(bool on) {
    m_nightMode = on;
    m_renderCache.clear();
    update();
}

void PdfCanvasWidget::setPendingSignature(const QImage &sig) {
    m_pendingSignature = sig;
}

void PdfCanvasWidget::invalidateCache() {
    m_renderCache.clear();
    updateWidgetMinimumSize();
    update();
}

bool PdfCanvasWidget::hasModifiedRastersOrAnnotations() const {
    return !m_annotations.isEmpty() || !m_aiCleanedPages.isEmpty();
}

QVector<PdfCanvasWidget::PageBox> PdfCanvasWidget::computeLayout() const {
    QVector<PageBox> boxes;
    if (!m_doc || m_doc->pageCount() <= 0) return boxes;

    const qreal dpiScale = (96.0 / 72.0) * m_zoom;
    const qreal gap = 22.0;
    const int availW = std::max(width(), 640);

    if (m_layoutMode == ViewLayoutMode::SinglePage) {
        const QSizeF pts = m_doc->pagePointSize(m_currentPage);
        const qreal pw = pts.width() * dpiScale;
        const qreal ph = pts.height() * dpiScale;
        const qreal x = std::max<qreal>(gap, (availW - pw) * 0.5);
        boxes.push_back({m_currentPage, QRectF(x, gap, pw, ph)});
        return boxes;
    }

    if (m_layoutMode == ViewLayoutMode::DoublePage) {
        const int p0 = (m_currentPage / 2) * 2;
        const QSizeF s0 = m_doc->pagePointSize(p0);
        const qreal w0 = s0.width() * dpiScale;
        const qreal h0 = s0.height() * dpiScale;
        if (p0 + 1 < m_doc->pageCount()) {
            const QSizeF s1 = m_doc->pagePointSize(p0 + 1);
            const qreal w1 = s1.width() * dpiScale;
            const qreal h1 = s1.height() * dpiScale;
            const qreal totalW = w0 + w1 + gap;
            const qreal x0 = std::max<qreal>(gap, (availW - totalW) * 0.5);
            boxes.push_back({p0, QRectF(x0, gap, w0, h0)});
            boxes.push_back({p0 + 1, QRectF(x0 + w0 + gap, gap, w1, h1)});
        } else {
            const qreal x0 = std::max<qreal>(gap, (availW - w0) * 0.5);
            boxes.push_back({p0, QRectF(x0, gap, w0, h0)});
        }
        return boxes;
    }

    // Continuous scroll
    qreal y = gap;
    for (int i = 0; i < m_doc->pageCount(); ++i) {
        const QSizeF pts = m_doc->pagePointSize(i);
        const qreal pw = pts.width() * dpiScale;
        const qreal ph = pts.height() * dpiScale;
        const qreal x = std::max<qreal>(gap, (availW - pw) * 0.5);
        boxes.push_back({i, QRectF(x, y, pw, ph)});
        y += ph + gap;
    }
    return boxes;
}

void PdfCanvasWidget::updateWidgetMinimumSize() {
    if (!m_doc || m_doc->pageCount() <= 0) {
        setMinimumSize(400, 400);
        return;
    }
    const qreal dpiScale = (96.0 / 72.0) * m_zoom;
    const qreal gap = 22.0;
    qreal maxW = 600.0;
    qreal totalH = gap;
    if (m_layoutMode == ViewLayoutMode::SinglePage) {
        const QSizeF pts = m_doc->pagePointSize(m_currentPage);
        maxW = std::max(maxW, pts.width() * dpiScale + gap * 2);
        totalH = pts.height() * dpiScale + gap * 2;
    } else if (m_layoutMode == ViewLayoutMode::DoublePage) {
        const int p0 = (m_currentPage / 2) * 2;
        const QSizeF s0 = m_doc->pagePointSize(p0);
        qreal rowW = s0.width() * dpiScale + gap * 2;
        qreal rowH = s0.height() * dpiScale;
        if (p0 + 1 < m_doc->pageCount()) {
            const QSizeF s1 = m_doc->pagePointSize(p0 + 1);
            rowW += s1.width() * dpiScale + gap;
            rowH = std::max(rowH, s1.height() * dpiScale);
        }
        maxW = std::max(maxW, rowW);
        totalH = rowH + gap * 2;
    } else {
        for (int i = 0; i < m_doc->pageCount(); ++i) {
            const QSizeF pts = m_doc->pagePointSize(i);
            maxW = std::max(maxW, pts.width() * dpiScale + gap * 2);
            totalH += pts.height() * dpiScale + gap;
        }
    }
    setMinimumSize(qRound(maxW), qRound(totalH));
    resize(std::max(width(), qRound(maxW)), qRound(totalH));
}

QImage PdfCanvasWidget::renderPageBase(int page, int targetW, int targetH) const {
    if (m_aiCleanedPages.contains(page)) {
        return m_aiCleanedPages.value(page).scaled(targetW, targetH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    return m_doc->render(page, QSize(targetW, targetH));
}

QImage PdfCanvasWidget::cachedPageImage(int page, const QSize &pixelSize) const {
    const QString key = QStringLiteral("%1_%2x%3_%4").arg(page).arg(pixelSize.width()).arg(pixelSize.height()).arg(m_nightMode ? 1 : 0);
    auto it = m_renderCache.constFind(key);
    if (it != m_renderCache.constEnd()) return it.value();
    if (m_renderCache.size() > 24) m_renderCache.clear();

    QImage img = renderPageBase(page, pixelSize.width(), pixelSize.height());
    if (m_nightMode) img = PdfOps::applyNightInversion(img);
    m_renderCache.insert(key, img);
    return img;
}

void PdfCanvasWidget::paintEvent(QPaintEvent *ev) {
    QPainter p(this);
    p.fillRect(rect(), QColor(QStringLiteral("#0b1015")));

    if (!m_doc || m_doc->pageCount() <= 0) {
        p.setPen(QColor(QStringLiteral("#64748b")));
        p.drawText(rect(), Qt::AlignCenter,
                   omapdf::i18n("Niciun document PDF deschis.\nDeschide un PDF sau trage fișierul aici.",
                      "No PDF document open.\nOpen a PDF or drop a file here."));
        return;
    }

    const qreal dpr = devicePixelRatioF();
    const auto boxes = computeLayout();
    const QRect visibleRegion = ev ? ev->rect() : rect();

    for (const auto &box : boxes) {
        if (!box.widgetRect.intersects(QRectF(visibleRegion).adjusted(-40, -40, 40, 40))) continue;

        const QRectF r = box.widgetRect;
        // Shadow & clean border frame ca în OmaImage
        p.fillRect(r.adjusted(-2, -2, 2, 2), QColor(QStringLiteral("#18222e")));
        const QSize pxSize(qMax(1, qRound(r.width() * dpr)), qMax(1, qRound(r.height() * dpr)));
        QImage pageImg = cachedPageImage(box.page, pxSize);
        if (!pageImg.isNull()) {
            pageImg.setDevicePixelRatio(dpr);
            p.drawImage(r.topLeft(), pageImg);
        }

        // Adnotări salvate pe pagină
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setClipRect(r);
        for (const auto &ann : m_annotations) {
            if (ann.page != box.page) continue;
            p.setOpacity(ann.opacity);
            if (ann.type == PageAnnotation::Type::Stroke && ann.normPoints.size() >= 2) {
                QPen pen(ann.color, ann.strokeWidth * m_zoom, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
                p.setPen(pen);
                QPainterPath path;
                path.moveTo(r.left() + ann.normPoints[0].x() * r.width(), r.top() + ann.normPoints[0].y() * r.height());
                for (int i = 1; i < ann.normPoints.size(); ++i) {
                    path.lineTo(r.left() + ann.normPoints[i].x() * r.width(), r.top() + ann.normPoints[i].y() * r.height());
                }
                p.drawPath(path);
            } else if (ann.type == PageAnnotation::Type::HighlightRect) {
                const QRectF hr(r.left() + ann.normRect.x() * r.width(), r.top() + ann.normRect.y() * r.height(),
                                ann.normRect.width() * r.width(), ann.normRect.height() * r.height());
                p.fillRect(hr, ann.color);
            } else if (ann.type == PageAnnotation::Type::Underline && ann.normPoints.size() >= 2) {
                QPen pen(ann.color, std::max<qreal>(2.0, ann.strokeWidth * 0.6 * m_zoom), Qt::SolidLine, Qt::RoundCap);
                p.setPen(pen);
                const QPointF p0(r.left() + ann.normPoints[0].x() * r.width(), r.top() + ann.normPoints[0].y() * r.height());
                const QPointF p1(r.left() + ann.normPoints[1].x() * r.width(), r.top() + ann.normPoints[0].y() * r.height());
                p.drawLine(p0, p1);
            } else if (ann.type == PageAnnotation::Type::Text) {
                p.setPen(ann.color);
                QFont f = p.font();
                f.setPointSizeF(std::max<qreal>(10.0, (ann.strokeWidth * 2.5 + 8.0) * m_zoom));
                f.setBold(true);
                p.setFont(f);
                p.drawText(QPointF(r.left() + ann.normRect.x() * r.width(), r.top() + ann.normRect.y() * r.height()), ann.text);
            } else if (ann.type == PageAnnotation::Type::Note) {
                const QPointF pt(r.left() + ann.normRect.x() * r.width(), r.top() + ann.normRect.y() * r.height());
                const QRectF card(pt.x(), pt.y(), 170 * m_zoom, 42 * m_zoom);
                p.fillRect(card, QColor(QStringLiteral("#fef08a")));
                p.setPen(QColor(QStringLiteral("#854d0e")));
                p.drawRect(card);
                p.drawText(card.adjusted(6, 4, -6, -4), Qt::TextWordWrap, ann.text);
            } else if (ann.type == PageAnnotation::Type::SignatureImg && !ann.image.isNull()) {
                const QRectF sr(r.left() + ann.normRect.x() * r.width(), r.top() + ann.normRect.y() * r.height(),
                                ann.normRect.width() * r.width(), ann.normRect.height() * r.height());
                p.drawImage(sr, ann.image);
            }
        }

        // Mască Radieră AI activă (overlay semitransparent albastru OmaImage)
        if (m_aiMaskPage == box.page && !m_aiMaskGray.isNull()) {
            p.setOpacity(0.55);
            QImage blueMask(m_aiMaskGray.size(), QImage::Format_ARGB32);
            blueMask.fill(Qt::transparent);
            for (int yy = 0; yy < m_aiMaskGray.height(); ++yy) {
                const uchar *src = m_aiMaskGray.constScanLine(yy);
                auto *dst = reinterpret_cast<QRgb *>(blueMask.scanLine(yy));
                for (int xx = 0; xx < m_aiMaskGray.width(); ++xx) {
                    if (src[xx] > 20) dst[xx] = qRgba(59, 130, 246, 175);
                }
            }
            p.drawImage(r, blueMask);
        }

        // Trăsătură / dreptunghi în curs
        if (m_dragging && m_dragPage == box.page) {
            p.setOpacity(0.8);
            if ((m_tool == ToolMode::Pen || m_tool == ToolMode::Highlight) && m_activeStroke.size() >= 2) {
                const QColor c = m_tool == ToolMode::Highlight ? QColor(m_color.red(), m_color.green(), m_color.blue(), 100) : m_color;
                p.setPen(QPen(c, (m_tool == ToolMode::Highlight ? m_strokeWidth * 3.0 : m_strokeWidth) * m_zoom,
                              Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                QPainterPath path;
                path.moveTo(r.left() + m_activeStroke[0].x() * r.width(), r.top() + m_activeStroke[0].y() * r.height());
                for (int i = 1; i < m_activeStroke.size(); ++i)
                    path.lineTo(r.left() + m_activeStroke[i].x() * r.width(), r.top() + m_activeStroke[i].y() * r.height());
                p.drawPath(path);
            } else if (m_tool == ToolMode::Crop || m_tool == ToolMode::SelectText) {
                const QRectF nr = QRectF(m_normStart, m_normEnd).normalized();
                const QRectF wr(r.left() + nr.x() * r.width(), r.top() + nr.y() * r.height(),
                                nr.width() * r.width(), nr.height() * r.height());
                p.setPen(QPen(m_tool == ToolMode::Crop ? QColor(QStringLiteral("#22c55e")) : QColor(QStringLiteral("#3b82f6")), 1.6, Qt::DashLine));
                p.fillRect(wr, m_tool == ToolMode::Crop ? QColor(34, 197, 94, 40) : QColor(59, 130, 246, 55));
                p.drawRect(wr);
            }
        }
        p.restore();
    }
}

int PdfCanvasWidget::hitTestPage(const QPointF &pos, QPointF *outNorm, QRectF *outBox) const {
    const auto boxes = computeLayout();
    for (const auto &b : boxes) {
        if (b.widgetRect.contains(pos)) {
            if (outNorm) {
                *outNorm = QPointF(
                    std::clamp((pos.x() - b.widgetRect.left()) / b.widgetRect.width(), 0.0, 1.0),
                    std::clamp((pos.y() - b.widgetRect.top()) / b.widgetRect.height(), 0.0, 1.0));
            }
            if (outBox) *outBox = b.widgetRect;
            return b.page;
        }
    }
    return -1;
}

void PdfCanvasWidget::mousePressEvent(QMouseEvent *ev) {
    if (!m_doc || ev->button() != Qt::LeftButton) return;
    if (m_tool == ToolMode::HandPan) {
        m_dragging = true;
        m_lastMouse = ev->globalPosition();
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    QPointF norm;
    const int pg = hitTestPage(ev->position(), &norm);
    if (pg < 0) return;

    if (pg != m_currentPage) {
        m_currentPage = pg;
        emit currentPageChanged(pg);
    }

    if (m_tool == ToolMode::AddText) {
        bool ok = false;
        const QString txt = QInputDialog::getText(this, omapdf::i18n("Adaugă Text în PDF", "Add Text to PDF"),
                                                  omapdf::i18n("Text de inserat:", "Text to insert:"), QLineEdit::Normal, QString(), &ok);
        if (ok && !txt.trimmed().isEmpty()) {
            PageAnnotation ann;
            ann.page = pg;
            ann.type = PageAnnotation::Type::Text;
            ann.color = m_color;
            ann.strokeWidth = m_strokeWidth;
            ann.opacity = m_opacity;
            ann.normRect = QRectF(norm.x(), norm.y(), 0.3, 0.05);
            ann.text = txt;
            m_annotations.push_back(ann);
            m_redoStack.clear();
            emit annotationsChanged();
            update();
        }
        return;
    }

    if (m_tool == ToolMode::Note) {
        bool ok = false;
        const QString txt = QInputDialog::getText(this, omapdf::i18n("Notiță / Comentariu PDF", "PDF Sticky Note"),
                                                  omapdf::i18n("Conținut notiță:", "Note content:"), QLineEdit::Normal, QString(), &ok);
        if (ok && !txt.trimmed().isEmpty()) {
            PageAnnotation ann;
            ann.page = pg;
            ann.type = PageAnnotation::Type::Note;
            ann.opacity = 0.96;
            ann.normRect = QRectF(norm.x(), norm.y(), 0.25, 0.08);
            ann.text = txt;
            m_annotations.push_back(ann);
            m_redoStack.clear();
            emit annotationsChanged();
            update();
        }
        return;
    }

    if (m_tool == ToolMode::Signature) {
        if (m_pendingSignature.isNull()) {
            emit signatureNeeded();
            return;
        }
        PageAnnotation ann;
        ann.page = pg;
        ann.type = PageAnnotation::Type::SignatureImg;
        ann.opacity = 1.0;
        const qreal aspect = static_cast<qreal>(m_pendingSignature.height()) / std::max(1, m_pendingSignature.width());
        const qreal wNorm = 0.22;
        const qreal hNorm = std::clamp(wNorm * aspect * 1.4, 0.05, 0.22);
        ann.normRect = QRectF(std::clamp(norm.x() - wNorm * 0.5, 0.0, 1.0 - wNorm),
                              std::clamp(norm.y() - hNorm * 0.5, 0.0, 1.0 - hNorm),
                              wNorm, hNorm);
        ann.image = m_pendingSignature;
        m_annotations.push_back(ann);
        m_redoStack.clear();
        emit annotationsChanged();
        update();
        return;
    }

    m_dragging = true;
    m_dragPage = pg;
    m_normStart = norm;
    m_normEnd = norm;
    m_activeStroke = {norm};

    if (m_tool == ToolMode::AiErase) {
        if (m_aiMaskPage != pg || m_aiMaskGray.isNull()) {
            m_aiMaskPage = pg;
            m_aiMaskGray = QImage(1000, 1400, QImage::Format_Grayscale8);
            m_aiMaskGray.fill(0);
        }
        QPainter mp(&m_aiMaskGray);
        mp.setPen(Qt::NoPen);
        mp.setBrush(Qt::white);
        const int rPx = qMax(8, qRound(m_strokeWidth * 3.5));
        mp.drawEllipse(QPoint(qRound(norm.x() * m_aiMaskGray.width()), qRound(norm.y() * m_aiMaskGray.height())), rPx, rPx);
    }
    update();
}

void PdfCanvasWidget::mouseMoveEvent(QMouseEvent *ev) {
    if (!m_dragging) return;
    if (m_tool == ToolMode::HandPan) {
        const QPointF delta = ev->globalPosition() - m_lastMouse;
        m_lastMouse = ev->globalPosition();
        if (auto *sa = qobject_cast<QScrollArea *>(parentWidget() ? parentWidget()->parentWidget() : nullptr)) {
            sa->horizontalScrollBar()->setValue(sa->horizontalScrollBar()->value() - qRound(delta.x()));
            sa->verticalScrollBar()->setValue(sa->verticalScrollBar()->value() - qRound(delta.y()));
        }
        return;
    }

    QPointF norm;
    if (hitTestPage(ev->position(), &norm) == m_dragPage) {
        m_normEnd = norm;
        if (m_tool == ToolMode::Pen || m_tool == ToolMode::Highlight) {
            m_activeStroke.push_back(norm);
        } else if (m_tool == ToolMode::AiErase && !m_aiMaskGray.isNull()) {
            QPainter mp(&m_aiMaskGray);
            const int rPx = qMax(14, qRound(m_strokeWidth * 6.0));
            mp.setPen(QPen(Qt::white, rPx, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPoint a(qRound(m_activeStroke.last().x() * m_aiMaskGray.width()),
                           qRound(m_activeStroke.last().y() * m_aiMaskGray.height()));
            const QPoint b(qRound(norm.x() * m_aiMaskGray.width()), qRound(norm.y() * m_aiMaskGray.height()));
            mp.drawLine(a, b);
            m_activeStroke.push_back(norm);
        }
        update();
    }
}

void PdfCanvasWidget::mouseReleaseEvent(QMouseEvent *ev) {
    if (!m_dragging || ev->button() != Qt::LeftButton) return;
    m_dragging = false;

    if (m_tool == ToolMode::HandPan) {
        setCursor(Qt::OpenHandCursor);
        return;
    }

    if (m_dragPage >= 0 && m_doc) {
        if (m_tool == ToolMode::SelectText) {
            const QSizeF pts = m_doc->pagePointSize(m_dragPage);
            const QPointF p1(m_normStart.x() * pts.width(), m_normStart.y() * pts.height());
            const QPointF p2(m_normEnd.x() * pts.width(), m_normEnd.y() * pts.height());
            const QPdfSelection sel = m_doc->getSelection(m_dragPage, p1, p2);
            if (sel.isValid() && !sel.text().trimmed().isEmpty()) {
                QApplication::clipboard()->setText(sel.text());
                emit textSelected(sel.text());
                emit statusInfoChanged(omapdf::i18n("Text copiat în clipboard (%1 caractere).", "Text copied to clipboard (%1 chars).").arg(sel.text().size()));
            }
        } else if (m_tool == ToolMode::Pen && m_activeStroke.size() >= 2) {
            PageAnnotation ann;
            ann.page = m_dragPage;
            ann.type = PageAnnotation::Type::Stroke;
            ann.color = m_color;
            ann.strokeWidth = m_strokeWidth;
            ann.opacity = m_opacity;
            ann.normPoints = m_activeStroke;
            m_annotations.push_back(ann);
            m_redoStack.clear();
            emit annotationsChanged();
        } else if (m_tool == ToolMode::Highlight && m_activeStroke.size() >= 2) {
            PageAnnotation ann;
            ann.page = m_dragPage;
            ann.type = PageAnnotation::Type::Stroke;
            ann.color = QColor(m_color.red(), m_color.green(), m_color.blue(), 110);
            ann.strokeWidth = m_strokeWidth * 3.2;
            ann.opacity = 0.45;
            ann.normPoints = m_activeStroke;
            m_annotations.push_back(ann);
            m_redoStack.clear();
            emit annotationsChanged();
        } else if (m_tool == ToolMode::Underline) {
            PageAnnotation ann;
            ann.page = m_dragPage;
            ann.type = PageAnnotation::Type::Underline;
            ann.color = m_color;
            ann.strokeWidth = m_strokeWidth;
            ann.opacity = 1.0;
            ann.normPoints = {m_normStart, m_normEnd};
            m_annotations.push_back(ann);
            m_redoStack.clear();
            emit annotationsChanged();
        } else if (m_tool == ToolMode::Crop) {
            const QRectF nr = QRectF(m_normStart, m_normEnd).normalized();
            if (nr.width() > 0.05 && nr.height() > 0.05) {
                emit cropRequested(m_dragPage, nr);
            }
        } else if (m_tool == ToolMode::AiErase) {
            emit statusInfoChanged(omapdf::i18n("Zone selectate cu Radiera AI. Apasă «Aplică Radieră AI» pentru curățare.",
                                      "AI Erase mask ready. Click Apply AI Clean to reconstruct background."));
        }
    }

    m_dragPage = -1;
    m_activeStroke.clear();
    update();
}

void PdfCanvasWidget::wheelEvent(QWheelEvent *ev) {
    if (ev->modifiers() & Qt::ControlModifier) {
        const qreal factor = ev->angleDelta().y() > 0 ? 1.12 : 0.89;
        setZoomFactor(m_zoom * factor);
        ev->accept();
        return;
    }
    QWidget::wheelEvent(ev);
}

void PdfCanvasWidget::applyAiCleanMask() {
    if (!m_doc || m_aiMaskPage < 0 || m_aiMaskGray.isNull()) return;
    const QSizeF pts = m_doc->pagePointSize(m_aiMaskPage);
    const QSize hiSize(qRound(pts.width() * 2.5), qRound(pts.height() * 2.5));
    const QImage base = renderPageBase(m_aiMaskPage, hiSize.width(), hiSize.height());
    const QImage cleaned = PdfOps::aiCleanInpaint(base, m_aiMaskGray);
    m_aiCleanedPages.insert(m_aiMaskPage, cleaned);
    m_aiMaskPage = -1;
    m_aiMaskGray = QImage();
    m_renderCache.clear();
    emit annotationsChanged();
    emit statusInfoChanged(omapdf::i18n("Radieră AI aplicată cu succes (fundal reconstruit).", "AI Erase applied successfully."));
    update();
}

void PdfCanvasWidget::clearAiMask() {
    m_aiMaskPage = -1;
    m_aiMaskGray = QImage();
    update();
}

void PdfCanvasWidget::applyAiUpscalePage(int page, int factor) {
    if (!m_doc || page < 0 || page >= m_doc->pageCount()) return;
    const QSizeF pts = m_doc->pagePointSize(page);
    const QSize baseSize(qRound(pts.width() * 2.0), qRound(pts.height() * 2.0));
    const QImage base = renderPageBase(page, baseSize.width(), baseSize.height());
    const QImage enhanced = PdfOps::aiUpscaleAndEnhance(base, factor);
    m_aiCleanedPages.insert(page, enhanced);
    m_renderCache.clear();
    emit annotationsChanged();
    emit statusInfoChanged(omapdf::i18n("Pagina %1 a fost clarificată AI (%2x).", "Page %1 enhanced (%2x).").arg(page + 1).arg(factor));
    update();
}

void PdfCanvasWidget::undo() {
    if (!m_annotations.isEmpty()) {
        m_redoStack.push_back(m_annotations.takeLast());
        emit annotationsChanged();
        update();
    }
}

void PdfCanvasWidget::redo() {
    if (!m_redoStack.isEmpty()) {
        m_annotations.push_back(m_redoStack.takeLast());
        emit annotationsChanged();
        update();
    }
}

bool PdfCanvasWidget::saveAnnotatedPdf(const QString &outPdf, QString &err) const {
    if (!m_doc || m_doc->pageCount() <= 0) {
        err = QStringLiteral("Niciun document încărcat.");
        return false;
    }
    const QString tmpPdf = outPdf + QStringLiteral(".raw_export.pdf");
    {
        QPdfWriter writer(tmpPdf);
        writer.setCreator(QStringLiteral("OmaPDF v1.0"));
        writer.setResolution(200);
        QPainter p(&writer);
        if (!p.isActive()) {
            err = QStringLiteral("Nu am putut inițializa QPdfWriter.");
            return false;
        }
        for (int i = 0; i < m_doc->pageCount(); ++i) {
            const QSizeF pts = m_doc->pagePointSize(i);
            writer.setPageSize(QPageSize(pts, QPageSize::Point));
            if (i > 0) writer.newPage();

            const QRect targetRect = p.viewport();
            const QImage base = renderPageBase(i, targetRect.width(), targetRect.height());
            p.drawImage(targetRect, base);

            p.setRenderHint(QPainter::Antialiasing, true);
            for (const auto &ann : m_annotations) {
                if (ann.page != i) continue;
                p.save();
                p.setOpacity(ann.opacity);
                const qreal rw = targetRect.width();
                const qreal rh = targetRect.height();
                if (ann.type == PageAnnotation::Type::Stroke && ann.normPoints.size() >= 2) {
                    p.setPen(QPen(ann.color, ann.strokeWidth * (rw / 750.0), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                    QPainterPath path;
                    path.moveTo(ann.normPoints[0].x() * rw, ann.normPoints[0].y() * rh);
                    for (int k = 1; k < ann.normPoints.size(); ++k)
                        path.lineTo(ann.normPoints[k].x() * rw, ann.normPoints[k].y() * rh);
                    p.drawPath(path);
                } else if (ann.type == PageAnnotation::Type::Underline && ann.normPoints.size() >= 2) {
                    p.setPen(QPen(ann.color, std::max<qreal>(2.0, ann.strokeWidth * 0.6 * (rw / 750.0))));
                    p.drawLine(QPointF(ann.normPoints[0].x() * rw, ann.normPoints[0].y() * rh),
                               QPointF(ann.normPoints[1].x() * rw, ann.normPoints[0].y() * rh));
                } else if (ann.type == PageAnnotation::Type::Text) {
                    p.setPen(ann.color);
                    QFont f = p.font();
                    f.setPointSizeF(std::max<qreal>(10.0, ann.strokeWidth * 2.5 + 8.0));
                    f.setBold(true);
                    p.setFont(f);
                    p.drawText(QPointF(ann.normRect.x() * rw, ann.normRect.y() * rh), ann.text);
                } else if (ann.type == PageAnnotation::Type::Note) {
                    const QRectF card(ann.normRect.x() * rw, ann.normRect.y() * rh, rw * 0.24, rh * 0.055);
                    p.fillRect(card, QColor(QStringLiteral("#fef08a")));
                    p.setPen(QColor(QStringLiteral("#854d0e")));
                    p.drawRect(card);
                    p.drawText(card.adjusted(10, 8, -10, -8), Qt::TextWordWrap, ann.text);
                } else if (ann.type == PageAnnotation::Type::SignatureImg && !ann.image.isNull()) {
                    const QRectF sr(ann.normRect.x() * rw, ann.normRect.y() * rh, ann.normRect.width() * rw, ann.normRect.height() * rh);
                    p.drawImage(sr, ann.image);
                }
                p.restore();
            }
        }
    }
    const bool ok = PdfOps::compressPdf(tmpPdf, outPdf, err);
    QFile::remove(tmpPdf);
    return ok;
}

} // namespace omapdf
