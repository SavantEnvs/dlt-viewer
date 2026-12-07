// QDltFile: open a .dlt log file, build the message index (storage-header scan, DLTv1/v2),
// decode the indexed messages, and export the file to ASCII the way `dlt-commander -c` does.
// Input: byte 0 = flags (bit0 DLTv2 support, bit1 also run the CSV exporter), rest = the file.
#include "fuzz_common.h"
#include "qdltfile.h"
#include "qdltmsg.h"
#include "qdltexporter.h"
#include "qdltpluginmanager.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) return -1;
    const bool v2 = data[0] & 1;
    const bool csv = data[0] & 2;
    const QString in = fuzz_write_temp(data + 1, size - 1, ".dlt");
    const QString out = fuzz_write_temp(nullptr, 0, ".txt");
    {
        QDltFile file;
        file.setProgressOutputEnabled(false);
        file.setDLTv2Support(v2);
        if (file.open(in) && file.createIndex()) {
            const int n = file.size() < 256 ? file.size() : 256;
            for (int i = 0; i < n; i++) {
                QDltMsg msg;
                if (file.messageAt(i, msg)) {
                    (void)msg.toStringHeader();
                    (void)msg.toStringPayload();
                }
            }
            QDltPluginManager pluginManager;
            QDltExporter exporter(&file, out, &pluginManager,
                                  csv ? QDltExporter::FormatCsv : QDltExporter::FormatAscii,
                                  QDltExporter::SelectionAll, 0, 1, 0, 0);
            exporter.exportMessages();
        }
    }
    QFile::remove(in);
    QFile::remove(out);
    return 0;
}
