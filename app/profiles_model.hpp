#ifndef APP_PROFILES_MODEL_HPP_INCLUDED
#define APP_PROFILES_MODEL_HPP_INCLUDED

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <string>
#include <vector>

class ProfilesModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QStringList names READ names NOTIFY listed)
    Q_PROPERTY(QString note READ note NOTIFY noteChanged)

public:
    enum Role
    {
        NameRole = Qt::UserRole + 1,
        ProgramsRole,
        FixedRole,
    };

    explicit ProfilesModel(QObject* parent = nullptr);

    int                    rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant               data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QStringList names() const;
    QString     note() const;
public slots:
    void    list();
    QString nameProblem(const QString& name) const;
    QString create(const QString& name, const QString& copyOf);
    QString rename(const QString& from, const QString& to);
    QString remove(const QString& name);
    QString nameIn(const QUrl& file) const;
    QString share(const QString& name, const QUrl& file);
    QString receive(const QUrl& file, const QString& name);
    void    forgetNote();

signals:
    void listed();
    void changed();
    void noteChanged();

private:
    struct Profile
    {
        std::string              name;
        std::vector<std::string> programs;
    };

    void say(const QString& what);

    std::vector<Profile> profiles;
    QString              lastNote;
};

#endif
