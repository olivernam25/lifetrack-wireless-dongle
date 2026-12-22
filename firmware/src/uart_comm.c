#include "uart_comm.h"
#include <zephyr/drivers/uart.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(uart_comm, LOG_LEVEL_INF);

/* Devicetree reference to UART0 */
static const struct device *const uart_dev = DEVICE_DT_GET(DT_NODELABEL(uart0));

/* Double buffering for continuous EasyDMA reception */
static uint8_t rx_buf[2][UART_BUF_SIZE];
static uint8_t *next_buf = rx_buf[1];

/* Dedicated RAM buffer for asynchronous EasyDMA transmission */
static uint8_t tx_dma_buf[UART_BUF_SIZE];

/* Semaphore to protect asynchronous transmission sequence */
static K_SEM_DEFINE(tx_done_sem, 1, 1);

/* UART Async Event Callback Handler */
static void uart_callback(const struct device *dev, struct uart_event *evt, void *user_data)
{
    switch (evt->type) {
    case UART_RX_RDY:
        /* Data packet received (triggered by buffer full or timeout) */
        LOG_HEXDUMP_INF(evt->data.rx.buf + evt->data.rx.offset,
                        evt->data.rx.len,
                        "UART RX Payload:");
        break;

    case UART_RX_BUF_REQUEST:
        /* EasyDMA asks for the next buffer before the current one overflows */
        uart_rx_buf_rsp(uart_dev, next_buf, UART_BUF_SIZE);
        break;

    case UART_RX_BUF_RELEASED:
        /* Assign released buffer to be the next available target */
        next_buf = evt->data.rx_buf.buf;
        break;

    case UART_RX_DISABLED:
        /* Automatically re-enable reception if stopped */
        next_buf = rx_buf[1];
        uart_rx_enable(uart_dev, rx_buf[0], UART_BUF_SIZE, UART_RX_TIMEOUT_US);
        break;

    case UART_TX_DONE:
        LOG_DBG("UART TX Complete.");
        k_sem_give(&tx_done_sem);
        break;

    case UART_TX_ABORTED:
        LOG_WRN("UART TX Aborted!");
        k_sem_give(&tx_done_sem);
        break;

    default:
        break;
    }
}

int uart_comm_init(void)
{
    int ret;

    if (!device_is_ready(uart_dev)) {
        LOG_ERR("UART0 device driver is not ready!");
        return -ENODEV;
    }

    /* 1. Register asynchronous callback */
    ret = uart_callback_set(uart_dev, uart_callback, NULL);
    if (ret < 0) {
        LOG_ERR("Failed to set UART callback: %d", ret);
        return ret;
    }

    /* 2. Start reception with initial buffer and timeout in microseconds */
    ret = uart_rx_enable(uart_dev, rx_buf[0], UART_BUF_SIZE, UART_RX_TIMEOUT_US);
    if (ret < 0) {
        LOG_ERR("Failed to enable async UART RX: %d", ret);
        return ret;
    }

    LOG_INF("UART0 Async interface initialized (TX: P0.08, RX: P1.09, Baud: 115200).");
    return 0;
}

int uart_comm_send(const uint8_t *data, size_t len)
{
    int ret;

    if (len == 0 || data == NULL || len > sizeof(tx_dma_buf)) {
        return -EINVAL;
    }

    /* Non-blocking timeout so callers are never starved */
    ret = k_sem_take(&tx_done_sem, K_MSEC(20));
    if (ret != 0) {
        LOG_WRN("UART TX busy, dropping frame.");
        return -EBUSY;
    }

    /* Copy into dedicated RAM buffer before DMA transfer */
    memcpy(tx_dma_buf, data, len);

    /* Start async EasyDMA transfer */
    ret = uart_tx(uart_dev, tx_dma_buf, len, SYS_FOREVER_US);
    if (ret < 0) {
        LOG_ERR("Failed to initiate UART TX: %d", ret);
        k_sem_give(&tx_done_sem);
        return ret;
    }

    return 0;
}