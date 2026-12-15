LOCAL_PATH := $(call my-dir)

# P11U
ifneq (, $(filter $(call get-miodm-device-name), myron))
$(info "touch driver build for $(call get-miodm-device-name)")
include $(LOCAL_PATH)/p11u/Android.mk
endif
