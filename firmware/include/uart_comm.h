#ifndef UART_COMM_H_
#define UART_COMM_H_

#include <zephyr/kernel.h>
#include <stdint.h>
#include <stddef.h>

#define UART_BUF_SIZE       64
#define UART_RX_TIMEOUT_US  10000 /* 10ms inactivity timeout */

/**
 * @brief Initialize Asynchronous UART on P0.08 (TX) and P1.09 (RX).
 * @return 0 on success, negative error code on failure.
 */
int uart_comm_init(void);

/**
 * @brief Transmit data asynchronously over UART using EasyDMA.
 * @param data Pointer to the buffer to transmit.
 * @param len Number of bytes to send.
 * @return 0 on success, negative error code on failure.
 */
int uart_comm_send(const uint8_t *data, size_t len);

#endif /* UART_COMM_H_ */