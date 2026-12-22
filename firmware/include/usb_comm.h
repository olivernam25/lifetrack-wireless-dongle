#ifndef USB_COMM_H_
#define USB_COMM_H_

#include <zephyr/kernel.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/**
 * @brief Initialize USB device stack and register VBUS connection callbacks.
 * @return 0 on success, negative error code on failure.
 */
int usb_comm_init(void);

/**
 * @brief Check if USB VBUS is connected and device is enumerated.
 * @return true if USB host is attached and configured, false otherwise.
 */
bool usb_comm_is_connected(void);

/**
 * @brief Transmit data over USB CDC-ACM Virtual COM Port.
 * @param data Pointer to buffer to send.
 * @param len Length of the data in bytes.
 * @return Number of bytes written on success, negative error code on failure.
 */
int usb_comm_send(const uint8_t *data, size_t len);

#endif /* USB_COMM_H_ */