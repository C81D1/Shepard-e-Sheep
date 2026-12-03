#include "core/HelpOptions.h"

#include <QFileInfo>
#include <QStringList>

namespace esheep::help {

namespace {

constexpr int pageFiles = 2;
constexpr int pageSystem = 3;
constexpr int pageSecurity = 4;

QVariantMap item(const QString &key, const QString &kind, const QString &text, const QString &tone, int page,
                 int index)
{
    return {{QStringLiteral("key"), key},   {QStringLiteral("kind"), kind}, {QStringLiteral("text"), text},
            {QStringLiteral("tone"), tone}, {QStringLiteral("page"), page}, {QStringLiteral("index"), index}};
}

} // namespace

QVariantList rank(const QVariantList &flaggedItems, bool lowSpace, const QVariantMap &storage,
                  const QVariantList &toTidy, const QVariantList &looseFiles, const QVariantList &duplicates,
                  int maxLoose)
{
    QVariantList out;

    // 1. Security: likely tricks (rose) before "worth a look" (wheat).
    for (const QString &severity : {QStringLiteral("rose"), QString()}) {
        for (int i = 0; i < flaggedItems.size(); ++i) {
            const QVariantMap f = flaggedItems.at(i).toMap();
            const bool rose = f.value(QStringLiteral("severity")).toString() == QLatin1String("rose");
            if (severity.isEmpty() ? rose : !rose) {
                continue;
            }
            out << item(QStringLiteral("flag:") + f.value(QStringLiteral("key")).toString(), QStringLiteral("security"),
                        QStringLiteral("%1 looks suspicious. Want a look?").arg(f.value(QStringLiteral("name")).toString()),
                        QStringLiteral("concerned"), pageSecurity, i);
        }
    }

    // 2. A nearly full drive.
    if (lowSpace) {
        const QString free = storage.value(QStringLiteral("freeText")).toString();
        out << item(QStringLiteral("space"), QStringLiteral("space"),
                    free.isEmpty() ? QStringLiteral("A drive is nearly full. Want to see what's taking up room?")
                                   : QStringLiteral("Nearly out of room: %1. Want to see the big files?").arg(free),
                    QStringLiteral("concerned"), pageSystem, -1);
    }

    // 3. Files ready to tidy: say exactly what would move where.
    for (int i = 0; i < toTidy.size(); ++i) {
        const QVariantMap g = toTidy.at(i).toMap();
        const QStringList paths = g.value(QStringLiteral("paths")).toStringList();
        const QString to = g.value(QStringLiteral("to")).toString();
        const QString type = g.value(QStringLiteral("type")).toString();
        QString text;
        if (paths.size() == 1) {
            text = QStringLiteral("Move %1 to %2?").arg(QFileInfo(paths.first()).fileName(), to);
        } else if (!type.isEmpty()) {
            text = QStringLiteral("Move %1 .%2 files to %3?").arg(paths.size()).arg(type, to);
        } else {
            text = QStringLiteral("Move %1 to %2?").arg(g.value(QStringLiteral("desc")).toString(), to);
        }
        const QVariant pid = g.value(QStringLiteral("patternId"));
        out << item(QStringLiteral("tidy:") + (pid.isValid() ? pid.toString() : g.value(QStringLiteral("destination")).toString()),
                    QStringLiteral("tidy"), text, QStringLiteral("curious"), pageFiles, i);
    }

    // 4. Loose files the sheep has no rule for.
    for (int i = 0; i < looseFiles.size() && i < maxLoose; ++i) {
        const QVariantMap f = looseFiles.at(i).toMap();
        out << item(QStringLiteral("loose:") + f.value(QStringLiteral("path")).toString(), QStringLiteral("loose"),
                    QStringLiteral("I don't know where %1 goes. Show me?").arg(f.value(QStringLiteral("name")).toString()),
                    QStringLiteral("curious"), pageFiles, i);
    }

    // 5. Duplicates (only found while reading files is allowed).
    if (!duplicates.isEmpty()) {
        out << item(QStringLiteral("duplicates"), QStringLiteral("duplicates"),
                    duplicates.size() == 1 ? QStringLiteral("I found a pair of identical files. Want a look?")
                                           : QStringLiteral("I found %1 sets of identical files. Want a look?").arg(duplicates.size()),
                    QStringLiteral("info"), pageFiles, -1);
    }
    return out;
}

} // namespace esheep::help
