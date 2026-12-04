/*
 * HOLYIOT-21014 custom BLE peripheral
 *
 * Target: Zephyr board holyiot_21014 (nRF52810)
 * Initial milestone: connectable BLE advertising + simple custom GATT
 * characteristic + RGB connection status.
 *
 * The board DTS marks the RGB LED pins active-low. GPIO_DT_SPEC_GET()
 * and gpio_pin_set_dt() handle that polarity automatically.
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/sys/printk.h>
#include <string.h>

#if !DT_NODE_EXISTS(DT_ALIAS(led0)) || \
    !DT_NODE_EXISTS(DT_ALIAS(led1)) || \
    !DT_NODE_EXISTS(DT_ALIAS(led2))
#error "The selected board does not expose led0/led1/led2 aliases"
#endif

static const struct gpio_dt_spec led_red =
    GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led_green =
    GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static const struct gpio_dt_spec led_blue =
    GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);

static uint8_t user_value[20] = "HOLYIOT READY";

/* Private 128-bit service UUID: 7b2e0001-6d3a-4f91-a2c8-5e1042101400 */
#define BT_UUID_HOLYIOT_SERVICE_VAL \
    BT_UUID_128_ENCODE(0x7b2e0001, 0x6d3a, 0x4f91, 0xa2c8, 0x5e1042101400)

/* Private 128-bit characteristic UUID: 7b2e0002-6d3a-4f91-a2c8-5e1042101400 */
#define BT_UUID_HOLYIOT_VALUE_VAL \
    BT_UUID_128_ENCODE(0x7b2e0002, 0x6d3a, 0x4f91, 0xa2c8, 0x5e1042101400)

static struct bt_uuid_128 service_uuid =
    BT_UUID_INIT_128(BT_UUID_HOLYIOT_SERVICE_VAL);
static struct bt_uuid_128 value_uuid =
    BT_UUID_INIT_128(BT_UUID_HOLYIOT_VALUE_VAL);

static void set_rgb(bool red, bool green, bool blue)
{
    (void)gpio_pin_set_dt(&led_red, red ? 1 : 0);
    (void)gpio_pin_set_dt(&led_green, green ? 1 : 0);
    (void)gpio_pin_set_dt(&led_blue, blue ? 1 : 0);
}

static ssize_t read_user_value(struct bt_conn *conn,
                               const struct bt_gatt_attr *attr,
                               void *buf, uint16_t len, uint16_t offset)
{
    ARG_UNUSED(conn);
    const uint8_t *value = attr->user_data;

    return bt_gatt_attr_read(conn, attr, buf, len, offset,
                             value, sizeof(user_value));
}

static ssize_t write_user_value(struct bt_conn *conn,
                                const struct bt_gatt_attr *attr,
                                const void *buf, uint16_t len,
                                uint16_t offset, uint8_t flags)
{
    ARG_UNUSED(conn);
    ARG_UNUSED(flags);

    if (offset != 0 || len > sizeof(user_value)) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    }

    memset(user_value, 0, sizeof(user_value));
    memcpy(user_value, buf, len);
    printk("GATT value updated (%u bytes)\n", len);

    return len;
}

BT_GATT_SERVICE_DEFINE(holyiot_service,
    BT_GATT_PRIMARY_SERVICE(&service_uuid),
    BT_GATT_CHARACTERISTIC(&value_uuid.uuid,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
        BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
        read_user_value, write_user_value, user_value),
);

static const struct bt_data advertising_data[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS,
                  (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA(BT_DATA_NAME_COMPLETE,
            CONFIG_BT_DEVICE_NAME,
            sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static const struct bt_data scan_response_data[] = {
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_HOLYIOT_SERVICE_VAL),
};

static void start_advertising(void)
{
    int err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_2,
                              advertising_data,
                              ARRAY_SIZE(advertising_data),
                              scan_response_data,
                              ARRAY_SIZE(scan_response_data));
    if (err && err != -EALREADY) {
        printk("Advertising start failed: %d\n", err);
        set_rgb(true, false, false);
        return;
    }

    printk("Advertising as %s\n", CONFIG_BT_DEVICE_NAME);
    set_rgb(false, true, false);
}

static void connected(struct bt_conn *conn, uint8_t err)
{
    ARG_UNUSED(conn);

    if (err) {
        printk("Connection failed (err %u)\n", err);
        set_rgb(true, false, false);
        return;
    }

    printk("BLE connected\n");
    set_rgb(false, false, true);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    ARG_UNUSED(conn);
    printk("BLE disconnected (reason %u)\n", reason);
    start_advertising();
}

BT_CONN_CB_DEFINE(connection_callbacks) = {
    .connected = connected,
    .disconnected = disconnected,
};

int main(void)
{
    int err;

    if (!gpio_is_ready_dt(&led_red) ||
        !gpio_is_ready_dt(&led_green) ||
        !gpio_is_ready_dt(&led_blue)) {
        printk("RGB LED GPIO device not ready\n");
        return 0;
    }

    err = gpio_pin_configure_dt(&led_red, GPIO_OUTPUT_INACTIVE);
    if (err) {
        printk("Red LED init failed: %d\n", err);
        return 0;
    }
    err = gpio_pin_configure_dt(&led_green, GPIO_OUTPUT_INACTIVE);
    if (err) {
        printk("Green LED init failed: %d\n", err);
        return 0;
    }
    err = gpio_pin_configure_dt(&led_blue, GPIO_OUTPUT_INACTIVE);
    if (err) {
        printk("Blue LED init failed: %d\n", err);
        return 0;
    }

    set_rgb(false, false, false);

    printk("HOLYIOT-21014 firmware starting\n");

    err = bt_enable(NULL);
    if (err) {
        printk("Bluetooth init failed: %d\n", err);
        set_rgb(true, false, false);
        return 0;
    }

    start_advertising();

    while (1) {
        k_sleep(K_SECONDS(30));
    }

    return 0;
}
