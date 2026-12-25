#include "games_model.hpp"

#include "config_serializer.hpp"
#include "logger.hpp"
#include "run_record.hpp"

#include <QProcess>
#include <QStandardPaths>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>

using namespace vkBasalt;

namespace
{
    const std::string steam        = "Steam";
    const QString     steamCommand = QStringLiteral("steam");

    QString nameOf(const LibraryRow& row)
    {
        return QString::fromStdString(row.game ? row.game->name : row.programs.front().name);
    }

    std::string identityOf(const LibraryRow& row)
    {
        return row.game ? row.game->key : row.programs.front().name;
    }

    bool found(const LibraryRow& row, const QString& words)
    {
        if (nameOf(row).contains(words, Qt::CaseInsensitive))
            return true;
        return std::ranges::any_of(row.programs, [&](const LibraryProgram& program) {
            return QString::fromStdString(program.name).contains(words, Qt::CaseInsensitive);
        });
    }
}

GamesModel::GamesModel(GamesEnvironment environment, QObject* parent) : QAbstractListModel(parent), environment(std::move(environment))
{
    list();
}

int GamesModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(rows.size());
}

QVariant GamesModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const LibraryRow& row  = rows[static_cast<size_t>(index.row())];
    const Game        game = row.game.value_or(Game{});
    switch (role)
    {
        case KeyRole:
            return QString::fromStdString(game.key);
        case NameRole:
            return nameOf(row);
        case LauncherRole:
            return QString::fromStdString(game.launcher);
        case OnRole:
            return game.on;
        case LaunchOptionsRole:
            return QString::fromStdString(game.launchOptions);
        case LauncherRunsRole:
            return game.launcherRuns;
        case IsGameRole:
            return row.game.has_value();
        case ProgramsRole:
        {
            QVariantList programs;
            for (const LibraryProgram& program : row.programs)
                programs.append(QVariantMap{
                    {QStringLiteral("name"), QString::fromStdString(program.name)},
                    {QStringLiteral("window"), program.window ? QString::fromStdString(windowSystemName(*program.window)) : QString()},
                    {QStringLiteral("profile"), QString::fromStdString(program.profile)},
                    {QStringLiteral("leftOut"), program.leftOut},
                });
            return programs;
        }
        default:
            return {};
    }
}

QHash<int, QByteArray> GamesModel::roleNames() const
{
    return {{KeyRole, "key"},
            {NameRole, "name"},
            {LauncherRole, "launcher"},
            {OnRole, "on"},
            {LaunchOptionsRole, "launchOptions"},
            {LauncherRunsRole, "launcherRuns"},
            {IsGameRole, "isGame"},
            {ProgramsRole, "programs"}};
}

QStringList GamesModel::notes() const
{
    QStringList list;
    for (const std::string& note : games.notes)
        list.append(QString::fromStdString(note));
    return list;
}

bool GamesModel::runCommandFound() const
{
    return runCommand;
}

int GamesModel::count() const
{
    return rowCount();
}

bool GamesModel::gamesFound() const
{
    return !games.games.empty();
}

bool GamesModel::everOn() const
{
    return std::ranges::any_of(library, [](const LibraryRow& row) { return !row.programs.empty() || row.game->on; });
}

int GamesModel::canSwitchOn() const
{
    return runCommand ? switchable(true) : 0;
}

int GamesModel::canSwitchOff() const
{
    return switchable(false);
}

int GamesModel::switchable(bool on) const
{
    return static_cast<int>(std::ranges::count_if(games.games, [on](const Game& game) { return game.on != on && !game.launcherRuns; }));
}

QStringList GamesModel::runningLaunchers() const
{
    QStringList launchers;
    for (const Game& game : games.games)
        if (game.launcherRuns && !launchers.contains(QString::fromStdString(game.launcher)))
            launchers.append(QString::fromStdString(game.launcher));
    return launchers;
}

QString GamesModel::problem() const
{
    return lastProblem;
}

QString GamesModel::search() const
{
    return searched;
}

void GamesModel::setSearch(const QString& words)
{
    if (words == searched)
        return;
    searched = words;
    show();
}

void GamesModel::list()
{
    games      = readGames(environment);
    runCommand = runCommandIsOnPath(environment);
    library    = libraryRows(games.games, readRunRecords(runRecordsFolder(Logger::stateFolder())), profileOfEachProgram(ConfigSerializer::profileUsers()),
                             DEFAULT_PROFILE_NAME, BYPASS_PROFILE_NAME);
    show();
}

void GamesModel::show()
{
    std::vector<LibraryRow> fresh;
    std::ranges::copy_if(library, std::back_inserter(fresh), [this](const LibraryRow& row) { return found(row, searched.trimmed()); });
    if (std::ranges::equal(fresh, rows, {}, identityOf, identityOf))
    {
        for (size_t row = 0; row < fresh.size(); ++row)
            if (fresh[row] != rows[row])
            {
                rows[row] = std::move(fresh[row]);
                emit dataChanged(index(static_cast<int>(row)), index(static_cast<int>(row)));
            }
    }
    else
    {
        beginResetModel();
        rows = std::move(fresh);
        endResetModel();
    }
    emit listed();
}

void GamesModel::switchGames(const QStringList& keys, bool on)
{
    std::vector<GameSwitch> switches;
    for (const QString& key : keys)
        switches.push_back({key.toStdString(), on});
    apply(switches);
}

void GamesModel::switchEvery(bool on)
{
    std::vector<GameSwitch> switches;
    QStringList             keys;
    for (const Game& game : games.games)
        if (game.on != on && !game.launcherRuns)
        {
            switches.push_back({game.key, on});
            keys.append(QString::fromStdString(game.key));
        }
    if (!switches.empty() && apply(switches))
        emit everySwitched(keys, on);
}

bool GamesModel::canClose(const QString& launcher) const
{
    return launcher.toStdString() == steam && !QStandardPaths::findExecutable(steamCommand).isEmpty();
}

void GamesModel::close(const QString& launcher)
{
    if (canClose(launcher))
        QProcess::startDetached(steamCommand, {QStringLiteral("-shutdown")});
}

void GamesModel::runProfile(const QString& program, const QString& profile)
{
    if (!ConfigSerializer::setActiveProfile(program.toStdString(), profile.toStdString()))
    {
        lastProblem = QStringLiteral("configs/.active_profiles could not be written, so %1 keeps its profile").arg(program);
        emit problemChanged();
    }
    list();
    emit profileRun();
}

void GamesModel::forgetProblem()
{
    lastProblem.clear();
    emit problemChanged();
}

bool GamesModel::apply(const std::vector<GameSwitch>& switches)
{
    const GameSwitchResult result = vkBasalt::switchGames(environment, switches);
    lastProblem                   = QString::fromStdString(result.problem);
    emit problemChanged();
    list();
    return result.problem.empty();
}
