
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/sys/util.h>

/* HOLYIOT-21014 */
#define LED_PORT "GPIO_0"

#define LED_RED_PIN   29
#define LED_GREEN_PIN 30
#define LED_BLUE_PIN  28

/* Custom UUIDs */
#define BT_UUID_HOLYIOT_SERVICE \
    BT_UUID_DECLARE_128(BT_UUID_128_ENCODE( \
    0x7b2e0001, 0x6d3a, 0x4f91, 0xa2c8, 0x5e1042101400))

#define BT_UUID_HOLYIOT_RGB \
    BT_UUID_DECLARE_128(BT_UUID_128_ENCODE( \
    0x7b2e0002, 0x6d3a, 0x4f91, 0xa2c8, 0x5e1042101400))

static const struct device *gpio_dev;
static struct bt_conn *current_conn;

static uint8_t rgb[3] = {0, 0, 0};

/* RGB active-low */
static void set_rgb(uint8_t red, uint8_t green, uint8_t blue)
{
    rgb[0] = red;
    rgb[1] = green;
    rgb[2] = blue;

    gpio_pin_set(gpio_dev, LED_RED_PIN, red ? 0 : 1);
    gpio_pin_set(gpio_dev, LED_GREEN_PIN, green ? 0 : 1);
    gpio_pin_set(gpio_dev, LED_BLUE_PIN, blue ? 0 : 1);
}

/* RGB write */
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

    return len;
}

/* RGB read */
static ssize_t rgb_read(
    struct bt_conn *conn,
    const struct bt_gatt_attr *attr,
    void *buf,
    uint16_t len,
    uint16_t offset)
{
    return bt_gatt_attr_read(
        conn, attr, buf, len, offset,
        rgb, sizeof(rgb));
}

/* GATT service */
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

/* BLE advertising */
static const struct bt_data advertising[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS,
        BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
};

static const struct bt_data scan_response[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE,
        CONFIG_BT_DEVICE_NAME,
        sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

/* Connected */
static void connected(struct bt_conn *conn, uint8_t err)
{
    if (err) {
        set_rgb(255, 0, 0);
        return;
    }

    current_conn = bt_conn_ref(conn);

    /* Blue = connected */
    set_rgb(0, 0, 255);
}

/* Disconnected */
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    if (current_conn) {
        bt_conn_unref(current_conn);
        current_conn = NULL;
    }

    /* Green = advertising */
    set_rgb(0, 255, 0);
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
        return 0;
    }

    gpio_pin_configure(gpio_dev, LED_RED_PIN, GPIO_OUTPUT);
    gpio_pin_configure(gpio_dev, LED_GREEN_PIN, GPIO_OUTPUT);
    gpio_pin_configure(gpio_dev, LED_BLUE_PIN, GPIO_OUTPUT);

    /* LEDs off */
    set_rgb(0, 0, 0);

    err = bt_enable(NULL);

    if (err) {
        set_rgb(255, 0, 0);
        return 0;
    }

    /* Green = Bluetooth ready */
    set_rgb(0, 255, 0);

    err = bt_le_adv_start(
        BT_LE_ADV_CONN_FAST_1,
        advertising,
        ARRAY_SIZE(advertising),
        scan_response,
        ARRAY_SIZE(scan_response)
    );

    if (err) {
        set_rgb(255, 0, 0);
        return 0;
    }

    while (1) {
        k_sleep(K_SECONDS(30));
    }

    return 0;
}
