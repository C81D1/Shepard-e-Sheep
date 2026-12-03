// esheep-handoff: writes the Kiro handoff from a terminal.
//
//   esheep-handoff [--db <file>] [--out <folder>] [--print]
//
// Writes kiro-handoff.json, kiro-handoff.md, GUIDE.md, GLOSSARY.md and
// KIRO_TASKS.md. It reads eSheep's database and settings only; it never opens
// a user file. Opening the database upgrades it if it came from an older
// build, exactly as the app does. A database that does not exist is never
// created.
//
// Exit codes: 0 done, 1 could not read the database or write the files,
// 2 bad command line.
#include "core/Handoff.h"
#include "core/HandoffDocs.h"
#include "core/UiSettings.h"
#include "memory/Database.h"
#include "security/PermissionPolicy.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QTextStream>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    // Same names as the app, so the default database path is the app's.
    QCoreApplication::setApplicationName(QStringLiteral("eSheep Shepard"));
    QCoreApplication::setOrganizationName(QStringLiteral("eSheep"));
    QCoreApplication::setApplicationVersion(QStringLiteral(ESHEEP_VERSION));

    QTextStream out(stdout);
    QTextStream err(stderr);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Writes the eSheep handoff for Kiro: the data (JSON and Markdown) and the documents\n"
                       "that explain it. Reads eSheep's own records only, never a user file."));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption dbOption({QStringLiteral("d"), QStringLiteral("db")},
                                      QStringLiteral("The eSheep database to read. Default: the app's own."),
                                      QStringLiteral("file"));
    const QCommandLineOption outOption({QStringLiteral("o"), QStringLiteral("out")},
                                       QStringLiteral("Folder to write into. Default: ./esheep-handoff"),
                                       QStringLiteral("folder"));
    const QCommandLineOption printOption(QStringLiteral("print"),
                                         QStringLiteral("Print the Markdown handoff instead of writing files."));
    parser.addOptions({dbOption, outOption, printOption});
    if (!parser.parse(QCoreApplication::arguments())) {
        err << parser.errorText() << "\n";
        return 2;
    }
    if (parser.isSet(QStringLiteral("help"))) {
        parser.showHelp(0);
    }
    if (parser.isSet(QStringLiteral("version"))) {
        parser.showVersion();
    }
    if (!parser.positionalArguments().isEmpty()) {
        err << "Unexpected argument: " << parser.positionalArguments().first() << "\n";
        return 2;
    }

    const QString dbPath = parser.isSet(dbOption) ? QDir::cleanPath(QDir::current().absoluteFilePath(parser.value(dbOption)))
                                                  : esheep::Database::defaultPath();
    if (!QFileInfo(dbPath).isFile()) {
        err << "No eSheep database at " << QDir::toNativeSeparators(dbPath)
            << "\nRun eSheep once first, or pass --db <file>.\n";
        return 1;
    }

    esheep::Database db(QStringLiteral("handoff_cli"));
    if (!db.open(dbPath)) {
        err << "Could not open the database: " << db.lastError() << "\n";
        return 1;
    }
    const esheep::PermissionLevel level = esheep::PermissionPolicy::load(&db);
    const QVariantMap settings = esheep::UiSettings::load(&db);

    if (parser.isSet(printOption)) {
        out << esheep::Handoff::build(&db, level, settings);
        return 0;
    }

    const QString folder = QDir::current().absoluteFilePath(parser.isSet(outOption) ? parser.value(outOption)
                                                                                    : QStringLiteral("esheep-handoff"));
    const esheep::HandoffDocs::Result r = esheep::HandoffDocs::writeBundle(&db, level, settings, folder);
    if (!r.ok) {
        err << "Could not write the handoff: " << r.error << "\n";
        return 1;
    }
    out << "Wrote the handoff to " << QDir::toNativeSeparators(QDir::cleanPath(folder)) << "\n";
    for (const QString &f : r.files) {
        out << "  " << QFileInfo(f).fileName() << "\n";
    }
    out << "Start with kiro-handoff.json, then GUIDE.md.\n";
    return 0;
}
