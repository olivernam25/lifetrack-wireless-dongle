#include "ble_comm.h"
#include <zephyr/kernel.h>
#include <zephyr/types.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/conn.h>
#include <bluetooth/services/nus.h>
#include <zephyr/logging/log.h>
#include <ctype.h>
#include <string.h>
#include <stdio.h>

#include "io_control.h"
#include "mp2731.h"

LOG_MODULE_REGISTER(ble_comm, LOG_LEVEL_INF);

#define DEVICE_NAME CONFIG_BT_DEVICE_NAME
#define DEVICE_NAME_LEN (sizeof(DEVICE_NAME) - 1)

/* Active Bluetooth connection reference */
static struct bt_conn *current_conn = NULL;

/* 1. BLE Advertising Data Configuration */
static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA(BT_DATA_NAME_COMPLETE, DEVICE_NAME, DEVICE_NAME_LEN),
};

/* Scan Response Data: Expose 128-bit NUS Service UUID */
static const struct bt_data sd[] = {
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_NUS_VAL),
};

static bool str_equals_ignore_case(const char *s1, const char *s2)
{
    while (*s1 && *s2) {
        if (tolower((unsigned char)*s1) != tolower((unsigned char)*s2)) {
            return false;
        }
        s1++;
        s2++;
    }
    return (*s1 == *s2);
}

static volatile bool nus_notify_enabled = false;

static void nus_send_enabled_cb(enum bt_nus_send_status status)
{
    nus_notify_enabled = (status == BT_NUS_SEND_STATUS_ENABLED);
    LOG_INF("BLE NUS Notification state changed: %s",
            nus_notify_enabled ? "ENABLED (Receiving data)" : "DISABLED");
}

/* 2. NUS Characteristic Received Callback (Host writes to E73 RX) */
static void nus_received_cb(struct bt_conn *conn, const uint8_t *const data, uint16_t len)
{
    LOG_HEXDUMP_INF(data, len, "BLE NUS RX Payload:");

    char buf[128];
    if (len < sizeof(buf)) {
        memcpy(buf, data, len);
        buf[len] = '\0';

        /* Trim leading whitespace */
        char *cmd = buf;
        while (*cmd == ' ' || *cmd == '\t' || *cmd == '\r' || *cmd == '\n') {
            cmd++;
        }

        /* Trim trailing whitespace */
        size_t cmd_len = strlen(cmd);
        while (cmd_len > 0 && (cmd[cmd_len - 1] == '\r' || cmd[cmd_len - 1] == '\n' || cmd[cmd_len - 1] == ' ' || cmd[cmd_len - 1] == '\t')) {
            cmd[--cmd_len] = '\0';
        }

        if (cmd_len == 0) {
            return;
        }

        LOG_INF("Received BLE NUS Command: '%s'", cmd);

        char resp[128];
        int resp_len = 0;

        if (str_equals_ignore_case(cmd, "ping")) {
            resp_len = snprintf(resp, sizeof(resp), "pong\r\n");
        } else if (str_equals_ignore_case(cmd, "led on") || str_equals_ignore_case(cmd, "1")) {
            io_set_led(true);
            resp_len = snprintf(resp, sizeof(resp), "LED: ON\r\n");
        } else if (str_equals_ignore_case(cmd, "led off") || str_equals_ignore_case(cmd, "0")) {
            io_set_led(false);
            resp_len = snprintf(resp, sizeof(resp), "LED: OFF\r\n");
        } else if (str_equals_ignore_case(cmd, "led toggle")) {
            io_toggle_led();
            resp_len = snprintf(resp, sizeof(resp), "LED: %s\r\n", io_get_led() ? "ON" : "OFF");
        } else if (str_equals_ignore_case(cmd, "status")) {
            if (mp2731_is_ready()) {
                uint16_t vbatt = 0, vin = 0;
                mp2731_chg_stat_t chg_stat = MP2731_CHG_STAT_NOT_CHARGING;
                uint8_t fault = 0;
                mp2731_get_status(&chg_stat, &fault);
                mp2731_get_vbatt_mv(&vbatt);
                mp2731_get_vin_mv(&vin);

                const char *chg_str = "Not Charging";
                if (chg_stat == MP2731_CHG_STAT_TRICKLE_CHARGE) chg_str = "Trickle";
                else if (chg_stat == MP2731_CHG_STAT_CC_CHARGE) chg_str = "Fast Charging";
                else if (chg_stat == MP2731_CHG_STAT_CHARGE_DONE) chg_str = "Full";

                resp_len = snprintf(resp, sizeof(resp),
                                    "STATUS: VBAT=%umV | VIN=%umV | Chg=%s | LED=%s\r\n",
                                    vbatt, vin, chg_str, io_get_led() ? "ON" : "OFF");
            } else {
                resp_len = snprintf(resp, sizeof(resp),
                                    "STATUS: E73 Hub | PMIC: Not attached | LED=%s\r\n",
                                    io_get_led() ? "ON" : "OFF");
            }
        } else if (str_equals_ignore_case(cmd, "vbat") || str_equals_ignore_case(cmd, "battery")) {
            if (mp2731_is_ready()) {
                uint16_t vbatt = 0, ichg = 0;
                mp2731_get_vbatt_mv(&vbatt);
                mp2731_get_ichg_ma(&ichg);
                resp_len = snprintf(resp, sizeof(resp), "BATTERY: VBAT=%umV | ICHG=%umA\r\n", vbatt, ichg);
            } else {
                resp_len = snprintf(resp, sizeof(resp), "BATTERY: PMIC Not attached\r\n");
            }
        } else {
            /* Echo back the received message */
            resp_len = snprintf(resp, sizeof(resp), "Echo: %s\r\n", cmd);
        }

        if (resp_len > 0) {
            int ret = ble_comm_send((const uint8_t *)resp, (uint16_t)resp_len);
            LOG_INF("BLE response sent: '%s' (result: %d)", resp, ret);
        }
    } else {
        /* Direct raw echo if packet is larger */
        ble_comm_send(data, len);
    }
}

static struct bt_nus_cb nus_cb = {
    .received = nus_received_cb,
    .sent = NULL,
    .send_enabled = nus_send_enabled_cb,
};

/* 3. GATT Callbacks for MTU Exchange */
static void att_mtu_updated(struct bt_conn *conn, uint16_t tx, uint16_t rx)
{
    LOG_INF("ATT MTU Negotiated: TX=%u, RX=%u bytes (Max NUS Payload: %u bytes)",
            tx, rx, tx > 3 ? tx - 3 : 0);
}

static struct bt_gatt_cb gatt_callbacks = {
    .att_mtu_updated = att_mtu_updated,
};

static void mtu_exchange_cb(struct bt_conn *conn, uint8_t err, struct bt_gatt_exchange_params *params)
{
    if (err) {
        LOG_WRN("MTU exchange request failed: %u", err);
    } else {
        LOG_INF("MTU exchange completed successfully. Effective MTU: %u bytes", bt_gatt_get_mtu(conn));
    }
}

static struct bt_gatt_exchange_params exchange_params = {
    .func = mtu_exchange_cb,
};

#include "usb_comm.h"

static volatile bool adv_active = false;

/* 4. Connection Callbacks */
static void connected_cb(struct bt_conn *conn, uint8_t err)
{
    if (err) {
        LOG_ERR("BLE connection failed (err: %u)", err);
        return;
    }

    adv_active = false;
    current_conn = bt_conn_ref(conn);
    LOG_INF("BLE Central device connected!");

    /* Proactively negotiate increased MTU (up to 247 bytes) */
    int ret = bt_gatt_exchange_mtu(conn, &exchange_params);
    if (ret != 0) {
        LOG_WRN("Could not initiate MTU exchange: %d (Central may initiate it)", ret);
    }
}

static void disconnected_cb(struct bt_conn *conn, uint8_t reason)
{
    LOG_INF("BLE Central disconnected (reason: %u)", reason);

    if (current_conn) {
        bt_conn_unref(current_conn);
        current_conn = NULL;
        nus_notify_enabled = false;
    }

    /* Only restart advertising if USB cable is NOT connected */
    if (!usb_comm_is_connected()) {
        ble_comm_start_adv();
    } else {
        LOG_INF("BLE disconnected. USB is connected, keeping BLE radio disabled.");
    }
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
    .connected = connected_cb,
    .disconnected = disconnected_cb,
};

int ble_comm_start_adv(void)
{
    if (usb_comm_is_connected()) {
        LOG_INF("USB is plugged in, BLE Advertising disabled (Exclusive USB Mode).");
        return 0;
    }

    if (current_conn != NULL) {
        return 0;
    }

    if (adv_active) {
        return 0;
    }

    int ret = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
    if (ret && ret != -EALREADY) {
        LOG_ERR("Failed to start advertising: %d", ret);
        return ret;
    }

    adv_active = true;
    LOG_INF("BLE Advertising started. Device name: '%s'", CONFIG_BT_DEVICE_NAME);
    return 0;
}

int ble_comm_stop(void)
{
    int ret = 0;

    if (adv_active) {
        ret = bt_le_adv_stop();
        adv_active = false;
        LOG_INF("BLE Advertising stopped (USB mode active).");
    }

    if (current_conn) {
        LOG_INF("Terminating active BLE connection for USB priority...");
        bt_conn_disconnect(current_conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    }

    return ret;
}

int ble_comm_init(void)
{
    int ret;

    /* Register GATT Callbacks (MTU update event) */
    bt_gatt_cb_register(&gatt_callbacks);

    /* Enable Zephyr Bluetooth subsystem */
    ret = bt_enable(NULL);
    if (ret) {
        LOG_ERR("Bluetooth initialization failed: %d", ret);
        return ret;
    }

    LOG_INF("Bluetooth subsystem initialized.");

    /* Initialize Nordic UART Service */
    ret = bt_nus_init(&nus_cb);
    if (ret) {
        LOG_ERR("Failed to initialize Nordic UART Service: %d", ret);
        return ret;
    }

    /* Start advertising only if USB is not currently plugged in */
    return ble_comm_start_adv();
}

bool ble_comm_is_connected(void)
{
    return (current_conn != NULL);
}

int ble_comm_send(const uint8_t *data, uint16_t len)
{
    if (!current_conn) {
        return -ENOTCONN;
    }

    if (data == NULL || len == 0) {
        return 0;
    }

    /* Dynamic maximum payload fitting in single GATT Notification */
    uint32_t max_chunk = bt_nus_get_mtu(current_conn);
    if (max_chunk == 0) {
        max_chunk = 20; /* Default BLE 4.0 fallback */
    }

    uint16_t offset = 0;
    while (offset < len) {
        uint16_t chunk_len = len - offset;
        if (chunk_len > (uint16_t)max_chunk) {
            chunk_len = (uint16_t)max_chunk;
        }

        int ret = bt_nus_send(current_conn, data + offset, chunk_len);
        if (ret < 0) {
            LOG_WRN("bt_nus_send failed (offset: %u, chunk: %u, err: %d)", offset, chunk_len, ret);
            return ret;
        }
        offset += chunk_len;
    }

    return 0;
}