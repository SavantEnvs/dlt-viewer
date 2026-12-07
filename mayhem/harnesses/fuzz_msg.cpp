// QDltMsg::setMsg: one DLT message (storage header optional, DLTv1 or DLTv2), then every
// decoder the viewer runs on it: header/payload text, verbose arguments, re-serialisation.
// Input: byte 0 = flags (bit0 withStorageHeader, bit1 supportDLTv2), rest = the message bytes.
#include "fuzz_common.h"
#include "qdltmsg.h"
#include "qdltargument.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) return -1;
    const bool withStorageHeader = data[0] & 1;
    const bool supportDLTv2 = data[0] & 2;
    QByteArray buf(reinterpret_cast<const char *>(data + 1), (int)(size - 1));

    QDltMsg msg;
    msg.checkMsgSize(buf.constData(), (quint32)buf.size(), supportDLTv2);
    if (!msg.setMsg(buf, withStorageHeader, supportDLTv2))
        return 0;
    (void)msg.toStringHeader();
    (void)msg.toStringPayload();
    for (int i = 0; i < msg.getNumberOfArguments(); i++) {
        QDltArgument arg;
        if (msg.getArgument(i, arg)) {
            (void)arg.toString();
            (void)arg.toString(true);
        }
    }
    QByteArray out;
    msg.getMsg(out, withStorageHeader);
    return 0;
}
