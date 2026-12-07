// DLT File Transfer plugin: reassembly of files embedded in a DLT log (FLST start, FLDA data
// packages, FLFI finish, FLER error, FLIF info) and their export, through the plugin interface
// the viewer drives: initViewer, initFileStart(file), initMsg per message, then the "export"
// command (`dlt-commander` uses the same command). Input: the .dlt file.
// The plugin owns a widget, so this harness runs a QApplication on the offscreen platform.
// Export writes into a fresh per-input directory under $TMPDIR (the plugin keeps only the last
// path component of a transferred file name), which is removed afterwards.
#include "fuzz_common.h"
#include <QApplication>
#include <QDir>
#include "qdltfile.h"
#include "filetransferplugin.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    static int argc = 1;
    static char arg0[] = "fuzz";
    static char *argv[] = {arg0, nullptr};
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qInstallMessageHandler(fuzz_null_message_handler);
    new QApplication(argc, argv);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const QString in = fuzz_write_temp(data, size, ".dlt");
    const char *tmp = getenv("TMPDIR");
    char dirTemplate[4096];
    snprintf(dirTemplate, sizeof(dirTemplate), "%s/dltfuzz-export-XXXXXX", (tmp && *tmp) ? tmp : "/tmp");
    if (!mkdtemp(dirTemplate)) abort();
    const QString outDir = QString::fromLocal8Bit(dirTemplate);
    {
        QDltFile file;
        file.setProgressOutputEnabled(false);
        FiletransferPlugin plugin;
        QWidget *viewer = plugin.initViewer();
        if (file.open(in) && file.createIndex()) {
            plugin.initFileStart(&file);
            const int n = file.size() < 1024 ? file.size() : 1024;
            for (int i = 0; i < n; i++) {
                QDltMsg msg;
                if (file.messageAt(i, msg)) plugin.initMsg(i, msg);
            }
            plugin.initFileFinish();
            plugin.command("export", QList<QString>{outDir});
        }
        delete viewer;
    }
    QDir(outDir).removeRecursively();
    QFile::remove(in);
    return 0;
}
