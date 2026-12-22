/* ============================================================================
 * ezcplugin.h — codec plugin ABI v2 (header-only, major=2, JSON manifest
 * self-report).
 *
 * Authoritative text: codec plugin ABI spec v2.0; this header is its
 * compilable projection. The v1 ezccodec.h structs/enums are borrowed below
 * unchanged as the historical compatibility face.
 *
 * Export face (identical for every plugin):
 *   1. Two fixed query symbols (every plugin must export exactly these two;
 *      a missing symbol = load-time rejection, named in the rejection):
 *        const char* get_codec_manifest(void);  // manifest JSON text
 *        const char* get_version(void);         // {"abi":[2,0],"manifest":"enrle-codec-manifest/1","plugin_version":"x.y.z+8hex"}
 *      Return value = JSON text in DLL static storage (UTF-8 without BOM,
 *      no comments, no duplicate keys — a violation counts as parse
 *      failure); the caller never frees it; lifetime not shorter than the
 *      DLL itself.
 *   2. Execution symbol groups (one group per manifest entry, independently
 *      named): <entry canonical name>_<action>, action in {create, encode,
 *      decode, destroy, bound}; e.g. enrle_create, enrleb_encode.
 *      **No extra vendor prefix in the symbol name.** Names exist only in
 *      the manifest (resolved via GetProcAddress at load time); runtime
 *      calls go through the opaque handle. One DLL may carry several
 *      entries, each pointing at its own group; two entries sharing one
 *      group = load-time rejection (named).
 *
 * Usage (plugin side):
 *   ENRLE_PLUGIN_DECLARE_EXPORTS(ENRLE_<ALGO>_API);        // fixed query pair
 *   ENRLE_PLUGIN_DECLARE_CODEC(ENRLE_<ALGO>_API, enrle);   // once per entry
 *     (the name is the convention; the manifest is authoritative)
 * ============================================================================ */
#ifndef ENRLE_EZCPLUGIN_H
#define ENRLE_EZCPLUGIN_H

#include <stddef.h>
#include <stdint.h>
#include "ezccodec.h"  /* borrows the v1 enrle_status / enrle_geom compatibility face, unchanged */

#define ENRLE_PLUGIN_ABI_MAJOR 2u  /* get_version abi[0] must equal this; anything else is rejected at load (abi 1.x always rejected) */
#define ENRLE_PLUGIN_ABI_MINOR 0u  /* abi[1]; a minor bump may only add optional manifest fields */
#define ENRLE_PLUGIN_MANIFEST_SCHEMA "enrle-codec-manifest/1"

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque handle: entries are unrelated to each other; consumers must not
 * inspect its memory layout (a new type, unrelated to the v1 EnrleCodecCtx). */
typedef struct EnrlePluginCtx EnrlePluginCtx;

/* ---- unified execution prototypes (one symbol group per entry; symbol
 * name = <entry canonical name>_<action>, named by manifest.codecs[].api) ----
 * create: params_json = task-line JSON object, UTF-8 (e.g. {"level":1};
 *   plugin-private knobs ride the same channel). NULL = all defaults (no
 *   indirection layer for entry parameters). Unknown key answers
 *   ENRLE_ERR_UNSUPPORTED; a known key with an out-of-domain value answers
 *   ENRLE_ERR_PARAM. Success returns ENRLE_OK with *out non-null; failure
 *   returns a negative code with *out = NULL. */
typedef int (*enrle_plugin_create_fn)(const char* params_json, EnrlePluginCtx** out);

/* encode/decode: success returns ENRLE_OK with *out_bytes = bytes written;
 * failure returns a negative enrle_status with *out_bytes = 0; capacity
 * shortfall must answer ENRLE_ERR_CAP with zero write-through (the v1
 * capacity red line carries over). */
typedef int (*enrle_plugin_encode_fn)(EnrlePluginCtx* handle, const uint8_t* in, uint32_t in_bytes,
                                      uint8_t* out, uint32_t out_cap, uint32_t* out_bytes);
typedef enrle_plugin_encode_fn enrle_plugin_decode_fn;

/* bound (optional action): capacity upper bound. Mandatory for the RLE
 * family; the geometry stays the C struct (enrle_geom = the v1 type).
 * manifest.api.bound present <=> the loader resolves the symbol; an
 * unresolvable symbol = whole-plugin rejection (named). Returns the minimum
 * safe capacity. */
typedef uint32_t (*enrle_plugin_bound_fn)(EnrlePluginCtx* handle, const enrle_geom* geom);

/* destroy: accepts NULL as a no-op; the handle must not be used after. */
typedef void (*enrle_plugin_destroy_fn)(EnrlePluginCtx* handle);

/* ---- pointer types for the fixed query symbols (held by the loader after GetProcAddress) ---- */
typedef const char* (*enrle_plugin_get_manifest_fn)(void);
typedef const char* (*enrle_plugin_get_version_fn)(void);

#ifdef __cplusplus
#  define ENRLE_PLUGIN_EXTERN_C extern "C"
#else
#  define ENRLE_PLUGIN_EXTERN_C
#endif

/* Declaration macro for the two fixed query symbols (api_macro is defined
 * per repo following the ezccodec.h template; STATIC is checked first). */
#define ENRLE_PLUGIN_DECLARE_EXPORTS(api_macro) \
    ENRLE_PLUGIN_EXTERN_C api_macro const char* get_codec_manifest(void); \
    ENRLE_PLUGIN_EXTERN_C api_macro const char* get_version(void)

/* Execution symbol-group declaration macro: generates
 * <entry>_{create,encode,decode,destroy,bound} — independent naming per
 * entry, no extra prefix; one call per entry (enrle_create…, enrleb_create…).
 * Two entries sharing a group = whole-plugin rejection at the load gate.
 * This macro is a repo-side declaration convenience only; the loader honors
 * only the names written in manifest.codecs[].api — a repo-side symbol
 * diverging from the manifest = consistency-gate FAIL. */
#define ENRLE_PLUGIN_FN(action, family) family##_##action
#define ENRLE_PLUGIN_DECLARE_CODEC(api_macro, family) \
    ENRLE_PLUGIN_EXTERN_C api_macro int ENRLE_PLUGIN_FN(create, family)(const char* params_json, EnrlePluginCtx** out); \
    ENRLE_PLUGIN_EXTERN_C api_macro int ENRLE_PLUGIN_FN(encode, family)(EnrlePluginCtx* handle, const uint8_t* in, uint32_t in_bytes, uint8_t* out, uint32_t out_cap, uint32_t* out_bytes); \
    ENRLE_PLUGIN_EXTERN_C api_macro int ENRLE_PLUGIN_FN(decode, family)(EnrlePluginCtx* handle, const uint8_t* in, uint32_t in_bytes, uint8_t* out, uint32_t out_cap, uint32_t* out_bytes); \
    ENRLE_PLUGIN_EXTERN_C api_macro void ENRLE_PLUGIN_FN(destroy, family)(EnrlePluginCtx* handle); \
    ENRLE_PLUGIN_EXTERN_C api_macro uint32_t ENRLE_PLUGIN_FN(bound, family)(EnrlePluginCtx* handle, const enrle_geom* geom)

#ifdef __cplusplus
}  /* extern "C" */
#endif

#endif /* ENRLE_EZCPLUGIN_H */
