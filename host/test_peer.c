/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <string.h>
#include "plat.h"
#include "btdev.h"
enum { OBJ_PEER, PARAM_GLOBAL_BT_AUTO = 0 };
static int values[1], state, attempts, failure, writes;
static uint32_t now;
static struct plat_ble_peer target;
uint32_t plat_ms(void) { return now; }
int plat_ble_state(void) { return BLE_READY; }
int btdev_busy(void) { return state >= BLE_DEV_CONNECTING; }
int btdev_ready(void) { return state == BLE_DEV_READY; }
void btdev_page(int on) { if (!btdev_busy()) state = on ? BLE_DEV_SCANNING : BLE_DEV_OFF; }
void plat_ble_disconnect(void) { state = BLE_DEV_OFF; }
int btdev_save(void) { plat_ble_disconnect(); return BTDEV_LET_GO; }
int plat_ble_device_fail(uint32_t *code) { (void)code; return failure; }
int plat_ble_connect_peer(const struct plat_ble_peer *p)
{
    target = *p;
    attempts++;
    state = BLE_DEV_CONNECTING;
    return 0;
}
int plat_ble_rpa_resolve(const uint8_t irk[16], const uint8_t addr[6])
{
    return irk[0] == 42 && addr[0] == 9;
}
void app_say(const char *a, const char *b) { (void)a; (void)b; assert(0); }
#include "../firmware/src/midi/peer.h"
static struct controller_record disk;
int plat_store_load(uint32_t id, void *dst, uint32_t size)
{
    assert(id == OBJ_PEER && size == sizeof disk);
    memcpy(dst, &disk, size);
    return size;
}
int plat_store_save(uint32_t id, const void *src, uint32_t size)
{
    assert(id == OBJ_PEER && size == sizeof disk);
    memcpy(&disk, src, size);
    writes++;
    return 0;
}
static void report(uint8_t id)
{
    uint8_t p[] = {64,27,id,2,3,4,5,0xc0,17,7,0,0xc7,0xc4,0x4e,0xe3,0x6c,0x51,0xa7,
        0x33,0x4b,0xe8,0xed,0x5a,0x0e,0xb8,3,2,9,'X'};
    if (id == 9)
        p[7] = 0x40;
    app_ble_scan_report(p, sizeof p, 60);
}
int main(void)
{
    controller_init();
    controller_frame(1);
    report(1);
    report(2);
    assert(!strcmp(controller_name(0), controller_name(1)));
    controller.pick = 1;
    assert(controller_save() == BTDEV_CONNECTING && target.addr[0] == 2);
    app_ble_device_keys(&(struct plat_ble_keys){.has=PLAT_BLE_KEYS_ID|PLAT_BLE_KEYS_LTK,.irk={42},.ltk={7}});
    state = BLE_DEV_READY;
    controller_frame(1);
    assert(writes == 1);
    values[0] = 1;
    state = BLE_DEV_OFF;
    controller_init();
    controller_frame(0);
    report(1);
    controller_frame(0);
    assert(attempts == 1);
    unsigned pauses[] = {5000,15000,30000,30000};
    for (unsigned i = 0; i < 4; i++) {
        now += 5000;
        controller_frame(0);
        assert(state == BLE_DEV_OFF);
        now += pauses[i];
        controller_frame(0);
        assert(state == BLE_DEV_SCANNING);
    }
    report(9);
    controller_frame(0);
    assert(attempts == 2 && target.bonded && target.ltk[0] == 7);
    state = BLE_DEV_READY;
    controller_frame(0);
    state = BLE_DEV_OFF;
    controller_frame(0);
    now += 5000;
    controller_frame(0);
    assert(state == BLE_DEV_SCANNING);
    controller_frame(1);
    report(3);
    assert(controller_save() == BTDEV_CONNECTING);
    failure = PLAT_BLE_CF_PAIRING;
    state = BLE_DEV_OFF;
    controller_frame(1);
    assert(disk.peer.addr[0] == 2 && writes == 1);
    report(3);
    assert(controller_save() == BTDEV_CONNECTING);
    state = BLE_DEV_READY;
    controller_frame(1);
    assert(disk.peer.addr[0] == 3 && !disk.peer.bonded);
    return 0;
}
