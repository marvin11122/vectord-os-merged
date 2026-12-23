#include "vectord/types.h"
#include "vectord/serial.h"
#include "vectord/utf8.h"
#include "vectord/memory.h"
#include "vectord/pci.h"
#include "vectord/apic.h"
#include "vectord/shell.h"
#include "vectord/desktop.h"
#include "ai/muir.h"

static u8 linebuf[256];

/* ---- small helpers (kernel has no libc string functions) ---- */

static usize cstrlen(const char *s)
{
    usize n = 0;
    while (s[n]) n++;
    return n;
}

static int bytes_eq(const u8 *a, const char *b, usize n)
{
    if (cstrlen(b) != n) return 0;
    for (usize i = 0; i < n; i++)
        if (a[i] != (u8)b[i]) return 0;
    return 1;
}

static int starts_with(const u8 *a, usize n, const char *prefix)
{
    usize m = cstrlen(prefix);
    if (n < m) return 0;
    for (usize i = 0; i < m; i++)
        if (a[i] != (u8)prefix[i]) return 0;
    return 1;
}

static void puts_crlf(const char *s)
{
    serial_puts(s);
    serial_puts("\r\n");
}

static void print_size(size_t v) { serial_dec((u64)v); }

static void print_utf8_report(const u8 *s, usize len)
{
    utf8_report_t r;
    utf8_status_t st = utf8_validate(s, len, &r);
    serial_puts("UTF8 bytes=");
    print_size(r.input_bytes);
    serial_puts(" cps=");
    print_size(r.valid_codepoints);
    serial_puts(" nulls=");
    print_size(r.null_bytes);
    serial_puts(" fmtctrl=");
    print_size(r.format_controls);
    serial_puts(" nonchar=");
    print_size(r.noncharacters);
    serial_puts(" combining=");
    print_size(r.combining_marks);
    serial_puts(" status=");
    serial_puts(utf8_status_string(st));
    serial_puts(" err@=");
    if (r.error_offset == (size_t)-1) serial_putc('-');
    else print_size(r.error_offset);
    serial_puts("\r\n");
}

static void print_hex_bytes(const u8 *s, usize len)
{
    static const char h[] = "0123456789ABCDEF";
    for (usize i = 0; i < len; i++) {
        serial_putc(h[(s[i] >> 4) & 15]);
        serial_putc(h[s[i] & 15]);
    }
    serial_puts("\r\n");
}

/* ---- muir command: build the reference Dense/ReLU/Add program ---- */

static u8 mprog[512];
static usize mlen;

static void m_put8(u8 v) { mprog[mlen++] = v; }
static void m_put16(u16 v)
{
    m_put8((u8)v);
    m_put8((u8)(v >> 8));
}
static void m_put32(u32 v)
{
    m_put16((u16)v);
    m_put16((u16)(v >> 16));
}
static void m_put_f32(float value)
{
    union { float f; u32 u; } pun;
    pun.f = value;
    m_put32(pun.u);
}
static void m_begin(void)
{
    mlen = 0;
    m_put32(MUIR_MAGIC);
    m_put16((u16)MUIR_VERSION);
    m_put16(0);
    m_put32(0);
}
static void m_finish(void)
{
    u32 payload = (u32)(mlen - 12);
    mprog[8] = (u8)payload;
    mprog[9] = (u8)(payload >> 8);
    mprog[10] = (u8)(payload >> 16);
    mprog[11] = (u8)(payload >> 24);
}
static void m_tensor(u8 opcode, u8 id, const float *values, u16 count)
{
    m_put8(opcode);
    m_put8(id);
    m_put16(count);
    for (u16 i = 0; i < count; i++) m_put_f32(values[i]);
}
static void m_assert_close(u8 id, u16 count, float tol,
                           float e0, float e1)
{
    m_put8(MUIR_OP_ASSERT_CLOSE);
    m_put8(id);
    m_put16(count);
    m_put_f32(tol);
    m_put_f32(e0);
    if (count > 1) m_put_f32(e1);
}

static float f_abs(float x) { return x < 0.0f ? -x : x; }

static void print_milli(float x)
{
    float m = x * 1000.0f;
    long v = (long)(m >= 0.0f ? m + 0.5f : m - 0.5f);
    if (v < 0) {
        serial_putc('-');
        serial_dec((u64)(-v));
    } else {
        serial_dec((u64)v);
    }
}

static void run_muir(void)
{
    static const float input[] = {1.0f, 0.5f, -0.2f, 0.8f};
    static const float weights[] = {0.0f, 0.1f, 0.2f, 0.3f,
                                    0.4f, 0.0f, 0.1f, 0.2f};
    static const float bias[] = {0.01f, 0.01f};
    static muir_vm_t vm;

    m_begin();
    m_tensor(MUIR_OP_INPUT, 0, input, 4);
    m_tensor(MUIR_OP_CONST, 1, weights, 8);
    m_tensor(MUIR_OP_CONST, 2, bias, 2);
    m_put8(MUIR_OP_DENSE); m_put8(3); m_put8(0); m_put8(1); m_put8(2);
    m_put16(4); m_put16(2);
    m_put8(MUIR_OP_RELU); m_put8(4); m_put8(3);
    m_assert_close(4, 2, 0.00001f, 0.11f, 0.42f);
    m_put8(MUIR_OP_ADD); m_put8(5); m_put8(4); m_put8(4);
    m_assert_close(5, 2, 0.00001f, 0.22f, 0.84f);
    m_put8(MUIR_OP_END);
    m_finish();

    u8 *raw = (u8 *)&vm;
    for (usize i = 0; i < sizeof vm; i++) raw[i] = 0;

    u32 lo1, hi1, lo2, hi2;
    __asm__ volatile("rdtsc" : "=a"(lo1), "=d"(hi1));
    muir_status_t st = muir_execute(&vm, mprog, mlen);
    __asm__ volatile("rdtsc" : "=a"(lo2), "=d"(hi2));
    serial_puts("MUIR cycles=");
    serial_dec((u64)((((u64)hi2 << 32) | lo2) - (((u64)hi1 << 32) | lo1)));
    serial_puts("\r\n");
    serial_puts("MUIR status=");
    serial_puts(muir_status_string(st));
    serial_puts("\r\n");
    if (st == MUIR_OK) {
        serial_puts("MUIR out[0]*1000=");
        print_milli(vm.tensors[4].data[0]);
        serial_puts(" out[1]*1000=");
        print_milli(vm.tensors[4].data[1]);
        serial_puts("\r\n");
    }
    int pass = (st == MUIR_OK && vm.tensors[4].length == 2 &&
                f_abs(vm.tensors[4].data[0] - 0.11f) < 0.00001f &&
                f_abs(vm.tensors[4].data[1] - 0.42f) < 0.00001f &&
                f_abs(vm.tensors[5].data[0] - 0.22f) < 0.00001f &&
                f_abs(vm.tensors[5].data[1] - 0.84f) < 0.00001f);
    puts_crlf(pass ? "MUIR=PASS" : "MUIR=FAIL");
}

/* ---- utf8test command: embedded extreme cases, raw bytes only ---- */

typedef struct {
    const char *name;
    u8 bytes[8];
    usize len;
    utf8_status_t want;
} utf8_case_t;

static const utf8_case_t utf8_cases[] = {
    {"ascii",               {'h', 'i'},                                2, UTF8_OK},
    {"embedded-nul",        {'a', 0x00, 'b'},                          3, UTF8_OK},
    {"composed-e-acute",    {0xC3, 0xA9},                              2, UTF8_OK},
    {"decomposed-e-acute",  {'e', 0xCC, 0x81},                         3, UTF8_OK},
    {"cyrillic-a-homoglyph",{0xD0, 0xB0},                              2, UTF8_OK},
    {"greek-alpha-homoglyph",{0xCE, 0xB1},                             2, UTF8_OK},
    {"overlong-slash",      {0xC0, 0xAF},                              2, UTF8_E_OVERLONG},
    {"surrogate-d800",      {0xED, 0xA0, 0x80},                        3, UTF8_E_SURROGATE},
    {"out-of-range-110000", {0xF4, 0x90, 0x80, 0x80},                  4, UTF8_E_RANGE},
    {"truncated-c3",        {0xC3},                                    1, UTF8_E_TRUNCATED},
    {"bad-continuation",    {0xC3, 0x28},                              2, UTF8_E_CONTINUATION},
    {"lone-continuation",   {0x80},                                    1, UTF8_E_CONTINUATION},
    {"emoji-1f600",         {0xF0, 0x9F, 0x98, 0x80},                  4, UTF8_OK},
    {"bidi-202e",           {0xE2, 0x80, 0xAE},                        3, UTF8_OK},
    {"noncharacter-fdd0",   {0xEF, 0xB7, 0x90},                        3, UTF8_OK},
};

static void run_utf8test(void)
{
    unsigned failures = 0;
    unsigned total = (unsigned)(sizeof utf8_cases / sizeof utf8_cases[0]);
    for (unsigned i = 0; i < total; i++) {
        const utf8_case_t *c = &utf8_cases[i];
        utf8_report_t r;
        utf8_status_t st = utf8_validate(c->bytes, c->len, &r);
        int ok = (st == c->want);
        if (ok && st == UTF8_OK && r.valid_bytes != c->len) ok = 0;
        if (!ok) failures++;
        serial_puts("CASE ");
        serial_puts(c->name);
        serial_puts(" -> ");
        serial_puts(utf8_status_string(st));
        serial_puts(ok ? " (expected) cps=" : " (MISMATCH want ");
        if (!ok) serial_puts(utf8_status_string(c->want));
        if (!ok) serial_puts(") cps=");
        print_size(r.valid_codepoints);
        serial_puts(" nulls=");
        print_size(r.null_bytes);
        serial_puts(" fmt=");
        print_size(r.format_controls);
        serial_puts(" nonchar=");
        print_size(r.noncharacters);
        serial_puts(" comb=");
        print_size(r.combining_marks);
        serial_puts("\r\n");
    }
    serial_puts("UTF8TEST=");
    serial_puts(failures ? "FAIL failures=" : "PASS cases=");
    serial_dec(failures ? (u64)failures : (u64)total);
    serial_puts("\r\n");
}

/* ---- commands ---- */

static void print_help(void)
{
    puts_crlf("commands:");
    puts_crlf("  help      this list");
    puts_crlf("  ver       version");
    puts_crlf("  mem       heap total/free bytes");
    puts_crlf("  pci       rescan and list PCI devices");
    puts_crlf("  apic      reinitialise/report local APIC");
    puts_crlf("  muir      run embedded Dense/ReLU/Add program in-kernel");
    puts_crlf("  utf8test  run embedded UTF-8 stress cases");
    puts_crlf("  desktop   VGA text desktop (mouse, q quits)");
    puts_crlf("  echo TEXT echo argument bytes + hex + UTF-8 report");
    puts_crlf("  fs ls|write NAME TEXT|cat NAME  in-kernel RAMFS (volatile)");
}

/* ---- RAMFS: tiny in-kernel file table (no disk, volatile) ---- */
#define RAMFS_MAX_FILES 8
#define RAMFS_NAME_MAX 24
#define RAMFS_DATA_MAX 256
static char ramfs_names[RAMFS_MAX_FILES][RAMFS_NAME_MAX];
static u8 ramfs_data[RAMFS_MAX_FILES][RAMFS_DATA_MAX];
static usize ramfs_len[RAMFS_MAX_FILES];
static int ramfs_count;

static int ramfs_find(const char *name, usize nlen)
{
    for (int i = 0; i < ramfs_count; i++) {
        if (cstrlen(ramfs_names[i]) != nlen) continue;
        int eq = 1;
        for (usize k = 0; k < nlen; k++)
            if ((u8)ramfs_names[i][k] != (u8)name[k]) { eq = 0; break; }
        if (eq) return i;
    }
    return -1;
}
static void ramfs_cmd(const u8 *line, usize len)
{
    /* fs ls | fs write NAME TEXT... | fs cat NAME */
    if (bytes_eq(line, "fs ls", len)) {
        serial_puts("FS files=");
        serial_dec((u64)ramfs_count);
        serial_puts("\r\n");
        for (int i = 0; i < ramfs_count; i++) {
            serial_puts("  ");
            serial_puts(ramfs_names[i]);
            serial_puts(" bytes=");
            serial_dec((u64)ramfs_len[i]);
            serial_puts("\r\n");
        }
        return;
    }
    if (starts_with(line, len, "fs write ")) {
        const u8 *p = line + 9; usize rem = len - 9, nl = 0;
        while (nl < rem && p[nl] != ' ') nl++;
        if (!nl || nl >= RAMFS_NAME_MAX) { puts_crlf("ERR fs write needs name<24"); return; }
        int idx = ramfs_find((const char *)p, nl);
        if (idx < 0) {
            if (ramfs_count >= RAMFS_MAX_FILES) { puts_crlf("ERR fs full"); return; }
            idx = ramfs_count++;
            for (usize i = 0; i < nl; i++) ramfs_names[idx][i] = (char)p[i];
            ramfs_names[idx][nl] = '\0';
        }
        const u8 *data = p + nl + (nl < rem ? 1 : 0);
        usize dlen = rem - nl - (nl < rem ? 1 : 0);
        if (dlen > RAMFS_DATA_MAX) dlen = RAMFS_DATA_MAX;
        for (usize i = 0; i < dlen; i++) ramfs_data[idx][i] = data[i];
        ramfs_len[idx] = dlen;
        puts_crlf("FS wrote=");
        serial_puts(ramfs_names[idx]);
        serial_puts("\r\n");
        return;
    }
    if (starts_with(line, len, "fs cat ")) {
        const u8 *p = line + 7; usize nl = len - 7;
        int idx = ramfs_find((const char *)p, nl);
        if (idx < 0) { puts_crlf("ERR fs cat: not found"); return; }
        serial_puts("FS ");
        serial_puts(ramfs_names[idx]);
        serial_puts("=");
        serial_write_bytes(ramfs_data[idx], ramfs_len[idx]);
        serial_puts("\r\n");
        return;
    }
    puts_crlf("ERR usage: fs ls | fs write NAME TEXT | fs cat NAME");
}

static void dispatch(const u8 *line, usize len)
{
    if (bytes_eq(line, "help", len)) {
        print_help();
    } else if (bytes_eq(line, "ver", len)) {
        puts_crlf("VecOS x86_64 stage3 (serial shell, Multiboot2)");
    } else if (bytes_eq(line, "mem", len)) {
        serial_puts("HEAP total=");
        serial_dec((u64)heap_total());
        serial_puts(" free=");
        serial_dec((u64)heap_free());
        serial_puts("\r\n");
    } else if (bytes_eq(line, "pci", len)) {
        pci_init();
    } else if (bytes_eq(line, "apic", len)) {
        (void)apic_init();
    } else if (bytes_eq(line, "muir", len)) {
        run_muir();
    } else if (bytes_eq(line, "utf8test", len)) {
        run_utf8test();
    } else if (bytes_eq(line, "desktop", len)) {
        desktop_run();
    } else if (starts_with(line, len, "fs")) {
        ramfs_cmd(line, len);
    } else if (starts_with(line, len, "echo ")) {
        const u8 *arg = line + 5;
        usize arglen = len - 5;
        serial_puts("ECHO bytes=");
        print_size(arglen);
        serial_puts(" data=");
        serial_write_bytes(arg, arglen);
        serial_puts("\r\nHEX ");
        print_hex_bytes(arg, arglen);
        print_utf8_report(arg, arglen);
    } else if (bytes_eq(line, "echo", len)) {
        serial_puts("ECHO bytes=0 data=\r\nHEX \r\n");
        print_utf8_report(line, 0);
    } else {
        serial_puts("ERR unknown command bytes=");
        print_size(len);
        serial_puts("\r\n");
        print_utf8_report(line, len);
    }
}

void shell_run(void)
{
    for (;;) {
        serial_puts("\r\nvectord> ");
        usize len = 0;
        int cancelled = 0;
        for (;;) {
            int c = serial_getc();
            if (c == '\r' || c == '\n') {
                serial_puts("\r\n");
                break;
            }
            if (c == 3) {               /* Ctrl-C */
                len = 0;
                cancelled = 1;
                serial_puts("^C\r\n");
                break;
            }
            if (c == 8 || c == 127) {   /* BS / DEL */
                if (len) {
                    len--;
                    serial_puts("\b \b");
                }
                continue;
            }
            if (len < sizeof linebuf) {
                linebuf[len++] = (u8)c;   /* raw byte, incl. >=0x80 and 0x00 */
                if (c >= 0x20 || c == '\t') serial_putc((char)c);
            } else if (c >= 0x20) {
                serial_putc('\a');
            }
        }
        if (cancelled || len == 0) continue;
        dispatch(linebuf, len);
    }
}
