#include "ai_setup_dialog.hpp"
#include "i18n.hpp"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace omapdf {

AiSetupDialog::AiSetupDialog(AiClient *client, QWidget *parent)
    : QDialog(parent), m_client(client) {
    setWindowTitle(omapdf::i18n("OmaPDF • Configurare AI Studio", "OmaPDF • AI Studio Setup"));
    setMinimumWidth(520);

    const AiConfig cfg = AiConfig::load();
    auto *root = new QVBoxLayout(this);
    root->setSpacing(12);
    root->setContentsMargins(18, 18, 18, 18);

    auto *head = new QLabel(omapdf::i18n(
        "<b>Conectează motorul AI pentru OmaPDF</b><br>"
        "<span style='color:#94a3b8'>Alege Ollama Local (100% gratuit și offline) sau Google Gemini. Poți apăsa «Omite» pentru editare PDF fără AI.</span>",
        "<b>Connect OmaPDF AI Engine</b><br>"
        "<span style='color:#94a3b8'>Choose Local Ollama (free & offline) or Google Gemini. Click Skip to use purely as an instant PDF studio.</span>"));
    head->setWordWrap(true);
    root->addWidget(head);

    m_rbOllama = new QRadioButton(omapdf::i18n("Ollama Local (Gratuit 24/7 — Qwen / Llama / DeepSeek)", "Local Ollama (Free 24/7)"));
    m_rbGemini = new QRadioButton(omapdf::i18n("Google Gemini API (Gemini 4 / 3.1 Pro / 3 Flash)", "Google Gemini API"));
    m_rbOllama->setChecked(cfg.backend != QStringLiteral("gemini"));
    m_rbGemini->setChecked(cfg.backend == QStringLiteral("gemini"));
    root->addWidget(m_rbOllama);
    root->addWidget(m_rbGemini);

    auto *form = new QFormLayout();
    form->setSpacing(8);
    m_ollamaUrl = new QLineEdit(cfg.ollamaUrl);
    m_ollamaModels = new QComboBox();
    m_ollamaModels->setEditable(true);
    m_ollamaModels->addItems({cfg.ollamaModel, QStringLiteral("qwen2.5-coder:7b"), QStringLiteral("llama3.1:8b"), QStringLiteral("gemma3:4b"), QStringLiteral("deepseek-r1:7b")});
    m_ollamaModels->setCurrentText(cfg.ollamaModel);

    auto *ollamaRow = new QHBoxLayout();
    ollamaRow->addWidget(m_ollamaModels, 1);
    auto *btnScan = new QPushButton(omapdf::i18n("Detectează", "Detect"));
    ollamaRow->addWidget(btnScan);

    m_geminiModels = new QComboBox();
    m_geminiModels->setEditable(true);
    m_geminiModels->addItems({QStringLiteral("gemini-4-hydrogen"), QStringLiteral("gemini-4-neon"), QStringLiteral("gemini-4-carbon"), QStringLiteral("gemini-3.1-pro-preview"), QStringLiteral("gemini-3-flash-preview")});
    m_geminiModels->setCurrentText(cfg.geminiModel);

    m_geminiKey = new QLineEdit(cfg.geminiApiKey);
    m_geminiKey->setEchoMode(QLineEdit::Password);
    m_geminiKey->setPlaceholderText(QStringLiteral("AIza..."));

    m_autoTranslate = new QCheckBox(omapdf::i18n("Traducere automată în fundal Română ↔ Engleză pentru prompturi", "Auto-translate prompts RO ↔ EN"));
    m_autoTranslate->setChecked(cfg.autoTranslatePrompt);

    form->addRow(omapdf::i18n("Server Ollama:", "Ollama URL:"), m_ollamaUrl);
    form->addRow(omapdf::i18n("Model Ollama:", "Ollama Model:"), ollamaRow);
    form->addRow(omapdf::i18n("Model Gemini:", "Gemini Model:"), m_geminiModels);
    form->addRow(omapdf::i18n("Cheie API Gemini:", "Gemini API Key:"), m_geminiKey);
    form->addRow(QString(), m_autoTranslate);
    root->addLayout(form);

    m_status = new QLabel(omapdf::i18n("Curățarea AI (Radieră) & Upscale 4x folosesc OpenCV local și funcționează mereu offline.",
                             "Visual AI Clean & 4x Upscale run natively via local OpenCV offline."));
    m_status->setStyleSheet(QStringLiteral("color:#60a5fa; font-size:11px;"));
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    auto *btns = new QHBoxLayout();
    auto *btnSkip = new QPushButton(omapdf::i18n("Omite (Doar Editor PDF)", "Skip (PDF Editor Only)"));
    auto *btnCancel = new QPushButton(omapdf::i18n("Anulează", "Cancel"));
    auto *btnSave = new QPushButton(omapdf::i18n("Salvează și Activează", "Save & Enable"));
    btnSave->setObjectName(QStringLiteral("accentGreen"));
    btns->addWidget(btnSkip);
    btns->addStretch();
    btns->addWidget(btnCancel);
    btns->addWidget(btnSave);
    root->addLayout(btns);

    connect(btnScan, &QPushButton::clicked, this, [this]() {
        m_status->setText(omapdf::i18n("Se verifică modelele Ollama instalate...", "Scanning local Ollama models..."));
        m_client->probeOllamaModels();
    });
    connect(m_client, &AiClient::ollamaModelsReady, this, [this](const QStringList &models) {
        if (models.isEmpty()) {
            m_status->setText(omapdf::i18n("Nu s-a găsit Ollama activ pe 127.0.0.1:11434.", "No running Ollama server found at 127.0.0.1:11434."));
        } else {
            m_ollamaModels->clear();
            m_ollamaModels->addItems(models);
            m_status->setText(omapdf::i18n("Modele Ollama detectate: %1", "Detected Ollama models: %1").arg(models.join(QStringLiteral(", "))));
        }
    });
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnSkip, &QPushButton::clicked, this, [this]() {
        AiConfig next = AiConfig::load();
        next.backend = QStringLiteral("skip");
        next.save();
        accept();
    });
    connect(btnSave, &QPushButton::clicked, this, [this]() {
        AiConfig next;
        next.backend = m_rbGemini->isChecked() ? QStringLiteral("gemini") : QStringLiteral("ollama");
        next.ollamaUrl = m_ollamaUrl->text().trimmed();
        next.ollamaModel = m_ollamaModels->currentText().trimmed();
        next.geminiModel = m_geminiModels->currentText().trimmed();
        next.geminiApiKey = m_geminiKey->text().trimmed();
        next.autoTranslatePrompt = m_autoTranslate->isChecked();
        next.save();
        accept();
    });
}

} // namespace omapdf
