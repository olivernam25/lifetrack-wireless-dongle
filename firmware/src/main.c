#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include "io_control.h"
#include "mp2731.h"
#include "ble_comm.h"
#include "usb_comm.h"
#include <stdio.h>

/* Register main logging module */
LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

/* Semaphore to signal button events from workqueue to main loop safely */
static K_SEM_DEFINE(button_event_sem, 0, 10);
static volatile uint32_t press_count = 0;

static void on_button_pressed(void)
{
    press_count++;
    LOG_INF(">>> [EVENT] Button Press #%u detected! LED state: %s <<<",
            press_count, io_get_led() ? "ON" : "OFF");
    k_sem_give(&button_event_sem);
}

int main(void)
{
    int ret;

    LOG_INF("==============================================");
    LOG_INF("  E73 nRF52840 - Step 4: IO + BLE + PMIC + USB");
    LOG_INF("==============================================");

    /* 1. Initialize IO Subsystem (Status LED P0.29, Boost EN P1.13, User Button P0.31) */
    ret = io_control_init();
    if (ret < 0) {
        LOG_ERR("Failed to initialize IO control subsystem: %d", ret);
        return 0;
    }
    io_register_button_callback(on_button_pressed);

    /* 2. Initialize PMIC Subsystem (Non-blocking probe over I2C0) */
    ret = mp2731_init();
    if (ret < 0) {
        LOG_WRN("MP2731 PMIC initialization skipped or unattached (code: %d)", ret);
    }

    /* 3. Initialize USB CDC-ACM Subsystem */
    ret = usb_comm_init();
    if (ret < 0) {
        LOG_WRN("USB CDC-ACM initialization skipped or failed: %d", ret);
    }

    /* 4. Initialize Bluetooth LE Subsystem & Nordic UART Service (NUS) */
    ret = ble_comm_init();
    if (ret < 0) {
        LOG_ERR("Failed to initialize BLE communication: %d", ret);
        return 0;
    }

    LOG_INF("System ready! BLE: '%s', PMIC: %s, USB: READY.", CONFIG_BT_DEVICE_NAME,
            mp2731_is_ready() ? "READY" : "NOT DETECTED");

    /* 5. Main loop: Event-driven broadcast + Periodic Heartbeat (BLE & USB) */
    uint32_t heartbeat_count = 0;
    while (1) {
        /* Wait up to 5000ms for button event */
        int sret = k_sem_take(&button_event_sem, K_MSEC(5000));
        if (sret == 0) {
            /* Button press event triggered! */
            char btn_msg[64];
            int blen = snprintf(btn_msg, sizeof(btn_msg), "[EVENT #%u] Button Pressed! LED: %s\r\n",
                                press_count, io_get_led() ? "ON" : "OFF");

            /* Exclusive Routing: Priority 1 = USB CDC, Priority 2 = BLE NUS */
            if (usb_comm_is_connected()) {
                usb_comm_send((const uint8_t *)btn_msg, (size_t)blen);
            } else if (ble_comm_is_connected()) {
                ble_comm_send((const uint8_t *)btn_msg, (uint16_t)blen);
            }
        } else {
            /* 5-second periodic heartbeat */
            heartbeat_count++;

            uint16_t vbatt = 0, vin = 0;
            mp2731_chg_stat_t chg_stat = MP2731_CHG_STAT_NOT_CHARGING;
            uint8_t fault = 0;
            if (mp2731_is_ready()) {
                mp2731_get_status(&chg_stat, &fault);
                mp2731_get_vbatt_mv(&vbatt);
                mp2731_get_vin_mv(&vin);
            }

            LOG_INF("[Heartbeat #%u] Mode: %s | BLE: %s | USB: %s | VBAT: %umV | LED: %s",
                    heartbeat_count,
                    usb_comm_is_connected() ? "USB_MODE" : "BLE_WIRELESS_MODE",
                    ble_comm_is_connected() ? "CONN" : "DISC",
                    usb_comm_is_connected() ? "CONN" : "DISC",
                    vbatt, io_get_led() ? "ON" : "OFF");

            char msg[96];
            int hlen;
            if (mp2731_is_ready() && vbatt > 0) {
                hlen = snprintf(msg, sizeof(msg),
                                "[E73 Heartbeat #%u] VBAT: %umV | VIN: %umV | LED: %s\r\n",
                                heartbeat_count, vbatt, vin, io_get_led() ? "ON" : "OFF");
            } else {
                hlen = snprintf(msg, sizeof(msg),
                                "[E73 Heartbeat #%u] Status LED: %s\r\n",
                                heartbeat_count, io_get_led() ? "ON" : "OFF");
            }

            /* Exclusive Routing: Priority 1 = USB CDC, Priority 2 = BLE NUS */
            if (usb_comm_is_connected()) {
                usb_comm_send((const uint8_t *)msg, (size_t)hlen);
            } else if (ble_comm_is_connected()) {
                ble_comm_send((const uint8_t *)msg, (uint16_t)hlen);
            }
        }
    }

    return 0;
}