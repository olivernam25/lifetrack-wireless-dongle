#ifndef BLE_COMM_H_
#define BLE_COMM_H_

#include <zephyr/kernel.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/**
 * @brief Initialize BLE stack, register NUS service, and start advertising.
 * @return 0 on success, negative error code on failure.
 */
int ble_comm_init(void);

/**
 * @brief Start BLE connectable advertising.
 * @return 0 on success, negative error code on failure.
 */
int ble_comm_start_adv(void);

/**
 * @brief Stop BLE advertising and disconnect active connection (Exclusive USB mode).
 * @return 0 on success, negative error code on failure.
 */
int ble_comm_stop(void);

/**
 * @brief Check if a central device (phone/PC) is actively connected.
 * @return true if connected, false otherwise.
 */
bool ble_comm_is_connected(void);

/**
 * @brief Transmit data to connected Central over Nordic UART Service (TX characteristic).
 * @param data Pointer to buffer to send.
 * @param len Length of the buffer in bytes.
 * @return 0 on success, negative error code on failure.
 */
int ble_comm_send(const uint8_t *data, uint16_t len);

#endif /* BLE_COMM_H_ */