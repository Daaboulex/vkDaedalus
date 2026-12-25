#ifndef APP_CHOICE_HPP_INCLUDED
#define APP_CHOICE_HPP_INCLUDED

#include <QString>
#include <QVariantMap>

inline QVariantMap choice(const QString& text, const QString& value)
{
    return {{QStringLiteral("text"), text}, {QStringLiteral("value"), value}};
}

#endif
