#pragma once
#include <stddef.h>
#include <stdint.h>

/*
 * Strict, length-aware UTF-8 (RFC 3629) validation.
 *
 * Semantics, deliberately:
 *  - Input is (pointer,length), never NUL-terminated. An embedded U+0000
 *    is a valid codepoint and is counted, not a terminator.
 *  - No normalization is performed and bytes are never rewritten.
 *    NFC and NFD forms of the same visual text therefore validate
 *    independently and are NOT equal as byte/codepoint sequences.
 *  - Homoglyphs (Latin/Cyrillic/Greek/Armenian look-alikes) are distinct
 *    codepoints; visual similarity is never treated as equality.
 *  - Overlong forms, UTF-16 surrogates (U+D800..U+DFFF), codepoints
 *    above U+10FFFF, truncated sequences, stray/bad continuations and
 *    leads >= 0xF5 are rejected with a stable status and the byte
 *    offset of the offending sequence.
 *  - Noncharacters (U+FDD0..U+FDEF, xFFFE/xFFFF) and format controls
 *    (zero-width / bidi controls) are valid scalar values, but are
 *    counted in the report so callers can flag them explicitly.
 */

typedef enum {
    UTF8_OK = 0,
    UTF8_E_TRUNCATED,
    UTF8_E_OVERLONG,
    UTF8_E_SURROGATE,
    UTF8_E_RANGE,
    UTF8_E_CONTINUATION,
    UTF8_E_INVALID
} utf8_status_t;

typedef struct {
    size_t input_bytes;        /* total bytes handed to the validator */
    size_t valid_bytes;        /* bytes of the valid prefix (== input_bytes when OK) */
    size_t valid_codepoints;   /* codepoints in the valid prefix */
    size_t null_bytes;         /* U+0000 count in the valid prefix */
    size_t noncharacters;      /* U+FDD0..FDEF / xFFFE / xFFFF in valid prefix */
    size_t format_controls;    /* zero-width + bidi controls in valid prefix */
    size_t combining_marks;    /* common combining ranges in valid prefix */
    size_t error_offset;       /* start offset of first bad sequence, SIZE_MAX if OK */
    uint8_t error_byte;        /* first byte of the bad sequence (0 when OK) */
} utf8_report_t;

/* Decode one codepoint. On error *consumed is left untouched. */
utf8_status_t utf8_decode_one(const uint8_t *s, size_t len,
                              uint32_t *code_point, size_t *consumed);

/* Validate a whole buffer; fills *report when non-NULL. */
utf8_status_t utf8_validate(const uint8_t *s, size_t len,
                            utf8_report_t *report);

int utf8_is_noncharacter(uint32_t cp);
int utf8_is_format_control(uint32_t cp);
int utf8_is_combining_mark(uint32_t cp);
const char *utf8_status_string(utf8_status_t status);
