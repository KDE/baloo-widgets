/*
    SPDX-FileCopyrightText: 2014 Vishesh Handa <me@vhanda.in>
    SPDX-FileCopyrightText: 2026 Méven Car <meven@kde.org>

    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

#include "extractorutil_p.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDataStream>
#include <QFile>
#include <QMimeDatabase>

#include <KFileMetaData/Extractor>
#include <KFileMetaData/ExtractorCollection>
#include <KFileMetaData/MimeUtils>
#include <KFileMetaData/SimpleExtractionResult>

#include <cstdio>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

static KFileMetaData::PropertyMultiMap extract(const QString &url, KFileMetaData::ExtractorCollection &collection, const QMimeDatabase &mimeDatabase)
{
    const QString mimetype = KFileMetaData::MimeUtils::strictMimeType(url, mimeDatabase).name();

    KFileMetaData::SimpleExtractionResult result(url, mimetype, KFileMetaData::ExtractionResult::ExtractMetaData);
    const QList<KFileMetaData::Extractor *> exList = collection.fetchExtractors(mimetype);
    for (KFileMetaData::Extractor *ex : exList) {
        ex->extract(&result);
    }
    return result.properties();
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    QCommandLineParser parser;
    const QCommandLineOption batchOption(
        QStringLiteral("batch"),
        QStringLiteral("Read file paths from the standard input as QDataStream strings, and write the properties of each file."));
    parser.addOption(batchOption);
    parser.addPositionalArgument(QLatin1String("url"), QString());
    parser.process(app);

    const bool batch = parser.isSet(batchOption);
    if (parser.positionalArguments().size() != (batch ? 0 : 1)) {
        parser.showHelp(1);
    }

    // The results go to the original standard output; a library that prints there must not corrupt them.
    int resultFd = fileno(stdout);
#ifdef Q_OS_UNIX
    fflush(stdout);
    resultFd = dup(resultFd);
    dup2(fileno(stderr), fileno(stdout));
#endif

    QFile out;
    if (!out.open(resultFd, QIODevice::WriteOnly | QIODevice::Unbuffered, QFileDevice::AutoCloseHandle)) {
        return 1;
    }
    QDataStream stream(&out);

    KFileMetaData::ExtractorCollection collection;
    const QMimeDatabase mimeDatabase;

    if (!batch) {
        writeProperties(stream, extract(parser.positionalArguments().constFirst(), collection, mimeDatabase));
        return 0;
    }

    // Unbuffered, so that a read returns as soon as one request has arrived.
    QFile in;
    if (!in.open(fileno(stdin), QIODevice::ReadOnly | QIODevice::Unbuffered)) {
        return 1;
    }
    QDataStream requests(&in);
    while (true) {
        QString url;
        requests >> url;
        if (requests.status() != QDataStream::Ok) {
            break;
        }
        writeProperties(stream, extract(url, collection, mimeDatabase));
    }

    return 0;
}
