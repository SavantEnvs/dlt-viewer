// QDltConnection: reassembly of a live TCP/UDP/serial DLT byte stream (serial-header sync,
// resync after garbage, DLTv1/v2 framing) or of an ASCII line stream.
// Input: byte 0 = flags (bit0 sync on serial header "DLS\1", bit1 DLTv2, bit2 ASCII mode,
// bits 4-7 = chunk size selector), rest = the received bytes, fed in chunks like a socket does.
#include "fuzz_common.h"
#include "qdltconnection.h"
#include "qdltmsg.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) return -1;
    const uint8_t flags = data[0];
    const bool v2 = flags & 2;
    const bool ascii = flags & 4;
    const size_t chunk = 1u + (size_t)(flags >> 4) * 17u;
    data++; size--;

    QDltConnection conn;
    conn.setSyncSerialHeader(flags & 1);
    size_t off = 0;
    int guard = 0;
    while (off < size) {
        size_t n = size - off < chunk ? size - off : chunk;
        conn.add(QByteArray(reinterpret_cast<const char *>(data + off), (int)n));
        off += n;
        QDltMsg msg;
        while (ascii ? conn.parseAscii(msg) : conn.parseDlt(msg, v2)) {
            (void)msg.toStringHeader();
            (void)msg.toStringPayload();
            if (++guard > 100000) break;  // each parse consumes bytes; bound the decode work
        }
    }
    return 0;
}
