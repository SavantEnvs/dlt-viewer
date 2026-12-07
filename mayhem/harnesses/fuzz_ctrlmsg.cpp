// qdlt::msg::payload::parse: decoding of DLT control-message response payloads
// (GetLogInfo, GetSoftwareVersion, GetDefaultLogLevel, SetLogLevel, Timezone, UnregisterContext),
// which the viewer runs on every control message received from an ECU.
// Input: byte 0 bit0 = big-endian payload, rest = the control payload.
#include "fuzz_common.h"
#include "qdltctrlmsg.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***) { fuzz_qt_init(); return 0; }

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) return -1;
    const bool be = data[0] & 1;
    const QByteArray payload(reinterpret_cast<const char *>(data + 1), (int)(size - 1));
    auto r = qdlt::msg::payload::parse(payload, be);
    size_t sink = 0;
    std::visit(overloaded{
        [&](const qdlt::msg::payload::GetLogInfo &g) {
            for (const auto &app : g.apps) {
                sink += app.id.size() + app.description.size();
                for (const auto &ctx : app.ctxs) sink += ctx.id.size() + ctx.description.size();
            }
        },
        [&](const auto &) { sink++; }}, r);
    if (sink == (size_t)-1) abort();
    return 0;
}
