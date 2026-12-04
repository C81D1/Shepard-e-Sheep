#include "core/KiroRunner.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QStandardPaths>

namespace esheep {

namespace {

constexpr int maxExplanationChars = 4000;

QString firstLine(const QString &text, int maxChars)
{
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        const QString t = line.trimmed();
        if (!t.isEmpty()) {
            return t.left(maxChars);
        }
    }
    return {};
}

} // namespace

KiroRunner::KiroRunner(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &KiroRunner::onTimeout);
    connect(&m_process, &QProcess::started, this, &KiroRunner::onStarted);
    connect(&m_process, &QProcess::finished, this, &KiroRunner::onFinished);
    connect(&m_process, &QProcess::errorOccurred, this, &KiroRunner::onErrorOccurred);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        if (m_raw.size() < maxOutputBytes) {
            m_raw += m_process.readAllStandardOutput().left(maxOutputBytes - m_raw.size());
        } else {
            m_process.readAllStandardOutput(); // drop the rest
        }
        if (m_state == State::Working) {
            set(State::Working, QStringLiteral("Kiro is writing its suggestions..."));
        }
    });
    connect(&m_process, &QProcess::readyReadStandardError, this, [this]() {
        if (m_err.size() < 64 * 1024) {
            m_err += m_process.readAllStandardError().left(64 * 1024 - m_err.size());
        } else {
            m_process.readAllStandardError();
        }
    });
}

KiroRunner::~KiroRunner()
{
    if (m_process.state() != QProcess::NotRunning) {
        m_process.disconnect(this);
        m_process.kill();
        m_process.waitForFinished(2000);
    }
}

QString KiroRunner::programName()
{
    return QStringLiteral("kiro-cli");
}

QString KiroRunner::findProgram()
{
    return QStandardPaths::findExecutable(programName());
}

QStringList KiroRunner::arguments()
{
    return {QStringLiteral("chat"), QStringLiteral("--v3"), QStringLiteral("--no-interactive")};
}

QString KiroRunner::installCommand()
{
    return QStringLiteral("irm 'https://cli.kiro.dev/install.ps1' | iex");
}

QString KiroRunner::installPage()
{
    return QStringLiteral("https://kiro.dev/downloads/");
}

QString KiroRunner::installHelp()
{
    return QStringLiteral(
        "Kiro isn't installed on this computer yet. To add it (Windows 11):\n"
        "1. Open PowerShell (press the Windows key, type PowerShell, press Enter).\n"
        "2. Paste this line and press Enter:\n"
        "   %1\n"
        "3. Type kiro-cli login, press Enter, and sign in when the browser opens. Then close that window.\n"
        "4. Close eSheep and open it again, then press the button once more.\n"
        "Prefer a download? Get it from %2")
        .arg(installCommand(), installPage());
}

QString KiroRunner::stripAnsi(const QString &text)
{
    static const QRegularExpression csi(QStringLiteral("\x1B\\[[0-9;?]*[ -/]*[@-~]"));
    static const QRegularExpression osc(QStringLiteral("\x1B\\][^\x07\x1B]*(\x07|\x1B\\\\)"));
    QString out = text;
    out.remove(osc);
    out.remove(csi);
    out.remove(QLatin1Char('\r'));
    return out;
}

KiroRunner::Reply KiroRunner::parseReply(const QString &textIn)
{
    Reply r;
    const QString text = stripAnsi(textIn);
    static const QRegularExpression begin(QStringLiteral("^[ \\t]*BEGIN RULES[ \\t]*$"),
                                          QRegularExpression::MultilineOption);
    static const QRegularExpression end(QStringLiteral("^[ \\t]*END RULES[ \\t]*$"),
                                        QRegularExpression::MultilineOption);
    const QRegularExpressionMatch b = begin.match(text);
    if (!b.hasMatch()) {
        r.explanation = text.trimmed().left(maxExplanationChars);
        r.problem = QStringLiteral("Kiro answered, but without a list of rules I could use.");
        return r;
    }
    r.explanation = text.left(b.capturedStart()).trimmed().left(maxExplanationChars);
    const int bodyStart = b.capturedEnd();
    const QRegularExpressionMatch e = end.match(text, bodyStart);
    if (!e.hasMatch()) {
        r.problem = QStringLiteral("Kiro's list of rules was cut off, so I didn't use it.");
        return r;
    }
    QString body = text.mid(bodyStart, e.capturedStart() - bodyStart);
    // Drop Markdown code fences if Kiro added them.
    QStringList lines;
    for (const QString &line : body.split(QLatin1Char('\n'))) {
        if (!line.trimmed().startsWith(QLatin1String("```"))) {
            lines << line;
        }
    }
    body = lines.join(QLatin1Char('\n')).trimmed();

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(body.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        r.problem = QStringLiteral("Kiro's rules weren't in a form I can read, so I didn't use them.");
        return r;
    }
    const QJsonValue rules = doc.object().value(QStringLiteral("rules"));
    if (rules.isArray() && rules.toArray().isEmpty()) {
        return r; // Kiro had nothing to suggest
    }
    r.rulesJson = doc.toJson(QJsonDocument::Compact);
    r.hasRules = true;
    return r;
}

void KiroRunner::set(State state, const QString &message)
{
    const bool changed = state != m_state || message != m_message;
    m_state = state;
    m_message = message;
    if (changed) {
        emit stateChanged();
    }
}

bool KiroRunner::ask(const QString &prompt, const QString &workDir)
{
    if (running()) {
        return false;
    }
    const QString program = m_program.isEmpty() ? findProgram() : m_program;
    if (program.isEmpty() || !QFileInfo::exists(program)) {
        set(State::NotInstalled, installHelp());
        emit finished(false);
        return false;
    }
    if (!QDir().mkpath(workDir)) {
        set(State::Failed, QStringLiteral("I couldn't make a folder to run Kiro in."));
        emit finished(false);
        return false;
    }
    m_prompt = prompt;
    m_raw.clear();
    m_err.clear();
    m_output.clear();
    m_cancelled = false;
    m_timedOut = false;
    m_failedToStart = false;

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("NO_COLOR"), QStringLiteral("1"));
    env.insert(QStringLiteral("TERM"), QStringLiteral("dumb"));
    m_process.setProcessEnvironment(env);
    m_process.setWorkingDirectory(workDir);
    m_process.setProgram(program);
    m_process.setArguments(arguments());

    set(State::Starting, QStringLiteral("Kiro is opening now..."));
    m_timer.start(m_timeoutMs);
    m_process.start();
    return true;
}

void KiroRunner::onStarted()
{
    set(State::Working, QStringLiteral("Kiro is open now. It's reading my notes and thinking..."));
    m_process.write(m_prompt.toUtf8());
    m_process.closeWriteChannel();
    m_prompt.clear();
}

void KiroRunner::cancel()
{
    if (!running()) {
        return;
    }
    m_cancelled = true;
    m_timer.stop();
    m_process.kill();
}

void KiroRunner::onTimeout()
{
    if (!running()) {
        return;
    }
    m_timedOut = true;
    m_process.kill();
}

void KiroRunner::onErrorOccurred(QProcess::ProcessError error)
{
    if (error == QProcess::FailedToStart) {
        m_failedToStart = true;
        m_timer.stop();
        if (QFileInfo::exists(m_process.program())) {
            set(State::Failed, QStringLiteral("I found Kiro but couldn't start it. Try running kiro-cli --version in PowerShell."));
        } else {
            set(State::NotInstalled, installHelp());
        }
        emit finished(false);
    }
}

QString KiroRunner::failureMessage(int exitCode) const
{
    const QString err = stripAnsi(QString::fromUtf8(m_err));
    const QString all = (err + QLatin1Char(' ') + stripAnsi(QString::fromUtf8(m_raw))).toLower();
    if (all.contains(QLatin1String("log in")) || all.contains(QLatin1String("login"))
        || all.contains(QLatin1String("sign in")) || all.contains(QLatin1String("not authenticated"))
        || all.contains(QLatin1String("unauthenticated")) || all.contains(QLatin1String("credential"))) {
        return QStringLiteral(
            "Kiro needs you to sign in first. Open PowerShell, type kiro-cli login, press Enter, sign in "
            "in the browser, then try again.");
    }
    QString msg = QStringLiteral("Kiro couldn't answer this time (code %1).").arg(exitCode);
    const QString line = firstLine(err, 160);
    if (!line.isEmpty()) {
        msg += QStringLiteral(" It said: ") + line;
    }
    return msg;
}

void KiroRunner::onFinished(int exitCode, QProcess::ExitStatus status)
{
    m_timer.stop();
    if (m_failedToStart) {
        return; // already reported
    }
    if (m_cancelled) {
        set(State::Idle, QString());
        emit finished(false);
        return;
    }
    if (m_timedOut) {
        set(State::Failed, QStringLiteral("Kiro took too long, so I stopped it. Please try again."));
        emit finished(false);
        return;
    }
    // Read anything still buffered.
    m_raw += m_process.readAllStandardOutput();
    m_err += m_process.readAllStandardError();
    if (status != QProcess::NormalExit || exitCode != 0) {
        set(State::Failed, failureMessage(exitCode));
        emit finished(false);
        return;
    }
    m_output = stripAnsi(QString::fromUtf8(m_raw)).trimmed();
    if (m_output.isEmpty()) {
        set(State::Failed, QStringLiteral("Kiro didn't say anything. Please try again."));
        emit finished(false);
        return;
    }
    set(State::Done, QStringLiteral("Kiro has answered."));
    emit finished(true);
}

} // namespace esheep
