#include "games_model.hpp"

#include "config_serializer.hpp"
#include "logger.hpp"
#include "run_record.hpp"

#include <QVariantList>
#include <QVariantMap>

using namespace vkBasalt;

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
            return QString::fromStdString(row.game ? game.name : row.programs.front().name);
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

void GamesModel::list()
{
    beginResetModel();
    games      = readGames(environment);
    runCommand = runCommandIsOnPath(environment);
    rows       = libraryRows(games.games, readRunRecords(runRecordsFolder(Logger::stateFolder())), profileOfEachProgram(ConfigSerializer::profileUsers()),
                             DEFAULT_PROFILE_NAME, BYPASS_PROFILE_NAME);
    endResetModel();
    emit listed();
}

void GamesModel::switchGame(int row, bool on)
{
    if (row < 0 || row >= rowCount())
        return;
    if (const LibraryRow& asked = rows[static_cast<size_t>(row)]; asked.game)
        apply({{asked.game->key, on}});
}

void GamesModel::switchEvery(bool on)
{
    std::vector<GameSwitch> switches;
    for (const Game& game : games.games)
        if (game.on != on)
            switches.push_back({game.key, on});
    if (!switches.empty())
        apply(switches);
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

void GamesModel::apply(const std::vector<GameSwitch>& switches)
{
    const GameSwitchResult result = switchGames(environment, switches);
    lastProblem                   = QString::fromStdString(result.problem);
    emit problemChanged();
    list();
}
