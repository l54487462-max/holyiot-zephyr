# HOLYIOT-21014 Zephyr firmware

Initial cloud-build project for the HOLYIOT 21014 / Nordic nRF52810.

## First milestone

- BLE connectable peripheral advertising
- Device name: `HOLYIOT-21014`
- Private 128-bit GATT service
- One readable/writable 20-byte GATT characteristic
- RGB status: green = advertising, blue = connected, red = error

## Build

GitHub Actions builds this application for the Zephyr board target `holyiot_21014`.
The resulting files are uploaded as the workflow artifact:
- `zephyr.hex`
- `zephyr.bin`
- `zephyr.elf`

## Important flash warning

The upstream Zephyr board description currently defines a bootloader region and
two MCUboot image slots, and selects `slot0_partition` as the code partition.
Therefore, the build artifact may be linked for the MCUboot slot rather than
for direct execution from address 0x00000.

**Do not flash this first build yet.** First establish whether the factory
HOLYIOT firmware contains a compatible MCUboot bootloader, and decide whether
to preserve it or create a direct-flash layout. Flashing an image at the wrong
offset can leave the module unable to boot and require SWD recovery.

The nRF52810 has 192 KiB flash and 24 KiB RAM. The board documentation says
programming/debugging requires an external SWD probe (for example J-Link).
