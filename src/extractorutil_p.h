/*
    SPDX-FileCopyrightText: 2019 Stefan Brüns <stefan.bruens@rwth-aachen.de>

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include <KFileMetaData/Properties>
#include <QDataStream>

/*
 * The extractor process and its caller exchange the properties with these helpers.
 * Stream operators for the Property enum would only be found by templates in its namespace.
 */
static inline void writeProperties(QDataStream &stream, const KFileMetaData::PropertyMultiMap &properties)
{
    stream << static_cast<quint32>(properties.size());
    for (auto it = properties.cbegin(); it != properties.cend(); ++it) {
        stream << static_cast<quint16>(it.key()) << it.value();
    }
}

static inline KFileMetaData::PropertyMultiMap readProperties(QDataStream &stream)
{
    KFileMetaData::PropertyMultiMap properties;
    quint32 count = 0;
    stream >> count;
    for (quint32 i = 0; i < count && stream.status() == QDataStream::Ok; ++i) {
        quint16 property = 0;
        QVariant value;
        stream >> property >> value;
        properties.insert(properties.cend(), static_cast<KFileMetaData::Property::Property>(property), value);
    }
    return properties;
}
