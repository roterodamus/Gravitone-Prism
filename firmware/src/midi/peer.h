/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* Keep controller credentials separate from exported settings and the host bond. */
struct controller_record {
    uint32_t magic;
    struct plat_ble_peer peer;
    struct plat_ble_keys keys;
    char name[21];
};
enum { CONTROLLER_MAGIC = 0x47544201 };
struct controller_report { uint8_t addr[6], random, midi; char name[21]; uint32_t seen; };
static struct {
    struct controller_record saved, current;
    struct controller_report reports[24];
    unsigned list[8];
    int count, pick, active, ready, automatic, paused, enabled, scanning, manual, retry, rejected;
    uint32_t deadline;
} controller;

static void controller_init(void)
{
    memset(&controller, 0, sizeof controller);
    struct controller_record *r = &controller.saved;
    if (plat_store_load(OBJ_PEER, r, sizeof *r) != (int)sizeof *r ||
        r->magic != CONTROLLER_MAGIC || r->name[20] || r->peer.addr_rand > 1)
        memset(r, 0, sizeof *r);
}

static int controller_match(const uint8_t *addr, int random)
{
    const struct controller_record *r = &controller.saved;
    if (!r->magic)
        return 0;
    if (r->peer.addr_rand == random && !memcmp(r->peer.addr, addr, 6))
        return 1;
    return (r->keys.has & PLAT_BLE_KEYS_ID) &&
        ((r->keys.id_rand == random && !memcmp(r->keys.id, addr, 6)) ||
         (random && (addr[5] & 0xc0) == 0x40 && plat_ble_rpa_resolve(r->keys.irk, addr)));
}

void app_ble_device_keys(const struct plat_ble_keys *keys)
{
    if (!controller.active)
        return;
    struct controller_record *r = &controller.current;
    r->keys = *keys;
    if (keys->has & PLAT_BLE_KEYS_LTK) {
        r->peer.bonded = 1;
        r->peer.sec = keys->has & PLAT_BLE_KEYS_AUTH ? PLAT_BLE_PEER_AUTH : 0;
        memcpy(r->peer.ltk, keys->ltk, 16);
        memcpy(r->peer.rand, keys->rand, 8);
        r->peer.ediv = keys->ediv;
    }
}

/* Join advertisements and scan responses by address. Keep displayed slots
   stable so a new report cannot change which controller SAVE selects. */
void app_ble_scan_report(const uint8_t *pdu, uint32_t n, uint32_t rssi)
{
    static const uint8_t midi[16] = {0,0xc7,0xc4,0x4e,0xe3,0x6c,0x51,0xa7,0x33,0x4b,0xe8,0xed,0x5a,0x0e,0xb8,3};
    (void)rssi;
    if (n < 8 || !controller.scanning || (pdu[1] & 63u) + 2u != n)
        return;
    if ((pdu[0] & 15) != 0 && (pdu[0] & 15) != 4)
        return;
    int random = (pdu[0] >> 6) & 1;
    if (!controller.manual && !controller_match(pdu+2, random))
        return;
    unsigned slot = 24;
    for (unsigned i = 0; i < 24; i++) {
        if (controller.reports[i].random == random && !memcmp(controller.reports[i].addr, pdu+2, 6)) {
            slot = i;
            break;
        }
        if (!controller.reports[i].midi && (slot == 24 || controller.reports[i].seen < controller.reports[slot].seen))
            slot = i;
    }
    if (slot == 24)
        return;
    struct controller_report *entry = &controller.reports[slot];
    if (entry->random != random || memcmp(entry->addr, pdu+2, 6)) {
        memset(entry, 0, sizeof *entry);
        memcpy(entry->addr, pdu+2, 6);
        entry->random = random;
    }
    entry->seen = plat_ms();
    for (unsigned i = 8; i < n && pdu[i] && i + pdu[i] < n; i += pdu[i]+1u) {
        unsigned type = pdu[i+1], bytes = pdu[i]-1u;
        if (type == 8 || type == 9) {
            if (bytes > 20)
                bytes = 20;
            for (unsigned j = 0; j < bytes; j++) {
                unsigned c = pdu[i+2+j];
                entry->name[j] = c >= 32 && c < 127 ? (char)c : '?';
            }
            entry->name[bytes] = 0;
        }
        if (type == 6 || type == 7 || type == 0x21)
            for (unsigned j = 0; j + 16 <= bytes; j += 16)
                if (!memcmp(pdu+i+2+j, midi, 16) && !entry->midi && controller.count < 8) {
                    entry->midi = 1;
                    controller.list[controller.count++] = slot;
                }
    }
}

static const char *controller_name(int i)
{
    const char *name = controller.reports[controller.list[i]].name;
    return *name ? name : "BLE MIDI";
}

static int controller_connect(int i, int automatic)
{
    const struct controller_report *e = &controller.reports[controller.list[i]];
    struct controller_record r = {.magic = CONTROLLER_MAGIC};
    int known = controller_match(e->addr, e->random);
    if (known)
        r = controller.saved;
    if (known && controller.rejected) {
        memset(&r, 0, sizeof r);
        r.magic = CONTROLLER_MAGIC;
    }
    memcpy(r.peer.addr, e->addr, 6);
    r.peer.addr_rand = e->random;
    memcpy(r.name, e->name, sizeof r.name);
    if (!r.name[0])
        memcpy(r.name, "BLE MIDI", 9);
    if (plat_ble_connect_peer(&r.peer))
        return BTDEV_NO_DEVICE;
    /* A rotating private address is only needed for this connection. */
    if (known && (r.keys.has & PLAT_BLE_KEYS_ID)) {
        memcpy(r.peer.addr, controller.saved.peer.addr, 6);
        r.peer.addr_rand = controller.saved.peer.addr_rand;
    }
    controller.current = r;
    controller.active = 1;
    controller.automatic = automatic;
    controller.scanning = 0;
    controller.count = controller.pick = 0;
    return BTDEV_CONNECTING;
}

static int controller_save(void)
{
    if (btdev_busy()) {
        controller.paused = 1;
        return btdev_save();
    }
    if (!controller.count)
        return BTDEV_NO_DEVICE;
    controller.paused = 0;
    return controller_connect(controller.pick, 0);
}

static void controller_wait(uint32_t now)
{
    static const unsigned delay[] = {5000,15000,30000};
    controller.deadline = now + delay[controller.retry];
    if (controller.retry < 2)
        controller.retry++;
}

static void controller_frame(int manual)
{
    uint32_t now = plat_ms();
    int enabled = values[PARAM_GLOBAL_BT_AUTO];
    if (enabled != controller.enabled) {
        controller.enabled = enabled;
        controller.paused = controller.retry = 0;
        controller.deadline = now;
        if (!enabled && controller.automatic && btdev_busy() && !btdev_ready())
            plat_ble_disconnect();
    }
    if (controller.automatic && manual && !btdev_ready() && btdev_busy()) {
        controller.automatic = 0;
        plat_ble_disconnect();
    }
    if (controller.active && btdev_ready()) {
        controller.ready = 1;
        controller.rejected = 0;
        controller.retry = 0;
        if (memcmp(&controller.saved, &controller.current, sizeof controller.saved)) {
            controller.saved = controller.current;
            if (plat_store_save(OBJ_PEER, &controller.saved, sizeof controller.saved))
                app_say("BT-MIDI CONNECT", "SAVE FAILED");
        }
    } else if (controller.active && !btdev_busy()) {
        int fail = plat_ble_device_fail(0);
        if (!controller.ready && fail == PLAT_BLE_CF_KEY)
            controller.rejected = controller.paused = 1;
        if (!controller.ready && controller.automatic &&
            (fail == PLAT_BLE_CF_PAIRING || fail == PLAT_BLE_CF_AUTH || fail == PLAT_BLE_CF_NEED_MITM))
            controller.paused = 1;
        controller.active = controller.ready = controller.automatic = 0;
        controller_wait(now);
    }
    int wanted = enabled && controller.saved.magic && !controller.paused && !manual;
    int due = (int32_t)(now - controller.deadline) >= 0;
    int scan = manual;
    if (wanted && !btdev_busy()) {
        scan = controller.scanning ? !due : due;
        if (controller.scanning && due)
            controller_wait(now);
    }
    scan = scan && !btdev_busy() && plat_ble_state() == BLE_READY;
    if (scan != controller.scanning || manual != controller.manual) {
        controller.manual = manual;
        controller.scanning = scan;
        controller.count = controller.pick = 0;
        memset(controller.reports, 0, sizeof controller.reports);
        if (scan)
            controller.deadline = now + 5000u;
    }
    btdev_page(scan);
    if (scan && manual) {
        for (int i = controller.count - 1; i >= 0; i--) {
            struct controller_report *e = &controller.reports[controller.list[i]];
            if (now - e->seen < 6000u)
                continue;
            e->midi = 0;
            controller.count--;
            for (int j = i; j < controller.count; j++)
                controller.list[j] = controller.list[j+1];
            if (controller.pick && (controller.pick >= i))
                controller.pick--;
        }
    }
    if (scan && wanted)
        for (int i = 0; i < controller.count; i++) {
            const struct controller_report *e = &controller.reports[controller.list[i]];
            int known = controller_match(e->addr, e->random);
    if (known) {
                controller_connect(i, 1);
                break;
            }
        }
}
