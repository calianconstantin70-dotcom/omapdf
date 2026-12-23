#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QStringList>

namespace omapdf {

struct AiConfig {
    QString backend = QStringLiteral("ollama"); // "ollama" | "gemini" | "skip"
    QString ollamaUrl = QStringLiteral("http://127.0.0.1:11434");
    QString ollamaModel = QStringLiteral("qwen2.5-coder:7b");
    QString geminiModel = QStringLiteral("gemini-3.1-pro-preview");
    QString geminiApiKey;
    bool autoTranslatePrompt = true;

    static AiConfig load();
    void save() const;
};

class AiClient : public QObject {
    Q_OBJECT
public:
    explicit AiClient(QObject *parent = nullptr);

    void probeOllamaModels();
    void askDocument(const AiConfig &cfg, const QString &systemPrompt, const QString &userPrompt,
                     const QString &docContext, bool targetRomanian);

signals:
    void ollamaModelsReady(const QStringList &models);
    void responseReady(const QString &text);
    void requestFailed(const QString &error);

private:
    QNetworkAccessManager m_net;
};

} // namespace omapdf
