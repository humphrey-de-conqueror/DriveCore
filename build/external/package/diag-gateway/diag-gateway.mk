DIAG_GATEWAY_VERSION = 1.0
DIAG_GATEWAY_SITE = $(BR2_EXTERNAL_DRIVECORE_PATH)/../../src/diag-gateway
DIAG_GATEWAY_SITE_METHOD = local

define DIAG_GATEWAY_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) CC="$(TARGET_CC)" CFLAGS="$(TARGET_CFLAGS)" -C $(@D) all
endef

define DIAG_GATEWAY_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/diag-gateway $(TARGET_DIR)/usr/bin/diag-gateway
endef

$(eval $(generic-package))
