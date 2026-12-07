// DLT D-Bus plugin: decoding of D-Bus wire messages carried in DLT network-trace (IPC) messages,
// including NWST/NWCH/NWEN segmented-message reassembly (QDltSegmentedMsg), through the plugin's
// decoder interface the viewer calls (initFileStart/initMsg, then isMsg/decodeMsg per message).
// Input: a sequence of DLT messages (storage header optional). The plugin configuration (which
// APID/CTID pairs carry D-Bus) is upstream's example plugin/examples/dbusplugin_configuration.xml,
// loaded into a fresh plugin object for every input.
#include "fuzz_common.h"
#include "qdltfile.h"
#include "dltdbusplugin.h"

static QString g_config;

static const char kConfig[] =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<dbuspluginconfiguration>\n"
    "<logid>\n<APID>DBSY</APID>\n<CTID>DBSY</CTID>\n</logid>\n"
    "<logid>\n<APID>DBCN</APID>\n<CTID>DBCN</CTID>\n</logid>\n</dbuspluginconfiguration>\n";

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz_qt_init();
    // Written once, never modified: every input loads the same configuration.
    g_config = fuzz_write_temp(reinterpret_cast<const uint8_t *>(kConfig), sizeof(kConfig) - 1, ".xml");
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    DltDBusPlugin plugin;
    if (!plugin.loadConfig(g_config)) abort();
    QDltFile file;
    plugin.initFileStart(&file);
    int index = 0;
    fuzz_for_each_msg(data, size, false, 512, [&](QDltMsg &msg) { plugin.initMsg(index++, msg); });
    plugin.initFileFinish();
    index = 0;
    fuzz_for_each_msg(data, size, false, 512, [&](QDltMsg &msg) {
        if (plugin.isMsg(msg, 0) && plugin.decodeMsg(msg, 0))
            (void)msg.toStringPayload();
        index++;
    });
    return 0;
}
