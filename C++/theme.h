#pragma once

#include <QApplication>
#include <QFile>
#include <QPainter>
#include <QPalette>
#include <QProxyStyle>

// Значки сообщений без системных цветовых акцентов.
class MonochromeStyle final : public QProxyStyle {
public:
    MonochromeStyle() : QProxyStyle("Fusion") {}

    QIcon standardIcon(StandardPixmap icon, const QStyleOption *option = nullptr,
                       const QWidget *widget = nullptr) const override
    {
        QString mark;
        switch (icon) {
        case SP_MessageBoxInformation: mark = "i"; break;
        case SP_MessageBoxQuestion:    mark = "?"; break;
        case SP_MessageBoxWarning:     mark = "!"; break;
        case SP_MessageBoxCritical:    mark = "×"; break;
        default: return QProxyStyle::standardIcon(icon, option, widget);
        }
        QPixmap badge(64, 64);
        badge.fill(Qt::transparent);
        QPainter p(&badge);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        p.drawEllipse(2, 2, 60, 60);
        QFont font = p.font();
        font.setPixelSize(42);
        font.setBold(true);
        p.setFont(font);
        p.setPen(Qt::white);
        p.drawText(badge.rect(), Qt::AlignCenter, mark);
        p.end();
        return QIcon(badge);
    }
};

inline void applyTheme(QApplication &app)
{
    app.setStyle(new MonochromeStyle);
    QPalette palette(Qt::white);
    palette.setColor(QPalette::Window, Qt::white);
    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::Button, QColor("#f5f5f5"));
    palette.setColor(QPalette::Text, Qt::black);
    palette.setColor(QPalette::ButtonText, Qt::black);
    palette.setColor(QPalette::WindowText, Qt::black);
    palette.setColor(QPalette::PlaceholderText, QColor("#666666"));
    palette.setColor(QPalette::Highlight, Qt::black);
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::Link, Qt::black);
    palette.setColor(QPalette::LinkVisited, QColor("#555555"));
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    palette.setColor(QPalette::Accent, Qt::black);
#endif
    app.setPalette(palette);
    QFile style(":/monochrome.qss");
    if (style.open(QFile::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(style.readAll()));
}
