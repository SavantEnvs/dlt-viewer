// DLT Non-Verbose Mode plugin: FIBEX XML parsing (frames, PDUs, signals) and the decoding of
// non-verbose DLT messages against it, through the plugin interface the viewer and
// `dlt-commander -b "Non Verbose Mode Plugin|..."` use (loadConfig, then isMsg/decodeMsg).
// Input: 2-byte little-endian length L, then L bytes of FIBEX XML, then DLT messages
// (storage header optional) to decode with it.
#include "fuzz_common.h"
#include "nonverboseplugin.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 2) return -1;
    size_t xmlLen = (size_t)data[0] | ((size_t)data[1] << 8);
    if (xmlLen > size - 2) xmlLen = size - 2;
    const QString fibex = fuzz_write_temp(data + 2, xmlLen, ".xml");
    {
        NonverbosePlugin plugin;
        if (plugin.loadConfig(fibex)) {
            (void)plugin.infoConfig();
            fuzz_for_each_msg(data + 2 + xmlLen, size - 2 - xmlLen, false, 256, [&](QDltMsg &msg) {
                if (plugin.isMsg(msg, 0) && plugin.decodeMsg(msg, 0))
                    (void)msg.toStringPayload();
            });
        }
    }
    QFile::remove(fibex);
    return 0;
}
