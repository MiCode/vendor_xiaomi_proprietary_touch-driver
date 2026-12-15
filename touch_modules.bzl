# Importing to touch module entry api from touch_modules_build.bzl to define module entried for touch drivers
load(":touch_modules_build.bzl", "touch_module_entry")

# Importing the touch driver headers defined in BUILD.bazel
touch_driver_modules = touch_module_entry([":touch_drivers_headers"])

#Including the headers in the modules to be declared
module_entry = touch_driver_modules.register

#--------------- TOUCH-DRIVERS MODULES ------------------

#define ddk_module() for focaltech_3683
module_entry(
    name = "focaltech_touch_3683",
    config_option = "CONFIG_TOUCHSCREEN_FOCALTECH_3683",
    srcs = [
            "p11u/focaltech_3683/focaltech_core.c",
            "p11u/focaltech_3683/focaltech_esdcheck.c",
            "p11u/focaltech_3683/focaltech_ex_fun.c",
            "p11u/focaltech_3683/focaltech_ex_mode.c",
            "p11u/focaltech_3683/focaltech_flash.c",
            "p11u/focaltech_3683/focaltech_gesture.c",
            "p11u/focaltech_3683/focaltech_point_report_check.c",
            "p11u/focaltech_3683/focaltech_spi.c",
            "p11u/focaltech_3683/focaltech_flash/focaltech_upgrade_ft3683.c",
            "p11u/focaltech_3683/focaltech_test/focaltech_test.c",
            "p11u/focaltech_3683/focaltech_test/focaltech_test_ini.c",
            "p11u/focaltech_3683/focaltech_test/supported_ic/focaltech_test_ft3683.c",
    ],
    deps = [
            "xiaomi_touch",
    ],
    kconfig = "config/Kconfig",
    defconfig = "config/touch_p11u_consolidate.conf",
    conditional_srcs = {
            "CONFIG_TRUSTED_TOUCH": {
                  True: ["p11u/qts/qts_core.c"],
              }
    },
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