#include "ai_client.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>

namespace omapdf {

AiConfig AiConfig::load() {
    QSettings st(QStringLiteral("OmaTools"), QStringLiteral("OmaPDF"));
    AiConfig c;
    c.backend = st.value(QStringLiteral("ai/backend"), QStringLiteral("ollama")).toString();
    c.ollamaUrl = st.value(QStringLiteral("ai/ollamaUrl"), QStringLiteral("http://127.0.0.1:11434")).toString();
    c.ollamaModel = st.value(QStringLiteral("ai/ollamaModel"), QStringLiteral("qwen2.5-coder:7b")).toString();
    c.geminiModel = st.value(QStringLiteral("ai/geminiModel"), QStringLiteral("gemini-3.1-pro-preview")).toString();
    c.geminiApiKey = st.value(QStringLiteral("ai/geminiApiKey"), qEnvironmentVariable("GEMINI_API_KEY")).toString();
    c.autoTranslatePrompt = st.value(QStringLiteral("ai/autoTranslate"), true).toBool();
    return c;
}

void AiConfig::save() const {
    QSettings st(QStringLiteral("OmaTools"), QStringLiteral("OmaPDF"));
    st.setValue(QStringLiteral("ai/backend"), backend);
    st.setValue(QStringLiteral("ai/ollamaUrl"), ollamaUrl);
    st.setValue(QStringLiteral("ai/ollamaModel"), ollamaModel);
    st.setValue(QStringLiteral("ai/geminiModel"), geminiModel);
    st.setValue(QStringLiteral("ai/geminiApiKey"), geminiApiKey);
    st.setValue(QStringLiteral("ai/autoTranslate"), autoTranslatePrompt);
}

AiClient::AiClient(QObject *parent) : QObject(parent) {}

void AiClient::probeOllamaModels() {
    const AiConfig cfg = AiConfig::load();
    QNetworkRequest req{QUrl(cfg.ollamaUrl + QStringLiteral("/api/tags"))};
    req.setTransferTimeout(2500);
    auto *reply = m_net.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        QStringList out;
        if (reply->error() == QNetworkReply::NoError) {
            const auto doc = QJsonDocument::fromJson(reply->readAll());
            const auto arr = doc.object().value(QStringLiteral("models")).toArray();
            for (const auto &v : arr) {
                const QString n = v.toObject().value(QStringLiteral("name")).toString();
                if (!n.isEmpty()) out << n;
            }
        }
        emit ollamaModelsReady(out);
    });
}

void AiClient::askDocument(const AiConfig &cfg, const QString &systemPrompt, const QString &userPrompt,
                           const QString &docContext, bool targetRomanian) {
    if (cfg.backend == QStringLiteral("skip")) {
        emit requestFailed(targetRomanian
            ? QStringLiteral("AI este în modul Skip. Deschide «AI Studio → Configurare AI» pentru a alege Ollama sau Gemini.")
            : QStringLiteral("AI is set to Skip. Open AI Setup to enable Ollama or Gemini."));
        return;
    }

    const QString langRule = targetRomanian
        ? QStringLiteral("Răspunde clar, precis și natural exclusiv în LIMBA ROMÂNĂ.")
        : QStringLiteral("Respond clearly and accurately in ENGLISH.");

    const QString fullPrompt = QStringLiteral("%1\n%2\n\n--- DOCUMENT PDF CONTEXT ---\n%3\n\n--- CERINȚĂ ---\n%4")
        .arg(systemPrompt, langRule, docContext.left(14000), userPrompt);

    if (cfg.backend == QStringLiteral("gemini")) {
        if (cfg.geminiApiKey.trimmed().isEmpty()) {
            emit requestFailed(targetRomanian
                ? QStringLiteral("Lipsește cheia Gemini API. Adaug-o în Configurare AI sau alege Ollama local.")
                : QStringLiteral("Missing Gemini API key in AI Setup."));
            return;
        }
        const QUrl url(QStringLiteral("https://generativelanguage.googleapis.com/v1beta/models/%1:generateContent?key=%2")
            .arg(cfg.geminiModel, cfg.geminiApiKey.trimmed()));
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        req.setTransferTimeout(60000);
        const QJsonObject body{
            {QStringLiteral("contents"), QJsonArray{
                QJsonObject{{QStringLiteral("parts"), QJsonArray{
                    QJsonObject{{QStringLiteral("text"), fullPrompt}}
                }}}
            }}
        };
        auto *reply = m_net.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            const QByteArray raw = reply->readAll();
            if (reply->error() != QNetworkReply::NoError) {
                emit requestFailed(QStringLiteral("Gemini: %1").arg(reply->errorString()));
                return;
            }
            const auto root = QJsonDocument::fromJson(raw).object();
            const auto cands = root.value(QStringLiteral("candidates")).toArray();
            if (cands.isEmpty()) {
                emit requestFailed(QStringLiteral("Răspuns gol de la Gemini."));
                return;
            }
            const auto parts = cands.first().toObject().value(QStringLiteral("content")).toObject().value(QStringLiteral("parts")).toArray();
            QString txt;
            for (const auto &p : parts) txt += p.toObject().value(QStringLiteral("text")).toString();
            emit responseReady(txt.trimmed());
        });
        return;
    }

    // Ollama local (100% gratuit și offline)
    QNetworkRequest req{QUrl(cfg.ollamaUrl + QStringLiteral("/api/generate"))};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(90000);
    const QJsonObject body{
        {QStringLiteral("model"), cfg.ollamaModel},
        {QStringLiteral("prompt"), fullPrompt},
        {QStringLiteral("stream"), false}
    };
    auto *reply = m_net.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, cfg]() {
        reply->deleteLater();
        const QByteArray raw = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            emit requestFailed(QStringLiteral("Ollama (%1): %2 — verifică dacă Ollama rulează (`ollama serve`) și ai modelul `%3`.")
                .arg(cfg.ollamaUrl, reply->errorString(), cfg.ollamaModel));
            return;
        }
        const auto obj = QJsonDocument::fromJson(raw).object();
        const QString out = obj.value(QStringLiteral("response")).toString().trimmed();
        if (out.isEmpty()) {
            emit requestFailed(obj.value(QStringLiteral("error")).toString(QStringLiteral("Răspuns gol de la Ollama.")));
        } else {
            emit responseReady(out);
        }
    });
}

} // namespace omapdf
