#ifndef IO_CONTROL_H
#define IO_CONTROL_H

#include <zephyr/kernel.h>

/**
 * @brief Initialize all board GPIO peripherals (Status LED, Boost EN, User Button).
 * @return 0 on success, negative error code on failure.
 */
int io_control_init(void);

/**
 * @brief Set Status LED (P0.29) output state.
 * @param state true to turn ON, false to turn OFF.
 */
void io_set_led(bool state);

/**
 * @brief Get current Status LED output state.
 * @return true if ON, false if OFF.
 */
bool io_get_led(void);

/**
 * @brief Toggle Status LED output state.
 */
void io_toggle_led(void);

/**
 * @brief Enable or disable Boost converter IC (P1.13).
 * @param enable true to enable, false to disable.
 */
void io_set_boost(bool enable);

/**
 * @brief Register application callback for debounced button press events.
 * @param cb Function pointer to invoke on valid button press.
 */
typedef void (*io_button_handler_t)(void);
void io_register_button_callback(io_button_handler_t cb);

#endif