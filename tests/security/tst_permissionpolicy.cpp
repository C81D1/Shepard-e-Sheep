// PermissionPolicy: every rule, the safety defaults, and stored levels.
#include "memory/Database.h"
#include "security/PermissionPolicy.h"

#include <QTemporaryDir>
#include <QtTest>

using esheep::Action;
using esheep::Database;
using esheep::Decision;
using esheep::PermissionLevel;
using esheep::PermissionPolicy;

namespace {

constexpr PermissionLevel kLevels[] = {PermissionLevel::Observe, PermissionLevel::Suggest,
                                       PermissionLevel::Approve, PermissionLevel::Automate};
constexpr Action kActions[] = {Action::ObserveFiles, Action::ShowSuggestion, Action::MoveFile,
                               Action::DeleteFile, Action::RunProgram, Action::ChangeSystemSetting};

const char *levelName(PermissionLevel l)
{
    static const char *n[] = {"observe", "suggest", "approve", "automate"};
    return n[int(l)];
}

const char *actionName(Action a)
{
    static const char *n[] = {"ObserveFiles", "ShowSuggestion", "MoveFile",
                              "DeleteFile", "RunProgram", "ChangeSystemSetting"};
    return n[int(a)];
}

} // namespace

class PermissionPolicyTest : public QObject
{
    Q_OBJECT

private slots:
    void table_data();
    void table();
    void authorisedBeforeDefaultsToFalse();
    void deleteNeverAllowed();
    void runAndSystemAlwaysDenied();
    void unknownActionsDenied();
    void unknownLevelActsAsObserve();
    void stringRoundTrip();
    void badStringsFallBackToObserve_data();
    void badStringsFallBackToObserve();
    void levelNamesInOrder();
    void defaultIsObserve();
    void loadFallsBackWithoutDatabase();
    void loadFallsBackForMissingOrInvalid();
    void saveThenLoad();

private:
    QTemporaryDir m_dir;
};

// The full table from design.md section 4, with authorisedBefore false and true.
void PermissionPolicyTest::table_data()
{
    QTest::addColumn<int>("level");
    QTest::addColumn<int>("action");
    QTest::addColumn<bool>("authorised");
    QTest::addColumn<int>("expected");

    const Decision D = Decision::Deny, A = Decision::Ask, Y = Decision::Allow;
    // rows: actions; columns: observe, suggest, approve, automate
    const Decision notAuthorised[6][4] = {
        {Y, Y, Y, Y}, // ObserveFiles
        {D, Y, Y, Y}, // ShowSuggestion
        {D, D, A, A}, // MoveFile
        {D, D, A, A}, // DeleteFile
        {D, D, D, D}, // RunProgram
        {D, D, D, D}, // ChangeSystemSetting
    };
    const Decision authorised[6][4] = {
        {Y, Y, Y, Y},
        {D, Y, Y, Y},
        {D, D, A, Y}, // only MoveFile at automate changes
        {D, D, A, A},
        {D, D, D, D},
        {D, D, D, D},
    };

    for (int a = 0; a < 6; ++a) {
        for (int l = 0; l < 4; ++l) {
            for (bool auth : {false, true}) {
                const Decision want = auth ? authorised[a][l] : notAuthorised[a][l];
                QTest::addRow("%s/%s/%s", actionName(kActions[a]), levelName(kLevels[l]),
                              auth ? "authorised" : "not-authorised")
                    << l << a << auth << int(want);
            }
        }
    }
}

void PermissionPolicyTest::table()
{
    QFETCH(int, level);
    QFETCH(int, action);
    QFETCH(bool, authorised);
    QFETCH(int, expected);
    QCOMPARE(int(PermissionPolicy::decide(PermissionLevel(level), Action(action), authorised)), expected);
}

void PermissionPolicyTest::authorisedBeforeDefaultsToFalse()
{
    QCOMPARE(PermissionPolicy::decide(PermissionLevel::Automate, Action::MoveFile), Decision::Ask);
}

void PermissionPolicyTest::deleteNeverAllowed()
{
    for (PermissionLevel l : kLevels) {
        for (bool auth : {false, true}) {
            QVERIFY(PermissionPolicy::decide(l, Action::DeleteFile, auth) != Decision::Allow);
        }
    }
}

void PermissionPolicyTest::runAndSystemAlwaysDenied()
{
    for (PermissionLevel l : kLevels) {
        for (bool auth : {false, true}) {
            QCOMPARE(PermissionPolicy::decide(l, Action::RunProgram, auth), Decision::Deny);
            QCOMPARE(PermissionPolicy::decide(l, Action::ChangeSystemSetting, auth), Decision::Deny);
        }
    }
}

void PermissionPolicyTest::unknownActionsDenied()
{
    for (int raw : {6, 99, -1, 1000000}) {
        for (PermissionLevel l : kLevels) {
            for (bool auth : {false, true}) {
                QCOMPARE(PermissionPolicy::decide(l, static_cast<Action>(raw), auth), Decision::Deny);
            }
        }
    }
}

void PermissionPolicyTest::unknownLevelActsAsObserve()
{
    for (int raw : {4, 99, -1}) {
        const auto bogus = static_cast<PermissionLevel>(raw);
        for (Action a : kActions) {
            for (bool auth : {false, true}) {
                QCOMPARE(PermissionPolicy::decide(bogus, a, auth),
                         PermissionPolicy::decide(PermissionLevel::Observe, a, auth));
            }
        }
        QCOMPARE(PermissionPolicy::toString(bogus), QStringLiteral("observe"));
    }
}

void PermissionPolicyTest::stringRoundTrip()
{
    for (PermissionLevel l : kLevels) {
        const QString s = PermissionPolicy::toString(l);
        QCOMPARE(s, QString::fromLatin1(levelName(l)));
        bool ok = false;
        QCOMPARE(PermissionPolicy::fromString(s, &ok), l);
        QVERIFY(ok);
    }
}

void PermissionPolicyTest::badStringsFallBackToObserve_data()
{
    QTest::addColumn<QString>("text");
    QTest::newRow("empty") << QString();
    QTest::newRow("capitalised") << QStringLiteral("Observe");
    QTest::newRow("upper") << QStringLiteral("AUTOMATE");
    QTest::newRow("unknown") << QStringLiteral("admin");
    QTest::newRow("trailing-space") << QStringLiteral("automate ");
    QTest::newRow("number") << QStringLiteral("3");
}

void PermissionPolicyTest::badStringsFallBackToObserve()
{
    QFETCH(QString, text);
    bool ok = true;
    QCOMPARE(PermissionPolicy::fromString(text, &ok), PermissionLevel::Observe);
    QVERIFY(!ok);
}

void PermissionPolicyTest::levelNamesInOrder()
{
    QCOMPARE(PermissionPolicy::levelNames(),
             (QStringList{QStringLiteral("observe"), QStringLiteral("suggest"),
                          QStringLiteral("approve"), QStringLiteral("automate")}));
}

void PermissionPolicyTest::defaultIsObserve()
{
    QCOMPARE(PermissionPolicy::defaultLevel, PermissionLevel::Observe);
}

void PermissionPolicyTest::loadFallsBackWithoutDatabase()
{
    QCOMPARE(PermissionPolicy::load(nullptr), PermissionLevel::Observe);

    Database closed(QStringLiteral("p_closed"));
    QCOMPARE(PermissionPolicy::load(&closed), PermissionLevel::Observe);
    QVERIFY(!PermissionPolicy::save(&closed, PermissionLevel::Automate));
    QVERIFY(!PermissionPolicy::save(nullptr, PermissionLevel::Automate));

    // A database that failed to open counts as unreadable.
    Database broken(QStringLiteral("p_broken"));
    QVERIFY(!broken.open(m_dir.filePath(QStringLiteral("no/such/dir/x.sqlite"))));
    QCOMPARE(PermissionPolicy::load(&broken), PermissionLevel::Observe);
}

void PermissionPolicyTest::loadFallsBackForMissingOrInvalid()
{
    Database db(QStringLiteral("p_invalid"));
    QVERIFY2(db.open(m_dir.filePath(QStringLiteral("invalid.sqlite"))), qPrintable(db.lastError()));

    // missing
    QCOMPARE(PermissionPolicy::load(&db), PermissionLevel::Observe);

    // invalid values written straight into the settings table
    const QString key = QString::fromLatin1(PermissionPolicy::settingKey);
    for (const QString &bad : {QStringLiteral("root"), QStringLiteral(""), QStringLiteral("Automate"),
                               QStringLiteral("automate; DROP TABLE settings")}) {
        QVERIFY(db.setSetting(key, bad));
        QCOMPARE(PermissionPolicy::load(&db), PermissionLevel::Observe);
    }
}

void PermissionPolicyTest::saveThenLoad()
{
    const QString path = m_dir.filePath(QStringLiteral("saved.sqlite"));
    for (PermissionLevel l : kLevels) {
        {
            Database db(QStringLiteral("p_save"));
            QVERIFY(db.open(path));
            QVERIFY(PermissionPolicy::save(&db, l));
        }
        Database reopened(QStringLiteral("p_load"));
        QVERIFY(reopened.open(path));
        QCOMPARE(PermissionPolicy::load(&reopened), l);
    }
}

QTEST_GUILESS_MAIN(PermissionPolicyTest)
#include "tst_permissionpolicy.moc"
