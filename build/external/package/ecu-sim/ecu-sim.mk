ECU_SIM_VERSION = 1.0
ECU_SIM_SITE = $(BR2_EXTERNAL_DRIVECORE_PATH)/../../src/ecu-sim
ECU_SIM_SITE_METHOD = local

define ECU_SIM_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) CC="$(TARGET_CC)" CFLAGS="$(TARGET_CFLAGS)" -C $(@D) all
endef

define ECU_SIM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/ecu-sim $(TARGET_DIR)/usr/bin/ecu-sim
endef

$(eval $(generic-package))
