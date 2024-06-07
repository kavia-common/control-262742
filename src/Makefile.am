##########################################################################
# If not stated otherwise in this file or this component's LICENSE
# file the following copyright and licenses apply:
#
# Copyright 2020 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
##########################################################################

AM_CPPFLAGS = -I$(top_srcdir)/                     \
              -I$(top_srcdir)/include/             \
              -I$(top_srcdir)/src/                 \
              -I$(top_srcdir)/src/asb/             \
              -I$(top_srcdir)/src/attributes       \
              -I$(top_srcdir)/src/auth/            \
              -I$(top_srcdir)/src/config           \
              -I$(top_srcdir)/src/shared_memory    \
              -I$(top_srcdir)/src/database         \
              -I$(top_srcdir)/src/network          \
              -I$(top_srcdir)/src/rfc              \
              -I$(top_srcdir)/src/irdb/            \
              -I$(top_srcdir)/src/irdb/ipc/        \
              -I$(top_srcdir)/src/voice/           \
              -I$(top_srcdir)/src/voice/endpoints/ \
              -I$(top_srcdir)/src/voice/ipc/       \
              -I$(top_srcdir)/src/voice/telemetry/ \
              -I$(top_srcdir)/src/thunder/         \
              -I$(top_srcdir)/src/thunder/helpers  \
              -I$(top_srcdir)/src/thunder/plugins  \
              -I$(top_srcdir)/src/telemetry        \
              -I$(top_srcdir)/src/ipc              \
              -I$(top_srcdir)/src/input_event

AM_LDFLAGS = -larchive

if ASB_ENABLED
AM_CPPFLAGS += -DASB
endif

bin_PROGRAMS       = controlMgr
controlMgr_SOURCES = ctrlm_main.cpp                           \
                     ctrlm_main_iarm.cpp                      \
                     ctrlm_utils.cpp                          \
                     ctrlm_network.cpp                        \
                     ctrlm_controller.cpp                     \
                     ctrlm_ir_controller.cpp                  \
                     ctrlm_rcu.cpp                            \
                     ctrlm_rcu_iarm.cpp                       \
                     attributes/ctrlm_attr.cpp                \
                     attributes/ctrlm_version.cpp             \
                     attributes/ctrlm_attr_general.cpp        \
                     attributes/ctrlm_attr_voice.cpp          \
                     config/ctrlm_config.cpp                  \
                     config/ctrlm_config_types.cpp            \
                     config/ctrlm_config_attr.cpp             \
                     shared_memory/ctrlm_shared_memory.cpp    \
                     database/ctrlm_database.cpp              \
                     database/ctrlm_db_attr.cpp               \
                     database/ctrlm_db_types.cpp              \
                     network/ctrlm_ir_rf_db.cpp               \
                     network/ctrlm_ir_rf_db_entry.cpp         \
                     ctrlm_validation.cpp                     \
                     ctrlm_device_update.cpp                  \
                     ctrlm_device_update_iarm.cpp             \
                     ctrlm_recovery.cpp                       \
                     ctrlm_tr181.cpp                          \
                     rfc/ctrlm_rfc.cpp                        \
                     rfc/ctrlm_rfc_attr.cpp                   \
                     json_config.cpp                          \
                     irdb/ctrlm_irdb.cpp                      \
                     irdb/ctrlm_irdb_stub.cpp                 \
                     irdb/ipc/ctrlm_irdb_ipc_iarm_thunder.cpp \
                     ipc/ctrlm_rcp_ipc_iarm_thunder.cpp       \
                     ipc/ctrlm_ipc_iarm.cpp                   \
                     ipc/ctrlm_rcp_ipc_event.cpp              \
                     input_event/ctrlm_input_event_writer.cpp

if PLATFORM_STB
AM_CPPFLAGS += -DPLATFORM_STB
endif

if PLATFORM_TV
AM_CPPFLAGS += -DPLATFORM_TV
endif

if TELEMETRY_SUPPORT
AM_CPPFLAGS += -DTELEMETRY_SUPPORT
controlMgr_SOURCES  += telemetry/ctrlm_telemetry.cpp                       \
                       telemetry/ctrlm_telemetry_event.cpp                 \
                       voice/telemetry/ctrlm_voice_telemetry_events.cpp

endif

controlMgr_SOURCES  += voice/ctrlm_voice_obj.cpp                           \
                       voice/ctrlm_voice_obj_generic.cpp                   \
                       voice/ipc/ctrlm_voice_ipc_iarm_legacy.cpp           \
                       voice/ipc/ctrlm_voice_ipc_iarm_thunder.cpp          \
                       voice/ipc/ctrlm_voice_ipc_iarm_all.cpp              \
                       voice/ipc/ctrlm_voice_ipc_request_type.c            \
                       voice/endpoints/ctrlm_voice_endpoint.cpp            \
                       voice/endpoints/ctrlm_voice_endpoint_ws_nextgen.cpp \
                       voice/endpoints/ctrlm_voice_endpoint_ws_nsp.cpp

if SUPPORT_VOICE_DEST_HTTP
controlMgr_SOURCES  += voice/endpoints/ctrlm_voice_endpoint_http.cpp
endif

if SUPPORT_VOICE_DEST_ALSA
controlMgr_SOURCES  += voice/endpoints/ctrlm_voice_endpoint_sdt.cpp
endif

if CPC_ENABLED
AM_LDFLAGS  += $(CTRLM_CPC_LIBRARY)
endif

if RF4CE_ENABLED
AM_CPPFLAGS += -DCTRLM_NETWORK_RF4CE
AM_CPPFLAGS += -DCTRLM_NETWORK_HAS_HAL_NVM
AM_CPPFLAGS += -I$(top_srcdir)/src/rf4ce/rib
AM_LDFLAGS  += $(CTRLM_HAL_RF4CE_LIBRARY)

controlMgr_SOURCES  += rf4ce/ctrlm_rf4ce_battery.cpp                                       \
                       rf4ce/ctrlm_rf4ce_controller.cpp                                    \
                       rf4ce/ctrlm_rf4ce_device_update.cpp                                 \
                       rf4ce/ctrlm_rf4ce_discovery.cpp                                     \
                       rf4ce/ctrlm_rf4ce_indication.cpp                                    \
                       rf4ce/ctrlm_rf4ce_network.cpp                                       \
                       rf4ce/ctrlm_rf4ce_pairing.cpp                                       \
                       rf4ce/ctrlm_rf4ce_rcu.cpp                                           \
                       rf4ce/ctrlm_rf4ce_rib.cpp                                           \
                       rf4ce/ctrlm_rf4ce_utils.cpp                                         \
                       rf4ce/ctrlm_rf4ce_validation.cpp                                    \
                       rf4ce/controller/attributes/ctrlm_rf4ce_controller_attr_version.cpp \
                       rf4ce/controller/attributes/ctrlm_rf4ce_controller_attr_general.cpp \
                       rf4ce/controller/attributes/ctrlm_rf4ce_controller_attr_battery.cpp \
                       rf4ce/controller/attributes/ctrlm_rf4ce_controller_attr_voice.cpp   \
                       rf4ce/controller/attributes/ctrlm_rf4ce_controller_attr_irdb.cpp    \
                       rf4ce/network/attributes/ctrlm_rf4ce_network_attr_config.cpp        \
                       rf4ce/rib/ctrlm_rf4ce_rib_attr.cpp                                  \
                       rf4ce/rib/ctrlm_rf4ce_rib.cpp

if RF4CE_HAL_QORVO
AM_CPPFLAGS += -DRF4CE_HAL_QORVO
endif

endif

if BLE_ENABLED
AM_CPPFLAGS += -DCTRLM_NETWORK_BLE

AM_CPPFLAGS += -I$(top_srcdir)/src/ble/hal/ \
               -I$(top_srcdir)/src/ble/hal/blercu/ \
               -I$(top_srcdir)/src/ble/hal/utils \
               -I$(top_srcdir)/src/ble/hal/configsettings

controlMgr_SOURCES  += ble/ctrlm_ble_controller.cpp \
                       ble/ctrlm_ble_iarm.cpp \
                       ble/ctrlm_ble_network.cpp \
                       ble/ctrlm_ble_utils.cpp \
                       ble/ctrlm_ble_controller_attr_version.cpp \
                       ble/ctrlm_ble_rcu_interface.cpp \
                       ble/hal/blercu/blercucontroller.cpp \
                       ble/hal/blercu/blercuerror.cpp \
                       ble/hal/blercu/blercupairingstatemachine.cpp \
                       ble/hal/blercu/blercuscannerstatemachine.cpp \
                       ble/hal/blercu/btrmgradapter.cpp \
                       ble/hal/blercu/bleservices/blercuservicesfactory.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_audiopipe.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_audioservice_rdk.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_batteryservice.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_deviceinfoservice.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_findmeservice.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_infraredservice.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_infraredsignal.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_remotecontrolservice.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_services.cpp \
                       ble/hal/blercu/bleservices/gatt/gatt_upgradeservice.cpp \
                       ble/hal/blercu/bluez/blegattcharacteristic.cpp \
                       ble/hal/blercu/bluez/blegattdescriptor.cpp \
                       ble/hal/blercu/bluez/blegattnotifypipe.cpp \
                       ble/hal/blercu/bluez/blegattprofile.cpp \
                       ble/hal/blercu/bluez/blegattservice.cpp \
                       ble/hal/blercu/bluez/blercuadapter.cpp \
                       ble/hal/blercu/bluez/blercudevice.cpp \
                       ble/hal/configsettings/configmodelsettings.cpp \
                       ble/hal/configsettings/configsettings.cpp \
                       ble/hal/dbus/dbusabstractinterface.cpp \
                       ble/hal/dbus/dbusobjectmanager.cpp \
                       ble/hal/dbus/dbusservicewatcher.cpp \
                       ble/hal/dbus/dbusutils.cpp \
                       ble/hal/dbus/dbusvariant.cpp \
                       ble/hal/dbus/gdbusabstractinterface.cpp \
                       ble/hal/utils/bleaddress.cpp \
                       ble/hal/utils/bleconnectionparameters.cpp \
                       ble/hal/utils/bleuuid.cpp \
                       ble/hal/utils/crc32.cpp \
                       ble/hal/utils/filedescriptor.cpp \
                       ble/hal/utils/audioformat.cpp \
                       ble/hal/utils/futureaggregator.cpp \
                       ble/hal/utils/fwimagefile.cpp \
                       ble/hal/utils/hcisocket.cpp \
                       ble/hal/utils/statemachine.cpp 
endif

if IP_ENABLED
AM_CPPFLAGS += -DCTRLM_NETWORK_IP -DCTRLM_IP_HAL_LOG_ENABLED
endif

if AUTH_ENABLED
AM_CPPFLAGS += -DAUTH_ENABLED

if AUTH_RECEIVER_ID
AM_CPPFLAGS += -DAUTH_RECEIVER_ID
endif

if AUTH_DEVICE_ID
AM_CPPFLAGS += -DAUTH_DEVICE_ID
endif

if AUTH_ACCOUNT_ID
AM_CPPFLAGS += -DAUTH_ACCOUNT_ID
endif

if AUTH_PARTNER_ID
AM_CPPFLAGS += -DAUTH_PARTNER_ID
endif

if AUTH_EXPERIENCE
AM_CPPFLAGS += -DAUTH_EXPERIENCE
endif

if AUTH_SAT_TOKEN
AM_CPPFLAGS += -DAUTH_SAT_TOKEN
endif
endif

if IRDB_ENABLED
AM_CPPFLAGS += -DIRDB_ENABLED
else
controlMgr_SOURCES  += irdb/ctrlm_irdb_factory.cpp
endif

if !RF4CE_PACKET_ANALYSIS_ENABLED
controlMgr_SOURCES  += stubs/stubs_voice_packet_analysis.cpp
endif

if THUNDER_ENABLED
AM_CPPFLAGS += -DCTRLM_THUNDER
if THUNDER_SECURITY
AM_CPPFLAGS += -DTHUNDER_SECURITY
endif
controlMgr_SOURCES +=  thunder/ctrlm_thunder_plugin.cpp    \
                       thunder/ctrlm_thunder_controller.cpp \
                       thunder/helpers/ctrlm_thunder_helpers.cpp \
                       thunder/plugins/ctrlm_thunder_plugin_system.cpp \
                       thunder/plugins/ctrlm_thunder_plugin_display_settings.cpp \
                       thunder/plugins/ctrlm_thunder_plugin_device_info.cpp \
                       thunder/plugins/ctrlm_thunder_plugin_hdmi_input.cpp \
                       thunder/plugins/ctrlm_thunder_plugin_cec_sink.cpp \
                       thunder/plugins/ctrlm_thunder_plugin_cec_source.cpp \
                       thunder/plugins/ctrlm_thunder_plugin_cec.cpp
endif

if VOICE_KEYWORD_BEEP
controlMgr_SOURCES +=  thunder/ctrlm_thunder_plugin_system_audio_player.cpp
AM_CPPFLAGS += -DBEEP_ON_KWD_ENABLED
endif

controlMgr_SOURCES += ctrlm_rf4ce_voice_packet_analysis.cpp \
                      ctrlm_vendor_network_factory.cpp

if VOICE_NEXTGEN_MAC
AM_CPPFLAGS += -DVOICE_NEXTGEN_MAC
endif

if BREAKPAD_ENABLED
AM_CPPFLAGS += -DBREAKPAD_SUPPORT

AM_LDFLAGS += -lbreakpad_client
endif

if FDC_ENABLED
AM_CPPFLAGS += -DFDC_ENABLED
endif

if SUPPORT_VOICE_DEST_HTTP
AM_CPPFLAGS += -DSUPPORT_VOICE_DEST_HTTP
endif

if SUPPORT_VOICE_DEST_ALSA
AM_CPPFLAGS += -DSUPPORT_VOICE_DEST_ALSA
AM_LDFLAGS  += -lvirtualmic
endif

if DUNFELL_BUILD_ENABLED
AM_CPPFLAGS += -DDUNFELL_BUILD_SUPPORT
endif

if MICROPHONE_TAP_ENABLED
AM_CPPFLAGS += -DCTRLM_LOCAL_MIC_TAP
endif

CTRLM_CONFIG_JSON        =ctrlm_config.json
CTRLM_CONFIG_JSON_DEF    =ctrlm_config_default.json
CTRLM_CONFIG_JSON_TMPL   =ctrlm_config.json.template
CTRLM_CONFIG_H           =ctrlm_config_default.h
CTRLM_VERSION_H          =ctrlm_version_build.h
CTRLM_REQUEST_TYPE_C     =voice/ipc/ctrlm_voice_ipc_request_type.c
CTRLM_REQUEST_TYPE_HASH  =voice/ipc/ctrlm_voice_ipc_request_type.hash

BUILT_SOURCES = $(CTRLM_VERSION_H) $(CTRLM_CONFIG_H) $(CTRLM_CONFIG_JSON_TMPL) $(CTRLM_CONFIG_JSON) $(CTRLM_REQUEST_TYPE_C)
CLEANFILES    = $(CTRLM_VERSION_H) $(CTRLM_CONFIG_H) $(CTRLM_CONFIG_JSON_TMPL) $(CTRLM_CONFIG_JSON) $(CTRLM_REQUEST_TYPE_C)

dist_sysconf_DATA = $(CTRLM_CONFIG_JSON_TMPL)

$(CTRLM_REQUEST_TYPE_C): ${CTRLM_REQUEST_TYPE_HASH}
	${STAGING_BINDIR_NATIVE}/gperf --output-file=$(srcdir)/${CTRLM_REQUEST_TYPE_C} $(srcdir)/${CTRLM_REQUEST_TYPE_HASH}

$(CTRLM_VERSION_H):
	echo "#define CTRLM_MAIN_VER_MAJOR \"1\"" >$@
	echo "#define CTRLM_MAIN_VER_MINOR \"`git -C ${srcdir} rev-list --count 4b825dc642cb6eb9a060e54bf8d69288fbee4904..HEAD``git -C ${srcdir} diff --quiet || echo \"++\"`\"" >>$@
	echo "#define CTRLM_MAIN_BRANCH    \"${GIT_BRANCH}\"" >>$@
	echo "#define CTRLM_MAIN_COMMIT_ID \"`git -C ${srcdir} log --format="%H" -n 1`\"" >>$@
	echo "#define CTRLM_MAIN_VERSION (CTRLM_MAIN_VER_MAJOR \".\" CTRLM_MAIN_VER_MINOR)" >>$@

$(CTRLM_CONFIG_JSON): $(CTRLM_CONFIG_JSON_DEF)
	python3 "${CTRLM_UTILS_JSON_COMBINE}" -i $< -a "$(CTRLM_CONFIG_JSON_VSDK):vsdk" -a "$(CTRLM_CONFIG_JSON_CPC)" -s "$(CTRLM_CONFIG_JSON_CPC_SUB)" -a "$(CTRLM_CONFIG_JSON_CPC_ADD)" -s "$(CTRLM_CONFIG_JSON_OEM_SUB)" -a "$(CTRLM_CONFIG_JSON_OEM_ADD)" -o $@

$(CTRLM_CONFIG_JSON_TMPL): $(CTRLM_CONFIG_JSON)
	cp $< $@

$(CTRLM_CONFIG_H): $(CTRLM_CONFIG_JSON_TMPL)
	python3 "${CTRLM_UTILS_JSON_TO_HEADER}" -i $< -o $@ -v "ctrlm_global,network_rf4ce,network_ip,network_ble,ir,voice,device_update"
