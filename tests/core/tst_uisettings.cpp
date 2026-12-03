// UiSettings: keys, defaults, validation, and storing in the settings table.
#include "core/UiSettings.h"
#include "memory/Database.h"

#include <QTemporaryDir>
#include <QtTest>

#include <limits>

using esheep::Database;
using esheep::UiSettings;

class UiSettingsTest : public QObject
{
    Q_OBJECT

private slots:
    void defaultsMatchTheOldUi();
    void everyKeyHasADefaultOfTheRightType();
    void validateBools();
    void validateLevels();
    void validateName();
    void validatePaths();
    void unknownKeysRejected();
    void loadWithoutDatabaseGivesDefaults();
    void saveThenLoad();
    void invalidStoredValuesFallBack();
    void saveRejectsInvalidAndClosed();

private:
    QTemporaryDir m_dir;
};

void UiSettingsTest::defaultsMatchTheOldUi()
{
    // The values the toggles and sliders showed before Phase 3.
    const QVariantMap d = UiSettings::defaults();
    QCOMPARE(d.value("wander").toBool(), true);
    QCOMPARE(d.value("sleep_when_idle").toBool(), true);
    QCOMPARE(d.value("react_to_clicks").toBool(), true);
    QCOMPARE(d.value("sit_when_panel_opens").toBool(), false);
    QCOMPARE(d.value("blinking").toBool(), true);
    QCOMPARE(d.value("step_aside_fullscreen").toBool(), true);
    QCOMPARE(d.value("calm_motion").toBool(), false);
    QCOMPARE(d.value("learn_from_moves").toBool(), true);
    QCOMPARE(d.value("suggest_destinations").toBool(), true);
    QCOMPARE(d.value("always_ask").toBool(), true);
    QCOMPARE(d.value("speech_bubbles").toBool(), true);
    QCOMPARE(d.value("sounds").toBool(), false);
    QCOMPARE(d.value("quiet_hours").toBool(), true);
    QCOMPARE(d.value("keep_local").toBool(), true);
    QCOMPARE(d.value("never_read_contents").toBool(), true);
    QCOMPARE(d.value("forget_after_30_days").toBool(), false);
    for (const char *level : {"animation_frequency", "movement", "proactiveness", "chatter", "character_size"}) {
        QCOMPARE(d.value(level).toInt(), 1);
    }
    QCOMPARE(d.value("sheep_name").toString(), QStringLiteral("Shepard"));
    QVERIFY(d.value("watched_folders").toStringList().isEmpty());
}

void UiSettingsTest::everyKeyHasADefaultOfTheRightType()
{
    const QVariantMap d = UiSettings::defaults();
    QCOMPARE(d.size(), UiSettings::keys().size());
    for (const QString &key : UiSettings::keys()) {
        QVERIFY2(d.contains(key), qPrintable(key));
        QVariant normalized;
        QVERIFY2(UiSettings::validate(key, d.value(key), &normalized), qPrintable(key));
    }
}

void UiSettingsTest::validateBools()
{
    QVariant n;
    QVERIFY(UiSettings::validate("wander", true, &n));
    QCOMPARE(n, QVariant(true));
    QVERIFY(UiSettings::validate("wander", false, &n));
    QVERIFY(!UiSettings::validate("wander", 1, &n));
    QVERIFY(!UiSettings::validate("wander", QStringLiteral("true"), &n));
    QVERIFY(!UiSettings::validate("wander", QVariant(), &n));
}

void UiSettingsTest::validateLevels()
{
    QVariant n;
    for (int v : {0, 1, 2}) {
        QVERIFY(UiSettings::validate("chatter", v, &n));
        QCOMPARE(n.toInt(), v);
    }
    QVERIFY(UiSettings::validate("chatter", 2.0, &n)); // QML numbers can arrive as double
    QCOMPARE(n.toInt(), 2);
    QVERIFY(!UiSettings::validate("chatter", 3, &n));
    QVERIFY(!UiSettings::validate("chatter", -1, &n));
    QVERIFY(!UiSettings::validate("chatter", 1.5, &n));
    QVERIFY(!UiSettings::validate("chatter", std::numeric_limits<double>::quiet_NaN(), &n));
    QVERIFY(!UiSettings::validate("chatter", true, &n));
    QVERIFY(!UiSettings::validate("chatter", QStringLiteral("1"), &n));
}

void UiSettingsTest::validateName()
{
    QVariant n;
    QVERIFY(UiSettings::validate("sheep_name", QStringLiteral("  Dolly  "), &n));
    QCOMPARE(n.toString(), QStringLiteral("Dolly"));
    QVERIFY(UiSettings::validate("sheep_name", QString(40, QLatin1Char('a')), &n));
    QVERIFY(!UiSettings::validate("sheep_name", QString(41, QLatin1Char('a')), &n));
    QVERIFY(!UiSettings::validate("sheep_name", QStringLiteral("   "), &n));
    QVERIFY(!UiSettings::validate("sheep_name", QString(), &n));
    QVERIFY(!UiSettings::validate("sheep_name", 5, &n));
}

void UiSettingsTest::validatePaths()
{
    QVariant n;
    QVERIFY(UiSettings::validate("watched_folders",
                                 QVariantList{QStringLiteral("C:/A"), QStringLiteral(" C:/A "), QStringLiteral("D:/B")}, &n));
    QCOMPARE(n.toStringList(), (QStringList{QStringLiteral("C:/A"), QStringLiteral("D:/B")})); // trimmed, no duplicates
    QVERIFY(UiSettings::validate("watched_folders", QStringList{}, &n));
    QVERIFY(n.toStringList().isEmpty());
    QVERIFY(!UiSettings::validate("watched_folders", QVariantList{QStringLiteral("C:/A"), QString()}, &n));
    QVERIFY(!UiSettings::validate("watched_folders", QVariantList{QStringLiteral("C:/A"), 3}, &n));
    QVERIFY(!UiSettings::validate("watched_folders", QStringLiteral("C:/A"), &n));
}

void UiSettingsTest::unknownKeysRejected()
{
    QVariant n;
    QVERIFY(!UiSettings::isKnown("permission_level")); // owned by PermissionPolicy, not here
    QVERIFY(!UiSettings::validate("permission_level", QStringLiteral("automate"), &n));
    QVERIFY(!UiSettings::validate("", true, &n));
    QVERIFY(!UiSettings::validate("Wander", true, &n));
}

void UiSettingsTest::loadWithoutDatabaseGivesDefaults()
{
    QCOMPARE(UiSettings::load(nullptr), UiSettings::defaults());
    Database closed(QStringLiteral("ui_closed"));
    QCOMPARE(UiSettings::load(&closed), UiSettings::defaults());
}

void UiSettingsTest::saveThenLoad()
{
    QVERIFY(m_dir.isValid());
    const QString path = m_dir.filePath(QStringLiteral("ui.sqlite"));
    {
        Database db(QStringLiteral("ui_save"));
        QVERIFY(db.open(path));
        QVERIFY(UiSettings::save(&db, "wander", false));
        QVERIFY(UiSettings::save(&db, "chatter", 2));
        QVERIFY(UiSettings::save(&db, "sheep_name", QStringLiteral(" Dolly ")));
        QVERIFY(UiSettings::save(&db, "watched_folders", QStringList{QStringLiteral("C:/Users/x/Downloads")}));
        bool ok = false;
        QCOMPARE(db.setting(QStringLiteral("ui.wander"), &ok), QStringLiteral("false")); // stored under ui.
        QVERIFY(ok);
    }
    Database reopened(QStringLiteral("ui_load"));
    QVERIFY(reopened.open(path));
    const QVariantMap s = UiSettings::load(&reopened);
    QCOMPARE(s.value("wander").toBool(), false);
    QCOMPARE(s.value("chatter").toInt(), 2);
    QCOMPARE(s.value("sheep_name").toString(), QStringLiteral("Dolly"));
    QCOMPARE(s.value("watched_folders").toStringList(), QStringList{QStringLiteral("C:/Users/x/Downloads")});
    QCOMPARE(s.value("sounds").toBool(), false); // untouched keys keep their defaults
}

void UiSettingsTest::invalidStoredValuesFallBack()
{
    Database db(QStringLiteral("ui_bad"));
    QVERIFY(db.open(m_dir.filePath(QStringLiteral("bad.sqlite"))));
    // Values written straight into the table, as a damaged or older file might hold.
    QVERIFY(db.setSetting("ui.wander", "yes"));
    QVERIFY(db.setSetting("ui.chatter", "7"));
    QVERIFY(db.setSetting("ui.movement", "x"));
    QVERIFY(db.setSetting("ui.sheep_name", "   "));
    QVERIFY(db.setSetting("ui.watched_folders", "not json"));
    QVERIFY(db.setSetting("ui.blinking", "false")); // a valid one among them
    const QVariantMap s = UiSettings::load(&db);
    const QVariantMap d = UiSettings::defaults();
    QCOMPARE(s.value("wander"), d.value("wander"));
    QCOMPARE(s.value("chatter"), d.value("chatter"));
    QCOMPARE(s.value("movement"), d.value("movement"));
    QCOMPARE(s.value("sheep_name"), d.value("sheep_name"));
    QCOMPARE(s.value("watched_folders").toStringList(), d.value("watched_folders").toStringList());
    QCOMPARE(s.value("blinking").toBool(), false);
}

void UiSettingsTest::saveRejectsInvalidAndClosed()
{
    Database db(QStringLiteral("ui_reject"));
    QVERIFY(db.open(m_dir.filePath(QStringLiteral("reject.sqlite"))));
    QVERIFY(!UiSettings::save(&db, "chatter", 9));
    QVERIFY(!UiSettings::save(&db, "no_such_key", true));
    bool ok = true;
    db.setting(QStringLiteral("ui.chatter"), &ok);
    QVERIFY(!ok); // nothing was written
    QVERIFY(!UiSettings::save(nullptr, "wander", true));
    Database closed(QStringLiteral("ui_reject_closed"));
    QVERIFY(!UiSettings::save(&closed, "wander", true));
}

QTEST_GUILESS_MAIN(UiSettingsTest)
#include "tst_uisettings.moc"
