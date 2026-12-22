/* ============================================================================
 * enrle_plugin.cpp — codec plugin `enrle_codec.dll` (plugin name `enrle`,
 * plugin ABI major=2, JSON manifest self-report; see codec-api/ezcplugin.h).
 *
 * Two manifest entries, two INDEPENDENT symbol groups:
 *   entry enrle  — algo_id 10, format 20 (0x14), ext .enrle,  ENRLE
 *                  symbols enrle_{create,encode,decode,destroy,bound}
 *                  = TI DLPC900 Enhanced RLE (CompressionMode::EnhancedRle)
 *   entry enrleb — algo_id 11, format 21 (0x15), ext .barle,  BARLE
 *                  symbols enrleb_{create,encode,decode,destroy,bound}
 *                  = DLPC900 Basic RLE baseline (CompressionMode::BasicRle)
 * display_name BARLE and ext .barle are the registry surface values and are
 * kept verbatim (not renamed to ENRLEB/.enrleb).
 *
 * Algorithm code: ZERO changes. Both entries are a thin interface over the
 * libenrle static sources (enrle::EncodeToBuffer / enrle::DecodeToBuffer,
 * single-byte-pixel call geometry: Encode(data, width, height,
 * pixelBytes=1, mode)).
 *
 * Geometry contract: the plugin ABI carries no geometry argument on
 * encode/decode, so block geometry rides create's params_json:
 *   {"width":W,"height":H,"pixel_bytes":P}  W in [1,65535], H >= 1,
 *   P in [1,4], P default 1; encode input must be exactly W*H*P bytes.
 *   create(NULL) = all defaults: no geometry pinned => encode treats the
 *   whole input as ONE row (width=in_bytes, height=1); decode has no
 *   derivable raw size then and answers ENRLE_ERR_PARAM by contract.
 * Unknown key => ENRLE_ERR_UNSUPPORTED; known key with out-of-domain value
 * or malformed JSON => ENRLE_ERR_PARAM (two-state parameter discipline).
 *
 * caps: legacy (raw byte stripes incl. unit=RAW geometry on bound),
 *       bound (bound group exported and RLE-mandatory),
 *       thread_safe (ctx is immutable after create; libenrle entry points
 *       are reentrant), stateless (per-block streams, no cross-block state).
 * No level knob: enrle/enrleb have none.
 * ============================================================================ */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>

#include <enrle/enrle.h>
#include <enrle/version.h>

#include "ezcplugin.h"

#define ENRLE_CODEC_API __declspec(dllexport)

/* ---- build fingerprint: x.y.z+8hex. The build stamps
 * ENRLE_BUILD_SHA8_RAW with `git rev-parse --short=8 HEAD`; the
 * fallback keeps the plugin shippable from a stamp-less tree. ---- */
#ifndef ENRLE_BUILD_SHA8_RAW
#define ENRLE_BUILD_SHA8_RAW 00000000
#endif
#define ENRLE_STRIFY2(x) #x
#define ENRLE_STRIFY(x) ENRLE_STRIFY2(x)
#define ENRLE_BUILD_SHA8 ENRLE_STRIFY(ENRLE_BUILD_SHA8_RAW)

/* ---- export face (plugin ABI): fixed query symbols + one execution
 * symbol group PER ENTRY, names `<entry canonical name>_<action>`. ---- */
ENRLE_PLUGIN_DECLARE_EXPORTS(ENRLE_CODEC_API);
ENRLE_PLUGIN_DECLARE_CODEC(ENRLE_CODEC_API, enrle);
ENRLE_PLUGIN_DECLARE_CODEC(ENRLE_CODEC_API, enrleb);

/* ---- plugin ctx: opaque handle type (defines the tag that ezcplugin.h
 * forward-declares at global scope); immutable after create => thread_safe
 * + stateless. Must stay at global scope — defining it in a namespace would
 * fork the tag from the exported signatures (C2872). ---- */
struct EnrlePluginCtx {
    enrle::CompressionMode mode;
    std::uint32_t width;        /* 0 = not pinned (encode single-row default) */
    std::uint32_t height;       /* 0 = not pinned                             */
    std::uint32_t pixel_bytes;  /* 1..4, default 1                            */
};

namespace {


/* Static-storage text with lifetime >= DLL, caller never frees:
 * intentionally leaked, no static destructors. */
const char* LeakText(const std::string& s) {
    const std::string* p = new std::string(s);
    return p->c_str();
}

const char* PluginVersionText() {
    static const char* const text = LeakText(
        std::string(ENRLE_VERSION_STRING) + "+" + ENRLE_BUILD_SHA8);
    return text;
}

/* manifest: pure static text, UTF-8 no BOM, no comments, no duplicate keys.
 * Registry rows 10/11 (enrleb display_name BARLE / ext .barle — surface
 * values, kept verbatim). */
std::string ManifestText() {
    std::string m;
    m.reserve(1536);
    m += "{\n";
    m += "  \"manifest\": \"enrle-codec-manifest/1\",\n";
    m += "  \"plugin\": { \"name\": \"enrle\", \"version\": \"";
    m += PluginVersionText();
    m += "\", \"abi\": [2, 0] },\n";
    m += "  \"codecs\": [\n";
    m += "    { \"algo_id\": 10, \"format_id\": 20, \"name\": \"enrle\","
         " \"display_name\": \"ENRLE\",\n";
    m += "      \"ext\": \".enrle\","
         " \"caps\": [\"legacy\", \"bound\", \"thread_safe\", \"stateless\"],\n";
    m += "      \"api\": { \"create\": \"enrle_create\","
         " \"encode\": \"enrle_encode\",\n";
    m += "               \"decode\": \"enrle_decode\","
         " \"destroy\": \"enrle_destroy\",\n";
    m += "               \"bound\": \"enrle_bound\" } },\n";
    m += "    { \"algo_id\": 11, \"format_id\": 21, \"name\": \"enrleb\","
         " \"display_name\": \"BARLE\",\n";
    m += "      \"ext\": \".barle\","
         " \"caps\": [\"legacy\", \"bound\", \"thread_safe\", \"stateless\"],\n";
    m += "      \"api\": { \"create\": \"enrleb_create\","
         " \"encode\": \"enrleb_encode\",\n";
    m += "               \"decode\": \"enrleb_decode\","
         " \"destroy\": \"enrleb_destroy\",\n";
    m += "               \"bound\": \"enrleb_bound\" } }\n";
    m += "  ]\n";
    m += "}";
    return m;
}

/* ---- minimal flat-integer-object params reader (no JSON library on the
 * plugin side). Grammar: '{' ws (member (',' member)*)?
 * ws '}' ; member = string ':' integer. Anything malformed is ENRLE_ERR_PARAM;
 * an unknown KEY is the distinct ENRLE_ERR_UNSUPPORTED (two-state). ---- */
struct ParamsScan {
    const char* s;
    std::size_t i = 0;
    bool bad = false;  /* malformed JSON surface */

    void Ws() {
        while (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r') ++i;
    }
    bool Eat(char c) {
        Ws();
        if (s[i] != c) { bad = true; return false; }
        ++i;
        return true;
    }
    /* key: plain ASCII string only (escapes / control chars rejected) */
    std::string Key() {
        if (!Eat('"')) return {};
        std::string k;
        for (;;) {
            const char c = s[i];
            if (c == '"') { ++i; return k; }
            if (c == '\0' || c == '\\' ||
                (unsigned char)c < 0x20) { bad = true; return {}; }
            k.push_back(c);
            ++i;
        }
    }
    bool Int(std::int64_t* out) {
        Ws();
        bool neg = false;
        if (s[i] == '-') { neg = true; ++i; }
        if (s[i] < '0' || s[i] > '9') { bad = true; return false; }
        std::int64_t v = 0;
        while (s[i] >= '0' && s[i] <= '9') {
            if (v > (std::int64_t(1) << 55)) { bad = true; return false; }
            v = v * 10 + (s[i] - '0');
            ++i;
        }
        *out = neg ? -v : v;
        return true;
    }
};

/* domain: width in [1,65535] (the DLPC900 pattern-header width field is
 * 16-bit), pixel_bytes 1..4 (libenrle pixel-size face), height >= 1. */
bool InDomain(const std::string& key, std::int64_t v) {
    if (key == "width")       return v >= 1 && v <= 65535;
    if (key == "height")      return v >= 1 && v <= 2147483647;
    if (key == "pixel_bytes") return v >= 1 && v <= 4;
    return false;
}

/* returns ENRLE_OK / ENRLE_ERR_PARAM / ENRLE_ERR_UNSUPPORTED */
int ParseParams(const char* params_json, EnrlePluginCtx* ctx) {
    if (params_json == nullptr) return ENRLE_OK;  /* NULL = all defaults */
    ParamsScan ps{params_json};
    if (!ps.Eat('{')) return ENRLE_ERR_PARAM;
    ps.Ws();
    if (ps.s[ps.i] == '}') {
        ++ps.i;
        ps.Ws();
        return ps.s[ps.i] == '\0' ? ENRLE_OK : ENRLE_ERR_PARAM;
    }
    bool seen_w = false, seen_h = false, seen_p = false;
    for (;;) {
        const std::string key = ps.Key();
        if (ps.bad) return ENRLE_ERR_PARAM;
        /* two-state: the KEY decides UNSUPPORTED before its value is
         * even parsed — an unknown knob is not masked by a malformed value */
        if (key != "width" && key != "height" && key != "pixel_bytes") {
            return ENRLE_ERR_UNSUPPORTED;
        }
        if (!ps.Eat(':')) return ENRLE_ERR_PARAM;
        std::int64_t v = 0;
        if (!ps.Int(&v)) return ENRLE_ERR_PARAM;
        bool* seen = key == "width" ? &seen_w
                   : key == "height" ? &seen_h : &seen_p;
        if (*seen) return ENRLE_ERR_PARAM;  /* duplicate key */
        *seen = true;
        if (!InDomain(key, v)) return ENRLE_ERR_PARAM;
        if (key == "width") ctx->width = static_cast<std::uint32_t>(v);
        else if (key == "height") ctx->height = static_cast<std::uint32_t>(v);
        else ctx->pixel_bytes = static_cast<std::uint32_t>(v);
        ps.Ws();
        if (ps.s[ps.i] == ',') { ++ps.i; continue; }
        break;
    }
    if (!ps.Eat('}')) return ENRLE_ERR_PARAM;
    ps.Ws();
    if (ps.s[ps.i] != '\0') return ENRLE_ERR_PARAM;
    /* block geometry is all-or-nothing (encode needs both or neither) */
    if ((ctx->width == 0) != (ctx->height == 0)) return ENRLE_ERR_PARAM;
    return ENRLE_OK;
}

/* ---- shared entry bodies (mode is the ONLY per-entry difference; the
 * export face stays two independent symbol groups per the v2 ruling). ---- */

int CreateCore(enrle::CompressionMode mode, const char* params_json,
               EnrlePluginCtx** out) {
    if (out == nullptr) return ENRLE_ERR_NULL;
    *out = nullptr;
    EnrlePluginCtx* ctx = new (std::nothrow) EnrlePluginCtx();
    if (ctx == nullptr) return ENRLE_ERR_NULL;
    ctx->mode = mode;
    ctx->width = 0;
    ctx->height = 0;
    ctx->pixel_bytes = 1;
    const int rc = ParseParams(params_json, ctx);
    if (rc != ENRLE_OK) {
        delete ctx;
        return rc;
    }
    *out = ctx;
    return ENRLE_OK;
}

int EncodeCore(EnrlePluginCtx* ctx, const std::uint8_t* in, std::uint32_t in_bytes,
               std::uint8_t* out, std::uint32_t out_cap,
               std::uint32_t* out_bytes) {
    if (out_bytes == nullptr) return ENRLE_ERR_NULL;
    *out_bytes = 0;
    if (ctx == nullptr || in == nullptr || out == nullptr) return ENRLE_ERR_NULL;
    if (in_bytes == 0) return ENRLE_ERR_LEN;

    /* geometry: pinned at create, else the create(NULL) default = one row */
    std::uint64_t w = ctx->width;
    std::uint64_t h = ctx->height;
    const std::uint64_t pb = ctx->pixel_bytes;
    if (w == 0) { w = in_bytes; h = 1; }
    if (w * h * pb != static_cast<std::uint64_t>(in_bytes)) return ENRLE_ERR_LEN;

    /* capacity face = libenrle's documented sufficient bound
     * (cap >= w*h*2 + h*4 + 64). Pre-checked so ERR_CAP is guaranteed
     * zero write-through. */
    const std::uint64_t need = w * h * 2ull + h * 4ull + 64ull;
    if (need > 0xFFFFFFFFull || static_cast<std::uint64_t>(out_cap) < need) {
        return ENRLE_ERR_CAP;
    }

    std::size_t out_size = 0;
    const auto st = enrle::EncodeToBuffer(
        in, static_cast<int>(w), static_cast<int>(h),
        static_cast<int>(pb), ctx->mode, out, out_cap, out_size);
    if (st != enrle::StatusCode::Ok) {
        /* EncodeToBuffer writes nothing usable on failure; do not claim bytes
         * and do not leave the buffer semantics to chance. */
        switch (st) {
            case enrle::StatusCode::BufferTooSmall:
                return ENRLE_ERR_CAP;
            case enrle::StatusCode::InvalidArgument:
                return ENRLE_ERR_DIM;
            default:
                return ENRLE_ERR_MALFORMED;
        }
    }
    *out_bytes = static_cast<std::uint32_t>(out_size);
    return ENRLE_OK;
}

int DecodeCore(EnrlePluginCtx* ctx, const std::uint8_t* in, std::uint32_t in_bytes,
               std::uint8_t* out, std::uint32_t out_cap,
               std::uint32_t* out_bytes) {
    if (out_bytes == nullptr) return ENRLE_ERR_NULL;
    *out_bytes = 0;
    if (ctx == nullptr || in == nullptr || out == nullptr) return ENRLE_ERR_NULL;
    if (in_bytes == 0) return ENRLE_ERR_LEN;
    /* decode needs an explicit raw geometry (stream size says nothing about
     * it); create(NULL) => ENRLE_ERR_PARAM by contract, see header banner. */
    if (ctx->width == 0 || ctx->height == 0) return ENRLE_ERR_PARAM;
    const std::uint64_t w = ctx->width;
    const std::uint64_t h = ctx->height;
    const std::uint64_t pb = ctx->pixel_bytes;
    const std::uint64_t raw = w * h * pb;
    if (raw > 0xFFFFFFFFull) return ENRLE_ERR_DIM;
    if (static_cast<std::uint64_t>(out_cap) < raw) return ENRLE_ERR_CAP;

    std::uint8_t bg[4] = {0, 0, 0, 0};  /* padding=0: background stays zero */
    const auto st = enrle::DecodeToBuffer(
        in, static_cast<std::size_t>(in_bytes), static_cast<int>(w),
        static_cast<int>(h), static_cast<int>(pb), ctx->mode, bg, out);
    if (st != enrle::StatusCode::Ok) {
        /* DecodeToBuffer materializes the full raw face even on failure;
         * the ABI contract is *out_bytes=0 on failure either way. */
        switch (st) {
            case enrle::StatusCode::InvalidArgument:
                return ENRLE_ERR_DIM;
            case enrle::StatusCode::BufferTooSmall:
                return ENRLE_ERR_CAP;
            default:
                return ENRLE_ERR_MALFORMED;
        }
    }
    *out_bytes = static_cast<std::uint32_t>(raw);
    return ENRLE_OK;
}

void DestroyCore(EnrlePluginCtx* ctx) { delete ctx; }

/* bound: minimum safe encode capacity for a geometry (w==0||h==0 -> 16;
 * else w*h*2 + h*4 + 64 saturating at UINT32_MAX). Geometry projections:
 *   unit PIXELS/RAW: pixels/row = width (stride, when larger, wins — the
 *     static path encodes padded stride rows);
 *   unit BITS: byte-as-pixel projection (pixels = ceil(bits/8), pb=1). */
std::uint32_t BoundCore(const enrle_geom* geom) {
    if (geom == nullptr) return 16;
    std::uint64_t per_row = 0;
    if (geom->unit == ENRLE_UNIT_BITS) {
        per_row = (static_cast<std::uint64_t>(geom->width_bits_or_pixels) + 7) / 8;
    } else {
        const std::uint32_t pb =
            geom->pixel_bytes != 0 ? geom->pixel_bytes : 1u;
        per_row = static_cast<std::uint64_t>(geom->width_bits_or_pixels) * pb;
        if (static_cast<std::uint64_t>(geom->stride) > per_row) {
            per_row = geom->stride;
        }
    }
    const std::uint64_t h = geom->height;
    if (per_row == 0 || h == 0) return 16;
    const std::uint64_t need = per_row * h * 2ull + h * 4ull + 64ull;
    return need > 0xFFFFFFFFull ? 0xFFFFFFFFu
                                : static_cast<std::uint32_t>(need);
}

}  // namespace

/* ------------------------------------------------ fixed query symbols
 * Both return DLL static-storage JSON text (UTF-8 no BOM, no comments, no
 * duplicate keys), lifetime >= DLL, caller never frees. */
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API const char* get_codec_manifest(void) {
    static const char* const text = LeakText(ManifestText());
    return text;
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API const char* get_version(void) {
    static const char* const text = LeakText(
        std::string("{\"abi\":[2,0],\"manifest\":\"") +
        ENRLE_PLUGIN_MANIFEST_SCHEMA + "\",\"plugin_version\":\"" +
        PluginVersionText() + "\"}");
    return text;
}

/* ---------------------------------------------------------- entry enrle
 * TI DLPC900 Enhanced RLE — algo_id 10, format 20 (0x14), .enrle / ENRLE */
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API int enrle_create(
    const char* params_json, EnrlePluginCtx** out) {
    return CreateCore(enrle::CompressionMode::EnhancedRle, params_json,
                      out);
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API int enrle_encode(
    EnrlePluginCtx* handle, const std::uint8_t* in, std::uint32_t in_bytes,
    std::uint8_t* out, std::uint32_t out_cap, std::uint32_t* out_bytes) {
    return EncodeCore(handle, in, in_bytes, out, out_cap, out_bytes);
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API int enrle_decode(
    EnrlePluginCtx* handle, const std::uint8_t* in, std::uint32_t in_bytes,
    std::uint8_t* out, std::uint32_t out_cap, std::uint32_t* out_bytes) {
    return DecodeCore(handle, in, in_bytes, out, out_cap, out_bytes);
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API void enrle_destroy(
    EnrlePluginCtx* handle) {
    DestroyCore(handle);
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API std::uint32_t enrle_bound(
    EnrlePluginCtx* handle, const enrle_geom* geom) {
    (void)handle;
    return BoundCore(geom);
}

/* ---------------------------------------------------------- entry enrleb
 * DLPC900 Basic RLE baseline — algo_id 11, format 21 (0x15), .barle / BARLE */
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API int enrleb_create(
    const char* params_json, EnrlePluginCtx** out) {
    return CreateCore(enrle::CompressionMode::BasicRle, params_json, out);
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API int enrleb_encode(
    EnrlePluginCtx* handle, const std::uint8_t* in, std::uint32_t in_bytes,
    std::uint8_t* out, std::uint32_t out_cap, std::uint32_t* out_bytes) {
    return EncodeCore(handle, in, in_bytes, out, out_cap, out_bytes);
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API int enrleb_decode(
    EnrlePluginCtx* handle, const std::uint8_t* in, std::uint32_t in_bytes,
    std::uint8_t* out, std::uint32_t out_cap, std::uint32_t* out_bytes) {
    return DecodeCore(handle, in, in_bytes, out, out_cap, out_bytes);
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API void enrleb_destroy(
    EnrlePluginCtx* handle) {
    DestroyCore(handle);
}
ENRLE_PLUGIN_EXTERN_C ENRLE_CODEC_API std::uint32_t enrleb_bound(
    EnrlePluginCtx* handle, const enrle_geom* geom) {
    (void)handle;
    return BoundCore(geom);
}
