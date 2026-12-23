#pragma once

#include "ai_client.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>

namespace omapdf {

class AiSetupDialog : public QDialog {
    Q_OBJECT
public:
    explicit AiSetupDialog(AiClient *client, QWidget *parent = nullptr);

private:
    AiClient *m_client = nullptr;
    QRadioButton *m_rbOllama = nullptr;
    QRadioButton *m_rbGemini = nullptr;
    QComboBox *m_ollamaModels = nullptr;
    QLineEdit *m_ollamaUrl = nullptr;
    QComboBox *m_geminiModels = nullptr;
    QLineEdit *m_geminiKey = nullptr;
    QCheckBox *m_autoTranslate = nullptr;
    QLabel *m_status = nullptr;
};

} // namespace omapdf
