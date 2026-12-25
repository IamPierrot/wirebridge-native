#include <wirebridge/plugin.h>
#include <stdlib.h>

static bool ready;

static int freeze(wb_registry *out)
{
    static wb_field field = {
        .id = 1, .name = "Code", .filter = "wbc.code", .blurb = "", .kind = WB_U8, .display = WB_DEC,
    };
    static wb_heuristic heuristic = {"udp", "wbc_udp", true};
    static wb_protocol spec = {
        .name = "WireBridge C sample", .short_name = "WBC", .filter = "wbc",
        .fields = &field, .field_count = 1, .heuristics = &heuristic, .heuristic_count = 1,
    };
    *out = (wb_registry){WB_ABI_VERSION, 1, &spec};
    return WB_OK;
}

static int dispatch(uint32_t id, int32_t heuristic, wb_packet *packet, wb_result *out)
{
    if (!ready || id != 0 || heuristic != 0 || packet->captured != 2 || packet->data[0] != 'C') {
        return WB_REJECT;
    }
    out->fields = malloc(sizeof *out->fields);
    if (!out->fields) return WB_FAILURE;
    out->fields[0] = (wb_item){.slot = 0, .offset = 1, .length = 1, .depth = 1};
    out->count = 1;
    out->consumed = 2;
    return WB_OK;
}

static int reset(void)
{
    ready = true;
    return WB_OK;
}

static int preferences(uint32_t id, uint32_t count, wb_preference *prefs)
{
    return id || count || prefs ? WB_INVALID : WB_OK;
}

static const wb_runtime adapter = {WB_ABI_VERSION, freeze, dispatch, reset, preferences};
WB_PLUGIN("0.1.0", adapter)
