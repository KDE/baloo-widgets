/*
    SPDX-FileCopyrightText: 2014 Vishesh Handa <me@vhanda.in>

    SPDX-License-Identifier: LGPL-2.1-or-later
*/

#ifndef BALOO_FILEFETCHJOB_H
#define BALOO_FILEFETCHJOB_H

#include "ondemandextractor.h"
#include <KJob>
#include <QHash>
#include <QVariantMap>

namespace Baloo
{
class FileFetchJob : public KJob
{
    Q_OBJECT
public:
    enum class UseRealtimeIndexing : char {
        Disabled = 0,
        Only,
        Fallback,
    };
    explicit FileFetchJob(const QStringList &urls, bool canEditAll, UseRealtimeIndexing useRealtime, QObject *parent = nullptr);

    QList<QVariantMap> data() const;
    bool canEditAll() const;

    void start() override;

protected:
    bool doKill() override;

private Q_SLOTS:
    void doStart();

private:
    void slotFileExtracted(const QString &filePath, const KFileMetaData::PropertyMultiMap &properties);

private:
    QStringList m_urls;
    QList<QVariantMap> m_data;
    bool m_canEditAll;
    UseRealtimeIndexing m_useRealtime;
    // Indexes in m_data of the files that the extractor has not reported yet.
    QHash<QString, QList<qsizetype>> m_extractedIndexes;
    qsizetype m_extractionCount = 0;
    Private::OnDemandExtractor m_extractor;
};
}

#endif // BALOO_FILEFETCHJOB_H
