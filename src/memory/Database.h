#pragma once

#include "security/PermissionPolicy.h"

#include <QDateTime>
#include <QList>
#include <QSqlDatabase>
#include <QString>

#include <optional>

namespace esheep {

// ---- records ----------------------------------------------------------------
// Times are UTC. A default QDateTime() passed to a write means "now".

// A learned preference, for example category "destination", key "pdf",
// value "Documents".
struct Preference {
    qint64 id = -1;
    QString category;
    QString key;
    QString value;
    double confidence = 0.0; // 0..1
    QDateTime updatedAt;
};

// Something the user did that matters for learning. Only file types and
// folders are kept, never file contents (docs/SECURITY.md section 6).
struct BehaviourEvent {
    qint64 id = -1;
    QDateTime occurredAt;
    QString kind;              // for example "move", "rename", "correction"
    QString fileType;          // for example "pdf"
    QString sourceFolder;
    QString destinationFolder;
    QString detail;            // short note; must not contain file contents
};

// A recognised organisation habit: files of this type, from this folder,
// usually go to that folder.
struct FilePattern {
    qint64 id = -1;
    QString fileType;
    QString sourceFolder;
    QString destinationFolder;
    int occurrences = 1;
    double confidence = 0.0; // 0..1; the PreferenceEngine score
    bool confirmed = false;  // the user said "that's right"
    QDateTime lastSeen;
    int accepts = 0;         // user verdicts for (schema v3)
    int total = 0;           // all user verdicts (accepts + rejects)
};

// Something the sheep could not handle, grouped by kind and detail.
// Details hold types, folders and reasons, never file contents.
struct GapEntry {
    qint64 id = -1;
    QString kind;   // "no_rule", "blocked", "refused", "unreadable", "import_rejected"
    QString detail;
    int count = 0;
    QDateTime firstSeen;
    QDateTime lastSeen;
};

// One keyword-search hit.
struct SearchHit {
    QString kind;   // "activity", "pattern", "preference", "gap"
    qint64 id = -1;
    QString text;
    QDateTime when;
};

enum class ActionStatus { Proposed, Completed, Undone, Failed, Rejected };

// A proposed or completed action. For a move, sourcePath is where the file
// was and destinationPath is where it went; together they are the undo data.
struct ActionRecord {
    qint64 id = -1;
    QDateTime createdAt;
    QString kind;              // "move" for moves
    ActionStatus status = ActionStatus::Proposed;
    QString summary;           // plain words for the Activity page
    QString sourcePath;
    QString destinationPath;
    QDateTime completedAt;     // invalid if not completed
    QDateTime undoneAt;        // invalid if not undone
    qint64 patternId = -1;     // the pattern that suggested it, if any (schema v3)
};

// What undoing a completed move means: move the file from `from` back to `to`.
struct UndoMove {
    qint64 actionId = -1;
    QString from;
    QString to;
};

// An automation capability the user approved, for example MoveFile for the
// scope "pattern:12". The policy still makes the final decision
// (PermissionPolicy::decide).
struct PermissionGrant {
    qint64 id = -1;
    Action action = Action::ObserveFiles;
    QString scope;
    QDateTime grantedAt;
    QDateTime revokedAt;       // invalid while the grant is active
    bool isActive() const { return !revokedAt.isValid(); }
};

// ---- database -----------------------------------------------------------------

// The app's local SQLite database, through Qt's built-in QSQLITE driver.
// The schema is upgraded by numbered migration steps when a database is
// opened (see Database.cpp).
class Database {
public:
    // The schema version this build creates and understands.
    static constexpr int schemaVersion = 3;

    // Each Database uses its own named connection, so several can be open at
    // once (tests rely on this).
    explicit Database(const QString &connectionName = QStringLiteral("esheep"));
    ~Database();

    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    // Opens the database at path and migrates it to schemaVersion. An empty
    // path means esheep.sqlite in the user's app-data folder. Returns false
    // and sets lastError() on failure, including when the file was written by
    // a newer build (it is then left unchanged).
    bool open(const QString &path = {});
    void close();
    bool isOpen() const;

    QString path() const { return m_path; }
    QString lastError() const { return m_error; }

    // The underlying connection, for tests and later phases. Do not keep
    // copies past the life of this object.
    QSqlDatabase handle() const;

    // Version stored in the open database, or -1 if it cannot be read.
    int storedSchemaVersion() const;

    static QString defaultPath();

    // ---- settings ----
    // Reads a setting. *ok is false if the key is missing or the query fails.
    QString setting(const QString &key, bool *ok = nullptr) const;
    // Writes a setting, replacing any existing value.
    bool setSetting(const QString &key, const QString &value);

    // ---- preferences ----
    // Creates or replaces the preference with this category and key.
    // Returns its id, or -1 on failure.
    qint64 setPreference(const QString &category, const QString &key, const QString &value,
                         double confidence, const QDateTime &when = {});
    std::optional<Preference> preference(const QString &category, const QString &key) const;
    // All preferences, or only one category. Ordered by category, then key.
    QList<Preference> preferences(const QString &category = {}) const;
    bool removePreference(const QString &category, const QString &key);
    bool clearPreferences();

    // ---- behaviour events (append-only) ----
    qint64 addEvent(const BehaviourEvent &event);
    std::optional<BehaviourEvent> event(qint64 id) const;
    // Newest first. limit <= 0 means no limit; an invalid since means all.
    QList<BehaviourEvent> events(int limit = 0, const QDateTime &since = {}) const;
    bool removeEvent(qint64 id);
    bool clearEvents();

    // ---- file patterns ----
    // Records one more sighting: creates the pattern or adds 1 to its
    // occurrences and updates lastSeen. Returns its id, or -1 on failure.
    qint64 recordPattern(const QString &fileType, const QString &sourceFolder,
                         const QString &destinationFolder, const QDateTime &when = {});
    std::optional<FilePattern> pattern(qint64 id) const;
    // Most occurrences first.
    QList<FilePattern> patterns() const;
    bool updatePattern(qint64 id, double confidence, bool confirmed);
    // Changes a pattern's file type and destination folder, keeping accepts,
    // total, occurrences and confirmed. The caller validates both values.
    // Fails if the pattern does not exist or another pattern would match.
    bool updatePatternRule(qint64 id, const QString &fileType, const QString &destinationFolder);
    // Adds one user verdict and stores the new score as confidence, in one
    // statement. score is computed by the caller (PreferenceEngine).
    bool addPatternVerdict(qint64 id, bool accepted, double newScore);
    bool removePattern(qint64 id);
    bool clearPatterns();

    // ---- gap log ----
    // Adds one sighting of a gap; the same kind and detail share a row.
    bool noteGap(const QString &kind, const QString &detail, const QDateTime &when = {});
    // Most recent first. limit <= 0 means no limit.
    QList<GapEntry> gaps(int limit = 0) const;
    bool clearGaps();

    // ---- keyword search ----
    // Every keyword must match (AND), ignoring case; % and _ match literally.
    // Searches activity, patterns, preferences and the gap log. At most limit hits.
    QList<SearchHit> search(const QString &query, int limit = 50) const;

    // ---- action history ----
    // Records a move. Both paths must be non-empty. Returns its id, or -1.
    qint64 recordMove(const QString &summary, const QString &sourcePath,
                      const QString &destinationPath,
                      ActionStatus status = ActionStatus::Completed, const QDateTime &when = {},
                      qint64 patternId = -1);
    std::optional<ActionRecord> action(qint64 id) const;
    // Newest first. limit <= 0 means no limit.
    QList<ActionRecord> actions(int limit = 0) const;
    // Changes a proposed action's status (to Completed, Failed or Rejected).
    // Use markUndone() to undo; Undone is not accepted here.
    bool setActionStatus(qint64 id, ActionStatus status, const QDateTime &when = {});
    // Links an action to the pattern it taught or used. The pattern must exist.
    bool setActionPattern(qint64 actionId, qint64 patternId);
    // The reverse move for a completed move, or nothing.
    std::optional<UndoMove> undoMove(qint64 id) const;
    // Completed move -> Undone, once. Returns false otherwise.
    bool markUndone(qint64 id, const QDateTime &when = {});
    bool removeAction(qint64 id);

    // ---- permissions (approved capabilities) ----
    // Grants, or re-grants a revoked one. Returns its id, or -1.
    qint64 grantPermission(Action action, const QString &scope, const QDateTime &when = {});
    // True if an active grant exists. False for unknown actions or on error.
    bool isAuthorised(Action action, const QString &scope) const;
    QList<PermissionGrant> permissions() const;
    bool revokePermission(Action action, const QString &scope, const QDateTime &when = {});
    bool removePermission(qint64 id);

    static QString statusName(ActionStatus status);
    static std::optional<ActionStatus> statusFromName(const QString &name);

private:
    bool migrate();
    bool runStep(int version);
    bool requireOpen();
    bool exec(QSqlQuery &query);
    void fail(const QString &message);

    QString m_connection;
    QString m_path;
    QString m_error;
};

} // namespace esheep
