LOCAL_PATH := $(call my-dir)
ifneq (, $(filter $(call get-miodm-device-name), nezha))
$(info "touch driver build for $(call get-miodm-device-name)")
include $(LOCAL_PATH)/p2/Android.mk
endif