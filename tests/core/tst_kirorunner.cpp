// Starting Kiro CLI (headless), reading its answer, and what happens when it is
// missing, signed out, slow or wrong. Uses a stand-in program, never the real CLI.
#include "core/HandoffDocs.h"
#include "core/KiroRunner.h"
#include "core/UiSettings.h"
#include "intelligence/RuleImport.h"
#include "memory/Database.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using esheep::HandoffDocs;
using esheep::KiroRunner;
using State = KiroRunner::State;

class KiroRunnerTest : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void cleanup();

    void usesHeadlessModeWithNoTools();
    void sendsThePromptOnStandardInput();
    void readsAColouredAnswer();
    void tellsHowToInstallWhenMissing();
    void explainsASignedOutCli();
    void reportsOtherFailuresBriefly();
    void emptyAnswerIsAFailure();
    void stopsASlowRun();
    void canBeCancelled();
    void refusesASecondRunAtTheSameTime();
    void parsesRulesBlocks();
    void parsesBrokenAnswers();
    void rulesFromKiroPassTheImporter();
    void promptHasNoFilePathsOrSecrets();
    void steeringFileIsWrittenInsideTheWorkspaceOnly();
    void liveWithTheRealCli();

private:
    QTemporaryDir m_dir;
    QString log() const { return m_dir.filePath(QStringLiteral("call.log")); }
    QString work() const { return m_dir.filePath(QStringLiteral("work")); }
    static void mode(const char *m) { qputenv("FAKE_KIRO_MODE", m); }
    QString readLog() const
    {
        QFile f(log());
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }
    // Starts a run and waits for it to end.
    bool run(KiroRunner &k, const QString &prompt = QStringLiteral("hello"), int timeoutMs = 20000)
    {
        QSignalSpy done(&k, &KiroRunner::finished);
        const bool started = k.ask(prompt, work());
        if (started && done.isEmpty()) {
            done.wait(timeoutMs);
        }
        return !done.isEmpty() && done.first().first().toBool();
    }
};

void KiroRunnerTest::init()
{
    QFile::remove(log());
    qputenv("FAKE_KIRO_LOG", log().toUtf8());
    mode("ok");
}

void KiroRunnerTest::cleanup()
{
    qunsetenv("FAKE_KIRO_LOG");
    qunsetenv("FAKE_KIRO_MODE");
}

void KiroRunnerTest::usesHeadlessModeWithNoTools()
{
    QCOMPARE(KiroRunner::arguments(), (QStringList{"chat", "--v3", "--no-interactive"}));
    QCOMPARE(KiroRunner::programName(), QStringLiteral("kiro-cli"));
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    QVERIFY(run(k));
    const QString called = readLog();
    QVERIFY2(called.contains(QStringLiteral("arg: chat")), qPrintable(called));
    QVERIFY(called.contains(QStringLiteral("arg: --v3")));
    QVERIFY(called.contains(QStringLiteral("arg: --no-interactive")));
    // Nothing that would let a headless Kiro run a tool.
    QVERIFY(!called.contains(QStringLiteral("trust")));
    QVERIFY(called.contains(QStringLiteral("no-color: 1")));
}

void KiroRunnerTest::sendsThePromptOnStandardInput()
{
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    const QString prompt = QStringLiteral("DATA: what eSheep has learned ") + QString(50000, QLatin1Char('x'));
    QVERIFY(run(k, prompt));
    const QString called = readLog();
    QVERIFY2(called.contains(QStringLiteral("stdin-bytes: %1").arg(prompt.toUtf8().size())), qPrintable(called));
    QVERIFY(called.contains(QStringLiteral("stdin-has-data-marker: 1")));
}

void KiroRunnerTest::readsAColouredAnswer()
{
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    QSignalSpy states(&k, &KiroRunner::stateChanged);
    QVERIFY(run(k));
    QCOMPARE(k.state(), State::Done);
    QVERIFY(!k.output().contains(QChar(0x1B)));
    QVERIFY(!k.output().contains(QLatin1Char('\r')));
    QVERIFY(k.output().contains(QStringLiteral("Here is what I suggest.")));
    QVERIFY(states.size() >= 3); // starting, working, done
    // The user is told Kiro is opening before anything else.
    QVERIFY(k.message().contains(QStringLiteral("answered")));
}

void KiroRunnerTest::tellsHowToInstallWhenMissing()
{
    KiroRunner k;
    k.setProgram(m_dir.filePath(QStringLiteral("no-such-kiro-cli.exe")));
    QSignalSpy done(&k, &KiroRunner::finished);
    QVERIFY(!k.ask(QStringLiteral("hello"), work()));
    QCOMPARE(k.state(), State::NotInstalled);
    QCOMPARE(done.size(), 1);
    QVERIFY(!done.first().first().toBool());
    const QString help = k.message();
    QVERIFY(help.contains(QStringLiteral("isn't installed")));
    QVERIFY(help.contains(KiroRunner::installCommand()));
    QVERIFY(help.contains(QStringLiteral("PowerShell")));
    QVERIFY(help.contains(QStringLiteral("sign in")));
    QCOMPARE(KiroRunner::installCommand(), QStringLiteral("irm 'https://cli.kiro.dev/install.ps1' | iex"));
    QCOMPARE(KiroRunner::installPage(), QStringLiteral("https://kiro.dev/downloads/"));
    QVERIFY(!k.running());
}

void KiroRunnerTest::explainsASignedOutCli()
{
    mode("login");
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    QVERIFY(!run(k));
    QCOMPARE(k.state(), State::Failed);
    QVERIFY2(k.message().contains(QStringLiteral("sign in")), qPrintable(k.message()));
    QVERIFY(k.message().contains(QStringLiteral("kiro-cli")));
}

void KiroRunnerTest::reportsOtherFailuresBriefly()
{
    mode("fail");
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    QVERIFY(!run(k));
    QCOMPARE(k.state(), State::Failed);
    QVERIFY(k.message().contains(QStringLiteral("code 3")));
    QVERIFY(k.message().contains(QStringLiteral("something broke inside")));
    QVERIFY(!k.message().contains(QStringLiteral("second line"))); // first line only
}

void KiroRunnerTest::emptyAnswerIsAFailure()
{
    mode("empty");
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    QVERIFY(!run(k));
    QCOMPARE(k.state(), State::Failed);
    QVERIFY(k.message().contains(QStringLiteral("didn't say anything")));
}

void KiroRunnerTest::stopsASlowRun()
{
    mode("slow");
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    k.setTimeoutMs(700);
    QElapsedTimer t;
    t.start();
    QVERIFY(!run(k));
    QVERIFY2(t.elapsed() < 10000, "the slow run was not stopped");
    QCOMPARE(k.state(), State::Failed);
    QVERIFY(k.message().contains(QStringLiteral("too long")));
}

void KiroRunnerTest::canBeCancelled()
{
    mode("slow");
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    QSignalSpy done(&k, &KiroRunner::finished);
    QVERIFY(k.ask(QStringLiteral("hello"), work()));
    QVERIFY(k.running());
    QTest::qWait(300);
    k.cancel();
    QVERIFY(done.wait(10000));
    QCOMPARE(k.state(), State::Idle);
    QVERIFY(!done.first().first().toBool());
    QVERIFY(k.message().isEmpty());
}

void KiroRunnerTest::refusesASecondRunAtTheSameTime()
{
    mode("slow");
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    QVERIFY(k.ask(QStringLiteral("one"), work()));
    QVERIFY(!k.ask(QStringLiteral("two"), work()));
    k.cancel();
    QSignalSpy done(&k, &KiroRunner::finished);
    QVERIFY(done.wait(10000));
}

void KiroRunnerTest::parsesRulesBlocks()
{
    const QString plain = QStringLiteral(
        "I'd file your PDFs in Documents.\n\nBEGIN RULES\n"
        R"({"version":1,"rules":[{"name":"a","extensions":["pdf"],"source":".","destination":"Documents"}]})"
        "\nEND RULES\n");
    KiroRunner::Reply r = KiroRunner::parseReply(plain);
    QVERIFY(r.hasRules);
    QVERIFY(r.problem.isEmpty());
    QCOMPARE(r.explanation, QStringLiteral("I'd file your PDFs in Documents."));
    QVERIFY(QJsonDocument::fromJson(r.rulesJson).isObject());

    // Code fences, colours, carriage returns and chatter around the block.
    const QString fenced = QStringLiteral("\x1B[1mHi\x1B[0m\r\nBEGIN RULES  \r\n```json\r\n")
                           + QString::fromUtf8(R"({"version":1,"rules":[{"name":"a","extensions":["pdf"],"source":".","destination":"D"}]})")
                           + QStringLiteral("\r\n```\r\nEND RULES\r\nbye\r\n");
    r = KiroRunner::parseReply(fenced);
    QVERIFY2(r.hasRules, qPrintable(r.problem));
    QCOMPARE(r.explanation, QStringLiteral("Hi"));

    // Kiro had nothing to suggest: not a problem.
    r = KiroRunner::parseReply(QStringLiteral("Not enough yet.\nBEGIN RULES\n{\"version\":1,\"rules\":[]}\nEND RULES"));
    QVERIFY(!r.hasRules);
    QVERIFY(r.problem.isEmpty());
    QCOMPARE(r.explanation, QStringLiteral("Not enough yet."));
}

void KiroRunnerTest::parsesBrokenAnswers()
{
    KiroRunner::Reply r = KiroRunner::parseReply(QStringLiteral("Just tidy your PDFs."));
    QVERIFY(!r.hasRules);
    QVERIFY(!r.problem.isEmpty());
    QCOMPARE(r.explanation, QStringLiteral("Just tidy your PDFs."));

    r = KiroRunner::parseReply(QStringLiteral("Hi\nBEGIN RULES\n{\"version\":1,\"rules\":[]}\n"));
    QVERIFY(!r.hasRules);
    QVERIFY(r.problem.contains(QStringLiteral("cut off")));

    r = KiroRunner::parseReply(QStringLiteral("Hi\nBEGIN RULES\n{not json\nEND RULES"));
    QVERIFY(!r.hasRules);
    QVERIFY(r.problem.contains(QStringLiteral("form I can read")));

    r = KiroRunner::parseReply(QStringLiteral("Hi\nBEGIN RULES\n[1,2,3]\nEND RULES"));
    QVERIFY(!r.hasRules);
    QVERIFY(!r.problem.isEmpty());

    // The words alone, mid-sentence, are not markers.
    r = KiroRunner::parseReply(QStringLiteral("I will BEGIN RULES soon and END RULES later"));
    QVERIFY(!r.hasRules);

    // A very long answer is shortened, not rejected.
    r = KiroRunner::parseReply(QString(20000, QLatin1Char('x')));
    QVERIFY(r.explanation.size() <= 4000);

    QCOMPARE(KiroRunner::stripAnsi(QStringLiteral("\x1B[31mred\x1B[0m\x1B]0;title\x07 ok\r")), QStringLiteral("red ok"));
}

// What Kiro writes must still pass the app's own strict importer.
void KiroRunnerTest::rulesFromKiroPassTheImporter()
{
    mode("ok");
    KiroRunner k;
    k.setProgram(QStringLiteral(FAKE_KIRO_PATH));
    QVERIFY(run(k));
    const KiroRunner::Reply r = KiroRunner::parseReply(k.output());
    QVERIFY2(r.hasRules, qPrintable(r.problem));
    const esheep::ImportCheck check = esheep::RuleImport::parse(r.rulesJson);
    QVERIFY2(check.ok, qPrintable(check.errors.join(QLatin1Char(' '))));
    QCOMPARE(check.rules.size(), 1);
    QCOMPARE(check.rules.first().destination, QStringLiteral("Documents"));

    mode("unsafe");
    QVERIFY(run(k));
    const KiroRunner::Reply bad = KiroRunner::parseReply(k.output());
    QVERIFY(bad.hasRules); // readable JSON, so it goes on to the importer...
    QVERIFY(!esheep::RuleImport::parse(bad.rulesJson).ok); // ...which refuses "../out"
}

void KiroRunnerTest::promptHasNoFilePathsOrSecrets()
{
    QTemporaryDir dir;
    esheep::Database db(QStringLiteral("kr_prompt"));
    QVERIFY(db.open(dir.filePath(QStringLiteral("k.sqlite"))));
    const QString home = QStringLiteral("C:/Users/sam");
    QVERIFY(db.recordPattern(QStringLiteral("pdf"), home + QStringLiteral("/Downloads"), home + QStringLiteral("/Documents")) > 0);
    QVERIFY(db.recordMove(QStringLiteral("Moved secret-plan.pdf to Documents"), home + QStringLiteral("/Downloads/secret-plan.pdf"),
                          home + QStringLiteral("/Documents/secret-plan.pdf")) > 0);
    QVariantMap settings = esheep::UiSettings::defaults();
    settings.insert(QStringLiteral("watched_folders"), QStringList{home + QStringLiteral("/Downloads")});
    settings.insert(QStringLiteral("api_key"), QStringLiteral("sk-live-123456"));
    const QString prompt = HandoffDocs::rulesPrompt(&db, esheep::PermissionLevel::Approve, settings, home,
                                                    QDateTime(QDate(2026, 3, 1), QTime(9, 30), QTimeZone::UTC));
    QVERIFY(prompt.contains(QStringLiteral("BEGIN RULES")));
    QVERIFY(prompt.contains(QStringLiteral("DATA: what eSheep has learned")));
    QVERIFY(prompt.contains(QStringLiteral("\"file_type\": \"pdf\"")));
    QVERIFY(prompt.contains(QStringLiteral("~/Downloads")));
    QVERIFY(!prompt.contains(QStringLiteral("C:/Users/sam")));
    QVERIFY(!prompt.contains(QStringLiteral("secret-plan.pdf")));
    QVERIFY(!prompt.contains(QStringLiteral("sk-live-123456")));
    QVERIFY(!QRegularExpression(QStringLiteral("@[A-Z_]+@")).match(prompt).hasMatch()); // every marker filled
    QVERIFY(prompt.contains(QStringLiteral("at most 8")) || prompt.contains(QStringLiteral("never more than 8")));
    QVERIFY(prompt.contains(QStringLiteral("Do not use any tools")));
    QVERIFY(prompt.contains(QStringLiteral("At most %1 rules").arg(esheep::RuleImport::maxRules)));
}

void KiroRunnerTest::steeringFileIsWrittenInsideTheWorkspaceOnly()
{
    QTemporaryDir dir;
    const QString ws = dir.filePath(QStringLiteral("kiro-workspace"));
    QVERIFY(HandoffDocs::writeWorkspace(ws));
    QFile f(ws + QStringLiteral("/.kiro/steering/esheep-rules.md"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    QVERIFY(text.startsWith(QStringLiteral("---\ninclusion: always\n---")));
    QVERIFY(text.contains(QStringLiteral("BEGIN RULES")));
    // A second call replaces the file; it does not touch other files.
    QFile other(ws + QStringLiteral("/mine.txt"));
    QVERIFY(other.open(QIODevice::WriteOnly));
    other.write("keep me");
    other.close();
    QVERIFY(HandoffDocs::writeWorkspace(ws));
    QVERIFY(QFileInfo::exists(ws + QStringLiteral("/mine.txt")));
    QVERIFY(!HandoffDocs::writeWorkspace(QString()));
}

// Runs the real kiro-cli on made-up example data. Off unless ESHEEP_LIVE_KIRO=1,
// because it needs a signed-in CLI and sends the example data to Kiro. It never
// reads the user's own database.
void KiroRunnerTest::liveWithTheRealCli()
{
    if (qgetenv("ESHEEP_LIVE_KIRO") != "1") {
        QSKIP("set ESHEEP_LIVE_KIRO=1 to run the real Kiro CLI");
    }
    const QString program = KiroRunner::findProgram();
    if (program.isEmpty()) {
        QSKIP("kiro-cli is not on PATH");
    }
    qunsetenv("FAKE_KIRO_MODE");
    qunsetenv("FAKE_KIRO_LOG");

    QTemporaryDir dir;
    const QString home = QStringLiteral("C:/Users/Example");
    esheep::Database db(QStringLiteral("kr_live"));
    QVERIFY(db.open(dir.filePath(QStringLiteral("example.sqlite"))));
    for (int i = 0; i < 6; ++i) {
        QVERIFY(db.recordPattern(QStringLiteral("pdf"), home + QStringLiteral("/Downloads"), home + QStringLiteral("/Documents")) > 0);
    }
    for (int i = 0; i < 4; ++i) {
        QVERIFY(db.noteGap(QStringLiteral("no_rule"), QStringLiteral(".zip in ") + home + QStringLiteral("/Downloads")));
    }
    QVariantMap settings = esheep::UiSettings::defaults();
    settings.insert(QStringLiteral("watched_folders"), QStringList{home + QStringLiteral("/Downloads")});

    const QString ws = dir.filePath(QStringLiteral("ws"));
    QVERIFY(HandoffDocs::writeWorkspace(ws));
    KiroRunner k;
    QSignalSpy done(&k, &KiroRunner::finished);
    QVERIFY(k.ask(HandoffDocs::rulesPrompt(&db, esheep::PermissionLevel::Approve, settings, home), ws));
    QVERIFY(done.wait(KiroRunner::defaultTimeoutMs + 10000));
    qInfo().noquote() << "live state:" << int(k.state()) << "message:" << k.message();

    if (!done.first().first().toBool()) {
        // Signed out is a normal answer, and the message must say how to fix it.
        QVERIFY2(k.state() == State::Failed, "expected a plain failure");
        QVERIFY2(k.message().contains(QStringLiteral("sign in")) && k.message().contains(QStringLiteral("kiro-cli login")),
                 qPrintable(k.message()));
        QSKIP("the real CLI is not signed in: sign-in message verified, answer not tested");
    }
    qInfo().noquote() << "live answer:\n" << k.output();
    const KiroRunner::Reply r = KiroRunner::parseReply(k.output());
    QVERIFY2(r.hasRules, qPrintable(r.problem + QLatin1Char('\n') + k.output()));
    const esheep::ImportCheck check = esheep::RuleImport::parse(r.rulesJson);
    QVERIFY2(check.ok, qPrintable(check.errors.join(QLatin1Char('\n'))));
    QVERIFY(!check.rules.isEmpty());
}

QTEST_GUILESS_MAIN(KiroRunnerTest)
#include "tst_kirorunner.moc"
