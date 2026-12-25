#ifndef APP_GAMES_MODEL_HPP_INCLUDED
#define APP_GAMES_MODEL_HPP_INCLUDED

#include "launchers/games.hpp"
#include "launchers/library.hpp"

#include <QAbstractListModel>
#include <QString>
#include <QStringList>

class GamesModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QStringList notes READ notes NOTIFY listed)
    Q_PROPERTY(bool runCommandFound READ runCommandFound NOTIFY listed)
    Q_PROPERTY(int count READ count NOTIFY listed)
    Q_PROPERTY(bool gamesFound READ gamesFound NOTIFY listed)
    Q_PROPERTY(bool everOn READ everOn NOTIFY listed)
    Q_PROPERTY(int canSwitchOn READ canSwitchOn NOTIFY listed)
    Q_PROPERTY(int canSwitchOff READ canSwitchOff NOTIFY listed)
    Q_PROPERTY(QStringList runningLaunchers READ runningLaunchers NOTIFY listed)
    Q_PROPERTY(QString problem READ problem NOTIFY problemChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY listed)

public:
    enum Role
    {
        KeyRole = Qt::UserRole + 1,
        NameRole,
        LauncherRole,
        OnRole,
        LaunchOptionsRole,
        LauncherRunsRole,
        IsGameRole,
        ProgramsRole,
    };

    explicit GamesModel(vkBasalt::GamesEnvironment environment, QObject* parent = nullptr);

    int                    rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant               data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QStringList notes() const;
    bool        runCommandFound() const;
    int         count() const;
    bool        gamesFound() const;
    bool        everOn() const;
    int         canSwitchOn() const;
    int         canSwitchOff() const;
    QStringList runningLaunchers() const;
    QString     problem() const;
    QString     search() const;
    void        setSearch(const QString& words);
public slots:
    void list();
    void switchGames(const QStringList& keys, bool on);
    void switchEvery(bool on);
    void runProfile(const QString& program, const QString& profile);
    void forgetProblem();
    bool canClose(const QString& launcher) const;
    void close(const QString& launcher);

signals:
    void listed();
    void profileRun();
    void problemChanged();
    void everySwitched(const QStringList& keys, bool on);

private:
    int  switchable(bool on) const;
    bool apply(const std::vector<vkBasalt::GameSwitch>& switches);
    void show();

    vkBasalt::GamesEnvironment        environment;
    vkBasalt::Games                   games;
    std::vector<vkBasalt::LibraryRow> library;
    std::vector<vkBasalt::LibraryRow> rows;
    bool                              runCommand = false;
    QString                           lastProblem;
    QString                           searched;
};

#endif
