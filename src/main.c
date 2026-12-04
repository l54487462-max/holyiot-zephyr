
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/sys/printk.h>
#include <string.h>

/* HOLYIOT-21014 RGB GPIO */
#define LED_RED_PIN   29
#define LED_GREEN_PIN 30
#define LED_BLUE_PIN  28
#define LED_PORT      "GPIO_0"

/* Custom GATT UUID */
#define BT_UUID_HOLYIOT_SERVICE \
    BT_UUID_DECLARE_128(BT_UUID_128_ENCODE( \
    0x7b2e0001, 0x6d3a, 0x4f91, 0xa2c8, 0x5e1042101400))

#define BT_UUID_HOLYIOT_RGB \
    BT_UUID_DECLARE_128(BT_UUID_128_ENCODE( \
    0x7b2e0002, 0x6d3a, 0x4f91, 0xa2c8, 0x5e1042101400))

static const struct device *gpio_dev;

static uint8_t rgb[3] = {0, 0, 0};

static struct bt_conn *current_conn;

/* RGB LEDs are active-low */
static void set_rgb(uint8_t red, uint8_t green, uint8_t blue)
{
    rgb[0] = red;
    rgb[1] = green;
    rgb[2] = blue;

    gpio_pin_set(gpio_dev, LED_RED_PIN, !red);
    gpio_pin_set(gpio_dev, LED_GREEN_PIN, !green);
    gpio_pin_set(gpio_dev, LED_BLUE_PIN, !blue);
}

/* GATT write callback */
static ssize_t rgb_write(
    struct bt_conn *conn,
    const struct bt_gatt_attr *attr,
    const void *buf,
    uint16_t len,
    uint16_t offset,
    uint8_t flags)
{
    if (offset != 0 || len != 3) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }

    const uint8_t *data = buf;

    set_rgb(data[0], data[1], data[2]);

    printk("RGB: R=%u G=%u B=%u\n",
           data[0], data[1], data[2]);

    return len;
}

/* GATT read callback */
static ssize_t rgb_read(
    struct bt_conn *conn,
    const struct bt_gatt_attr *attr,
    void *buf,
    uint16_t len,
    uint16_t offset)
{
    return bt_gatt_attr_read(
        conn, attr, buf, len, offset, rgb, sizeof(rgb));
}

/* Custom GATT service */
BT_GATT_SERVICE_DEFINE(holyiot_service,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_HOLYIOT_SERVICE),

    BT_GATT_CHARACTERISTIC(
        BT_UUID_HOLYIOT_RGB,
        BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
        BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
        rgb_read,
        rgb_write,
        NULL
    )
);

/* Advertising data */
static const struct bt_data advertising[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS,
        (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
};

static const struct bt_data scan_response[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE,
        CONFIG_BT_DEVICE_NAME,
        sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

/* Connection callbacks */
static void connected(struct bt_conn *conn, uint8_t err)
{
    if (err) {
        set_rgb(1, 0, 0);
        printk("Connection failed: %u\n", err);
        return;
    }

    current_conn = bt_conn_ref(conn);
    set_rgb(0, 0, 1);

    printk("HOLYIOT connected\n");
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    if (current_conn) {
        bt_conn_unref(current_conn);
        current_conn = NULL;
    }

    set_rgb(0, 1, 0);

    printk("Disconnected: %u\n", reason);
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
    .connected = connected,
    .disconnected = disconnected,
};

int main(void)
{
    int err;

    gpio_dev = device_get_binding(LED_PORT);

    if (!gpio_dev) {
        printk("GPIO device unavailable\n");
        return 0;
    }

    gpio_pin_configure(gpio_dev, LED_RED_PIN,
                       GPIO_OUTPUT_ACTIVE);
    gpio_pin_configure(gpio_dev, LED_GREEN_PIN,
                       GPIO_OUTPUT_ACTIVE);
    gpio_pin_configure(gpio_dev, LED_BLUE_PIN,
                       GPIO_OUTPUT_ACTIVE);

    set_rgb(0, 0, 0);

    printk("Starting HOLYIOT-21014\n");

    err = bt_enable(NULL);

    if (err) {
        printk("Bluetooth init failed: %d\n", err);
        set_rgb(1, 0, 0);
        return 0;
    }

    set_rgb(0, 1, 0);

    err = bt_le_adv_start(
        BT_LE_ADV_CONN_FAST_1,
        advertising,
        ARRAY_SIZE(advertising),
        scan_response,
        ARRAY_SIZE(scan_response)
    );

    if (err) {
        printk("Advertising failed: %d\n", err);
        set_rgb(1, 0, 0);
        return 0;
    }

    printk("HOLYIOT-21014 advertising\n");

    while (1) {
        k_sleep(K_SECONDS(10));
    }

    return 0;
}
