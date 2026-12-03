#pragma once

#include <QString>
#include <QStringList>

namespace esheep {

class Database;

// The permission levels, shown in the UI as the collar "charm".
// Ordered from least to most trusted (docs/SECURITY.md section 3).
enum class PermissionLevel { Observe, Suggest, Approve, Automate };

// Everything the app may ask permission for.
enum class Action {
    ObserveFiles,        // read names and types in permitted folders
    ShowSuggestion,      // show a proposed action in the UI
    MoveFile,            // move or rename a file within permitted folders
    DeleteFile,          // delete, or move to the Recycle Bin
    RunProgram,          // open or run a downloaded file
    ChangeSystemSetting, // change startup apps or other system settings
};

enum class Decision {
    Deny,  // not allowed at this level
    Ask,   // allowed only with the user's approval, every time
    Allow, // allowed without asking
};

// The one place the permission rules live. Nothing else in the C++ code may
// keep its own list of levels or its own rules.
class PermissionPolicy {
public:
    static constexpr PermissionLevel defaultLevel = PermissionLevel::Observe;

    // Key under which the chosen level is stored in the settings table.
    static constexpr const char *settingKey = "permission_level";

    // authorisedBefore: the user has already approved this kind of action.
    // It only matters for MoveFile at Automate. Unknown actions are denied,
    // and an unknown level is treated as Observe.
    static Decision decide(PermissionLevel level, Action action, bool authorisedBefore = false);

    // The exact strings the UI uses: "observe", "suggest", "approve", "automate".
    static QString toString(PermissionLevel level);

    // Exact and case-sensitive. Anything else gives Observe and sets *ok to false.
    static PermissionLevel fromString(const QString &text, bool *ok = nullptr);

    // All level strings, from least to most trusted.
    static QStringList levelNames();

    // Stable names for actions, used when they are stored (for example in the
    // permissions table): "ObserveFiles", "ShowSuggestion", "MoveFile",
    // "DeleteFile", "RunProgram", "ChangeSystemSetting". An unknown action
    // gives an empty string.
    static QString actionName(Action action);

    // Exact and case-sensitive. Anything else sets *ok to false and returns
    // ObserveFiles; callers must check ok before using the result.
    static Action actionFromName(const QString &name, bool *ok = nullptr);
    // The stored level. Gives Observe if db is null or closed, the setting is
    // missing, the query fails, or the stored text is not a valid level.
    static PermissionLevel load(const Database *db);

    // Stores the level. Returns false if db is null or closed, or the write fails.
    static bool save(Database *db, PermissionLevel level);
};

} // namespace esheep
