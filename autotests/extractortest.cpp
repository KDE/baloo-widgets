/*
    SPDX-FileCopyrightText: 2014 Vishesh Handa <me@vhanda.in>

    SPDX-License-Identifier: LGPL-2.1-or-later
*/

#include "extractortest.h"
#include "ondemandextractor.h"

#include <QFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace std::chrono_literals;
using namespace KFileMetaData::Property;

static void checkTestMp3(const KFileMetaData::PropertyMultiMap &data)
{
    QCOMPARE(data.value(Property::Channels).toInt(), 2);
    QCOMPARE(data.value(Property::SampleRate).toInt(), 44100);
    if (data.size() == 3) {
        QCOMPARE(data.value(Property::BitRate).toInt(), 255000);
    } else {
        QCOMPARE(data.size(), 2);
    }
}

void ExtractorTest::test()
{
    const QString fileUrl = QFINDTESTDATA("samplefiles/test.mp3");

    Baloo::Private::OnDemandExtractor extractor;
    QSignalSpy spy(&extractor, &Baloo::Private::OnDemandExtractor::fileExtracted);
    extractor.process(fileUrl);
    QVERIFY(spy.wait());

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), fileUrl);
    checkTestMp3(spy.at(0).at(1).value<KFileMetaData::PropertyMultiMap>());
}

void ExtractorTest::testSeveralFilesInQueueOrder()
{
    const QString mp3 = QFINDTESTDATA("samplefiles/test.mp3");
    const QString ogg = QFINDTESTDATA("samplefiles/test_multivalue.ogg");
    const QString missing = QStringLiteral("/nonexistent/file.mp3");

    Baloo::Private::OnDemandExtractor extractor;
    QSignalSpy spy(&extractor, &Baloo::Private::OnDemandExtractor::fileExtracted);
    for (const QString &file : {mp3, missing, ogg, mp3}) {
        extractor.process(file);
    }
    QTRY_COMPARE(spy.count(), 4);

    QCOMPARE(spy.at(0).at(0).toString(), mp3);
    QCOMPARE(spy.at(1).at(0).toString(), missing);
    QCOMPARE(spy.at(2).at(0).toString(), ogg);
    QCOMPARE(spy.at(3).at(0).toString(), mp3);
    checkTestMp3(spy.at(0).at(1).value<KFileMetaData::PropertyMultiMap>());
    QVERIFY(spy.at(1).at(1).value<KFileMetaData::PropertyMultiMap>().isEmpty());
    QVERIFY(!spy.at(2).at(1).value<KFileMetaData::PropertyMultiMap>().isEmpty());
    checkTestMp3(spy.at(3).at(1).value<KFileMetaData::PropertyMultiMap>());
}

void ExtractorTest::testSlowFileIsSkipped()
{
    const QString mp3 = QFINDTESTDATA("samplefiles/test.mp3");
    const QString ogg = QFINDTESTDATA("samplefiles/test_multivalue.ogg");

    Baloo::Private::OnDemandExtractor extractor;
    // The process cannot even start in 1 ms, so every file times out.
    extractor.setTimeout(1ms);
    QSignalSpy spy(&extractor, &Baloo::Private::OnDemandExtractor::fileExtracted);
    extractor.process(mp3);
    extractor.process(ogg);
    QTRY_COMPARE(spy.count(), 2);
    QCOMPARE(spy.at(0).at(0).toString(), mp3);
    QVERIFY(spy.at(0).at(1).value<KFileMetaData::PropertyMultiMap>().isEmpty());
    QCOMPARE(spy.at(1).at(0).toString(), ogg);
    QVERIFY(spy.at(1).at(1).value<KFileMetaData::PropertyMultiMap>().isEmpty());

    // A new process serves the next file.
    extractor.setTimeout(30s);
    extractor.process(mp3);
    QTRY_COMPARE(spy.count(), 3);
    checkTestMp3(spy.at(2).at(1).value<KFileMetaData::PropertyMultiMap>());
}

void ExtractorTest::testPrioritizedFilesGoFirst()
{
    const QString mp3 = QFINDTESTDATA("samplefiles/test.mp3");
    const QString ogg = QFINDTESTDATA("samplefiles/test_multivalue.ogg");
    const QString m4a = QFINDTESTDATA("samplefiles/testtagged.m4a");
    const QString tagged = QFINDTESTDATA("samplefiles/testtagged.mp3");

    Baloo::Private::OnDemandExtractor extractor;
    QSignalSpy spy(&extractor, &Baloo::Private::OnDemandExtractor::fileExtracted);
    for (const QString &file : {mp3, ogg, m4a, tagged}) {
        extractor.process(file);
    }
    // The process already has the first file.
    extractor.prioritize({tagged, m4a});
    QTRY_COMPARE(spy.count(), 4);

    QCOMPARE(spy.at(0).at(0).toString(), mp3);
    QCOMPARE(spy.at(1).at(0).toString(), tagged);
    QCOMPARE(spy.at(2).at(0).toString(), m4a);
    QCOMPARE(spy.at(3).at(0).toString(), ogg);
}

void ExtractorTest::testCancelledFileIsNotReported()
{
    const QString mp3 = QFINDTESTDATA("samplefiles/test.mp3");
    const QString ogg = QFINDTESTDATA("samplefiles/test_multivalue.ogg");
    const QString m4a = QFINDTESTDATA("samplefiles/testtagged.m4a");

    Baloo::Private::OnDemandExtractor extractor;
    QSignalSpy spy(&extractor, &Baloo::Private::OnDemandExtractor::fileExtracted);
    for (const QString &file : {mp3, ogg, m4a}) {
        extractor.process(file);
    }
    extractor.cancel(ogg);
    QTRY_COMPARE(spy.count(), 2);
    QCOMPARE(spy.at(0).at(0).toString(), mp3);
    QCOMPARE(spy.at(1).at(0).toString(), m4a);
    QTest::qWait(200);
    QCOMPARE(spy.count(), 2);
}

void ExtractorTest::testMissingExtractorFailsLater()
{
    const QByteArray path = qgetenv("PATH");
    qputenv("PATH", "");
    auto restorePath = qScopeGuard([&path] {
        qputenv("PATH", path);
    });

    Baloo::Private::OnDemandExtractor extractor;
    QSignalSpy spy(&extractor, &Baloo::Private::OnDemandExtractor::fileExtracted);
    extractor.process(QFINDTESTDATA("samplefiles/test.mp3"));
    extractor.process(QFINDTESTDATA("samplefiles/test_multivalue.ogg"));
    // Never from inside process(), so that a caller is not re-entered.
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE(spy.count(), 2);
    QVERIFY(spy.at(0).at(1).value<KFileMetaData::PropertyMultiMap>().isEmpty());
    QVERIFY(spy.at(1).at(1).value<KFileMetaData::PropertyMultiMap>().isEmpty());
}

void ExtractorTest::testNameWithNewline()
{
    QTemporaryDir dir;
    const QString file = dir.filePath(QStringLiteral("two\nlines.mp3"));
    QVERIFY(QFile::copy(QFINDTESTDATA("samplefiles/test.mp3"), file));

    Baloo::Private::OnDemandExtractor extractor;
    QSignalSpy spy(&extractor, &Baloo::Private::OnDemandExtractor::fileExtracted);
    extractor.process(file);
    QVERIFY(spy.wait());
    QCOMPARE(spy.at(0).at(0).toString(), file);
    checkTestMp3(spy.at(0).at(1).value<KFileMetaData::PropertyMultiMap>());
}

void ExtractorTest::testOlderExtractorWithoutBatch()
{
    // An extractor older than --batch shows its help and exits with 1; with one file it writes one property.
    QTemporaryDir dir;
    QFile script(dir.filePath(QStringLiteral("baloo_filemetadata_temp_extractor")));
    QVERIFY(script.open(QIODevice::WriteOnly));
    script.write(
        "#!/bin/sh\n"
        "if [ \"$1\" = --batch ]; then echo 'Usage: baloo_filemetadata_temp_extractor url'; exit 1; fi\n"
        "printf '\\000\\000\\000\\001\\000\\001\\000\\000\\000\\002\\000\\000\\000\\000\\007'\n");
    script.close();
    QVERIFY(script.setPermissions(script.permissions() | QFileDevice::ExeOwner));

    const QByteArray path = qgetenv("PATH");
    qputenv("PATH", QFile::encodeName(dir.path()));
    auto restorePath = qScopeGuard([&path] {
        qputenv("PATH", path);
    });

    Baloo::Private::OnDemandExtractor extractor;
    QSignalSpy spy(&extractor, &Baloo::Private::OnDemandExtractor::fileExtracted);
    extractor.process(QStringLiteral("/first"));
    extractor.process(QStringLiteral("/second"));
    QTRY_COMPARE(spy.count(), 2);

    for (int i = 0; i < 2; ++i) {
        const auto properties = spy.at(i).at(1).value<KFileMetaData::PropertyMultiMap>();
        QCOMPARE(properties.size(), 1);
        QCOMPARE(properties.first().toInt(), 7);
    }
}

QTEST_MAIN(ExtractorTest)

#include "moc_extractortest.cpp"
