// QDltImporter: convert a PCAP capture (Ethernet/VLAN/IPv4/UDP/TCP/PLP, DLT and IPC payloads)
// or an MDF4 (.mf4) measurement file to a DLT log, as `dlt-commander --pcap/--mf4` does.
// FUZZ_MF4 selects the MDF4 entry point at compile time; the input is the capture file itself.
#include "fuzz_common.h"
#include "qdltimporter.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
#ifdef FUZZ_MF4
    const QString in = fuzz_write_temp(data, size, ".mf4");
#else
    const QString in = fuzz_write_temp(data, size, ".pcap");
#endif
    const QString out = fuzz_write_temp(nullptr, 0, ".dlt");
    {
        QFile outFile(out);
        QDltImporter importer(&outFile);
#ifdef FUZZ_MF4
        importer.dltIpcFromMF4(in);
#else
        importer.dltIpcFromPCAP(in);
#endif
    }
    QFile::remove(in);
    QFile::remove(out);
    return 0;
}
