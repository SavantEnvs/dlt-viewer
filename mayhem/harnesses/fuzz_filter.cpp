// QDltFilterList::LoadFilter: parse a .dlf filter file (XML, regex compilation), then evaluate
// the loaded filters, markers and regex replacements against a fixed verbose DLT message,
// as the viewer and `dlt-commander -f` do. Input: the .dlf file.
#include "fuzz_common.h"
#include "qdltfilterlist.h"
#include "qdltmsg.h"

// A verbose DLTv1 log message with storage header: ECU1/APP1/CON1, INFO, one string arg "hello".
static const unsigned char kMsg[] = {
    'D', 'L', 'T', 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 'E', 'C', 'U', '1',
    0x35, 0x00, 0x00, 0x22, 'E', 'C', 'U', '1', 0x00, 0x00, 0x00, 0x01,
    0x41, 0x01, 'A', 'P', 'P', '1', 'C', 'O', 'N', '1',
    0x00, 0x02, 0x00, 0x00, 0x06, 0x00, 'h', 'e', 'l', 'l', 'o', 0x00};

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const QString in = fuzz_write_temp(data, size, ".dlf");
    {
        QDltFilterList list;
        if (list.LoadFilter(in, true)) {
            list.updateSortedFilter();
            QDltMsg msg;
            if (!msg.setMsg(QByteArray(reinterpret_cast<const char *>(kMsg), sizeof(kMsg)), true, false))
                abort();
            (void)list.checkFilter(msg);
            (void)list.checkMarker(msg);
            (void)list.matchMarkerFilter(msg);
            QString text = msg.toStringPayload();
            (void)list.applyRegExString(msg, text);
            (void)list.applyRegExStringMsg(msg);
            QString saved = fuzz_write_temp(nullptr, 0, ".dlf");
            list.SaveFilter(saved);
            QFile::remove(saved);
        }
    }
    QFile::remove(in);
    return 0;
}
