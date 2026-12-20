/*
    SPDX-FileCopyrightText: 2019 Stefan Brüns <stefan.bruens@rwth-aachen.de>
    SPDX-FileCopyrightText: 2026 Méven Car <meven@kde.org>

    SPDX-License-Identifier: LGPL-2.1-or-later
*/

#include "ondemandextractor.h"
#include "extractorutil_p.h"
#include "widgetsdebug.h"

#include <QDataStream>
#include <QStandardPaths>

using namespace std::chrono_literals;

namespace Baloo
{
namespace Private
{
OnDemandExtractor::OnDemandExtractor(QObject *parent)
    : QObject(parent)
{
    m_process.setReadChannel(QProcess::StandardOutput);
    m_process.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] {
        readResults();
        sendNext();
    });
    connect(&m_process, &QProcess::finished, this, &OnDemandExtractor::slotFinished);
    connect(&m_process, &QProcess::errorOccurred, this, &OnDemandExtractor::slotErrorOccurred);

    m_timeout.setSingleShot(true);
    m_timeout.setInterval(30s);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        qCWarning(WIDGETS) << "Extractor took too long on" << m_currentFile;
        m_killing = true;
        m_process.kill();
    });
}

OnDemandExtractor::~OnDemandExtractor()
{
    disconnect(&m_process, nullptr, this, nullptr);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished();
    }
}

void OnDemandExtractor::setTimeout(std::chrono::milliseconds timeout)
{
    m_timeout.setInterval(timeout);
}

void OnDemandExtractor::process(const QString &filePath)
{
    m_queue.append(filePath);
    sendNext();
}

void OnDemandExtractor::prioritize(const QStringList &filePaths)
{
    qsizetype front = 0;
    for (const QString &filePath : filePaths) {
        const qsizetype index = m_queue.indexOf(filePath, front);
        if (index >= 0) {
            m_queue.move(index, front++);
        }
    }
}

void OnDemandExtractor::cancel(const QString &filePath)
{
    m_queue.removeOne(filePath);
}

void OnDemandExtractor::startProcess(const QStringList &arguments)
{
    const QString exe = QStandardPaths::findExecutable(QStringLiteral("baloo_filemetadata_temp_extractor"));
    if (exe.isEmpty()) {
        qCWarning(WIDGETS) << "baloo_filemetadata_temp_extractor not found";
        m_cannotStart = true;
        QMetaObject::invokeMethod(this, &OnDemandExtractor::failAllFiles, Qt::QueuedConnection);
        return;
    }
    m_resultsFromProcess = 0;
    m_process.start(exe, arguments);
}

void OnDemandExtractor::sendNext()
{
    if (m_busy || m_killing || m_queue.isEmpty()) {
        return;
    }
    if (m_cannotStart) {
        // Never from inside process(), so that a caller is not re-entered.
        QMetaObject::invokeMethod(this, &OnDemandExtractor::failAllFiles, Qt::QueuedConnection);
        return;
    }
    if (m_singleFileMode) {
        // The process of the previous file may still be exiting.
        if (m_process.state() != QProcess::NotRunning) {
            return;
        }
        m_currentFile = m_queue.takeFirst();
        m_busy = true;
        ++m_request;
        startProcess({m_currentFile});
        if (!m_cannotStart) {
            m_timeout.start();
        }
        return;
    }

    if (m_process.state() == QProcess::NotRunning) {
        startProcess({QStringLiteral("--batch")});
        if (m_cannotStart) {
            return;
        }
    }

    m_currentFile = m_queue.takeFirst();
    m_busy = true;
    ++m_request;
    QDataStream stream(&m_process);
    stream << m_currentFile;
    m_timeout.start();
}

void OnDemandExtractor::readResults()
{
    QDataStream stream(&m_process);
    while (m_busy) {
        stream.startTransaction();
        const KFileMetaData::PropertyMultiMap properties = readProperties(stream);
        if (!stream.commitTransaction()) {
            return;
        }
        ++m_resultsFromProcess;
        finishCurrentFile(properties);
    }
}

void OnDemandExtractor::finishCurrentFile(const KFileMetaData::PropertyMultiMap &properties)
{
    m_busy = false;
    m_timeout.stop();
    Q_EMIT fileExtracted(m_currentFile, properties);
}

void OnDemandExtractor::slotFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    // A result written before the process stopped is still valid.
    const quint64 request = m_request;
    readResults();
    m_killing = false;
    // An older extractor rejects --batch with exit code 1 before any result.
    if (!m_singleFileMode && exitStatus == QProcess::NormalExit && exitCode == 1 && m_resultsFromProcess == 0 && m_busy && m_request == request) {
        qCWarning(WIDGETS) << "Extractor does not support --batch, using one process per file";
        m_singleFileMode = true;
        m_busy = false;
        m_timeout.stop();
        m_queue.prepend(m_currentFile);
        sendNext();
        return;
    }
    // A receiver of that result may have started a new process with another file.
    if (m_busy && m_request == request) {
        qCWarning(WIDGETS) << "Extractor stopped while processing" << m_currentFile << exitStatus << exitCode;
        finishCurrentFile({});
    }
    // A new process takes the remaining files.
    sendNext();
}

void OnDemandExtractor::slotErrorOccurred(QProcess::ProcessError error)
{
    if (error != QProcess::FailedToStart) {
        // A crash or a kill also emits finished().
        return;
    }
    qCWarning(WIDGETS) << "Extractor failed to start:" << m_process.errorString();
    m_cannotStart = true;
    m_timeout.stop();
    QMetaObject::invokeMethod(this, &OnDemandExtractor::failAllFiles, Qt::QueuedConnection);
}

void OnDemandExtractor::failAllFiles()
{
    if (m_busy) {
        finishCurrentFile({});
    }
    while (!m_queue.isEmpty()) {
        Q_EMIT fileExtracted(m_queue.takeFirst(), {});
    }
}

} // namespace Private
} // namespace Baloo

#include "moc_ondemandextractor.cpp"
