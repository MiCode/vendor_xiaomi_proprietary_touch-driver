load(":touch_modules.bzl", "touch_driver_modules")
load(":touch_modules_build.bzl", "define_target_variant_modules")

def define_shuntian(d,v):
    #for user version
    module_config_options_perf = {
        "xiaomi_touch": ["TOUCH_THP_SUPPORT","TOUCH_STYLUS_SUPPORT","DISABLE_POWER_STATUS"],
        "nt36536e_touch_shuntian": ["TOUCH_THP_SUPPORT", "TOUCH_STYLUS_SUPPORT", "TOUCH_THERMAL_TEMPERATURE", "CONFIG_TOUCHSCREEN_STYLUS_CONNECT_STRATEGY"],
    }
    #for userdebug version
    module_config_options_consolidate = {
        "xiaomi_touch": ["TOUCH_THP_SUPPORT","TOUCH_STYLUS_SUPPORT","DISABLE_POWER_STATUS"],
        "nt36536e_touch_shuntian": ["TOUCH_THP_SUPPORT", "TOUCH_STYLUS_SUPPORT", "USER_DEBUG_BUILD", "TOUCH_THERMAL_TEMPERATURE", "CONFIG_TOUCHSCREEN_STYLUS_CONNECT_STRATEGY"],
    }
    if v == "consolidate":
        module_config_options = module_config_options_consolidate
    else:
        module_config_options = module_config_options_perf
    define_target_variant_modules(
        target = "canoe",
        device = d,
        variant = v,
        registry = touch_driver_modules,
        modules = [
            "xiaomi_touch",
            "nt36536e_touch_shuntian",
        ],
        module_config_options = module_config_options,
)
