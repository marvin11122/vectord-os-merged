#include "vectord/utf8.h"

int utf8_is_noncharacter(uint32_t cp)
{
    if (cp >= 0xFDD0u && cp <= 0xFDEFu) return 1;
    return (cp & 0xFFFFu) >= 0xFFFEu;
}

int utf8_is_format_control(uint32_t cp)
{
    if (cp == 0xFEFFu) return 1;                              /* BOM / ZWNBSP */
    if (cp >= 0x200Bu && cp <= 0x200Fu) return 1;             /* ZWSP..RLM */
    if (cp >= 0x202Au && cp <= 0x202Eu) return 1;             /* bidi embeddings/override */
    if (cp >= 0x2060u && cp <= 0x2064u) return 1;             /* word joiner / invisibles */
    if (cp >= 0x2066u && cp <= 0x2069u) return 1;             /* bidi isolates */
    if (cp == 0x061Cu || cp == 0x180Eu) return 1;             /* ALM, Mongolian vowel sep. */
    return 0;
}

int utf8_is_combining_mark(uint32_t cp)
{
    if (cp >= 0x0300u && cp <= 0x036Fu) return 1;
    if (cp >= 0x1AB0u && cp <= 0x1AFFu) return 1;
    if (cp >= 0x1DC0u && cp <= 0x1DFFu) return 1;
    if (cp >= 0x20D0u && cp <= 0x20FFu) return 1;
    if (cp >= 0xFE20u && cp <= 0xFE2Fu) return 1;
    return 0;
}

const char *utf8_status_string(utf8_status_t status)
{
    switch (status) {
    case UTF8_OK:               return "OK";
    case UTF8_E_TRUNCATED:      return "TRUNCATED";
    case UTF8_E_OVERLONG:       return "OVERLONG";
    case UTF8_E_SURROGATE:      return "SURROGATE";
    case UTF8_E_RANGE:          return "RANGE";
    case UTF8_E_CONTINUATION:   return "CONTINUATION";
    case UTF8_E_INVALID:        return "INVALID";
    }
    return "UNKNOWN";
}

static int is_continuation(uint8_t b) { return (b & 0xC0u) == 0x80u; }

utf8_status_t utf8_decode_one(const uint8_t *s, size_t len,
                              uint32_t *code_point, size_t *consumed)
{
    if (!s || !code_point || !consumed) return UTF8_E_INVALID;
    if (len == 0) return UTF8_E_TRUNCATED;

    uint8_t b0 = s[0];
    uint32_t cp;
    size_t need;

    if (b0 < 0x80u) {
        *code_point = b0;
        *consumed = 1;
        return UTF8_OK;
    } else if (b0 >= 0xC2u && b0 <= 0xDFu) {
        need = 2; cp = b0 & 0x1Fu;
    } else if (b0 >= 0xE0u && b0 <= 0xEFu) {
        need = 3; cp = b0 & 0x0Fu;
    } else if (b0 >= 0xF0u && b0 <= 0xF4u) {
        need = 4; cp = b0 & 0x07u;
    } else if (b0 == 0xC0u || b0 == 0xC1u) {
        return UTF8_E_OVERLONG;             /* would encode U+0000..U+007F */
    } else if (b0 >= 0xF5u) {
        return UTF8_E_RANGE;                /* 5/6-byte leads, > U+10FFFF space */
    } else {
        return UTF8_E_CONTINUATION;         /* stray 0x80..0xBF lead */
    }

    /* Validate every continuation byte that is present, then truncation.
       This makes a present-but-malformed byte win over a missing tail,
       giving a deterministic, reproducible diagnosis. */
    size_t present = len < need ? len : need;
    for (size_t i = 1; i < present; i++) {
        if (!is_continuation(s[i])) return UTF8_E_CONTINUATION;
    }
    if (len < need) return UTF8_E_TRUNCATED;

    for (size_t i = 1; i < need; i++) cp = (cp << 6) | (uint32_t)(s[i] & 0x3Fu);

    if ((need == 2 && cp < 0x80u) || (need == 3 && cp < 0x800u) ||
        (need == 4 && cp < 0x10000u)) {
        return UTF8_E_OVERLONG;
    }
    if (cp >= 0xD800u && cp <= 0xDFFFu) return UTF8_E_SURROGATE;
    if (cp > 0x10FFFFu) return UTF8_E_RANGE;

    *code_point = cp;
    *consumed = need;
    return UTF8_OK;
}

utf8_status_t utf8_validate(const uint8_t *s, size_t len,
                            utf8_report_t *report)
{
    utf8_report_t local;
    utf8_report_t *r = report ? report : &local;
    *r = (utf8_report_t){0};
    r->input_bytes = len;
    r->error_offset = (size_t)-1;

    if (!s && len != 0) {
        r->error_offset = 0;
        return UTF8_E_INVALID;
    }

    size_t off = 0;
    while (off < len) {
        uint32_t cp = 0;
        size_t used = 0;
        utf8_status_t st = utf8_decode_one(s + off, len - off, &cp, &used);
        if (st != UTF8_OK) {
            r->valid_bytes = off;
            r->error_offset = off;
            r->error_byte = s[off];
            return st;
        }
        r->valid_codepoints++;
        if (cp == 0) r->null_bytes++;
        if (utf8_is_noncharacter(cp)) r->noncharacters++;
        if (utf8_is_format_control(cp)) r->format_controls++;
        if (utf8_is_combining_mark(cp)) r->combining_marks++;
        off += used;
    }
    r->valid_bytes = off;
    return UTF8_OK;
}
