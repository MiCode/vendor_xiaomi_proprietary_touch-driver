load(":touch_modules.bzl", "touch_driver_modules")
load(":touch_modules_build.bzl", "define_target_variant_modules")
load(":target_variants.bzl", "get_all_la_variants", "get_all_le_variants", "get_all_device_variants")
load(":build/canoe.bzl", "define_canoe")
load(":build/myron.bzl", "define_myron")


def define_touch_target():
    for (t, v) in get_all_la_variants() + get_all_le_variants() + get_all_device_variants():
        print("define t=", t, "v=", v)
        if t == "myron":
            print("define myron")
            define_myron(t, v)
