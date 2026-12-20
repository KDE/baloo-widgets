/*
    SPDX-FileCopyrightText: 2026 Méven Car <meven@kde.org>

    SPDX-License-Identifier: LGPL-2.1-or-later
*/

#include "filefetchjob.h"

#include <QPointer>
#include <QSignalSpy>
#include <QTest>

using namespace Baloo;

class FileFetchJobTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void testKilledJobReportsNothing();
    void testSeveralFilesKeepTheirOrder();
    void testKilledDuringExtraction();
};

void FileFetchJobTest::testKilledJobReportsNothing()
{
    auto job = new FileFetchJob({QFINDTESTDATA("samplefiles/test.mp3")}, false, FileFetchJob::UseRealtimeIndexing::Only);
    QPointer<FileFetchJob> guard(job);
    QSignalSpy resultSpy(job, &KJob::result);
    job->start();

    QVERIFY(job->kill(KJob::Quietly));
    QTRY_VERIFY(guard.isNull());
    QCOMPARE(resultSpy.count(), 0);
}

void FileFetchJobTest::testSeveralFilesKeepTheirOrder()
{
    const QStringList files{QFINDTESTDATA("samplefiles/test.mp3"), QStringLiteral("/nonexistent/file.mp3"), QFINDTESTDATA("samplefiles/test_multivalue.ogg")};
    auto job = new FileFetchJob(files, false, FileFetchJob::UseRealtimeIndexing::Only);
    QSignalSpy resultSpy(job, &KJob::result);
    job->start();
    QVERIFY(resultSpy.wait());

    const QList<QVariantMap> data = job->data();
    QCOMPARE(data.size(), 3);
    QCOMPARE(data.at(0).value(QStringLiteral("channels")).toInt(), 2);
    QCOMPARE(data.at(0).value(QStringLiteral("sampleRate")).toInt(), 44100);
    QVERIFY(!data.at(1).contains(QStringLiteral("channels")));
    QVERIFY(data.at(2).contains(QStringLiteral("title")));
}

void FileFetchJobTest::testKilledDuringExtraction()
{
    auto job = new FileFetchJob({QFINDTESTDATA("samplefiles/test.mp3"), QFINDTESTDATA("samplefiles/test_multivalue.ogg")},
                                false,
                                FileFetchJob::UseRealtimeIndexing::Only);
    QPointer<FileFetchJob> guard(job);
    QSignalSpy resultSpy(job, &KJob::result);
    job->start();
    // Let the job queue its files, without waiting for the results.
    QCoreApplication::processEvents();

    QVERIFY(job->kill(KJob::Quietly));
    QTRY_VERIFY(guard.isNull());
    QTest::qWait(100);
    QCOMPARE(resultSpy.count(), 0);
}

QTEST_GUILESS_MAIN(FileFetchJobTest)

#include "filefetchjobtest.moc"
