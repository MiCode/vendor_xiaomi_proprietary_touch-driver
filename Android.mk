LOCAL_PATH := $(call my-dir)

ifneq (, $(filter $(call get-miodm-device-name), songyuan))
$(info "touch driver build for $(call get-miodm-device-name)")
include $(LOCAL_PATH)/songyuan/Android.mk
endif
