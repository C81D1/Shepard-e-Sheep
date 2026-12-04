#pragma once

#include <QByteArray>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace esheep {

// Starts Kiro CLI in its headless mode, sends it one prompt on standard input
// and collects the answer. Nothing here changes a file in the user's folders.
//
//   kiro-cli chat --v3 --no-interactive      (prompt on stdin)
//
// No --trust-tools or --trust-all-tools is passed, so a headless Kiro cannot
// run any tool: it can only answer in text. The caller puts everything Kiro
// needs into the prompt.
//
// The program is found on PATH. It is never downloaded or installed by this
// class; when it is missing the state is NotInstalled and installHelp() says
// how to install it.
class KiroRunner : public QObject
{
    Q_OBJECT
public:
    enum class State { Idle, Starting, Working, Done, Failed, NotInstalled };
    Q_ENUM(State)

    static constexpr int defaultTimeoutMs = 180000;
    static constexpr int maxOutputBytes = 512 * 1024;

    explicit KiroRunner(QObject *parent = nullptr);
    ~KiroRunner() override;

    // ---- facts about the CLI ----
    static QString programName();     // "kiro-cli"
    static QString findProgram();     // full path from PATH, or empty
    static QStringList arguments();   // chat --v3 --no-interactive
    static QString installCommand();  // the PowerShell line from Kiro's install guide
    static QString installPage();     // https://kiro.dev/downloads/
    // Plain steps for someone who has never used a terminal.
    static QString installHelp();

    // ---- reading an answer ----
    // Removes terminal colour and cursor codes.
    static QString stripAnsi(const QString &text);

    struct Reply {
        QString explanation;    // the plain-words part, before the rules
        QByteArray rulesJson;   // compact JSON; empty when there are no rules
        bool hasRules = false;  // at least one rule
        QString problem;        // why no usable rules, in plain words; empty if simply none
    };
    // Splits an answer at the lines "BEGIN RULES" and "END RULES".
    static Reply parseReply(const QString &text);

    // ---- running ----
    // For tests: use this program instead of looking on PATH.
    void setProgram(const QString &path) { m_program = path; }
    void setTimeoutMs(int ms) { m_timeoutMs = ms; }

    // Starts a run in workDir (created if needed). Returns false if one is
    // already running or Kiro is not installed (state NotInstalled).
    bool ask(const QString &prompt, const QString &workDir);
    // Stops a run. The state goes back to Idle.
    void cancel();

    State state() const { return m_state; }
    // What to tell the user right now, in plain words.
    QString message() const { return m_message; }
    // The whole answer once the state is Done.
    QString output() const { return m_output; }
    bool running() const { return m_state == State::Starting || m_state == State::Working; }

signals:
    void stateChanged();
    // ok is true when the state became Done.
    void finished(bool ok);

private:
    void set(State state, const QString &message);
    void onStarted();
    void onFinished(int exitCode, QProcess::ExitStatus status);
    void onErrorOccurred(QProcess::ProcessError error);
    void onTimeout();
    QString failureMessage(int exitCode) const;

    QProcess m_process;
    QTimer m_timer;
    QString m_program;
    QString m_prompt;
    QString m_message;
    QString m_output;
    QByteArray m_raw;
    QByteArray m_err;
    State m_state = State::Idle;
    int m_timeoutMs = defaultTimeoutMs;
    bool m_cancelled = false;
    bool m_timedOut = false;
    bool m_failedToStart = false;
};

} // namespace esheep
