/* SPDX-License-Identifier: GPL-3.0-only */
#include "format.h"

/* Two 32 KiB copies per bank in the ordinary store window. Global objects keep their old sectors. */
#define PATCH_BANK_BASE 0x99000u
#define BANK_PAIR(i) {PATCH_BANK_BASE + 2u * (i) * BANK_COPY, PATCH_BANK_BASE + (2u * (i) + 1u) * BANK_COPY, BANK_COPY}
static const plat_file_t patch_banks[NBANKS] = {BANK_PAIR(0), BANK_PAIR(1), BANK_PAIR(2), BANK_PAIR(3)};
_Static_assert(PATCH_BANK_BASE + 2u * NBANKS * BANK_COPY <= 0xD9000u, "banks overlap platform objects");
_Static_assert(PATCH_HEADER + 4u + 4u * PARAM_COUNT <= PATCH_MAX, "dense patch capacity");

static const char *const bank_names[NBANKS] = {"bank-A", "bank-B", "bank-C", "bank-D"};
static int selected_slot = -1;
static char selected_name[17];
static uint8_t patch_buffer[PATCH_MAX]; /* main loop only */
static uint8_t bank_header[BANK_HEADER];
static struct {
    uint32_t bank, size, offset, crc, touched;
    unsigned slot, used;
    int active;
} upload;

static int app_notes_held(void)
{
    uint32_t lock = plat_lock();
    int held = synth.held_count || arp.count;
    plat_unlock(lock);
    return held;
}

static const uint8_t *bank_data(unsigned bank)
{
    const uint8_t *p = plat_file_data(&patch_banks[bank]);
    int n = plat_file_size(&patch_banks[bank]);
    return p && n >= BANK_HEADER && bank_size(p) == (unsigned)n ? p : 0;
}

static unsigned slot_length(const uint8_t *header, unsigned slot)
{
    return patch_u16(header + 8u + 2u * slot);
}

static const uint8_t *slot_data(const uint8_t *header, unsigned slot)
{
    const uint8_t *p = header + BANK_HEADER;
    for (unsigned i = 0; i < slot; i++)
        p += slot_length(header, i);
    return p;
}

static void patch_title(const uint8_t *p)
{
    memset(selected_name, 0, sizeof selected_name);
    if (p && p[8])
        memcpy(selected_name, p + 8, 16);
    else
        memcpy(selected_name, "INIT", 4);
}

static unsigned find_parameter(unsigned id)
{
    unsigned lo = 0, hi = PARAM_COUNT;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2u;
        if (param_defs[mid].id < id)
            lo = mid + 1u;
        else
            hi = mid;
    }
    return lo < PARAM_COUNT && param_defs[lo].id == id ? lo : PARAM_COUNT;
}

#include "sculpt.h"

static void patch_decode_values(int32_t *target, const uint8_t *p, unsigned len)
{
    for (unsigned i = 0; i < PARAM_COUNT; i++)
        if (!settings_parameter(i))
            target[i] = param_defs[i].def;
    if (!p)
        target[PARAM_POLY] = 8;
    for (unsigned off = PATCH_HEADER; p && off < len - 4u; off += 4) {
        unsigned param = find_parameter(patch_u16(p + off));
        int value = (int16_t)patch_u16(p + off + 2);
        if (param < PARAM_COUNT && !settings_parameter(param) &&
            (!is_destination(param) || !value || target_index(value) >= 0))
            target[param] = clamp(value, param_defs[param].min, param_defs[param].max);
    }
}

static void patch_apply(int index, const uint8_t *p, unsigned len)
{
    if (p && !patch_valid(p, len))
        p = 0;
    /* Sparse lookup and destination validation can fault in flash pages.
       Only publish the decoded patch while audio interrupts are masked. */
    uint32_t lock = plat_lock();
    staged_patch.ready = 0;
    staged_patch.bend = bend;
    memcpy(staged_patch.values, values, sizeof values);
    plat_unlock(lock);
    patch_decode_values(staged_patch.values, p, len);
    staged_patch.controls = decode_controls(staged_patch.values, staged_patch.bend);
    prism_prepare(&staged_patch.controls, &staged_patch.params);
    lock = plat_lock();
    int octave_before = values[PARAM_OCTAVE];
    for (unsigned i = 0; i < PARAM_COUNT; i++)
        if (!settings_parameter(i))
            values[i] = staged_patch.values[i];
    staged_patch.ready = 1;
    switch_count = 0;
    patch_dirty = 1;
    load_cap = PRISM_VOICES;
    for (unsigned lane = 0; lane < 2; lane++)
        lane_stats[lane].kernel_blocks = lane_stats[lane].general_blocks = 0;
    selected_slot = index;
    prism_ui.chord_dirty |= octave_before != values[PARAM_OCTAVE];
    plat_unlock(lock);
    patch_title(p);
    prism_ui.dirty = 0;
    prism_ui.redraw = 1;
}

static void patch_select(int index)
{
    unsigned bank = (unsigned)index / PATCH_SLOTS, slot = (unsigned)index % PATCH_SLOTS;
    const uint8_t *header = bank_data(bank);
    unsigned len = header ? slot_length(header, slot) : 0;
    const uint8_t *p = len ? slot_data(header, slot) : 0;
    patch_apply(index, p, len);
}

static unsigned encode_patch(void)
{
    uint8_t *p = patch_buffer;
    memcpy(p, "PRP1", 4);
    patch_put16(p + 4, 1);
    patch_put16(p + 6, 0);
    memcpy(p + 8, selected_name, 16);
    if (!memcmp(selected_name, "INIT", 5))
        memcpy(p + 8, "PATCH", 5);
    patch_put16(p + 26, 0);
    unsigned length = PATCH_HEADER;
    uint32_t lock = plat_lock();
    for (unsigned i = 0; i < PARAM_COUNT; i++) {
        if (!settings_parameter(i) && values[i] != param_defs[i].def) {
            patch_put16(p + length, param_defs[i].id);
            patch_put16(p + length + 2, (uint16_t)values[i]);
            length += 4;
        }
    }
    plat_unlock(lock);
    patch_put16(p + 24, (length - PATCH_HEADER) / 4u);
    patch_put32(p + length, patch_crc(0, p, length));
    return length + 4u;
}

static int upload_busy(void)
{
    return upload.active && (uint32_t)(plat_ms() - upload.touched) < 10000u;
}

static int write_part(const plat_file_t *bank, unsigned *offset, uint32_t *crc, const uint8_t *p, unsigned n)
{
    uint8_t block[256];
    while (n) {
        unsigned part = n > sizeof block ? sizeof block : n;
        memcpy(block, p, part);
        if (plat_file_write(bank, *offset, block, part))
            return -1;
        *crc = patch_crc(*crc, block, part);
        *offset += part;
        p += part;
        n -= part;
    }
    return 0;
}

static int patch_save_selected(void)
{
    if (selected_slot < 0)
        return 0;
    if (app_notes_held() || upload_busy())
        return -1;
    upload.active = 0;
    unsigned bank = (unsigned)selected_slot / PATCH_SLOTS, slot = (unsigned)selected_slot % PATCH_SLOTS;
    const uint8_t *old = bank_data(bank);
    unsigned len = encode_patch();
    memset(bank_header, 0, sizeof bank_header);
    if (old)
        memcpy(bank_header, old, sizeof bank_header);
    else {
        memcpy(bank_header, "PRB1", 4);
        patch_put16(bank_header + 4, 1);
        patch_put16(bank_header + 6, PATCH_SLOTS);
    }
    patch_put16(bank_header + 8u + slot * 2u, len);
    unsigned size = bank_size(bank_header);
    const plat_file_t *dest = &patch_banks[bank];
    if (!size || plat_file_begin(dest, size))
        return -1;
    unsigned offset = 0;
    uint32_t crc = 0;
    if (write_part(dest, &offset, &crc, bank_header, sizeof bank_header))
        return -1;
    const uint8_t *data = old ? old + BANK_HEADER : 0;
    for (unsigned i = 0; i < PATCH_SLOTS; i++) {
        unsigned n = old ? slot_length(old, i) : 0;
        if (i == slot) {
            if (write_part(dest, &offset, &crc, patch_buffer, len))
                return -1;
        } else if (n && write_part(dest, &offset, &crc, data, n)) {
            return -1;
        }
        if (data)
            data += n;
    }
    if (plat_file_commit(dest, offset, crc))
        return -1;
    patch_title(patch_buffer);
    return 0;
}

int app_file(uint32_t i, plat_file_info_t *f)
{
    if (i == 0) {
        int size = plat_store_size(OBJ_SETTINGS);
        *f = (plat_file_info_t){"settings", PLAT_FK_SETTINGS, PLAT_FF_READ,
                              size < 0 ? 0u : (uint32_t)size, APP_FILE_OBJ_MAX};
        return 0;
    }
    i--;
    if (i >= NBANKS)
        return -1;
    int n = plat_file_size(&patch_banks[i]);
    *f = (plat_file_info_t){bank_names[i], PLAT_FK_BANK, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE,
                           n < 0 ? 0u : (uint32_t)n, BANK_ROOM};
    return 0;
}

int app_file_read(uint32_t i, uint32_t off, uint8_t *dst, uint32_t n)
{
    if (i == 0) {
        static uint8_t snapshot[APP_FILE_OBJ_MAX];
        int size = plat_store_load(OBJ_SETTINGS, snapshot, sizeof snapshot);
        if (size < 0 || off > (unsigned)size || n > (unsigned)size - off)
            return -1;
        memcpy(dst, snapshot + off, n);
        return 0;
    }
    return i <= NBANKS ? plat_file_read(&patch_banks[i - 1u], off, dst, n) : -1;
}

int app_file_begin(uint32_t i, uint32_t size)
{
    i--;
    upload.active = 0;
    if (i >= NBANKS || size < BANK_HEADER || size > BANK_ROOM || plat_file_begin(&patch_banks[i], size))
        return -1;
    memset(&upload, 0, sizeof upload);
    upload.bank = i;
    upload.size = size;
    upload.touched = plat_ms();
    upload.active = 1;
    return 0;
}

/* Assemble and check one patch at a time before making the bank current. */
static int validate_chunk(const uint8_t *src, unsigned length, unsigned off)
{
    for (unsigned i = 0; i < length; i++, off++) {
        if (off < BANK_HEADER) {
            bank_header[off] = src[i];
            if (off + 1u == BANK_HEADER && bank_size(bank_header) != upload.size)
                return -1;
            continue;
        }
        while (upload.slot < PATCH_SLOTS && slot_length(bank_header, upload.slot) == 0)
            upload.slot++;
        if (upload.slot == PATCH_SLOTS)
            return -1;
        patch_buffer[upload.used++] = src[i];
        if (upload.used == slot_length(bank_header, upload.slot)) {
            if (!patch_valid(patch_buffer, upload.used))
                return -1;
            upload.used = 0;
            upload.slot++;
        }
    }
    return 0;
}

int app_file_write(uint32_t i, uint32_t off, const uint8_t *src, uint32_t n)
{
    i--;
    if (!upload.active || i != upload.bank || off != upload.offset || n > upload.size - off)
        return -1;
    if (validate_chunk(src, n, off) || plat_file_write(&patch_banks[i], off, src, n)) {
        upload.active = 0;
        return -1;
    }
    upload.crc = patch_crc(upload.crc, src, n);
    upload.offset += n;
    upload.touched = plat_ms();
    return 0;
}

int app_file_commit(uint32_t i, uint32_t size, uint32_t crc)
{
    i--;
    if (!upload.active || i != upload.bank || size != upload.size || size != upload.offset ||
        crc != upload.crc || upload.used)
        return -1;
    upload.active = 0;
    return plat_file_commit(&patch_banks[i], size, crc);
}

int app_file_delete(uint32_t i)
{
    i--;
    if (i >= NBANKS)
        return -1;
    /* Publish an empty bank through the same A/B transaction as a restore. */
    uint8_t empty[BANK_HEADER] = {0};
    memcpy(empty, "PRB1", 4);
    patch_put16(empty + 4, 1);
    patch_put16(empty + 6, PATCH_SLOTS);
    unsigned offset = 0;
    uint32_t crc = 0;
    const plat_file_t *bank = &patch_banks[i];
    if (upload_busy())
        return -1;
    upload.active = 0;
    if (plat_file_begin(bank, sizeof empty) || write_part(bank, &offset, &crc, empty, sizeof empty))
        return -1;
    return plat_file_commit(bank, offset, crc);
}
