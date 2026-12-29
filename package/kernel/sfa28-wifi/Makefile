# SPDX-License-Identifier: GPL-2.0-only

include $(TOPDIR)/rules.mk

PKG_NAME:=sfa28-wifi
PKG_VERSION:=20261230
PKG_RELEASE:=1

PKG_SOURCE:=$(PKG_NAME)-$(PKG_VERSION).tar.gz
PKG_SOURCE_URL:=https://codeload.github.com/981213/sfa28-wifi/tar.gz/$(PKG_VERSION)?
PKG_HASH:=c9a3e106a4b3445986ba353d233ce5f8f0a94ecbde3170b974d65d9c90eb600c

FW_NAME:=sfa28-wifi-fw-$(PKG_VERSION)
FW_SOURCE:=$(FW_NAME).tar.xz

PKG_MAINTAINER:=Chuanhong Guo <gch981213@gmail.com>
PKG_LICENSE:=GPL-2.0-only
PKG_LICENSE_FILES:=LICENSE
PKG_BUILD_PARALLEL:=1
PKG_FLAGS:=nonshared
PKG_EXTMOD_SUBDIRS:=driver

STAMP_CONFIGURED_DEPENDS := $(STAGING_DIR)/usr/include/mac80211-backport/backport/autoconf.h

include $(INCLUDE_DIR)/kernel.mk
include $(INCLUDE_DIR)/package.mk

define Download/firmware
  FILE:=$(FW_SOURCE)
  URL:=https://github.com/981213/sfa28-wifi/releases/download/$(PKG_VERSION)
  HASH:=e26d21381a1be2383c8014a3c40708b45e1bfe2a6c4003c39d9b3df46918e906
endef
$(eval $(call Download,firmware))

define KernelPackage/sfa28-wifi
  SUBMENU:=Wireless Drivers
  TITLE:=Siflower SF19A28 dual-band wireless driver
  URL:=https://github.com/981213/sfa28-wifi
  DEPENDS:= \
	@TARGET_siflower_sf19a2890 \
	+kmod-mac80211 \
	+kmod-hwmon-core \
	+sfa28-wifi-firmware \
	+@DRIVER_11AC_SUPPORT \
	+@KERNEL_PAGE_POOL
  FILES:= \
	$(PKG_BUILD_DIR)/driver/sfa28_rf.ko \
	$(PKG_BUILD_DIR)/driver/sfa28_wifi.ko
  AUTOLOAD:=$(call AutoProbe,sfa28_rf sfa28_wifi)
endef

define KernelPackage/sfa28-wifi/description
  Open-source mac80211 SoftMAC driver (sfa28_wifi and sfa28_rf) for the
  Siflower SF19A28 dual-band 2x2 802.11ac SoC.
endef

define Package/sfa28-wifi-firmware
  SECTION:=firmware
  CATEGORY:=Firmware
  TITLE:=Siflower SF19A28 wireless firmware
  URL:=https://github.com/981213/sfa28-wifi
  DEPENDS:=@TARGET_siflower_sf19a2890
  LICENSE:=LicenseRef-sfa28-wifi-firmware
  LICENSE_FILES:=README.md fw/$(FW_NAME)/THIRD_PARTY_NOTICES.txt
endef

define Package/sfa28-wifi-firmware/description
  Prebuilt M6251 WiFi firmware and Catena RF/PHY microcode blobs for the
  Siflower SF19A28 SoC.
endef

NOSTDINC_FLAGS := \
	$(KERNEL_NOSTDINC_FLAGS) \
	-I$(PKG_BUILD_DIR)/driver \
	-I$(PKG_BUILD_DIR)/driver/rf \
	-I$(STAGING_DIR)/usr/include/mac80211-backport/uapi \
	-I$(STAGING_DIR)/usr/include/mac80211-backport \
	-I$(STAGING_DIR)/usr/include/mac80211/uapi \
	-I$(STAGING_DIR)/usr/include/mac80211 \
	-include backport/autoconf.h \
	-include backport/backport.h

define Build/Prepare
	$(call Build/Prepare/Default)
	$(INSTALL_DIR) $(PKG_BUILD_DIR)/fw
	xzcat $(DL_DIR)/$(FW_SOURCE) | $(TAR) -C $(PKG_BUILD_DIR)/fw -x
endef

define Build/Compile
	+$(KERNEL_MAKE) $(PKG_JOBS) \
		M="$(PKG_BUILD_DIR)/driver" \
		NOSTDINC_FLAGS="$(NOSTDINC_FLAGS)" \
		modules
endef

define Package/sfa28-wifi-firmware/install
	$(INSTALL_DIR) $(1)/lib/firmware
	$(INSTALL_DATA) \
		$(PKG_BUILD_DIR)/fw/$(FW_NAME)/sfa28_lb_fw.elf \
		$(PKG_BUILD_DIR)/fw/$(FW_NAME)/sfa28_hb_fw.elf \
		$(PKG_BUILD_DIR)/blobs/rf_pmem.bin \
		$(PKG_BUILD_DIR)/blobs/rf_default_reg.bin \
		$(PKG_BUILD_DIR)/blobs/agcram.bin \
		$(PKG_BUILD_DIR)/blobs/agcram_24g.bin \
		$(PKG_BUILD_DIR)/blobs/ldpcram.bin \
		$(1)/lib/firmware/
endef

$(eval $(call KernelPackage,sfa28-wifi))
$(eval $(call BuildPackage,sfa28-wifi-firmware))
