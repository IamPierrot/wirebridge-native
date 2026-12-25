#include "native.h"
#include <epan/exceptions.h>

typedef struct wb_bundle {
    const wb_runtime *runtime;
    wb_route *routes;
    uint32_t route_count;
    wb_context *contexts;
    uint32_t count;
    struct wb_bundle *next;
} wb_bundle;

static wb_bundle *bundles;
static bool started, bound;
static void register_all(void);

int wb_attach(const wb_runtime *runtime, wb_route routes[WB_MAX_HEURISTICS])
{
    if (started || !runtime || runtime->version != WB_ABI_VERSION ||
        !runtime->freeze || !runtime->dispatch || !runtime->reset || !runtime->preferences || !routes) {
        wb_diagnostic("adapter", "late registration, incomplete callbacks or incompatible ABI");
        return WB_INVALID;
    }
    for (wb_bundle *b = bundles; b; b = b->next) {
        if (b->runtime == runtime || b->routes == routes) {
            return WB_INVALID;
        }
    }
    if (!bundles) {
        static const proto_plugin plugin = {register_all, wb_handoff};
        proto_register_plugin(&plugin);
    }
    wb_bundle *bundle = g_new0(wb_bundle, 1);
    bundle->runtime = runtime;
    bundle->routes = routes;
    bundle->next = bundles;
    bundles = bundle;
    return WB_OK;
}

static bool register_spec(wb_context *ctx, const wb_protocol *spec, uint32_t id)
{
    if (!spec->name || !spec->short_name || !spec->filter ||
        (spec->binding_count && !spec->bindings) || (spec->heuristic_count && !spec->heuristics) ||
        (spec->preference_count && !spec->preferences) ||
        proto_get_id_by_filter_name(spec->filter) != -1 || proto_get_id_by_short_name(spec->short_name) != -1 ||
        proto_registrar_get_byname(spec->filter) || find_dissector(spec->filter) ||
        spec->field_count > WB_MAX_FIELDS || spec->binding_count > WB_MAX_FIELDS ||
        spec->heuristic_count > WB_MAX_HEURISTICS || spec->preference_count > WB_MAX_PREFERENCES) {
        return false;
    }
    // EPAN treats duplicate long names as fatal and has no lookup by long name.
    void *cookie;
    for (int n = proto_get_first_protocol(&cookie); n != -1; n = proto_get_next_protocol(&cookie)) {
        if (g_strcmp0(proto_get_protocol_name(n), spec->name) == 0) {
            return false;
        }
    }
    *ctx = (wb_context){ .id = id, .ett = -1 };
    if (!wb_register_fields(ctx, spec)) {
        return false;
    }
    for (uint32_t i = 0; i < spec->table_count; i++) {
        const wb_table *t = &spec->tables[i];
        register_dissector_table(t->table, t->name, ctx->proto,
                                 t->kind == WB_UINT ? FT_UINT32 : FT_STRING,
                                 t->kind == WB_UINT ? BASE_DEC : STRING_CASE_SENSITIVE);
    }
    if (spec->preference_count && !wb_register_preferences(ctx, spec)) {
        return false;
    }
    ctx->spec = spec;
    return true;
}

static void reset_capture(void)
{
    for (wb_bundle *b = bundles; b; b = b->next) {
        if (b->count && b->runtime->reset() != WB_OK) {
            wb_diagnostic("capture", "reset failed");
        }
    }
}

static void register_all(void)
{
    if (started) {
        return;
    }
    started = true;
    for (wb_bundle *b = bundles; b; b = b->next) {
        wb_registry registry = {0};
        if (b->runtime->freeze(&registry) != WB_OK || registry.version != WB_ABI_VERSION ||
            !registry.count || registry.count > WB_MAX_PROTOCOLS || !registry.protocols) {
            wb_diagnostic("registration", "invalid registry or setup failed");
            continue;
        }
        if (!wb_check_tables(&registry)) {
            wb_diagnostic("registration", "invalid or duplicate dissector table");
            continue;
        }
        b->count = registry.count;
        b->contexts = g_new0(wb_context, b->count);
        for (uint32_t i = 0; i < b->count; i++) {
            const wb_protocol *spec = &registry.protocols[i];
            if (!register_spec(&b->contexts[i], spec, i)) {
                wb_diagnostic(spec->filter ? spec->filter : "registration", "invalid or duplicate registration");
                continue;
            }
            b->contexts[i].runtime = b->runtime;
        }
    }
    register_init_routine(reset_capture);
    register_cleanup_routine(reset_capture);
}

bool wb_valid_binding(const wb_binding *b)
{
    dissector_table_t table = find_dissector_table(b->table);
    if (!table) {
        return false;
    }
    if (b->kind == WB_DECODE_AS) {
        return dissector_table_supports_decode_as(table) && !b->number && (!b->key || !*b->key);
    }
    switch (get_dissector_table_selector_type(b->table)) {
    case FT_UINT8:  return b->kind == WB_UINT && b->number <= UINT8_MAX;
    case FT_UINT16: return b->kind == WB_UINT && b->number <= UINT16_MAX;
    case FT_UINT24: return b->kind == WB_UINT && b->number <= 0xffffff;
    case FT_UINT32: return b->kind == WB_UINT;
    case FT_STRING: case FT_STRINGZ: case FT_STRINGZPAD: case FT_STRINGZTRUNC:
        return b->kind == WB_STR;
    default: return false;
    }
}

bool wb_match(const wb_route *route, tvbuff_t *tvb, packet_info *pi, proto_tree *tree)
{
    return wb_run(route->context, route->index, tvb, pi, tree) > 0;
}

static void bind_protocol(wb_bundle *bundle, wb_context *ctx)
{
    const wb_protocol *spec = ctx->spec;
    if (!spec || spec->heuristic_count > WB_MAX_HEURISTICS - bundle->route_count) {
        return;
    }
    for (uint32_t j = 0; j < spec->binding_count; j++) {
        const wb_binding *binding = &spec->bindings[j];
        dissector_table_t table = find_dissector_table(binding->table);
        if (!wb_valid_binding(binding) || (dissector_table_supports_decode_as(table) &&
            dissector_table_get_dissector_handle(table, spec->short_name))) {
            wb_diagnostic(spec->bindings[j].table, "invalid table, selector or Decode As registration");
            return;
        }
    }
    for (uint32_t j = 0; j < spec->heuristic_count; j++) {
        const wb_heuristic *h = &spec->heuristics[j];
        if (!find_heur_dissector_list(h->parent) || find_heur_dissector_by_unique_short_name(h->name)) {
            wb_diagnostic(h->parent, "unknown heuristic parent or duplicate name");
            return;
        }
    }
    ctx->handle = register_dissector_with_data(spec->filter, wb_dissect, ctx->proto, ctx);
    for (uint32_t j = 0; j < spec->binding_count; j++) {
        const wb_binding *b = &spec->bindings[j];
        if (b->kind == WB_DECODE_AS) {
            dissector_add_for_decode_as(b->table, ctx->handle);
        } else if (b->kind == WB_UINT) {
            dissector_add_uint(b->table, b->number, ctx->handle);
        } else {
            dissector_add_string(b->table, b->key, ctx->handle);
        }
    }
    for (uint32_t j = 0; j < spec->heuristic_count; j++) {
        const wb_heuristic *h = &spec->heuristics[j];
        wb_route *route = &bundle->routes[bundle->route_count++];
        route->context = ctx;
        route->index = (int32_t)j;
        heur_dissector_add(h->parent, route->callback, spec->name, h->name, ctx->proto,
                           h->enabled ? HEURISTIC_ENABLE : HEURISTIC_DISABLE);
    }
}

void wb_handoff(void)
{
    if (!bound) {
        bound = true;
        for (wb_bundle *b = bundles; b; b = b->next) {
            for (uint32_t i = 0; i < b->count; i++) {
                bind_protocol(b, &b->contexts[i]);
            }
        }
    }
    for (wb_bundle *b = bundles; b; b = b->next) {
        for (uint32_t i = 0; i < b->count; i++) {
            wb_context *ctx = &b->contexts[i];
            if (ctx->handle && ctx->spec->preference_count) {
                wb_apply_preferences(ctx);
            }
        }
    }
}
