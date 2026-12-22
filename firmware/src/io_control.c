#include "io_control.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(io_ctrl, LOG_LEVEL_INF);

/* Devicetree hardware specifications */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led_status), gpios);
static const struct gpio_dt_spec boost_en = GPIO_DT_SPEC_GET(DT_ALIAS(boost_en), gpios);
static const struct gpio_dt_spec user_btn = GPIO_DT_SPEC_GET(DT_ALIAS(btn_user), gpios);

static struct gpio_callback button_cb_data;
static struct k_work_delayable button_debounce_work;
static io_button_handler_t app_button_cb = NULL;
static bool current_led_state = false;

static void button_debounce_work_handler(struct k_work *work)
{
    /* Read pin logical state: > 0 means active (button pressed down) */
    int val = gpio_pin_get_dt(&user_btn);
    if (val > 0) {
        /* Toggle LED state */
        io_toggle_led();
        LOG_INF("User button pressed. Status LED is now %s", current_led_state ? "ON" : "OFF");

        if (app_button_cb != NULL) {
            app_button_cb();
        }
    }
}

static void user_button_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
    /* Schedule debounce handler for 30ms */
    k_work_reschedule(&button_debounce_work, K_MSEC(30));
}

int io_control_init(void)
{
    int ret;

    if (!gpio_is_ready_dt(&led) || !gpio_is_ready_dt(&boost_en) || !gpio_is_ready_dt(&user_btn)) {
        LOG_ERR("One or more GPIO controllers are not ready!");
        return -ENODEV;
    }

    k_work_init_delayable(&button_debounce_work, button_debounce_work_handler);

    /* Configure Status LED output pin (Default ON on startup) */
    ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);
    if (ret < 0) {
        LOG_ERR("Failed to configure Status LED pin: %d", ret);
        return ret;
    }
    current_led_state = true;

    /* Configure Boost Enable output pin (active HIGH on startup) */
    ret = gpio_pin_configure_dt(&boost_en, GPIO_OUTPUT_ACTIVE);
    if (ret < 0) {
        LOG_ERR("Failed to configure Boost Enable pin: %d", ret);
        return ret;
    }
    LOG_INF("Boost IC enabled (P1.13 = HIGH)");

    /* Configure User Button input pin with interrupt on BOTH edges for reliable re-arming */
    ret = gpio_pin_configure_dt(&user_btn, GPIO_INPUT);
    if (ret < 0) {
        LOG_ERR("Failed to configure User Button pin: %d", ret);
        return ret;
    }

    ret = gpio_pin_interrupt_configure_dt(&user_btn, GPIO_INT_EDGE_BOTH);
    if (ret < 0) {
        LOG_ERR("Failed to configure User Button interrupt: %d", ret);
        return ret;
    }

    gpio_init_callback(&button_cb_data, user_button_isr, BIT(user_btn.pin));
    ret = gpio_add_callback(user_btn.port, &button_cb_data);
    if (ret < 0) {
        LOG_ERR("Failed to register button callback: %d", ret);
        return ret;
    }

    LOG_INF("GPIO subsystem initialized successfully (with hardware/software debouncing).");
    return 0;
}

void io_set_led(bool state)
{
    current_led_state = state;
    gpio_pin_set_dt(&led, state ? 1 : 0);
}

bool io_get_led(void)
{
    return current_led_state;
}

void io_toggle_led(void)
{
    current_led_state = !current_led_state;
    gpio_pin_set_dt(&led, current_led_state ? 1 : 0);
}

void io_set_boost(bool enable)
{
    gpio_pin_set_dt(&boost_en, enable ? 1 : 0);
}

void io_register_button_callback(io_button_handler_t cb)
{
    app_button_cb = cb;
}