#ifndef WB_PLUGIN_H
#define WB_PLUGIN_H

#include <wireshark.h>
#include <epan/packet.h>
#include <wsutil/plugins.h>
#include <wirebridge/bridge.h>

// EPAN has no user data parameter for heuristics. Each plugin supplies its
// own callback addresses so two adapters can both use local slot zero.
typedef struct {
    heur_dissector_t callback;
    void *context;
    int32_t index;
} wb_route;

WB_PUBLIC int wb_attach(const wb_runtime *, wb_route [WB_MAX_HEURISTICS]);
WB_PUBLIC bool wb_match(const wb_route *, tvbuff_t *, packet_info *, proto_tree *);

#define WB_ROUTE(n) \
    static bool wb_route_##n(tvbuff_t *tvb, packet_info *pi, proto_tree *tree, void *data _U_) \
    { return wb_match(&wb_routes[n], tvb, pi, tree); }
#define WB_EACH_ROUTE(F) \
    F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) F(10) F(11) F(12) F(13) F(14) F(15)
#define WB_ROUTE_INIT(n) [n] = { .callback = wb_route_##n },

// Expand once in the adapter shared object, never in libwirebridge itself.
#define WB_PLUGIN(version_string, runtime) \
    static wb_route wb_routes[WB_MAX_HEURISTICS]; \
    WB_EACH_ROUTE(WB_ROUTE) \
    static wb_route wb_routes[WB_MAX_HEURISTICS] = { WB_EACH_ROUTE(WB_ROUTE_INIT) }; \
    WB_PUBLIC const char plugin_version[] = version_string; \
    WB_PUBLIC const int plugin_want_major = WIRESHARK_VERSION_MAJOR; \
    WB_PUBLIC const int plugin_want_minor = WIRESHARK_VERSION_MINOR; \
    WB_PUBLIC uint32_t plugin_describe(void) { return WS_PLUGIN_DESC_DISSECTOR; } \
    WB_PUBLIC void plugin_register(void) { wb_attach(&(runtime), wb_routes); }

#endif
