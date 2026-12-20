/*
    SPDX-FileCopyrightText: 2019 Stefan Brüns <stefan.bruens@rwth-aachen.de>
    SPDX-FileCopyrightText: 2026 Méven Car <meven@kde.org>

    SPDX-License-Identifier: LGPL-2.1-or-later
*/

#ifndef ONDEMANDEXTRACTOR_H
#define ONDEMANDEXTRACTOR_H

#include <KFileMetaData/Properties>
#include <QProcess>
#include <QTimer>

#include <chrono>

namespace Baloo
{
namespace Private
{
/*
 * Extracts file metadata in a separate process, which serves every file queued with process().
 * The process gets one file at a time, so the queue can still be reordered.
 */
class OnDemandExtractor : public QObject
{
    Q_OBJECT

public:
    explicit OnDemandExtractor(QObject *parent = nullptr);
    ~OnDemandExtractor() override;

    // Queues the file; fileExtracted() follows once for it, unless it is cancelled.
    void process(const QString &filePath);

    // Moves these queued files to the front of the queue, in this order.
    void prioritize(const QStringList &filePaths);

    // Removes the file from the queue, unless the process already has it.
    void cancel(const QString &filePath);

    // Time a file may take before the process is restarted without it.
    void setTimeout(std::chrono::milliseconds timeout);

Q_SIGNALS:
    // The properties are empty when the extraction failed.
    void fileExtracted(const QString &filePath, const KFileMetaData::PropertyMultiMap &properties);

private:
    void startProcess(const QStringList &arguments);
    void sendNext();
    void readResults();
    void finishCurrentFile(const KFileMetaData::PropertyMultiMap &properties);
    void slotFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void slotErrorOccurred(QProcess::ProcessError error);
    void failAllFiles();

    QProcess m_process;
    // Files not sent to the process yet.
    QStringList m_queue;
    // The file that the process extracts, if m_busy.
    QString m_currentFile;
    bool m_busy = false;
    // A killed process stays Running until finished(), and must get no file.
    bool m_killing = false;
    // Counts the files sent, to see which process a failure belongs to.
    quint64 m_request = 0;
    QTimer m_timeout;
    bool m_cannotStart = false;
    // An older extractor without --batch gets one process per file.
    bool m_singleFileMode = false;
    qsizetype m_resultsFromProcess = 0;
};

} // namespace Private
} // namespace Baloo

#endif // ONDEMANDEXTRACTOR_H
