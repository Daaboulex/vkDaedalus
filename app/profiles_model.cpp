#include "profiles_model.hpp"

#include "config_serializer.hpp"
#include "file_text.hpp"
#include "profile_share.hpp"

#include <QFileInfo>

#include <cstdint>
#include <filesystem>

using namespace vkBasalt;

namespace
{
    constexpr std::uintmax_t largestProfileBytes = 1024 * 1024;
}

ProfilesModel::ProfilesModel(QObject* parent) : QAbstractListModel(parent)
{
    ConfigSerializer::moveOldConfigFolderOnce();
    ConfigSerializer::migrateToSharedProfilesOnce();
    list();
}

int ProfilesModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(profiles.size());
}

QVariant ProfilesModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    const Profile& profile = profiles[static_cast<size_t>(index.row())];
    switch (role)
    {
        case NameRole:
            return QString::fromStdString(profile.name);
        case ProgramsRole:
        {
            QStringList programs;
            for (const std::string& program : profile.programs)
                programs.append(QString::fromStdString(program));
            return programs;
        }
        case FixedRole:
            return profile.name == DEFAULT_PROFILE_NAME;
        default:
            return {};
    }
}

QHash<int, QByteArray> ProfilesModel::roleNames() const
{
    return {{NameRole, "name"}, {ProgramsRole, "programs"}, {FixedRole, "fixed"}};
}

QStringList ProfilesModel::names() const
{
    QStringList list;
    for (const Profile& profile : profiles)
        list.append(QString::fromStdString(profile.name));
    return list;
}

void ProfilesModel::list()
{
    beginResetModel();
    profiles.clear();
    const std::map<std::string, std::vector<std::string>> users = ConfigSerializer::profileUsers();
    for (const std::string& name : ConfigSerializer::listProfiles())
    {
        if (name == BYPASS_PROFILE_NAME)
            continue;
        Profile profile;
        profile.name = name;
        if (const auto found = users.find(name); found != users.end())
            profile.programs = found->second;
        profiles.push_back(std::move(profile));
    }
    endResetModel();
    emit listed();
}

QString ProfilesModel::nameProblem(const QString& name) const
{
    return QString::fromStdString(ConfigSerializer::profileNameProblem(name.toStdString()));
}

QString ProfilesModel::create(const QString& name, const QString& copyOf)
{
    const std::string problem = ConfigSerializer::createProfile(name.toStdString(), copyOf.toStdString());
    list();
    emit changed();
    return QString::fromStdString(problem);
}

QString ProfilesModel::rename(const QString& from, const QString& to)
{
    const std::string problem = ConfigSerializer::renameProfile(from.toStdString(), to.toStdString());
    list();
    emit changed();
    return QString::fromStdString(problem);
}

QString ProfilesModel::remove(const QString& name)
{
    const std::string problem = ConfigSerializer::deleteProfile(name.toStdString());
    list();
    emit changed();
    return QString::fromStdString(problem);
}

QString ProfilesModel::note() const
{
    return lastNote;
}

void ProfilesModel::say(const QString& what)
{
    lastNote = what;
    emit noteChanged();
}

void ProfilesModel::forgetNote()
{
    say({});
}

QString ProfilesModel::nameIn(const QUrl& file) const
{
    const QString     named = QFileInfo(file.toLocalFile()).completeBaseName();
    const QStringList taken = names();
    QString           free  = named;
    for (int next = 2; taken.contains(free); ++next)
        free = named + QLatin1Char(' ') + QString::number(next);
    return free;
}

QString ProfilesModel::share(const QString& name, const QUrl& file)
{
    const FileText profile = readFileText(ConfigSerializer::getProfilePath(name.toStdString()));
    if (!profile.problem.empty())
        return QString::fromStdString(profile.problem);

    const SharedProfile shared = profileForSharing(profile.text);
    WriteRules          rules;
    rules.followLinks = true;
    rules.writer      = "vkDaedalus";
    std::string problem;
    if (!replaceFileAtomically(file.toLocalFile().toStdString(), shared.text, "the exported profile", rules, problem))
        return QString::fromStdString(problem);

    QStringList files;
    for (const std::string& needed : shared.files)
        files.append(QString::fromStdString(needed));
    say(files.isEmpty() ? QStringLiteral("Exported %1.").arg(name)
                        : QStringLiteral("Exported %1. Whoever gets it needs these files: %2.").arg(name, files.join(QStringLiteral(", "))));
    return {};
}

QString ProfilesModel::receive(const QUrl& file, const QString& name)
{
    const std::string path = file.toLocalFile().toStdString();
    std::error_code   unreadable;
    const auto        size = std::filesystem::file_size(path, unreadable);
    if (unreadable)
        return QStringLiteral("%1 cannot be read: %2").arg(file.toLocalFile(), QString::fromStdString(unreadable.message()));
    if (size > largestProfileBytes)
        return QStringLiteral("%1 is larger than any profile, so it is not imported").arg(file.toLocalFile());
    const FileText shared = readFileText(path);
    if (!shared.problem.empty())
        return QString::fromStdString(shared.problem);
    if (shared.text.find('\0') != std::string::npos)
        return QStringLiteral("%1 is no text file, so it is no profile").arg(file.toLocalFile());

    const std::vector<std::string> folders  = ConfigSerializer::loadShaderManagerConfig().discoveredShaderPaths;
    const ReceivedProfile          received = profileFromSharing(shared.text, [&folders](const std::string& fileName) {
        for (const std::string& folder : folders)
            if (std::error_code missing; std::filesystem::is_regular_file(folder + "/" + fileName, missing))
                return folder + "/" + fileName;
        return std::string();
    });

    if (const std::string problem = ConfigSerializer::createProfile(name.toStdString(), ""); !problem.empty())
        return QString::fromStdString(problem);
    WriteRules rules;
    rules.writer = "vkDaedalus";
    std::string problem;
    const bool  written = replaceFileAtomically(ConfigSerializer::getProfilePath(name.toStdString()), received.text, "the imported profile", rules, problem);
    list();
    emit changed();
    if (!written)
        return QString::fromStdString(problem);

    QStringList missing;
    for (const std::string& absent : received.missing)
        missing.append(QString::fromStdString(absent));
    say(missing.isEmpty() ? QStringLiteral("Imported %1.").arg(name)
                          : QStringLiteral("Imported %1. These files it names are not in your shader folders: %2.").arg(name, missing.join(QStringLiteral(", "))));
    return {};
}
