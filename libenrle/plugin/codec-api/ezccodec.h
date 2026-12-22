/* ============================================================================
 * ezccodec.h — unified codec interface, shared header (header-only, v1 line).
 *
 * This header is the compilable projection of the project codec API spec
 * v1.0. Red line: a purely additive unification layer; it never replaces or
 * deprecates any existing per-repository codec API.
 *
 * Status: the plugin self-report line (ezcplugin.h, major=2, internal JSON
 * manifest query) is the current plugin face. The v1 structs/enums here
 * (ABI_VERSION=101) are retained unchanged as the historical compatibility
 * face — not deprecated, no further extension.
 *
 * Usage (per-repo codec adapter, rle4k as the example):
 *   1. Define the export macro in the repo (template, STATIC checked first):
 *        #if   defined(ENRLE_RLE4K_STATIC)
 *        #     define ENRLE_RLE4K_API
 *        #elif defined(ENRLE_RLE4K_BUILD)
 *        #     define ENRLE_RLE4K_API __declspec(dllexport)
 *        #else
 *        #     define ENRLE_RLE4K_API __declspec(dllimport)
 *        #endif
 *   2. Declare the single exported symbol:
 *        ENRLE_CODEC_DECLARE_ENTRY(ENRLE_RLE4K_API, rle4k);
 *      which expands to extern "C" const EnrleCodecVtbl* enrle_rle4k_codec(void);
 *   3. Static convenience linking (MSVC only; the call must sit at column 0
 *      and MUST NOT carry a trailing semicolon):
 *        ENRLE_CODEC_LINK_LIB(rle4k)
 *   4. Module form (one DLL reports N algorithms): additionally declare
 *        ENRLE_CODEC_DECLARE_MODULE(ENRLE_RLE4K_API);
 *      and provide a static enrle_codec_module_desc entry table; the loader
 *      prefers the module symbol and falls back to the single symbol.
 * ========================================================================== */

#ifndef ENRLE_EZCCODEC_H
#define ENRLE_EZCCODEC_H

#include <stddef.h>
#include <stdint.h>

#define ENRLE_CODEC_ABI_VERSION 101u  /* major*100+minor; v1.0=100; the param-spec addition raised the minor to 101 */

#ifdef __cplusplus
extern "C" {
#endif

/* ---- status codes: unified negative set (positive-code repos map inside their adapter) ---- */
typedef enum enrle_status {
    ENRLE_OK             = 0,
    ENRLE_ERR_NULL       = -1,   /* required pointer is null                 */
    ENRLE_ERR_DIM        = -2,   /* illegal geometry (width/height)          */
    ENRLE_ERR_STRIDE     = -3,   /* illegal row stride                       */
    ENRLE_ERR_LEN        = -4,   /* illegal input length                     */
    ENRLE_ERR_PARAM      = -5,   /* illegal parameter key/value              */
    ENRLE_ERR_CAP        = -100, /* output capacity insufficient — checked up-front, zero write-through */
    ENRLE_ERR_MALFORMED  = -101, /* corrupted stream (decode)                */
    ENRLE_ERR_UNSUPPORTED = -102 /* capability absent (empty slot, unsupported knob) */
} enrle_status;

/* ---- caps bitmap (enrle_codec_info.caps): declaration and empty slots must be mutually exact ---- */
#define ENRLE_CAPS_HAS_LEGACY  0x00000001u /* supports unit=RAW plain byte streams (legacy path) */
#define ENRLE_CAPS_HAS_BOUND   0x00000002u /* encode_bound is non-null                            */
#define ENRLE_CAPS_THREAD_SAFE 0x00000004u /* one ctx may be called concurrently                  */
#define ENRLE_CAPS_STATELESS   0x00000008u /* no cross-block history (reorderable/independently decodable) */
#define ENRLE_CAPS_PARAM_SET   0x00000010u /* set_param is non-null (level/variant knobs)         */

/* ---- geometry: one struct covers both the bit-plane and the byte-pixel/byte-stream models ---- */
typedef enum enrle_unit {
    ENRLE_UNIT_BITS   = 0, /* bit-plane: width = bits per raster line (native rle4k-family model) */
    ENRLE_UNIT_PIXELS = 1, /* byte pixels: width = pixel count, pixel_bytes = bytes per pixel     */
    ENRLE_UNIT_RAW    = 2  /* plain byte stream: width = bytes in this segment, height=1, stride=0 */
} enrle_unit;

typedef struct enrle_geom {
    uint32_t width_bits_or_pixels; /* see the unit meanings above        */
    uint32_t height;               /* raster lines; RAW = 1              */
    uint32_t stride;               /* row pitch in bytes; RAW = 0        */
    uint32_t pixel_bytes;          /* bytes/pixel; BITS=0, RAW=1         */
    enrle_unit unit;
} enrle_geom;
/* geom is never NULL. The RAW path must also declare ENRLE_CAPS_HAS_LEGACY,
 * otherwise the codec answers ENRLE_ERR_PARAM. */

/* ---- self-description and parameters ---- */
typedef struct enrle_codec_info {
    uint32_t    abi;      /* major*100+minor; consumers must check major equality */
    uint32_t    algo_id;  /* central algorithm-registry slot id                    */
    const char* name;     /* canonical name (lowercase, matches the registry)      */
    const char* version;  /* library version string (not the ABI version)          */
    uint32_t    caps;     /* ENRLE_CAPS_* bitmap                                   */
} enrle_codec_info;

/* Key/value knobs: key is a stable lowercase string ("level", "variant"), the
 * same key keeps the same meaning across repos. */
typedef struct enrle_param { const char* key; int64_t value; } enrle_param;

/* ---- param-spec self-description (v1 minor 101 addition) ----
 * Attached as the EnrleCodecVtbl tail field param_spec_list below; reachability
 * is decided by vt_size, and old consumers follow the forward-compatibility rule
 * and never touch tail fields. Pure addition — no v1.0 field was changed. */

/* Knob value-domain kind. */
typedef enum enrle_param_kind {
    ENRLE_PARAM_RANGE = 0, /* integer range: valid values are [min_value, max_value] */
    ENRLE_PARAM_ENUM  = 1  /* enum: valid values are listed per rung in enum_values  */
} enrle_param_kind;

/* One enum rung: value is the enrle_param/set_param value; label is a stable lowercase string. */
typedef struct enrle_param_value {
    int64_t     value;
    const char* label;
} enrle_param_value;

/* Per-knob self-description: the producer reports key/domain/default/rungs.
 * struct_size works like vt_size — consumers only touch fields covered by it. */
typedef struct enrle_param_spec {
    uint32_t                struct_size;   /* must be sizeof(enrle_param_spec)              */
    const char*             key;           /* stable key name, same as enrle_param.key      */
    enrle_param_kind        kind;
    int64_t                 min_value;     /* RANGE: lower bound; ENUM: min of the rungs    */
    int64_t                 max_value;     /* RANGE: upper bound; ENUM: max of the rungs    */
    int64_t                 default_value; /* value in effect when create() takes defaults  */
    uint32_t                enum_count;    /* ENUM: rung count; RANGE: must be 0            */
    const enrle_param_value* enum_values;  /* ENUM: array of enum_count; RANGE: NULL        */
} enrle_param_spec;

typedef struct EnrleCodecCtx EnrleCodecCtx;  /* opaque ctx; consumers must not inspect its layout */

/* ---- vtable: field order IS the ABI, reordering forbidden; extend only at the tail and bump minor ---- */
typedef struct EnrleCodecVtbl {
    size_t vt_size;  /* producers must fill sizeof(EnrleCodecVtbl); consumers use it for forward compat */

    /* info: callable any time (incl. before create), returns a static constant, never null. */
    const enrle_codec_info* (*info)(void);

    /* create: params=NULL && n=0 means all defaults; on success returns ENRLE_OK with *out non-null. */
    int (*create)(const enrle_param* params, uint32_t n, EnrleCodecCtx** out);

    /* encode/decode: on success ENRLE_OK with *written = output bytes; on failure a negative
     * enrle_status with *written = 0; capacity shortfall must answer ENRLE_ERR_CAP with zero
     * write-through. */
    int (*encode)(EnrleCodecCtx* ctx, const uint8_t* in, uint32_t in_bytes,
                  const enrle_geom* geom, uint8_t* out, uint32_t cap,
                  uint32_t* written);
    int (*decode)(EnrleCodecCtx* ctx, const uint8_t* in, uint32_t in_bytes,
                  const enrle_geom* geom, uint8_t* out, uint32_t cap,
                  uint32_t* written);

    /* encode_bound: optional; non-null iff caps has ENRLE_CAPS_HAS_BOUND. Returns the minimum safe capacity. */
    uint32_t (*encode_bound)(EnrleCodecCtx* ctx, const enrle_geom* geom);

    /* set_param: optional; non-null iff caps has ENRLE_CAPS_PARAM_SET. Unsupported keys answer
     * ENRLE_ERR_UNSUPPORTED (not ERR_PARAM). */
    int (*set_param)(EnrleCodecCtx* ctx, const char* key, int64_t value);

    /* error_string: never null; any code (incl. values outside this header) must map to a readable static string. */
    const char* (*error_string)(int code);

    /* destroy: accepts NULL as a no-op; ctx must not be used after destroy. */
    void (*destroy)(EnrleCodecCtx* ctx);

    /* ---- tail extension: these fields are NOT part of the v1.0 layout.
     * Producers implementing them fill vt_size = sizeof(EnrleCodecVtbl)
     * (valid from abi=101); producers without them may fill
     * ENRLE_CODEC_VTBL_V1_SIZE and old consumers gate access by vt_size.
     * Optional: implementers may leave them NULL. Old consumers may only
     * access a tail field when vt_size covers it. */
    const enrle_param_spec* (*param_spec_list)(uint32_t* out_count);
} EnrleCodecVtbl;

/* ---- module enumeration (one module symbol per DLL reporting N entries) ---- */

/* One registry slot = one entry (multi-algorithm repos split per slot). */
typedef struct enrle_codec_module_entry {
    uint32_t           struct_size; /* must be sizeof(enrle_codec_module_entry); consumers only
                                     * touch fields covered by it (same tail-extension rule)      */
    uint32_t           algo_id;     /* central algorithm-registry slot id                         */
    const char*        name;        /* canonical name = <algo> in enrle_<algo>_codec = info()->name */
    const EnrleCodecVtbl* (*factory)(void); /* idempotent: repeat calls return the same static
                                             * vtable; callable any time; factory()->info()'s
                                             * algo_id/name must match the entry                  */
} enrle_codec_module_entry;

/* Return value of enrle_codec_module(): a DLL-level module descriptor (static
 * storage, lifetime not shorter than the DLL itself). */
typedef struct enrle_codec_module_desc {
    uint32_t                       abi_version;  /* major*100+minor; consumers use it only when major matches */
    uint32_t                       vt_size;      /* must be sizeof(enrle_codec_module_desc)                   */
    uint32_t                       entry_count;  /* >=1; entry array starts at entries                        */
    const enrle_codec_module_entry* entries;     /* handshake/validation order per the spec                   */
} enrle_codec_module_desc;

/* v1.0 layout size = offset of the first tail field. Producers predating the
 * addition must fill this value (abi stays 100); later producers fill
 * sizeof(EnrleCodecVtbl) and enable tail fields as the minor bumps. */
#define ENRLE_CODEC_VTBL_V1_SIZE ((size_t)offsetof(EnrleCodecVtbl, param_spec_list))

/* Minimum reachable module descriptor: consumers require desc->vt_size to at
 * least cover the entries field. */
#define ENRLE_CODEC_MODULE_REQUIRED_SIZE \
    ((size_t)(offsetof(enrle_codec_module_desc, entries) + \
              sizeof(((enrle_codec_module_desc*)0)->entries)))

/* param_spec_list reachability test (same vt_size forward-compat mechanism). */
#define ENRLE_VTBL_HAS_PARAM_SPEC(vt) \
    ((vt) != NULL && (vt)->vt_size >= \
     (offsetof(EnrleCodecVtbl, param_spec_list) + sizeof((vt)->param_spec_list)))

/* ---- declaration macros (used in consumer headers; definitions live here, single point of maintenance) ---- */
#ifdef __cplusplus
#  define ENRLE_CODEC_EXTERN_C extern "C"
#else
#  define ENRLE_CODEC_EXTERN_C
#endif

/* The single exported symbol per codec repo: enrle_<algo>_codec. api_macro is
 * defined per repo following the template at the top of this header. */
#define ENRLE_CODEC_DECLARE_ENTRY(api_macro, algo) \
    ENRLE_CODEC_EXTERN_C api_macro const EnrleCodecVtbl *enrle_##algo##_codec(void)

/* Module-form declaration macro: generates the per-DLL module symbol
 * enrle_codec_module(). Coexists with ENRLE_CODEC_DECLARE_ENTRY; the loader
 * prefers the module symbol and falls back to the single symbol. */
#define ENRLE_CODEC_DECLARE_MODULE(api_macro) \
    ENRLE_CODEC_EXTERN_C api_macro const enrle_codec_module_desc *enrle_codec_module(void)

/* Static convenience linking: only MSVC emits comment(lib).
 * Pitfall (probe-proven): the macro call must sit at column 0 with no `#`
 * prefix (otherwise the macro name parses as a directive -> C1021); the body
 * uses __pragma, not #pragma (directives cannot expand from macro bodies). */
#if defined(_MSC_VER)
#  define ENRLE_CODEC_LINK_LIB(libname) __pragma(comment(lib, #libname ".lib"))
#else
#  define ENRLE_CODEC_LINK_LIB(libname)
#endif

#ifdef __cplusplus
}  /* extern "C" */
#endif

#endif /* ENRLE_EZCCODEC_H */
