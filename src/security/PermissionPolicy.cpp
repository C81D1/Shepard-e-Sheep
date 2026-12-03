#include "security/PermissionPolicy.h"

#include "memory/Database.h"

namespace esheep {

namespace {

const QStringList &names()
{
    static const QStringList list{
        QStringLiteral("observe"),
        QStringLiteral("suggest"),
        QStringLiteral("approve"),
        QStringLiteral("automate"),
    };
    return list;
}

const QStringList &actionNames()
{
    // Same order as the Action enum.
    static const QStringList list{
        QStringLiteral("ObserveFiles"),
        QStringLiteral("ShowSuggestion"),
        QStringLiteral("MoveFile"),
        QStringLiteral("DeleteFile"),
        QStringLiteral("RunProgram"),
        QStringLiteral("ChangeSystemSetting"),
    };
    return list;
}

bool isKnownLevel(PermissionLevel level)
{
    const int value = static_cast<int>(level);
    return value >= 0 && value < int(names().size());
}

} // namespace

Decision PermissionPolicy::decide(PermissionLevel level, Action action, bool authorisedBefore)
{
    if (!isKnownLevel(level)) {
        level = defaultLevel;
    }

    // One case per action and no default, so the compiler warns (-Wswitch)
    // if an action is added without a rule.
    switch (action) {
    case Action::ObserveFiles:
        return Decision::Allow;

    case Action::ShowSuggestion:
        return level == PermissionLevel::Observe ? Decision::Deny : Decision::Allow;

    case Action::MoveFile:
        if (level == PermissionLevel::Automate) {
            return authorisedBefore ? Decision::Allow : Decision::Ask;
        }
        return level == PermissionLevel::Approve ? Decision::Ask : Decision::Deny;

    case Action::DeleteFile:
        // Never without approval, whatever the level.
        return (level == PermissionLevel::Approve || level == PermissionLevel::Automate)
                   ? Decision::Ask
                   : Decision::Deny;

    case Action::RunProgram:
    case Action::ChangeSystemSetting:
        // Denied at every level until a feature needs them.
        return Decision::Deny;
    }

    // Any value outside the enum.
    return Decision::Deny;
}

QString PermissionPolicy::toString(PermissionLevel level)
{
    if (!isKnownLevel(level)) {
        level = defaultLevel;
    }
    return names().at(static_cast<int>(level));
}

PermissionLevel PermissionPolicy::fromString(const QString &text, bool *ok)
{
    const qsizetype index = names().indexOf(text);
    if (ok) {
        *ok = index >= 0;
    }
    return index >= 0 ? static_cast<PermissionLevel>(index) : defaultLevel;
}

QStringList PermissionPolicy::levelNames()
{
    return names();
}

QString PermissionPolicy::actionName(Action action)
{
    const int value = static_cast<int>(action);
    if (value < 0 || value >= int(actionNames().size())) {
        return {};
    }
    return actionNames().at(value);
}

Action PermissionPolicy::actionFromName(const QString &name, bool *ok)
{
    const qsizetype index = actionNames().indexOf(name);
    if (ok) {
        *ok = index >= 0;
    }
    return index >= 0 ? static_cast<Action>(index) : Action::ObserveFiles;
}

PermissionLevel PermissionPolicy::load(const Database *db)
{
    if (!db || !db->isOpen()) {
        return defaultLevel;
    }
    bool found = false;
    const QString stored = db->setting(QString::fromLatin1(settingKey), &found);
    if (!found) {
        return defaultLevel;
    }
    return fromString(stored);
}

bool PermissionPolicy::save(Database *db, PermissionLevel level)
{
    if (!db || !db->isOpen()) {
        return false;
    }
    return db->setSetting(QString::fromLatin1(settingKey), toString(level));
}

} // namespace esheep
