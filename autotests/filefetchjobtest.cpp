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

QTEST_GUILESS_MAIN(FileFetchJobTest)

#include "filefetchjobtest.moc"
