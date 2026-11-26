# SPDX-License-Identifier: GPL-2.0
KBUILD_OPTIONS := TOUCHFEATURE_ROOT=$(KERNEL_SRC)/$(M)/..#$(PWD)/$(M)/../
EXTRA_SYMBOLS := $(abspath $(O)/$(M)/../xiaomi/Module.symvers)
EXTRA_SYMBOLS += $(abspath $(O)/../kernel_device_modules-6.12/Module.symvers)
$(info "[tp-gt9916k:makefile] EXTRA_SYMBOLS:$(EXTRA_SYMBOLS)")
$(info "[tp-gt9916k:makefile] KERNEL_SRC = $(KERNEL_SRC) M = $(M) PWD $(PWD)")

define build_kernel_modules
	$(info [tp-gt9916k:Makefile:build] EXTRA_SYMBOLS = $(1))
	$(MAKE) -C $(KERNEL_SRC) M=$(M) modules $(KBUILD_OPTIONS) KBUILD_EXTRA_SYMBOLS="$(1)"
endef

define install_kernel_modules
	$(MAKE) M=$(M) -C $(KERNEL_SRC) modules_install
endef

define clean_kernel_modules
	$(MAKE) -C $(KERNEL_SRC) M=$(M) clean
endef

all:
	$(info [tp-gt9916k:Makefile] all enter)
	$(call build_kernel_modules,$(EXTRA_SYMBOLS))

modules_install:
	$(info [tp-gt9916k:Makefile] modules_install enter)
	$(call install_kernel_modules,$(EXTRA_SYMBOLS))

clean:
	$(info [tp-gt9916k:Makefile] clean enter)
	$(call clean_kernel_modules,$