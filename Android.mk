LOCAL_PATH := $(call my-dir)

ifneq (, $(filter $(call get-miodm-device-name), shuntian))
$(info "touch driver build for $(call get-miodm-device-name)")
include $(LOCAL_PATH)/shuntian/Android.mk
endif
