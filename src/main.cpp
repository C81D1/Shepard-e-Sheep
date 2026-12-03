#include "Backend.h"
#include "MusicBridge.h"
#include "memory/Database.h"

#include <QCoreApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QMetaObject>
#include <QQuickWindow>
#include <QString>
#include <QUrl>
#include <QVariant>

int main(int argc, char *argv[])
{
    QQuickWindow::setDefaultAlphaBuffer(true);

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("eSheep Shepard"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("eSheep Shepard"));
    QGuiApplication::setOrganizationName(QStringLiteral("eSheep"));

    // Local storage. Opened before the QML loads so the saved permission
    // level is ready. If it cannot open, the app still runs at "observe" and
    // changes last only for this session.
    esheep::Database database;
    if (!database.open()) {
        qWarning().noquote() << "[eSheep] database unavailable:" << database.lastError();
    }

    Backend backend(&database);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("Backend"), &backend);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(1); },
        Qt::QueuedConnection);

    engine.load(QUrl(QStringLiteral("qrc:/Sheep.qml")));

    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    // Bridge the sheep's QML signals to the backend, and let the backend tell
    // the sheep when work finishes so it can celebrate and speak.
    QObject *root = engine.rootObjects().constFirst();
    QObject::connect(root, SIGNAL(openShepardRequested()), &backend, SLOT(handleOpenShepard()));
    QObject::connect(root, SIGNAL(activityRequested()), &backend, SLOT(handleActivity()));
    QObject::connect(root, SIGNAL(settingsRequested()), &backend, SLOT(handleSettings()));
    QObject::connect(root, SIGNAL(helpRequested()), &backend, SLOT(handleHelp()));
    // Dancing to music. Off until the user turns it on; the pet window then asks
    // us to start the audio helper, and we pass what it hears back to the pet.
    MusicBridge musicBridge(root);
    QObject::connect(root, SIGNAL(musicListeningChanged(bool)), &musicBridge, SLOT(setListening(bool)));

    QObject::connect(&backend, &Backend::taskFinished, root, [root](const QString &summary) {
        if (!QMetaObject::invokeMethod(root, "taskCompleted", Q_ARG(QVariant, QVariant(summary)))) {
            qWarning("[eSheep] Could not invoke taskCompleted() on the sheep");
        }
    });

    // What the sheep has learned or noticed, said in a speech bubble.
    QObject::connect(&backend, &Backend::petSay, root, [root](const QString &text, const QString &kind) {
        if (!QMetaObject::invokeMethod(root, "say", Q_ARG(QVariant, QVariant(text)), Q_ARG(QVariant, QVariant(kind)),
                                       Q_ARG(QVariant, QVariant(4600)))) {
            qWarning("[eSheep] Could not invoke say() on the sheep");
        }
    });

    return app.exec();
}
