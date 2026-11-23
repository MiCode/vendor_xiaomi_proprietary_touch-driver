# Importing to touch module entry api from touch_modules_build.bzl to define module entried for touch drivers
load(":touch_modules_build.bzl", "touch_module_entry")

# Importing the touch driver headers defined in BUILD.bazel
touch_driver_modules = touch_module_entry([":touch_drivers_headers"])

#Including the headers in the modules to be declared
module_entry = touch_driver_modules.register

#--------------- TOUCH-DRIVERS MODULES ------------------

#define ddk_module() for focaltech_3685g
module_entry(
    name = "focaltech_touch_3685g_1",
    config_option = "CONFIG_TOUCHSCREEN_FOCALTECH_3685G_1",
    srcs = [
            "songyuan/focaltech_3685g/focaltech_core.c",
            "songyuan/focaltech_3685g/focaltech_debug.c",
            "songyuan/focaltech_3685g/focaltech_esdcheck.c",
            "songyuan/focaltech_3685g/focaltech_ex_fun.c",
            "songyuan/focaltech_3685g/focaltech_ex_mode.c",
            "songyuan/focaltech_3685g/focaltech_flash_spi.c",
            "songyuan/focaltech_3685g/focaltech_gesture.c",
            "songyuan/focaltech_3685g/focaltech_point_report_check.c",
            "songyuan/focaltech_3685g/focaltech_proximity.c",
            "songyuan/focaltech_3685g/focaltech_spi_v3.c",
            "songyuan/focaltech_3685g/focaltech_test/focaltech_test.c",
            "songyuan/focaltech_3685g/focaltech_test/focaltech_test_ini.c",
            "songyuan/focaltech_3685g/focaltech_test/supported_ic/focaltech_test_ft3685g.c",
    ],
    deps = [
            "xiaomi_touch",
    ],
    kconfig = "config/Kconfig",

     copts = [
        # Do nothing
    ]
)

#define ddk_module() for xiaomi_touch
module_entry(
    name = "xiaomi_touch",
    config_option = "CONFIG_TOUCHSCREEN_XIAOMITOUCH",
    srcs = [
            "xiaomi/xiaomi_touch_knock_data.c",
            "xiaomi/xiaomi_touch_core.c",
            "xiaomi/xiaomi_touch_proc.c",
            "xiaomi/xiaomi_touch_operations.c",
            "xiaomi/xiaomi_touch_sys.c",
            "xiaomi/xiaomi_touch_mode.c",
            "xiaomi/xiaomi_touch_evdev.c",
            "xiaomi/xiaomi_touch_device.c",
    ],
    copts = [
        # Do nothing
    ]
)
