#pragma once

#include "i18n.hpp"

#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>

namespace omapdf {

class SignaturePad : public QWidget {
    Q_OBJECT
public:
    explicit SignaturePad(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(460, 180);
        m_canvas = QImage(460, 180, QImage::Format_ARGB32_Premultiplied);
        m_canvas.fill(Qt::transparent);
    }

    void clear() {
        m_canvas.fill(Qt::transparent);
        m_hasInk = false;
        update();
    }

    QImage image() const { return m_canvas; }
    bool hasInk() const { return m_hasInk; }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(QStringLiteral("#f8fafc")));
        p.setPen(QPen(QColor(QStringLiteral("#cbd5e1")), 1, Qt::DashLine));
        p.drawLine(24, height() - 36, width() - 24, height() - 36);
        p.drawImage(0, 0, m_canvas);
    }

    void mousePressEvent(QMouseEvent *ev) override {
        if (ev->button() == Qt::LeftButton) {
            m_drawing = true;
            m_last = ev->position();
        }
    }

    void mouseMoveEvent(QMouseEvent *ev) override {
        if (!m_drawing) return;
        QPainter p(&m_canvas);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor(QStringLiteral("#0f172a")), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawLine(m_last, ev->position());
        m_last = ev->position();
        m_hasInk = true;
        update();
    }

    void mouseReleaseEvent(QMouseEvent *ev) override {
        if (ev->button() == Qt::LeftButton) m_drawing = false;
    }

private:
    QImage m_canvas;
    bool m_drawing = false;
    bool m_hasInk = false;
    QPointF m_last;
};

class SignatureDialog : public QDialog {
    Q_OBJECT
public:
    explicit SignatureDialog(QWidget *parent = nullptr) : QDialog(parent) {
        setWindowTitle(omapdf::i18n("OmaPDF • Semnătură PDF", "OmaPDF • PDF Signature"));
        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(16, 16, 16, 16);
        lay->setSpacing(10);

        auto *lbl = new QLabel(omapdf::i18n("Desenează semnătura mai jos sau încarcă o imagine PNG transparentă:",
                                 "Draw your signature below or load a transparent PNG image:"));
        lay->addWidget(lbl);

        m_pad = new SignaturePad(this);
        lay->addWidget(m_pad);

        auto *row = new QHBoxLayout();
        auto *btnClear = new QPushButton(omapdf::i18n("Golește", "Clear"));
        auto *btnLoadPng = new QPushButton(omapdf::i18n("Încarcă PNG...", "Load PNG..."));
        auto *btnCancel = new QPushButton(omapdf::i18n("Anulează", "Cancel"));
        auto *btnUse = new QPushButton(omapdf::i18n("Aplică Semnătura", "Use Signature"));
        btnUse->setObjectName(QStringLiteral("accentGreen"));
        row->addWidget(btnClear);
        row->addWidget(btnLoadPng);
        row->addStretch();
        row->addWidget(btnCancel);
        row->addWidget(btnUse);
        lay->addLayout(row);

        connect(btnClear, &QPushButton::clicked, this, [this]() {
            m_loadedPng = QImage();
            m_pad->clear();
        });
        connect(btnLoadPng, &QPushButton::clicked, this, [this]() {
            const QString f = QFileDialog::getOpenFileName(this, omapdf::i18n("Alege Semnătura PNG", "Choose Signature PNG"),
                                                           QString(), QStringLiteral("Images (*.png *.webp)"));
            if (!f.isEmpty()) {
                QImage img(f);
                if (!img.isNull()) {
                    m_loadedPng = img;
                    accept();
                }
            }
        });
        connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
        connect(btnUse, &QPushButton::clicked, this, &QDialog::accept);
    }

    QImage selectedSignature() const {
        if (!m_loadedPng.isNull()) return m_loadedPng;
        return m_pad->image();
    }

private:
    SignaturePad *m_pad = nullptr;
    QImage m_loadedPng;
};

} // namespace omapdf
