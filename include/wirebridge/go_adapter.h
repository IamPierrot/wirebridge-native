#ifndef WB_GO_ADAPTER_H
#define WB_GO_ADAPTER_H

#include <wirebridge/bridge.h>

// cgo probes the preamble before generating its export header. The real C
// compilation uses the generated declarations, never a copied signature.
#if __has_include("_cgo_export.h")
#include "_cgo_export.h"
#include <wirebridge/plugin.h>

const wb_runtime wb_go_runtime = {
    .version = WB_ABI_VERSION,
    .freeze = wbGoFreeze,
    .dispatch = wbGoDispatch,
    .reset = wbGoReset,
    .preferences = wbGoPreferences,
};
WB_PLUGIN("0.1.0", wb_go_runtime)
#endif

#endif
