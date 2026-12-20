/*
    SPDX-FileCopyrightText: 2014 Vishesh Handa <me@vhanda.in>

    SPDX-License-Identifier: LGPL-2.1-or-later
*/

#include "filefetchjob.h"
#include "filemetadatautil_p.h"
#include "widgetsdebug.h"

#include <Baloo/File>
#include <QFileInfo>
#include <QTimer>

#include <KFileMetaData/UserMetaData>

using namespace Baloo;

FileFetchJob::FileFetchJob(const QStringList &urls, bool canEditAll, FileFetchJob::UseRealtimeIndexing useRealtime, QObject *parent)
    : KJob(parent)
    , m_urls(urls)
    , m_canEditAll(canEditAll)
    , m_useRealtime(useRealtime)
{
    connect(&m_extractor, &Private::OnDemandExtractor::fileExtracted, this, &FileFetchJob::slotFileExtracted);
}

void FileFetchJob::start()
{
    QTimer::singleShot(0, this, SLOT(doStart()));
}

void FileFetchJob::doStart()
{
    // A job killed before it started is deleted later.
    if (isFinished()) {
        return;
    }

    for (const QString &filePath : std::as_const(m_urls)) {
        KFileMetaData::PropertyMultiMap fileProperties;

        // UseRealtimeIndexing::Fallback: try DB first, then filesystem
        // UseRealtimeIndexing::Disabled: DB contents only
        // UseRealtimeIndexing::Only:     DB disabled, use filesystem
        if (m_useRealtime != UseRealtimeIndexing::Only) {
            Baloo::File file(filePath);
            file.load();
            fileProperties = file.properties();
            qCDebug(WIDGETS) << filePath << "DB properties:" << fileProperties;
        }
        const bool extract = fileProperties.empty() && m_useRealtime != UseRealtimeIndexing::Disabled;

        QVariantMap prop;
        KFileMetaData::UserMetaData umd(filePath);

        if (umd.isSupported()) {
            using Attribute = KFileMetaData::UserMetaData::Attribute;
            auto umdData = Baloo::Private::fetchUserMetaData(umd, Attribute::Tags | Attribute::Rating | Attribute::Comment | Attribute::OriginUrl);
            prop = Baloo::Private::convertUserMetaData(umdData);
        } else {
            m_canEditAll = false;
        }
        if (m_canEditAll) {
            m_canEditAll = QFileInfo(filePath).isWritable();
        }

        if (!extract) {
            prop.insert(Baloo::Private::toNamedVariantMap(fileProperties));
        }
        m_data << prop;

        if (extract) {
            m_extractedIndexes[filePath].append(m_data.size() - 1);
            ++m_extractionCount;
            m_extractor.process(filePath);
        }
    }

    if (m_extractionCount == 0) {
        emitResult();
    }
}

void FileFetchJob::slotFileExtracted(const QString &filePath, const KFileMetaData::PropertyMultiMap &properties)
{
    auto it = m_extractedIndexes.find(filePath);
    if (isFinished() || it == m_extractedIndexes.end()) {
        return;
    }
    const qsizetype index = it->takeFirst();
    if (it->isEmpty()) {
        m_extractedIndexes.erase(it);
    }
    qCDebug(WIDGETS) << filePath << "  properties:" << properties;
    m_data[index].insert(Baloo::Private::toNamedVariantMap(properties));

    if (--m_extractionCount == 0) {
        emitResult();
    }
}

bool FileFetchJob::doKill()
{
    // Deleting the job stops the extractor process.
    return true;
}

QList<QVariantMap> Baloo::FileFetchJob::data() const
{
    return m_data;
}

bool FileFetchJob::canEditAll() const
{
    return m_canEditAll;
}

#include "moc_filefetchjob.cpp"
