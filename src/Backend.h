#pragma once

#include "security/PermissionPolicy.h"

#include <QObject>
#include <QString>
#include <QSet>
#include <QStringList>
#include <QThread>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace esheep {
class BackgroundService;
class Database;
class FileWorker;
class KiroRunner;
}

// Application backend for the eSheep desktop pet.
//
// It receives the sheep's QML signals, can push a completion notification back
// to the sheep via taskFinished(), owns the permission level ("charm"), and
// provides the data the Shepard, Notebook and Ledger windows show
// (docs/UI_INTEGRATION.md section 5.1). Rules live in core classes
// (PermissionPolicy, UiSettings, views); this class only holds state and tells
// QML when it changes.
class Backend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString charm READ charm NOTIFY charmChanged)
    Q_PROPERTY(QStringList charmLevels READ charmLevels CONSTANT)

    // ---- data from the database ----
    Q_PROPERTY(QVariantList learnedPatterns READ learnedPatterns NOTIFY memoryChanged)
    Q_PROPERTY(double learningConfidence READ learningConfidence NOTIFY memoryChanged)
    Q_PROPERTY(int patternsThisWeek READ patternsThisWeek NOTIFY memoryChanged)
    Q_PROPERTY(QVariantList activityLog READ activityLog NOTIFY memoryChanged)
    Q_PROPERTY(QVariantList recentActions READ recentActions NOTIFY memoryChanged)
    Q_PROPERTY(QVariantList ledgerHistory READ ledgerHistory NOTIFY memoryChanged)

    // ---- files (scanned on a worker thread, see core/FileWorker) ----
    Q_PROPERTY(QVariantList toTidy READ toTidy NOTIFY filesChanged)
    Q_PROPERTY(QVariantList duplicates READ duplicates NOTIFY filesChanged)
    // Files directly in a watched folder that no pattern covers yet:
    // [{ id, path, name, type, folder, folderPath }]
    Q_PROPERTY(QVariantList looseFiles READ looseFiles NOTIFY filesChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY filesChanged)
    Q_PROPERTY(QString filesMessage READ filesMessage NOTIFY filesChanged)
    // True while "Never read file contents" is on: no file is hashed.
    Q_PROPERTY(bool duplicateCheckOff READ duplicateCheckOff NOTIFY settingsChanged)

    // ---- learning (Phase 5) ----
    // [{ id, kind, detail, count, when }], most recent first.
    Q_PROPERTY(QVariantList gapLog READ gapLog NOTIFY memoryChanged)
    // The learning map (intelligence/LearningGraph): { nodes, edges, truncated }.
    Q_PROPERTY(QVariantMap learningGraph READ learningGraph NOTIFY memoryChanged)
    // { state: "none" | "checking" | "ready" | "rejected", errors: [string],
    //   names: [string], ruleCount, matches }
    Q_PROPERTY(QVariantMap pendingImport READ pendingImport NOTIFY importChanged)
    // The last note from search, import, handoff or automation, for the
    // Intelligence page.
    Q_PROPERTY(QString learningMessage READ learningMessage NOTIFY importChanged)
    // Asking Kiro CLI for sorting rules (core/KiroRunner):
    // { state: "idle" | "starting" | "working" | "done" | "failed" | "notInstalled" | "blocked",
    //   message, explanation, ruleCount, installCommand, installPage }
    Q_PROPERTY(QVariantMap kiro READ kiro NOTIFY kiroChanged)

    // ---- security and system monitors (filled by each scan) ----
    // [{ id, path, name, reason, detail, severity, key }]
    Q_PROPERTY(QVariantList flaggedItems READ flaggedItems NOTIFY filesChanged)
    Q_PROPERTY(QVariantList statusRows READ statusRows NOTIFY filesChanged)
    Q_PROPERTY(QVariantList storageBreakdown READ storageBreakdown NOTIFY filesChanged)
    Q_PROPERTY(QVariantList healthNotes READ healthNotes NOTIFY filesChanged)
    // [{ name, command, scope }], read from the Windows "Run" keys; never changed.
    Q_PROPERTY(QVariantList startupApps READ startupApps NOTIFY filesChanged)
    Q_PROPERTY(int healthScore READ healthScore NOTIFY filesChanged) // -1 = not checked yet
    // { freeText, usedText, usedFraction }; empty = not checked yet
    Q_PROPERTY(QVariantMap storage READ storage NOTIFY filesChanged)
    // ---- Home, built from the above and the database ----
    // [{ text, tone, page }]: page is a Shepard page number, or -2 for the Notebook.
    Q_PROPERTY(QVariantList suggestions READ suggestions NOTIFY filesChanged)
    Q_PROPERTY(QVariantList noticed READ noticed NOTIFY filesChanged)         // [string]
    Q_PROPERTY(QVariantList activitySummary READ activitySummary NOTIFY memoryChanged) // [string], last 24 hours

    // ---- settings (see core/UiSettings) ----
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList watchedFolders READ watchedFolders NOTIFY settingsChanged)

public:
    // database may be null or closed; everything then starts from defaults and
    // changes last only for this session.
    explicit Backend(esheep::Database *database = nullptr, QObject *parent = nullptr);
    ~Backend() override;

    QString charm() const;
    QStringList charmLevels() const;

    // Accepts only the four level strings. Returns false and changes nothing
    // for anything else.
    Q_INVOKABLE bool setCharm(const QString &level);

    QVariantList learnedPatterns() const { return m_learnedPatterns; }
    double learningConfidence() const { return m_learningConfidence; }
    int patternsThisWeek() const { return m_patternsThisWeek; }
    QVariantList activityLog() const { return m_activityLog; }
    QVariantList recentActions() const { return m_recentActions; }
    QVariantList ledgerHistory() const { return m_ledgerHistory; }
    QVariantList flaggedItems() const { return m_flaggedItems; }
    QVariantList statusRows() const { return m_statusRows; }
    QVariantList storageBreakdown() const { return m_storageBreakdown; }
    QVariantList healthNotes() const { return m_healthNotes; }
    QVariantList startupApps() const { return m_startupApps; }
    int healthScore() const { return m_healthScore; }
    QVariantMap storage() const { return m_storage; }
    QVariantList suggestions() const { return m_suggestions; }
    QVariantList noticed() const { return m_noticed; }
    QVariantList activitySummary() const { return m_activitySummary; }

    // "Let me help": what needs the user most right now, best first
    // (core/HelpOptions): [{ key, kind, text, tone, page, index }]. Built
    // from the latest scan, so calling it again re-checks an item.
    Q_INVOKABLE QVariantList helpOptions() const;

    // "Leave it": hides that warning, and remembers the answer.
    Q_INVOKABLE bool dismissFlag(int index);
    // "Set aside": moves a flagged file into the review folder (FileOrganizer,
    // at the current permission level). It can be undone like any move.
    Q_INVOKABLE bool setAsideFlag(int index);

    QVariantList toTidy() const { return m_toTidy; }
    QVariantList looseFiles() const { return m_looseFiles; }
    QVariantList duplicates() const;
    bool scanning() const { return m_busy; }
    // The last move or undo problem if there is one, otherwise the last scan note.
    QString filesMessage() const { return m_actionMessage.isEmpty() ? m_scanMessage : m_actionMessage; }
    bool duplicateCheckOff() const;

    QVariantMap settings() const { return m_settings; }
    QVariantList watchedFolders() const;

    // Validates and stores one setting (UiSettings). Returns false and changes
    // nothing for unknown keys or invalid values.
    Q_INVOKABLE bool setSetting(const QString &key, const QVariant &value);
    Q_INVOKABLE bool addWatchedFolder(const QString &path);
    Q_INVOKABLE bool removeWatchedFolder(const QString &path);

    // "That's right": flips the pattern's confirmed flag.
    Q_INVOKABLE bool confirmPattern(qint64 id);
    // "Forget": deletes one pattern.
    Q_INVOKABLE bool forgetPattern(qint64 id);
    // "Forget everything": clears patterns, preferences and behaviour events.
    Q_INVOKABLE bool forgetEverything();

    // ---- files: all run on the worker thread; results arrive later ----
    // Looks through the watched folders again.
    Q_INVOKABLE void rescan();
    // "Tidy": moves one Ready-to-tidy group to its destination.
    Q_INVOKABLE bool tidyGroup(int index);
    // "Set aside": moves a duplicate's extra copies to the review folder.
    Q_INVOKABLE bool setAsideDuplicates(int index);
    // "Keep both": hides that duplicate for this session.
    Q_INVOKABLE bool keepBoth(int index);
    // "Undo": moves a completed move back.
    Q_INVOKABLE bool undoAction(qint64 id);
    // "Put it in…": moves one loose file into folder (a path or file: URL),
    // which must be an existing folder inside a watched folder and not the
    // review folder. The move goes through FileOrganizer at the current level.
    // While "learn from moves" is on, a successful move teaches a pattern
    // (type, source, destination) that starts with this move as one accept.
    Q_INVOKABLE bool moveLooseFile(int index, const QString &folder);
    // "Edit" on a pattern: a new file type and destination folder. The type
    // is normalised (trim, lower case, no leading dot, 1-20 letters or
    // digits); the folder must exist inside a watched folder and not be the
    // review folder. Accepts, total and occurrences are kept. Any automation
    // grant is revoked, so the edited rule only asks until allowed again.
    // Returns false and sets learningMessage on failure.
    Q_INVOKABLE bool setPatternRule(qint64 id, const QString &fileType, const QString &folder);

    // ---- learning ----
    QVariantList gapLog() const { return m_gapLog; }
    QVariantMap learningGraph() const { return m_learningGraph; }
    QVariantMap pendingImport() const { return m_pendingImport; }
    QString learningMessage() const { return m_learningMessage; }

    // "Not there": the Ready-to-tidy group is wrong. Records a rejected
    // verdict (a correction) for its pattern and hides the group.
    Q_INVOKABLE bool notThere(int index);
    // Keyword search over activity, patterns, preferences and gaps.
    // [{ kind, text, when }]
    Q_INVOKABLE QVariantList search(const QString &query) const;
    // Starts checking a JSON rules file (a path or a file: URL) on the worker:
    // validate, practise in an empty temporary folder, count matches.
    // Nothing is learned until approveImport().
    Q_INVOKABLE bool importRules(const QString &pathOrUrl);
    // Adds the checked rules as patterns (each starts at "ask").
    Q_INVOKABLE bool approveImport();
    Q_INVOKABLE void cancelImport();
    // ---- asking Kiro ----
    QVariantMap kiro() const { return m_kiroInfo; }
    // Starts Kiro CLI (headless, no tools) with what I have learned and asks for
    // sorting rules. Refused while "Keep everything on this machine" is on.
    // Kiro's rules go through the same check, practice run and approval as an
    // imported file; nothing is learned until approveImport().
    Q_INVOKABLE bool askKiro();
    Q_INVOKABLE void cancelKiro();
    // For tests: run this program instead of looking for kiro-cli on PATH.
    void setKiroProgram(const QString &path);
    // Writes the Markdown handoff next to the database. Returns its path, or
    // an empty string on failure.
    Q_INVOKABLE QString writeHandoff();
    // The handoff text, without writing it.
    Q_INVOKABLE QString handoffText() const;
    // "Let it act": grants MoveFile for one pattern. Only for patterns with a
    // score of 0.9 or more and 10 or more examples. The collar must still be
    // at Automate before anything moves on its own.
    Q_INVOKABLE bool allowAutomation(qint64 patternId);
    Q_INVOKABLE bool stopAutomation(qint64 patternId);

    // Re-reads the database into the model properties.
    Q_INVOKABLE void refresh();

    // Call this from any real work you add later (e.g. "folder tidied").
    Q_INVOKABLE void notifyTaskCompleted(const QString &summary);

signals:
    void taskFinished(const QString &summary);
    void charmChanged();
    void memoryChanged();
    void settingsChanged();
    void filesChanged();
    void importChanged();
    void kiroChanged();
    // Something the sheep should say in a speech bubble. kind is one of the
    // bubble kinds ("info", "happy", "curious", "concerned"). Not emitted
    // while speech bubbles are turned off.
    void petSay(const QString &text, const QString &kind);

public slots:
    void handleOpenShepard();
    void handleActivity();
    void handleSettings();
    void handleHelp();

private:
    void startDemoIfRequested();
    void startFileWorker();
    bool startJob(const QString &busyMessage);
    QStringList folders() const;
    void onScanFinished(const QVariantMap &result);
    void onMovesFinished(const QVariantMap &result);
    void onUndoFinished(const QVariantMap &result);
    void onImportChecked(const QVariantMap &result);
    void onKiroStateChanged();
    void onKiroFinished(bool ok);
    void setKiro(const QString &state, const QString &message, const QString &explanation = {}, int ruleCount = 0);
    bool databaseReady() const;
    void say(const QString &text, const QString &kind);
    void updateHome();
    // An existing folder inside a watched folder, not the review folder.
    bool checkDestination(const QString &folder, QString *canonical, QString *why) const;
    void setLearningMessage(const QString &text);

    esheep::Database *m_database;
    esheep::PermissionLevel m_level;
    QVariantMap m_settings;

    QVariantList m_learnedPatterns;
    double m_learningConfidence = 0.0;
    int m_patternsThisWeek = 0;
    QVariantList m_activityLog;
    QVariantList m_recentActions;
    QVariantList m_ledgerHistory;

    QThread m_fileThread;
    esheep::FileWorker *m_worker = nullptr; // lives on m_fileThread
    bool m_busy = false;
    bool m_rescanPending = false;
    QVariantList m_toTidy;
    QVariantList m_looseFiles;
    QVariantList m_allDuplicates;
    QSet<QString> m_keptBoth;               // "keep" paths hidden this session
    QString m_actionMessage; // from the last move or undo; kept across rescans
    QString m_scanMessage;   // from the last scan

    QVariantList m_flaggedItems;
    QVariantList m_statusRows;
    QVariantList m_storageBreakdown;
    QVariantList m_healthNotes;
    QVariantList m_startupApps;
    int m_healthScore = -1;
    QVariantMap m_storage;
    bool m_lowSpace = false;
    QVariantList m_suggestions;
    QVariantList m_noticed;
    QVariantList m_activitySummary;
    esheep::BackgroundService *m_background = nullptr;

    QVariantList m_gapLog;
    QVariantMap m_learningGraph;
    QVariantMap m_pendingImport{{QStringLiteral("state"), QStringLiteral("none")}};
    QVariantList m_pendingRules; // checked rules waiting for approval
    QString m_learningMessage;
    esheep::KiroRunner *m_kiro = nullptr;
    bool m_importFromKiro = false; // the pending import is Kiro's suggestion
    QVariantMap m_kiroInfo{{QStringLiteral("state"), QStringLiteral("idle")}};
};
