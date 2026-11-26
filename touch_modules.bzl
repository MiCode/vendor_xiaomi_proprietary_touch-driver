# Importing to touch module entry api from touch_modules_build.bzl to define module entried for touch drivers
load(":touch_modules_build.bzl", "touch_module_entry")

# Importing the touch driver headers defined in BUILD.bazel
touch_driver_modules = touch_module_entry([":touch_drivers_headers"])

#Including the headers in the modules to be declared
module_entry = touch_driver_modules.register

#--------------- TOUCH-DRIVERS MODULES ------------------

#define ddk_module() for nt36536e_touch_shuntian
module_entry(
    name = "nt36536e_touch_shuntian",
    config_option = "TOUCHSCREEN_NT36xxx_HOSTDL_SPI",
    srcs = [
            "shuntian/nt36536e/nt36xxx_ext_proc.c",
            "shuntian/nt36536e/nt36xxx_fw_update.c",
            "shuntian/nt36536e/nt36xxx_mp_ctrlram.c",
            "shuntian/nt36536e/nt36xxx.c",
    ],
    deps = [
            "xiaomi_touch",
            "//vendor/qcom/opensource/display-drivers:%t_%v_msm_drm",
            "//soc-repo:%d_%v/drivers/power/supply/mca/mca_strategy/strategy_wireless/mca_wireless_revchg",
            "//soc-repo:%d_%v/kernel/sched/walt/sched-walt",
    ],
    kconfig = "config/Kconfig",
    copts = [
        "-DCONFIG_TOUCHSCREEN_NVT_DEBUG_FS"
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