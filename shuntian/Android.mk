ifeq (true, $(strip $(call is-factory-build)))
TOUCH_FACTORY_SELECT := CONFIG_TOUCH_FACTORY_SELECT=1
endif
$(info get-miodm-device-name = $(call get-miodm-device-name))
ifneq (, $(filter $(call get-miodm-device-name), shuntian))
TOUCH_KBUILD_OPTIONS += CONFIG_TOUCH_THP_SUPPORT=1
TOUCH_KBUILD_OPTIONS += CONFIG_TOUCH_TDDI_SUPPORT=1
TOUCH_KBUILD_OPTIONS += CONFIG_TOUCH_STYLUS_SUPPORT=1
TOUCH_KBUILD_OPTIONS += CONFIG_DISABLE_POWER_STATUS=1
endif
# This makefile is only for DLKM
ifneq ($(findstring vendor,$(LOCAL_PATH)),)
# Build xiaomi_touch.ko
###########################################################
KBUILD_OPTIONS := TOUCH_ROOT=$(TOUCH_BLD_DIR)
KBUILD_OPTIONS += BOARD_PLATFORM=$(TARGET_BOARD_PLATFORM)
KBUILD_OPTIONS += $(TOUCH_FACTORY_SELECT)
KBUILD_OPTIONS += $(TOUCH_KBUILD_OPTIONS)
# KBUILD_OPTIONS += $(QTS_KBUILD_OPTIONS)
###########################################################
DLKM_DIR   := device/qcom/common/dlkm
LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
# For incremental compilation
LOCAL_SRC_FILES           := $(wildcard $(LOCAL_PATH)/**/*) $(wildcard $(LOCAL_PATH)/*)
LOCAL_MODULE              := xiaomi_touch.ko
LOCAL_MODULE_DDK_BUILD    := true
LOCAL_MODULE_KBUILD_NAME  := xiaomi_touch.ko
LOCAL_MODULE_TAGS         := optional
LOCAL_MODULE_DEBUG_ENABLE := true
LOCAL_MODULE_OWNER := xiaomi
LOCAL_MODULE_PATH         := $(KERNEL_MODULES_OUT)
# Include kp_module.ko in the /vendor/lib/modules (vendor.img)
# BOARD_VENDOR_KERNEL_MODULES += $(LOCAL_MODULE_PATH)/$(LOCAL_MODULE)
include $(DLKM_DIR)/Build_external_kernelmodule.mk
include $(CLEAR_VARS)
# For incremental compilation
LOCAL_SRC_FILES           := $(wildcard $(LOCAL_PATH)/**/*) $(wildcard $(LOCAL_PATH)/*)
LOCAL_MODULE              := nt36536e_touch_shuntian.ko
LOCAL_MODULE_DDK_BUILD    := true
LOCAL_MODULE_KBUILD_NAME  := nt36536e_touch_shuntian.ko
LOCAL_MODULE_TAGS         := optional
LOCAL_MODULE_DEBUG_ENABLE := true
LOCAL_MODULE_PATH         := $(KERNEL_MODULES_OUT)
include $(DLKM_DIR)/Build_external_kernelmodule.mk
endif