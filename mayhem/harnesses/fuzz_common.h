// Shared setup for the dlt-viewer (libqdlt) harnesses.
#pragma once
#include <QCoreApplication>
#include <QByteArray>
#include <QString>
#include <QFile>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

// libqdlt logs heavily through qDebug(); a no-op handler keeps the fuzzer fast.
// It is installed once and never changed, so it is not state an input can alter.
static void fuzz_null_message_handler(QtMsgType, const QMessageLogContext &, const QString &) {}

static void fuzz_qt_init()
{
    static int argc = 1;
    static char arg0[] = "fuzz";
    static char *argv[] = {arg0, nullptr};
    qInstallMessageHandler(fuzz_null_message_handler);
    if (!QCoreApplication::instance())
        new QCoreApplication(argc, argv);
}

// Writes data to a fresh temp file under $TMPDIR (default /tmp) with the given suffix and returns
// its path; the caller removes it. Many libqdlt APIs only take file names.
static QString fuzz_write_temp(const uint8_t *data, size_t size, const char *suffix)
{
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !*tmp) tmp = "/tmp";
    char path[4096];
    snprintf(path, sizeof(path), "%s/dltfuzz-XXXXXX%s", tmp, suffix);
    int fd = mkstemps(path, (int)strlen(suffix));
    if (fd < 0) abort();
    size_t off = 0;
    while (off < size) {
        ssize_t n = write(fd, data + off, size - off);
        if (n <= 0) abort();
        off += (size_t)n;
    }
    close(fd);
    return QString::fromLocal8Bit(path);
}

#include "qdltmsg.h"
// Splits a byte stream into consecutive DLT messages (each with or without a storage header)
// using libqdlt's own QDltMsg::checkMsgSize, and calls fn(msg) for each one that parses.
template <typename Fn>
static void fuzz_for_each_msg(const uint8_t *data, size_t size, bool v2, int maxMsgs, Fn fn)
{
    size_t off = 0;
    for (int n = 0; n < maxMsgs && off < size; n++) {
        QDltMsg probe;
        const char *p = reinterpret_cast<const char *>(data + off);
        quint32 len = probe.checkMsgSize(p, (quint32)(size - off), v2);
        if (len == 0 || len > size - off) break;
        const bool storage = len >= 3 && p[0] == 'D' && p[1] == 'L' && p[2] == 'T';
        QDltMsg msg;
        if (msg.setMsg(QByteArray(p, (int)len), storage, v2)) fn(msg);
        off += len;
    }
}
