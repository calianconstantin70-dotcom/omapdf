#pragma once

#include <QHash>
#include <QString>

namespace omapdf {

enum class Lang { RO, EN };

inline Lang &currentLang() {
    static Lang lang = Lang::RO;
    return lang;
}

inline QString i18n(const char *roText, const char *enText) {
    return currentLang() == Lang::RO ? QString::fromUtf8(roText) : QString::fromUtf8(enText);
}

inline QString tr(const char *roText, const char *enText) {
    return i18n(roText, enText);
}

inline QString toolIconSvg(const QString &name, const QString &strokeHex = "#A7B1C1") {
    const QString s = strokeHex;
    if (name == "document")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.5' stroke-linecap='round' stroke-linejoin='round'><path d='M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z'/><polyline points='14 2 14 8 20 8'/><line x1='8' y1='13' x2='16' y2='13'/><line x1='8' y1='17' x2='13' y2='17'/></svg>").arg(s);
    if (name == "select")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'><path d='M5 3l14 9-7 1.5L9 21z'/></svg>").arg(s);
    if (name == "hand")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'><path d='M18 11V6a2 2 0 0 0-4 0v5'/><path d='M14 10V4a2 2 0 0 0-4 0v6'/><path d='M10 10.5V6a2 2 0 0 0-4 0v8'/><path d='M6 14v-1a2 2 0 0 0-2 2c0 4.4 3.6 7 8 7s6-3.1 6-7v-4a2 2 0 0 0-4 0'/></svg>").arg(s);
    if (name == "highlight")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'><path d='M9 11l-6 6v3h9l3-3'/><path d='M22 12l-4.6 4.6a2 2 0 0 1-2.8 0l-5.2-5.2a2 2 0 0 1 0-2.8L14 4'/></svg>").arg(s);
    if (name == "underline")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round'><path d='M6 4v6a6 6 0 0 0 12 0V4'/><line x1='4' y1='20' x2='20' y2='20'/></svg>").arg(s);
    if (name == "pen")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'><path d='M12 20h9'/><path d='M16.5 3.5a2.1 2.1 0 0 1 3 3L7 19l-4 1 1-4Z'/></svg>").arg(s);
    if (name == "text")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='2' stroke-linecap='round'><polyline points='4 7 4 4 20 4 20 7'/><line x1='9' y1='20' x2='15' y2='20'/><line x1='12' y1='4' x2='12' y2='20'/></svg>").arg(s);
    if (name == "note")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'><path d='M15 3H5a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h9l7-7V5a2 2 0 0 0-2-2z'/><path d='M14 21v-7h7'/></svg>").arg(s);
    if (name == "signature")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'><path d='M3 19h18'/><path d='M4 15c2-5 4-9 6-5s1 7 4 3 3-6 5-2'/></svg>").arg(s);
    if (name == "crop")
        return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'><path d='M6 2v14a2 2 0 0 0 2 2h14'/><path d='M18 22V8a2 2 0 0 0-2-2H2'/></svg>").arg(s);
    // Radiera AI (AI Erase / Clean)
    return QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'><path d='M7 21h10'/><path d='M5.5 13.5l8.8-8.8a2 2 0 0 1 2.8 0l2.2 2.2a2 2 0 0 1 0 2.8L10.5 18.5a2 2 0 0 1-1.4.6H6l-1.5-1.5a2 2 0 0 1 0-2.8z'/><circle cx='19' cy='4' r='1.7' fill='#8B5CF6' stroke='none'/></svg>").arg(s);
}

} // namespace omapdf
