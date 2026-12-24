#include "winesupport.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QRegularExpression>

namespace {
bool isHex(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool isOctal(char c)
{
    return c >= '0' && c <= '7';
}

// Decodes Wine's string escapes from pos until the unescaped terminator.
// On return pos is just behind the terminator.
QString unescape(const QByteArray &text, qsizetype &pos, char terminator)
{
    QString out;
    while (pos < text.size()) {
        const char c = text.at(pos++);
        if (c == terminator) break;
        if (c != '\\' || pos >= text.size()) {
            out.append(QLatin1Char(c));
            continue;
        }
        const char e = text.at(pos++);
        if (e == 'x' && pos < text.size() && isHex(text.at(pos))) {
            const qsizetype start = pos;
            while (pos < text.size() && pos - start < 4 && isHex(text.at(pos))) ++pos;
            out.append(QChar(text.mid(start, pos - start).toUShort(nullptr, 16)));
        } else if (isOctal(e)) {
            const qsizetype start = pos - 1;
            while (pos < text.size() && pos - start < 3 && isOctal(text.at(pos))) ++pos;
            out.append(QChar(text.mid(start, pos - start).toUShort(nullptr, 8)));
        } else {
            switch (e) {
            case 'a': out.append(QChar(0x07)); break;
            case 'b': out.append(QChar(0x08)); break;
            case 'e': out.append(QChar(0x1b)); break;
            case 'f': out.append(QChar(0x0c)); break;
            case 'n': out.append(QChar(0x0a)); break;
            case 'r': out.append(QChar(0x0d)); break;
            case 't': out.append(QChar(0x09)); break;
            case 'v': out.append(QChar(0x0b)); break;
            default: out.append(QLatin1Char(e)); break;
            }
        }
    }
    return out;
}

QStringList decodeValue(const QByteArray &data)
{
    QString text;
    if (data.startsWith('"') || data.startsWith("str(")) {
        qsizetype pos = data.indexOf('"') + 1;
        if (pos == 0) return {};
        text = unescape(data, pos, '"');
    } else if (data.startsWith("hex(1):") || data.startsWith("hex(2):") || data.startsWith("hex(7):")) {
        // UTF-16LE bytes, used by Wine when a string is not properly terminated.
        const QByteArray bytes = QByteArray::fromHex(data.mid(7));
        for (qsizetype i = 0; i + 1 < bytes.size(); i += 2) {
            text.append(QChar(static_cast<ushort>(static_cast<uchar>(bytes.at(i))
                                                  | (static_cast<uchar>(bytes.at(i + 1)) << 8))));
        }
    } else {
        return {};
    }
    return text.split(QChar(u'\0'), Qt::SkipEmptyParts);
}

// Windows file names are case-insensitive, the file system below usually is not.
QString resolveCase(const QString &root, const QString &relative)
{
    QString current = root;
    const QStringList parts = relative.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QDir dir(current);
        QString next = part;
        if (!QFileInfo::exists(dir.filePath(part))) {
            const QStringList entries = dir.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
            for (const QString &entry : entries) {
                if (entry.compare(part, Qt::CaseInsensitive) == 0) {
                    next = entry;
                    break;
                }
            }
        }
        current = dir.filePath(next);
    }
    return QDir::cleanPath(current);
}

QString driveRoot(const QString &prefix, QChar letter)
{
    const QString name = QString(letter.toLower()) + QLatin1Char(':');
    const QFileInfo link(QDir(prefix).filePath(QStringLiteral("dosdevices/") + name));
    if (link.isSymLink()) return QDir::cleanPath(link.symLinkTarget());
    if (link.isDir()) return link.absoluteFilePath();
    if (name == QLatin1String("c:")) return QDir(prefix).filePath(QStringLiteral("drive_c"));
    return {};
}
} // namespace

namespace WineSupport {
QString resolvePrefix(const QString &configured)
{
    const QString prefix = configured.trimmed();
    if (prefix.isEmpty()) return QDir::homePath() + QStringLiteral("/.wine");
    if (prefix == QLatin1String("~")) return QDir::homePath();
    if (prefix.startsWith(QLatin1String("~/"))) return QDir::cleanPath(QDir::homePath() + prefix.mid(1));
    return QDir::cleanPath(prefix);
}

RegistryKey readKey(const QString &regFile, const QString &key)
{
    RegistryKey result;
    QFile file(regFile);
    if (!file.open(QIODevice::ReadOnly)) return result;

    while (!file.atEnd()) {
        QByteArray line = file.readLine().trimmed();
        if (line.startsWith('[')) {
            if (result.found) break;
            qsizetype pos = 1;
            result.found = unescape(line, pos, ']').compare(key, Qt::CaseInsensitive) == 0;
            continue;
        }
        if (!result.found) continue;

        QString name;
        qsizetype pos = 1;
        if (line.startsWith('"')) {
            name = unescape(line, pos, '"').toLower();
        } else if (line.startsWith('@')) {
            name = QStringLiteral("@");
        } else {
            continue;
        }
        if (pos >= line.size() || line.at(pos) != '=') continue;
        QByteArray data = line.mid(pos + 1);
        while (data.startsWith("hex") && data.endsWith('\\') && !file.atEnd()) {
            data.chop(1);
            data += file.readLine().trimmed();
        }
        const QStringList strings = decodeValue(data);
        if (!strings.isEmpty()) result.values.insert(name, strings);
    }
    return result;
}

ProjectLists projectLists(const QString &prefix)
{
    // KRunner queries on every keystroke; only parse again when the file changed.
    static QMutex mutex;
    static QString cachedFile;
    static QDateTime cachedModified;
    static qint64 cachedSize = -1;
    static ProjectLists cached;

    const QFileInfo info(QDir(prefix).filePath(QStringLiteral("user.reg")));
    if (!info.isFile()) return {};
    QMutexLocker locker(&mutex);
    if (cachedFile == info.filePath() && cachedModified == info.lastModified() && cachedSize == info.size()) {
        return cached;
    }

    ProjectLists lists;
    for (const QString &key : {QStringLiteral("Software\\LiteratureAndLatte\\ScrivenerQt6"),
                               QStringLiteral("Software\\LiteratureAndLatte\\Scrivener")}) {
        const RegistryKey data = readKey(info.filePath(), key);
        if (!data.found) continue;
        lists.found = true;
        lists.favorites = data.values.value(QStringLiteral("favoriteprojects"));
        lists.recent = data.values.value(QStringLiteral("recent"));
        if (!lists.favorites.isEmpty() || !lists.recent.isEmpty()) break;
    }
    cachedFile = info.filePath();
    cachedModified = info.lastModified();
    cachedSize = info.size();
    cached = lists;
    return cached;
}

QString toUnixPath(const QString &prefix, const QString &path)
{
    QString p = path.trimmed();
    p.replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (p.startsWith(QLatin1String("//?/unix/"), Qt::CaseInsensitive)) return QDir::cleanPath(p.mid(8));
    if (p.startsWith(QLatin1String("//?/"))) p = p.mid(4);
    if (p.size() < 2 || !p.at(0).isLetter() || p.at(1) != QLatin1Char(':')) return path;
    const QString root = driveRoot(prefix, p.at(0));
    return root.isEmpty() ? QString() : resolveCase(root, p.mid(2));
}

QString toWindowsPath(const QString &prefix, const QString &path)
{
    const QString clean = QDir::cleanPath(path);
    QString bestRoot;
    QChar bestLetter;
    for (char c = 'a'; c <= 'z'; ++c) {
        const QString root = driveRoot(prefix, QLatin1Char(c));
        if (root.isEmpty() || root.size() <= bestRoot.size()) continue;
        const QString base = root.endsWith(QLatin1Char('/')) ? root : root + QLatin1Char('/');
        if (clean == root || clean.startsWith(base)) {
            bestRoot = root;
            bestLetter = QChar(QLatin1Char(c)).toUpper();
        }
    }
    QString relative;
    QString start;
    if (bestRoot.isEmpty()) {
        start = QStringLiteral("\\\\?\\unix");
        relative = clean;
    } else {
        start = QString(bestLetter) + QLatin1Char(':');
        relative = clean.mid(bestRoot.size());
        if (!relative.startsWith(QLatin1Char('/'))) relative.prepend(QLatin1Char('/'));
    }
    relative.replace(QLatin1Char('/'), QLatin1Char('\\'));
    return start + relative;
}

QString scrivenerExe(const QString &prefix)
{
    const QDir dir(prefix);
    static const QRegularExpression program(QStringLiteral(R"re(^\s*(?:"([^"]+)"|(\S+)))re"));
    for (const QString &reg : {QStringLiteral("user.reg"), QStringLiteral("system.reg")}) {
        const RegistryKey key = readKey(dir.filePath(reg),
                                        QStringLiteral("Software\\Classes\\scrivener.package\\shell\\open\\command"));
        const auto match = program.match(key.values.value(QStringLiteral("@")).value(0));
        if (!match.hasMatch()) continue;
        const QString exe = match.captured(1).isEmpty() ? match.captured(2) : match.captured(1);
        if (QFileInfo(toUnixPath(prefix, exe)).isFile()) return exe;
    }
    for (const QString &folder : {QStringLiteral("Program Files"), QStringLiteral("Program Files (x86)")}) {
        const QDir programs(dir.filePath(QStringLiteral("drive_c/") + folder));
        const QStringList installs = programs.entryList({QStringLiteral("Scrivener*")}, QDir::Dirs, QDir::Name | QDir::Reversed);
        for (const QString &install : installs) {
            const QString exe = programs.filePath(install + QStringLiteral("/Scrivener.exe"));
            if (QFileInfo(exe).isFile()) return toWindowsPath(prefix, exe);
        }
    }
    return {};
}
} // namespace WineSupport
