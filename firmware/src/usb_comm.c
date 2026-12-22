#include "usb_comm.h"
#include <zephyr/usb/usb_device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/uart/cdc_acm.h>
#include <zephyr/logging/log.h>
#include <ctype.h>
#include <string.h>
#include <stdio.h>

#include "io_control.h"
#include "mp2731.h"

LOG_MODULE_REGISTER(usb_comm, LOG_LEVEL_INF);

static const struct device *const cdc_dev = DEVICE_DT_GET_ONE(zephyr_cdc_acm_uart);
static volatile bool usb_connected = false;

static char usb_rx_buf[128];
static size_t usb_rx_idx = 0;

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

static void handle_usb_command(char *cmd)
{
    /* Trim leading whitespace */
    while (*cmd == ' ' || *cmd == '\t' || *cmd == '\r' || *cmd == '\n') {
        cmd++;
    }

    /* Trim trailing whitespace */
    size_t len = strlen(cmd);
    while (len > 0 && (cmd[len - 1] == '\r' || cmd[len - 1] == '\n' || cmd[len - 1] == ' ' || cmd[len - 1] == '\t')) {
        cmd[--len] = '\0';
    }

    if (len == 0) {
        return;
    }

    LOG_INF("Received USB CDC Command: '%s'", cmd);

    char resp[128];
    int resp_len = 0;

    if (str_equals_ignore_case(cmd, "ping")) {
        resp_len = snprintf(resp, sizeof(resp), "[USB] pong\r\n");
    } else if (str_equals_ignore_case(cmd, "led on") || str_equals_ignore_case(cmd, "1")) {
        io_set_led(true);
        resp_len = snprintf(resp, sizeof(resp), "[USB] LED: ON\r\n");
    } else if (str_equals_ignore_case(cmd, "led off") || str_equals_ignore_case(cmd, "0")) {
        io_set_led(false);
        resp_len = snprintf(resp, sizeof(resp), "[USB] LED: OFF\r\n");
    } else if (str_equals_ignore_case(cmd, "led toggle")) {
        io_toggle_led();
        resp_len = snprintf(resp, sizeof(resp), "[USB] LED: %s\r\n", io_get_led() ? "ON" : "OFF");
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
                                "[USB STATUS] VBAT=%umV | VIN=%umV | Chg=%s | LED=%s\r\n",
                                vbatt, vin, chg_str, io_get_led() ? "ON" : "OFF");
        } else {
            resp_len = snprintf(resp, sizeof(resp),
                                "[USB STATUS] E73 Hub | PMIC: Not attached | LED=%s\r\n",
                                io_get_led() ? "ON" : "OFF");
        }
    } else if (str_equals_ignore_case(cmd, "vbat") || str_equals_ignore_case(cmd, "battery")) {
        if (mp2731_is_ready()) {
            uint16_t vbatt = 0, ichg = 0;
            mp2731_get_vbatt_mv(&vbatt);
            mp2731_get_ichg_ma(&ichg);
            resp_len = snprintf(resp, sizeof(resp), "[USB BATTERY] VBAT=%umV | ICHG=%umA\r\n", vbatt, ichg);
        } else {
            resp_len = snprintf(resp, sizeof(resp), "[USB BATTERY] PMIC Not attached\r\n");
        }
    } else {
        resp_len = snprintf(resp, sizeof(resp), "[USB Echo] %s\r\n", cmd);
    }

    if (resp_len > 0) {
        usb_comm_send((const uint8_t *)resp, (size_t)resp_len);
    }
}

static void usb_cdc_irq_handler(const struct device *dev, void *user_data)
{
    while (uart_irq_update(dev) && uart_irq_is_pending(dev)) {
        if (uart_irq_rx_ready(dev)) {
            uint8_t byte;
            while (uart_fifo_read(dev, &byte, 1) > 0) {
                /* Echo character back for interactive typing feel */
                uart_poll_out(dev, byte);

                if (byte == '\r' || byte == '\n') {
                    uart_poll_out(dev, '\n');
                    if (usb_rx_idx > 0) {
                        usb_rx_buf[usb_rx_idx] = '\0';
                        handle_usb_command(usb_rx_buf);
                        usb_rx_idx = 0;
                    }
                } else if (byte == 0x08 || byte == 0x7F) {
                    /* Backspace handling */
                    if (usb_rx_idx > 0) {
                        usb_rx_idx--;
                    }
                } else if (usb_rx_idx < sizeof(usb_rx_buf) - 1) {
                    usb_rx_buf[usb_rx_idx++] = (char)byte;
                }
            }
        }
    }
}

#include "ble_comm.h"

/* USB Device Status Callback: Handles VBUS attach/detach & bus states */
static void usb_status_cb(enum usb_dc_status_code status, const uint8_t *param)
{
    switch (status) {
    case USB_DC_CONNECTED:
        usb_connected = true;
        LOG_INF("VBUS detected: USB cable plugged in. Switching to Exclusive USB Mode...");
        ble_comm_stop();
        break;

    case USB_DC_DISCONNECTED:
        usb_connected = false;
        LOG_INF("VBUS lost: USB cable unplugged. Switching back to Wireless BLE Mode...");
        ble_comm_start_adv();
        break;

    case USB_DC_CONFIGURED:
        usb_connected = true;
        LOG_INF("USB CDC-ACM Device configured and enumerated by PC.");
        ble_comm_stop();
        break;

    case USB_DC_SUSPEND:
        LOG_DBG("USB bus entered suspend state.");
        break;

    case USB_DC_RESUME:
        LOG_DBG("USB bus resumed.");
        break;

    case USB_DC_RESET:
        LOG_DBG("USB bus reset received.");
        break;

    case USB_DC_ERROR:
        LOG_ERR("USB Device error occurred!");
        break;

    default:
        break;
    }
}

int usb_comm_init(void)
{
    int ret;

    if (!device_is_ready(cdc_dev)) {
        LOG_ERR("CDC-ACM UART device is not ready!");
        return -ENODEV;
    }

    /* Enable USB subsystem and register status callback */
    ret = usb_enable(usb_status_cb);
    if (ret != 0) {
        LOG_ERR("Failed to enable USB subsystem: %d", ret);
        return ret;
    }

    /* Configure UART interrupt-driven RX callback */
    uart_irq_callback_set(cdc_dev, usb_cdc_irq_handler);
    uart_irq_rx_enable(cdc_dev);

    LOG_INF("USB CDC-ACM stack initialized. Virtual COM port ready.");
    return 0;
}

bool usb_comm_is_connected(void)
{
    return usb_connected;
}

int usb_comm_send(const uint8_t *data, size_t len)
{
    if (data == NULL || len == 0) {
        return 0;
    }

    if (!usb_connected) {
        return -ENOTCONN;
    }

    /* Write bytes over USB CDC endpoint */
    for (size_t i = 0; i < len; i++) {
        uart_poll_out(cdc_dev, data[i]);
    }

    return (int)len;
}