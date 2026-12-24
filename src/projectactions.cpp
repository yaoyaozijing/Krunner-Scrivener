#include "projectactions.h"

#include "launcher.h"

#include <KIO/CommandLauncherJob>

#include <QFileInfo>
#include <QMimeDatabase>
#include <QPainter>
#include <QPixmap>
#include <QPolygonF>

#include <cmath>

namespace Projects {
// KIO gives the program its own systemd unit. A plain detached process would stay
// in KRunner's service and be killed with it whenever KRunner restarts.
void launch(const QStringList &command)
{
    if (command.isEmpty()) return;
    auto *job = new KIO::CommandLauncherJob(command.first(), command.mid(1));
    job->start();
}

void openProject(const QString &path, const QJsonObject &config)
{
    launch(Launcher::buildCommand(path, config));
}

void revealProject(const QString &path)
{
    launch({QStringLiteral("xdg-open"), QFileInfo(path).absolutePath()});
}

QIcon documentIcon()
{
    const QMimeType type = QMimeDatabase().mimeTypeForFile(QStringLiteral("project.scrivx"),
                                                           QMimeDatabase::MatchExtension);
    if (!type.isDefault() && QIcon::hasThemeIcon(type.iconName())) return QIcon::fromTheme(type.iconName());
    return QIcon::fromTheme(QStringLiteral("x-office-document"));
}

// Theme emblems are monochrome and disappear on the light document icon in
// dark themes, so the badges bring their own background colour.
QIcon withBadge(const QIcon &base, Badge badge)
{
    QIcon result;
    for (const int size : {16, 22, 24, 32, 44, 48, 64, 128}) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        base.paint(&painter, 0, 0, size, size);

        // Relatively larger on small icons, where it would be unreadable otherwise.
        const qreal d = size * (size < 32 ? 0.6 : 0.45);
        painter.translate(size - d / 2, size - d / 2);
        painter.scale(d / 2, d / 2); // the badge is a circle of radius 1
        painter.setPen(Qt::NoPen);
        painter.setBrush(badge == Badge::Favorite ? QColor(0xe0, 0x8a, 0x00)
                                                  : badge == Badge::Recent ? QColor(0x1d, 0x7f, 0xc4)
                                                                           : QColor(0x5f, 0x6b, 0x76));
        painter.drawEllipse(QPointF(0, 0), 1, 1);
        if (badge == Badge::Favorite) {
            QPolygonF star;
            for (int i = 0; i < 10; ++i) {
                const qreal radius = i % 2 == 0 ? 0.78 : 0.34;
                const qreal angle = i * std::acos(-1.0) / 5;
                star << QPointF(radius * std::sin(angle), -radius * std::cos(angle));
            }
            painter.setBrush(Qt::white);
            painter.drawPolygon(star);
        } else {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(Qt::white, 0.26, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (badge == Badge::Recent) {
                painter.drawPolyline(QPolygonF{{0, -0.6}, {0, 0.05}, {0.45, 0.3}});
            } else {
                painter.drawEllipse(QPointF(-0.13, -0.13), 0.4, 0.4);
                painter.drawLine(QPointF(0.18, 0.18), QPointF(0.55, 0.55));
            }
        }
        painter.end();
        result.addPixmap(pixmap);
    }
    return result;
}
} // namespace Projects
