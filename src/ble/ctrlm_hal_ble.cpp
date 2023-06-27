/*
 * If not stated otherwise in this file or this component's license file the
 * following copyright and licenses apply:
 *
 * Copyright 2015 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
*/
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#ifdef DUNFELL_BUILD_SUPPORT
    #include <sys/sysmacros.h>
#else
    #include <stropts.h>
#endif
#include <sys/ioctl.h>
#include <sys/file.h>
#include <sys/types.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <dirent.h>

#include <gio/gunixfdlist.h>
#include <libevdev-1.0/libevdev/libevdev.h>
#include "ctrlm_ble_utils.h"
#include "ctrlm_hal_ble.h"
#include "ctrlm.h"
#include "ctrlm_log.h"
#include "ctrlm_hal.h"
#include "ctrlm_utils.h"
#include "json_config.h"
#include "ctrlm_ble_network.h"
#include <xr_mq.h>

using namespace std;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Defines
////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME                     "com.sky.blercu"
#define CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_CONTROLLER     "com.sky.blercu.Controller1"
#define CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE         "/com/sky/blercu"
#define CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_CONTROLLER   "/com/sky/blercu/controller"
#define CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE         "com.sky.blercu.Device1"
#define CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_INFRARED       "com.sky.blercu.Infrared1"
#define CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEBUG          "com.sky.blercu.Debug1"
#define CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_UPGRADE        "com.sky.blercu.Upgrade1"

#define CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES     "org.freedesktop.DBus.Properties"
#define CTRLM_HAL_BLE_SKY_RCU_DBUS_GET_PROPERTIES           "org.freedesktop.DBus.Properties.Get"

#define CODE_VOICE_KEY      66
#define KEY_INPUT_DEVICE_BASE_DIR    "/dev/input/"
#define KEY_INPUT_DEVICE_BASE_FILE   "event"

// Timeout (in ms) for all synchronous dbus calls to the BleRcuDaemon
#define CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT   2000
#define CTRLM_BLE_G_DBUS_CALL_TIMEOUT_LONG      10000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Function Prototypes
////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static ctrlm_hal_result_t   ctrlm_hal_ble_DaemonInit();

static bool                 ctrlm_hal_ble_dbus_init(void);

static bool ctrlm_hal_ble_HandleAddedDevice(unsigned long long ieee_address);
static void ctrlm_hal_ble_HandleRemovedDevice(unsigned long long ieee_address);
static void ctrlm_hal_ble_ParseVariantToRcuProperty(std::string prop, GVariant *value, ctrlm_hal_ble_RcuStatusData_t &rcu_status);
static void ctrlm_hal_ble_ReadDbusDictRcuProperties(GVariant *iter, ctrlm_hal_ble_RcuStatusData_t &rcu_data);

static int      ctrlm_hal_ble_OpenKeyInputDevice(unsigned long long ieee_address);
static void*    ctrlm_hal_ble_KeyMonitorThread(void *data);
static int      ctrlm_hal_ble_HandleKeypress(struct input_event *ev, unsigned long long macAddr);

static bool ctrlm_hal_ble_SetupDeviceDbusProxy(unsigned long long ieee_address, GDBusProxy **gdbus_proxy);
static bool ctrlm_hal_ble_SetupUpgradeDbusProxy(unsigned long long ieee_address, GDBusProxy **gdbus_proxy);

static void ctrlm_hal_ble_DBusOnSignalReceivedCB (GDBusProxy *proxy,
                                                    gchar      *sender_name,
                                                    gchar      *signal_name,
                                                    GVariant   *parameters,
                                                    gpointer    user_data);
static void ctrlm_hal_ble_DBusOnPropertyChangedCB (GDBusProxy *proxy,
                                                    GVariant   *changed_properties,
                                                    GStrv       invalidated_properties,
                                                    gpointer    user_data);

static uint16_t ctrlm_hal_ble_ConvertUsbKbdCodeToLinux(unsigned char usb_code);
static unsigned char ctrlm_hal_ble_ConvertLinuxCodeToUsbKdb(uint16_t linux_code);

static uint8_t ctrlm_hal_ble_VendorToIrControlBitmask(ctrlm_irdb_vendor_t vendor);

static ctrlm_hal_result_t ctrlm_hal_ble_req_StartThreads(void);
static ctrlm_hal_result_t ctrlm_hal_ble_req_PropertyGet(ctrlm_hal_network_property_t property, void **value);
static ctrlm_hal_result_t ctrlm_hal_ble_req_PropertySet(ctrlm_hal_network_property_t property, void *value);
static ctrlm_hal_result_t ctrlm_hal_ble_req_GetDevices(std::vector<unsigned long long> &ieee_addresses);
static ctrlm_hal_result_t ctrlm_hal_ble_GetAllRcuProperties(ctrlm_hal_ble_RcuStatusData_t &rcu_data);
static ctrlm_hal_result_t ctrlm_hal_ble_req_StartDiscovery(ctrlm_hal_ble_StartDiscovery_params_t params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_PairWithCode(ctrlm_hal_ble_PairWithCode_params_t params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_Unpair(unsigned long long ieee_address);
static ctrlm_hal_result_t ctrlm_hal_ble_req_StartAudioStream(ctrlm_hal_ble_StartAudioStream_params_t *params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_StopAudioStream(ctrlm_hal_ble_StopAudioStream_params_t params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_GetAudioStats(ctrlm_hal_ble_GetAudioStats_params_t *params);

static void ctrlm_hal_ble_IR_ResultCB(GDBusProxy *proxy, GAsyncResult *res, gpointer user_data);
static ctrlm_hal_result_t ctrlm_hal_ble_req_IRSetCode(ctrlm_hal_ble_IRSetCode_params_t params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_IRClear(ctrlm_hal_ble_IRClear_params_t params);

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetIrProtocolSupport(ctrlm_hal_ble_IrProtocol_params_t *params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_SetIrProtocolControl(ctrlm_hal_ble_IrProtocol_params_t params);

static ctrlm_hal_result_t ctrlm_hal_ble_req_FindMe(ctrlm_hal_ble_FindMe_params_t params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_GetDaemonLogLevel(daemon_logging_t *logging);
static ctrlm_hal_result_t ctrlm_hal_ble_req_SetDaemonLogLevel(daemon_logging_t logging);

static void ctrlm_hal_ble_FwUpgrade_ResultCB(GDBusProxy *proxy, GAsyncResult *res, gpointer user_data);
static ctrlm_hal_result_t ctrlm_hal_ble_req_FwUpgrade(ctrlm_hal_ble_FwUpgrade_params_t params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_FwUpgradeCancel(ctrlm_hal_ble_FwUpgradeCancel_params_t params);

static ctrlm_hal_result_t ctrlm_hal_ble_req_SetBLEConnParams(ctrlm_hal_ble_SetBLEConnParams_params_t params);

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetRcuUnpairReason(ctrlm_hal_ble_GetRcuUnpairReason_params_t *params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_GetRcuRebootReason(ctrlm_hal_ble_GetRcuRebootReason_params_t *params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_GetRcuLastWakeupKey(ctrlm_hal_ble_GetRcuLastWakeupKey_params_t *params);
static void ctrlm_hal_ble_RcuAction_ResultCB(GDBusProxy *proxy, GAsyncResult *res, gpointer user_data);
static void ctrlm_hal_ble_AdvertisingConfig_ResultCB(GDBusProxy *proxy, GAsyncResult *res, gpointer user_data);

static ctrlm_hal_result_t ctrlm_hal_ble_req_SendRcuAction(ctrlm_hal_ble_SendRcuAction_params_t params);
static ctrlm_hal_result_t ctrlm_hal_ble_req_WriteAdvertisingConfig(ctrlm_hal_ble_WriteRcuWakeupConfig_params_t params);

static ctrlm_hal_result_t ctrlm_hal_ble_req_HandleDeepsleep(ctrlm_hal_ble_HandleDeepsleep_params_t params);

static ctrlm_hal_result_t ctrlm_hal_ble_req_Terminate(void);

// -----------------------------------
// Utility functions
// -----------------------------------
static ctrlm_hal_result_t ctrlm_hal_ble_dbusSendMethodCall (GDBusProxy         *gdbus_proxy,
                                                            const char*         apcMethod,
                                                            GVariant           *params,
                                                            GVariant          **reply,
                                                            unsigned int        dbus_call_timeout = CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                                            GUnixFDList       **out_fds = NULL,
                                                            GUnixFDList        *in_fds = NULL,
                                                            bool                call_async = false,
                                                            GAsyncReadyCallback callback = NULL);

static ctrlm_hal_result_t ctrlm_hal_ble_GetDbusProperty(GDBusProxy   *gdbus_proxy,
                                                        const char   *interface,
                                                        const char   *propertyName,
                                                        GVariant    **propertyValue);
static ctrlm_hal_result_t ctrlm_hal_ble_SetDbusProperty(GDBusProxy   *gdbus_proxy,
                                                        const char   *interface,
                                                        const char   *propertyName,
                                                        GVariant     *value);

////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Structs and Globals
////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef enum {
    CTRLM_BLE_KEY_QUEUE_MSG_TYPE_DEVICE_ADDED,
    CTRLM_BLE_KEY_QUEUE_MSG_TYPE_TICKLE,
    CTRLM_BLE_KEY_QUEUE_MSG_TYPE_TERMINATE
} ctrlm_ble_key_queue_msg_type_t;

typedef struct {
   ctrlm_ble_key_queue_msg_type_t type;
} ctrlm_ble_key_queue_msg_header_t;
typedef struct {
    ctrlm_ble_key_queue_msg_header_t    header;
    ctrlm_hal_thread_monitor_response_t *response;
} ctrlm_ble_key_thread_monitor_msg_t;

#define CTRLM_BLE_KEY_MSG_QUEUE_MSG_MAX         (10)
#define CTRLM_BLE_KEY_MSG_QUEUE_MSG_SIZE_MAX    (sizeof(ctrlm_ble_key_thread_monitor_msg_t))


/// @brief keymapping for USB Keyboard usage page 0x07.  Index is the keyboard
/// code sent from the remote, and the value is the linux code
static const unsigned char hid_keyboard_to_linux[256] = {
      0,   0,   0,   0,   30,  48,  46,  32,  18,  33,  34,  35,  23,  36,  37,  38,
      50,  49,  24,  25,  16,  19,  31,  20,  22,  47,  17,  45,  21,  44,  2,   3,
      4,   5,   6,   7,   8,   9,   10,  11,  28,  1,   14,  15,  57,  12,  13,  26,
      27,  43,  43,  39,  40,  41,  51,  52,  53,  58,  59,  60,  61,  62,  63,  64,
      65,  66,  67,  68,  87,  88,  99,  70,  119, 110, 102, 104, 111, 107, 109, 106,
      105, 108, 103, 69,  98,  55,  74,  78,  96,  79,  80,  81,  75,  76,  77,  71,
      72,  73,  82,  83,  86,  127, 116, 117, 183, 184, 185, 186, 187, 188, 189, 190,
      191, 192, 193, 194, 134, 138, 130, 132, 128, 129, 131, 137, 133, 135, 136, 113,
      115, 114, 0,   0,   0,   121, 0,   89,  93,  124, 92,  94,  95,  0,   0,   0,
      122, 123, 90,  91,  85,  0,   0,   0,   0,   0,   0,   0,   111, 0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   179, 180, 0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   111, 0,   0,   0,   0,   0,   0,   0,
      29,  42,  56,  125, 97,  54,  100, 126, 164, 166, 165, 163, 161, 115, 114, 113,
      150, 158, 159, 128, 136, 177, 178, 176, 142, 152, 173, 140, 0,   0,   0,   0
};

const std::map<uint8_t, ctrlm_irdb_vendor_t> irdbVendorMap
{
   {0x2, CTRLM_IRDB_VENDOR_UEI},
   {0x4, CTRLM_IRDB_VENDOR_RUWIDO},
};

class rcu_metadata_t {
    public:
        rcu_metadata_t() {
            XLOGD_DEBUG ("constructor...");
            gdbus_proxy_device_ifce = NULL;
            gdbus_proxy_upgrade_ifce = NULL;
            input_device_fd = -1;
            device_minor_id = -1;
        }
        ~rcu_metadata_t() {
            // XLOGD_WARN ("destructor...");
        }

        GDBusProxy *gdbus_proxy_device_ifce;
        GDBusProxy *gdbus_proxy_upgrade_ifce;
        int         input_device_fd;
        int         device_minor_id;
};

class ctrlm_hal_ble_global_t{
    public:
        ctrlm_hal_ble_global_t() {
            XLOGD_DEBUG ("constructor...");

            gdbus_proxy_controller_ifce     = NULL;
            gdbus_proxy_controller_props    = NULL;

            key_thread.running  = false;
            key_thread_msgq     = XR_MQ_INVALID;
        }
        ~ctrlm_hal_ble_global_t() {
            if (NULL != gdbus_proxy_controller_ifce) {
                g_object_unref(gdbus_proxy_controller_ifce);
                gdbus_proxy_controller_ifce = NULL;
            }
            if (NULL != gdbus_proxy_controller_props) {
                g_object_unref(gdbus_proxy_controller_props);
                gdbus_proxy_controller_props = NULL;
            }
            XLOGD_INFO ("waiting for HAL threads to exit...");

            if (key_thread.running) {
                ctrlm_ble_key_queue_msg_header_t msg;
                msg.type = CTRLM_BLE_KEY_QUEUE_MSG_TYPE_TERMINATE;
                ctrlm_utils_queue_msg_push(key_thread_msgq, (const char *)&msg, sizeof(msg));
                ctrlm_utils_thread_join(&key_thread, 2);
            }
            ctrlm_utils_message_queue_close(&key_thread_msgq);

            for (auto it = rcu_metadata.begin(); it != rcu_metadata.end(); it++) {
                if (it->second.input_device_fd >= 0) {
                    close(it->second.input_device_fd);
                }
                if (NULL != it->second.gdbus_proxy_device_ifce) {
                    g_object_unref(it->second.gdbus_proxy_device_ifce);
                }
                if (NULL != it->second.gdbus_proxy_upgrade_ifce) {
                    g_object_unref(it->second.gdbus_proxy_upgrade_ifce);
                }
            }
            rcu_metadata.clear();

            pthread_mutex_destroy(&rcu_metadata_mutex);
        }

        GDBusProxy* getDbusDeviceIfceProxy (unsigned long long ieee_address) {
            if (rcu_metadata.end() == rcu_metadata.find(ieee_address)) {
                XLOGD_WARN("gdbus proxy for device (0x%llX) NOT found, returning NULL!!!!!!!", ieee_address);
                return NULL;
            } else {
                return rcu_metadata[ieee_address].gdbus_proxy_device_ifce;
            }
        }
        GDBusProxy* getDbusUpgradeIfceProxy (unsigned long long ieee_address) {
            if (rcu_metadata.end() == rcu_metadata.find(ieee_address)) {
                XLOGD_WARN("gdbus proxy for device (0x%llX) NOT found, returning NULL!!!!!!!", ieee_address);
                return NULL;
            } else {
                return rcu_metadata[ieee_address].gdbus_proxy_upgrade_ifce;
            }
        }

        ctrlm_hal_ble_main_init_t main_init;

        GDBusProxy *    gdbus_proxy_controller_ifce;
        GDBusProxy *    gdbus_proxy_controller_props;

        ctrlm_thread_t  key_thread;
        xr_mq_t         key_thread_msgq;
        sem_t           key_thread_sem;

        pthread_mutex_t rcu_metadata_mutex;

        std::map <unsigned long long, rcu_metadata_t> rcu_metadata;    // indexed with ieee_address of the RCU
};
static ctrlm_hal_ble_global_t *g_ctrlm_hal_ble;

typedef struct {
   ctrlm_controller_id_t      controller_id;
   unsigned long long         ieee_address;
   int                        fd;
   sem_t                      semaphore;
} ctrlm_hal_ble_ReadVoiceSocket_params_t;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Function Definitions
////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ctrlm_hal_result_t ctrlm_hal_ble_req_Terminate(void)
{
    XLOGD_INFO("Enter...");

    delete(g_ctrlm_hal_ble);
    return CTRLM_HAL_RESULT_SUCCESS;
}


// ==================================================================================================================================================================
// Init functions of the BLE HAL
// ==================================================================================================================================================================

bool ctrlm_hal_ble_dbus_init(void)
{
    bool result = true;
    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_CONTROLLER,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_CONTROLLER,
                                                    NULL, &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        result = false;
    } else {
        g_ctrlm_hal_ble->gdbus_proxy_controller_ifce = gdbus_proxy;

        if ( 0 > g_signal_connect ( g_ctrlm_hal_ble->gdbus_proxy_controller_ifce, "g-signal",
                                    G_CALLBACK (ctrlm_hal_ble_DBusOnSignalReceivedCB), NULL ) ) {
            XLOGD_ERROR("Failed connecting to signals (%s) on interface %s!!!", "g-signal", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_CONTROLLER);
            result = false;
        } else {
            XLOGD_INFO ("Successfully connected to signals (%s) on interface %s", "g-signal", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_CONTROLLER);
        }
        if ( 0 > g_signal_connect ( g_ctrlm_hal_ble->gdbus_proxy_controller_ifce, "g-properties-changed",
                                    G_CALLBACK (ctrlm_hal_ble_DBusOnPropertyChangedCB), NULL ) ) {
            XLOGD_ERROR("Failed connecting to signals (%s) on interface %s!!!", "g-properties-changed", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_CONTROLLER);
            result = false;
        } else {
            XLOGD_INFO("Successfully connected to signals (%s) on interface %s", "g-properties-changed", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_CONTROLLER);
        }
    }
    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_CONTROLLER,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL, &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        result = false;
    } else {
        g_ctrlm_hal_ble->gdbus_proxy_controller_props = gdbus_proxy;
    }

    if (false == result) {
        XLOGD_ERROR("an error occurred, unref all gdbus proxies...");
        if (NULL != g_ctrlm_hal_ble->gdbus_proxy_controller_ifce) {
            g_object_unref(g_ctrlm_hal_ble->gdbus_proxy_controller_ifce);
        }
        if (NULL != g_ctrlm_hal_ble->gdbus_proxy_controller_props) {
            g_object_unref(g_ctrlm_hal_ble->gdbus_proxy_controller_props);
        }
    }

    return result;
}

static ctrlm_hal_result_t ctrlm_hal_ble_DaemonInit() {
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t result = CTRLM_HAL_RESULT_SUCCESS;

    XLOGD_INFO("Register DBus signal handlers...");
    if (true == ctrlm_hal_ble_dbus_init()) {
        GVariant *reply;
        // Lets not hold up ctrlm init if BleRcuDaemon is not ready.  DBus calls to the daemon will fail, but it recovers automatically once the daemon is initialized.
        if (CTRLM_HAL_RESULT_SUCCESS == ctrlm_hal_ble_dbusSendMethodCall (  g_ctrlm_hal_ble->gdbus_proxy_controller_ifce, "IsReady", NULL, &reply ) ) {
            XLOGD_INFO("IsReady() returned SUCCESS, so BleRcuDaemon is ready");
        } else {
            XLOGD_WARN("IsReady() returned ERROR, so BleRcuDaemon is not ready, dbus calls to it will probably fail...");
        }
    }
    XLOGD_INFO("Get list of currently connected devices, and register RCU Device interface DBus signal handlers...");
    vector<unsigned long long> devices;
    ctrlm_hal_ble_req_GetDevices(devices);

    for (auto &it : devices) {
        XLOGD_INFO("Setting up HAL device metadata for ieee_address = 0x%llX", it);
        if (false == ctrlm_hal_ble_HandleAddedDevice(it)) {
            result = CTRLM_HAL_RESULT_ERROR;
        }
    }
    return result;
}

void *ctrlm_hal_ble_main(ctrlm_hal_ble_main_init_t *main_init_)
{
    XLOGD_INFO("Network id: %u", (unsigned)main_init_->network_id);
    ctrlm_hal_result_t result = CTRLM_HAL_RESULT_SUCCESS;
    errno_t safec_rc = -1;

    g_ctrlm_hal_ble = new ctrlm_hal_ble_global_t();

    ctrlm_hal_ble_DaemonInit();

    safec_rc = memcpy_s(&g_ctrlm_hal_ble->main_init, sizeof(ctrlm_hal_ble_main_init_t), main_init_, sizeof(ctrlm_hal_ble_main_init_t));
    ERR_CHK(safec_rc);

    if (g_ctrlm_hal_ble->main_init.cfm_init != 0) {
        ctrlm_hal_ble_cfm_init_params_t params;
        params.result = result;
        safec_rc = strcpy_s(params.version, sizeof(params.version), "1.0.0.0");
        ERR_CHK(safec_rc);

        params.term = ctrlm_hal_ble_req_Terminate;
        params.property_get = ctrlm_hal_ble_req_PropertyGet;
        params.property_set = ctrlm_hal_ble_req_PropertySet;
        params.start_threads = ctrlm_hal_ble_req_StartThreads;
        params.get_devices = ctrlm_hal_ble_req_GetDevices;
        params.get_all_rcu_props = ctrlm_hal_ble_GetAllRcuProperties;
        params.start_discovery = ctrlm_hal_ble_req_StartDiscovery;
        params.pair_with_code = ctrlm_hal_ble_req_PairWithCode;
        params.unpair = ctrlm_hal_ble_req_Unpair;
        params.start_audio_stream = ctrlm_hal_ble_req_StartAudioStream;
        params.stop_audio_stream = ctrlm_hal_ble_req_StopAudioStream;
        params.get_audio_stats = ctrlm_hal_ble_req_GetAudioStats;
        params.set_ir_codes = ctrlm_hal_ble_req_IRSetCode;
        params.clear_ir_codes = ctrlm_hal_ble_req_IRClear;
        params.get_ir_support = ctrlm_hal_ble_req_GetIrProtocolSupport;
        params.set_ir_control = ctrlm_hal_ble_req_SetIrProtocolControl;
        params.find_me = ctrlm_hal_ble_req_FindMe;
        params.set_ble_conn_params = ctrlm_hal_ble_req_SetBLEConnParams;
        params.get_daemon_log_levels = ctrlm_hal_ble_req_GetDaemonLogLevel;
        params.set_daemon_log_levels = ctrlm_hal_ble_req_SetDaemonLogLevel;
        params.fw_upgrade = ctrlm_hal_ble_req_FwUpgrade;
        params.fw_upgrade_cancel = ctrlm_hal_ble_req_FwUpgradeCancel;
        params.get_rcu_unpair_reason = ctrlm_hal_ble_req_GetRcuUnpairReason;
        params.get_rcu_reboot_reason = ctrlm_hal_ble_req_GetRcuRebootReason;
        params.get_rcu_last_wakeup_key = ctrlm_hal_ble_req_GetRcuLastWakeupKey;
        params.send_rcu_action = ctrlm_hal_ble_req_SendRcuAction;
        params.write_rcu_wakeup_config = ctrlm_hal_ble_req_WriteAdvertisingConfig;
        params.handle_deepsleep = ctrlm_hal_ble_req_HandleDeepsleep;

        g_ctrlm_hal_ble->main_init.cfm_init(g_ctrlm_hal_ble->main_init.network_id, params);
    }
    return NULL;
}


static ctrlm_hal_result_t ctrlm_hal_ble_req_HandleDeepsleep(ctrlm_hal_ble_HandleDeepsleep_params_t params)
{
    XLOGD_INFO("Enter... waking_up = <%s>", params.waking_up ? "TRUE" : "FALSE");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;

    if (params.waking_up) {
        pthread_mutex_lock(&g_ctrlm_hal_ble->rcu_metadata_mutex);
        for (auto it = g_ctrlm_hal_ble->rcu_metadata.begin(); it != g_ctrlm_hal_ble->rcu_metadata.end(); it++) {
            if (it->second.input_device_fd >= 0) {
                XLOGD_INFO("Closing key input device for RCU <0x%llX> so key monitor thread can reopen...", it->first);
                close(it->second.input_device_fd);
                it->second.input_device_fd = -1;
            }
        }
        pthread_mutex_unlock(&g_ctrlm_hal_ble->rcu_metadata_mutex);
    }
    return ret;
}


////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// BEGIN - Incoming callbacks from Sky Bluetooth RCU Daemon
// -------------------------------------------------------------------------------------------------------------

static void ctrlm_hal_ble_DBusOnPropertyChangedCB ( GDBusProxy *proxy,
                                                    GVariant   *changed_properties,
                                                    GStrv       invalidated_properties,
                                                    gpointer    user_data)
{
    GVariantIter *iter;
    GVariant *value;
    gchar *key;

    string obj_path = string(g_dbus_proxy_get_object_path(proxy));
    XLOGD_DEBUG("Recieved signal from object path = <%s>, variant type: '%s'", obj_path.c_str(), g_variant_get_type_string (changed_properties));

    if (false == g_variant_is_of_type (changed_properties, G_VARIANT_TYPE_DICTIONARY)) {
        XLOGD_WARN("changed_properties is NOT type dictionary");
    } else {
        g_variant_get (changed_properties, "a{sv}", &iter);
        while (g_variant_iter_loop (iter, "{sv}", &key, &value)) {

            string prop(key);

            ctrlm_hal_ble_RcuStatusData_t rcu_status;
            rcu_status.rcu_data.ieee_address = ctrlm_ble_utils_GetIEEEAddressFromObjPath(obj_path);

            ctrlm_hal_ble_ParseVariantToRcuProperty(prop, value, rcu_status);

            if (CTRLM_HAL_BLE_PROPERTY_CONNECTED == rcu_status.property_updated && true == rcu_status.rcu_data.connected) {
                pthread_mutex_lock(&g_ctrlm_hal_ble->rcu_metadata_mutex);
                if (g_ctrlm_hal_ble->rcu_metadata.end() != g_ctrlm_hal_ble->rcu_metadata.find(rcu_status.rcu_data.ieee_address)) {
                    if (g_ctrlm_hal_ble->rcu_metadata[rcu_status.rcu_data.ieee_address].input_device_fd >= 0) {
                        XLOGD_TELEMETRY("RCU <0x%llX> RE-CONNECTED, closing key input device so key monitor thread can reopen...", rcu_status.rcu_data.ieee_address);
                        close(g_ctrlm_hal_ble->rcu_metadata[rcu_status.rcu_data.ieee_address].input_device_fd);
                        g_ctrlm_hal_ble->rcu_metadata[rcu_status.rcu_data.ieee_address].input_device_fd = -1;
                    }
                }
                pthread_mutex_unlock(&g_ctrlm_hal_ble->rcu_metadata_mutex);

                if (g_ctrlm_hal_ble->key_thread.running) {
                    ctrlm_ble_key_queue_msg_header_t msg;
                    msg.type = CTRLM_BLE_KEY_QUEUE_MSG_TYPE_DEVICE_ADDED;
                    ctrlm_utils_queue_msg_push(g_ctrlm_hal_ble->key_thread_msgq, (const char *)&msg, sizeof(msg));
                }
            }

            if (NULL != g_ctrlm_hal_ble->main_init.ind_status && CTRLM_HAL_BLE_PROPERTY_UNKNOWN != rcu_status.property_updated) {
                // send updated property up to the network one at a time
                if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_status(g_ctrlm_hal_ble->main_init.network_id, &rcu_status)) {
                    XLOGD_ERROR("RCU status indication failed");
                }
            } else {
                XLOGD_WARN("NOT indicating status change to the network.");
            }
        }
        g_variant_iter_free (iter);
    }
}

static void ctrlm_hal_ble_DBusOnSignalReceivedCB (  GDBusProxy *proxy,
                                                    gchar      *sender_name,
                                                    gchar      *signal_name,
                                                    GVariant   *parameters,
                                                    gpointer    user_data)
{
    XLOGD_DEBUG ("Enter, signal: %s", signal_name);

    gchar *objPath;
    gchar *macAddr;

    if (0 == g_strcmp0(signal_name, "DeviceAdded") ||
        0 == g_strcmp0(signal_name, "DeviceRemoved")) {

        g_variant_get (parameters, "(os)", &objPath, &macAddr);
        XLOGD_DEBUG("objPath = <%s>, macAddr = <%s>", objPath, macAddr);
        unsigned long long ieee_address = ctrlm_convert_mac_string_to_long(macAddr);
        g_free(objPath);
        g_free(macAddr);

        if (0 == g_strcmp0(signal_name, "DeviceAdded")) {
            //Setup GDBus proxy object and register Property-Changed callback for the device that was added
            if (true == ctrlm_hal_ble_HandleAddedDevice(ieee_address)) {
                if (NULL == g_ctrlm_hal_ble->main_init.ind_paired) {
                    XLOGD_ERROR("ind_paired is NULL!!");
                } else {
                    ctrlm_hal_ble_RcuStatusData_t rcu_status;
                    errno_t safec_rc = memset_s(&rcu_status, sizeof(rcu_status), 0, sizeof(rcu_status));
                    ERR_CHK(safec_rc);
                    rcu_status.rcu_data.ieee_address = ieee_address;
                    ctrlm_hal_ble_GetAllRcuProperties(rcu_status);

                    ctrlm_hal_ble_IndPaired_params_t params;
                    params.rcu_data = rcu_status.rcu_data;

                    // Indicate up to the ControlMgr BLE network
                    if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_paired(g_ctrlm_hal_ble->main_init.network_id, &params)) {
                        XLOGD_ERROR("RCU paired indication failed");
                    }
                }

                if (g_ctrlm_hal_ble->key_thread.running) {
                    ctrlm_ble_key_queue_msg_header_t msg;
                    msg.type = CTRLM_BLE_KEY_QUEUE_MSG_TYPE_DEVICE_ADDED;
                    ctrlm_utils_queue_msg_push(g_ctrlm_hal_ble->key_thread_msgq, (const char *)&msg, sizeof(msg));
                }
            } else {
                XLOGD_ERROR("Failed to setup HAL metadata for device: 0x%llX, not sending indication up to network",ieee_address);
            }
        } else {    // DeviceRemoved
            ctrlm_hal_ble_HandleRemovedDevice(ieee_address);

            if (NULL == g_ctrlm_hal_ble->main_init.ind_unpaired) {
                XLOGD_ERROR("ind_unpaired is NULL!!");
            } else {
                ctrlm_hal_ble_IndUnPaired_params_t params;
                params.ieee_address = ieee_address;

                // Indicate up to the ControlMgr BLE network
                if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_unpaired(g_ctrlm_hal_ble->main_init.network_id, &params)) {
                    XLOGD_ERROR("RCU unpaired indication failed");
                }
            }
        }
    } else if (0 == g_strcmp0(signal_name, "Ready")) {
        XLOGD_INFO("BleRcuDaemon \"Ready\" signal received");
    } else if (0 == g_strcmp0(signal_name, "UpgradeError")) {
        gchar *upgrade_error;
        g_variant_get (parameters, "(s)", &upgrade_error);

        ctrlm_hal_ble_RcuStatusData_t rcu_status;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_UPGRADE_ERROR;
        rcu_status.rcu_data.ieee_address = ctrlm_ble_utils_GetIEEEAddressFromObjPath(g_dbus_proxy_get_object_path(proxy));
        errno_t safec_rc = strcpy_s(rcu_status.rcu_data.upgrade_error, sizeof(rcu_status.rcu_data.upgrade_error), upgrade_error);
        ERR_CHK(safec_rc);
        if (NULL != g_ctrlm_hal_ble->main_init.ind_status) {
            // report up to the network
            if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_status(g_ctrlm_hal_ble->main_init.network_id, &rcu_status)) {
                XLOGD_ERROR("RCU status indication failed");
            }
        } else {
            XLOGD_WARN("status callback to the network is NULL");
        }
        g_free(upgrade_error);
    } else {
        XLOGD_DEBUG("Ignoring irrelevant signal: %s",signal_name);
    }
}

// -------------------------------------------------------------------------------------------------------------
// END - Incoming callbacks from Sky Bluetooth RCU Daemon
////////////////////////////////////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// BEGIN - HAL API Function definitions that are invoked by the network
// -------------------------------------------------------------------------------------------------------------

ctrlm_hal_result_t ctrlm_hal_ble_req_StartThreads()
{
    // Create an asynchronous queue to receive incoming messages
    if (false == ctrlm_utils_message_queue_open(&g_ctrlm_hal_ble->key_thread_msgq, CTRLM_BLE_KEY_MSG_QUEUE_MSG_MAX, CTRLM_BLE_KEY_MSG_QUEUE_MSG_SIZE_MAX)) {
        XLOGD_ERROR("failed to create message queue to key monitor thread");
        return CTRLM_HAL_RESULT_ERROR;
    }
   
    if (pthread_mutex_init(&g_ctrlm_hal_ble->rcu_metadata_mutex, NULL)) {
        XLOGD_ERROR("failed to init mutex for rcu metadata");
        return CTRLM_HAL_RESULT_ERROR;
    }

    // Start key monitor thread.  This has to occur after the network as already added all the controllers
    // because this thread will indicate up the device node ID when it finds it.
    g_ctrlm_hal_ble->key_thread.name = "ctrlm_ble_key_mon";
    sem_init(&g_ctrlm_hal_ble->key_thread_sem, 0, 0);
    if (false == ctrlm_utils_thread_create(&g_ctrlm_hal_ble->key_thread, ctrlm_hal_ble_KeyMonitorThread, g_ctrlm_hal_ble)) {
        sem_destroy(&g_ctrlm_hal_ble->key_thread_sem);
        return CTRLM_HAL_RESULT_ERROR;
    }
    // Block until initialization is complete or a timeout occurs
    XLOGD_INFO("Waiting for %s thread initialization...", g_ctrlm_hal_ble->key_thread.name);
    sem_wait(&g_ctrlm_hal_ble->key_thread_sem);
    sem_destroy(&g_ctrlm_hal_ble->key_thread_sem);

    return CTRLM_HAL_RESULT_SUCCESS;
}

ctrlm_hal_result_t ctrlm_hal_ble_req_PropertyGet(ctrlm_hal_network_property_t property, void **value)
{
    XLOGD_INFO("STUB, property: %s ",ctrlm_hal_network_property_str(property));
    return CTRLM_HAL_RESULT_ERROR_NOT_IMPLEMENTED;
}

ctrlm_hal_result_t ctrlm_hal_ble_req_PropertySet(ctrlm_hal_network_property_t property, void *value)
{
    XLOGD_DEBUG("Property: %s ",ctrlm_hal_network_property_str(property));
    if (value == 0) {
        XLOGD_ERROR("Property value is 0");
        return CTRLM_HAL_RESULT_ERROR_INVALID_PARAMS;
    }
    if (property == CTRLM_HAL_NETWORK_PROPERTY_THREAD_MONITOR) {
        XLOGD_DEBUG("ctrlm checks whether we are still alive");

        ctrlm_ble_key_thread_monitor_msg_t msg;
        msg.header.type = CTRLM_BLE_KEY_QUEUE_MSG_TYPE_TICKLE;
        msg.response = ((ctrlm_hal_network_property_thread_monitor_t *)value)->response;
        if (false == ctrlm_utils_queue_msg_push(g_ctrlm_hal_ble->key_thread_msgq, (const char *)&msg, sizeof(msg))) {
            return CTRLM_HAL_RESULT_ERROR;
        }
        return CTRLM_HAL_RESULT_SUCCESS;
    }
    return CTRLM_HAL_RESULT_ERROR_INVALID_PARAMS;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_StartDiscovery(ctrlm_hal_ble_StartDiscovery_params_t params)
{
    XLOGD_INFO("Enter... params.timeout_ms = %d", params.timeout_ms);

    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    guint32 timeout;
    if (params.timeout_ms <= 0) {
        timeout = CTRLM_HAL_BLE_DEFAULT_DISCOVERY_TIMEOUT_MS;
    } else {
        timeout = params.timeout_ms;
    }

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->gdbus_proxy_controller_ifce,
                                            "StartScanning",
                                            g_variant_new ("(u)",
                                                           timeout),
                                            &reply);
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_PairWithCode(ctrlm_hal_ble_PairWithCode_params_t params)
{
    XLOGD_INFO("Enter... params.pair_code = 0x%X", params.pair_code);

    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    guchar pair_code = (guchar) params.pair_code;

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->gdbus_proxy_controller_ifce,
                                            "StartPairingMacHash",
                                            g_variant_new ("(y)",
                                                           pair_code),
                                            &reply);
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

ctrlm_hal_result_t ctrlm_hal_ble_req_Unpair(unsigned long long ieee_address)
{
    XLOGD_INFO("Enter... requesting to unpair device = 0x%llX", ieee_address);
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->gdbus_proxy_controller_ifce,
                                            "Unpair",
                                            g_variant_new ("(s)",
                                                           ctrlm_convert_mac_long_to_string(ieee_address).c_str()),
                                            &reply);
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_StartAudioStream(ctrlm_hal_ble_StartAudioStream_params_t *params)
{
    XLOGD_DEBUG("Enter...");

    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;
    GUnixFDList *fd_list = NULL;

    // encoding options from BleRcuDaemon StartAudioStreaming API:
    // enum class StreamAudioRequestType
    // {
    //     ADPCM = 1,
    //     PCM = 2
    // };
    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params->ieee_address),
                                            "StartAudioStreaming",
                                            g_variant_new ("(u)",
                                                        (guint32) (params->encoding == CTRLM_HAL_BLE_ENCODING_PCM ? 2 : 1)),
                                            &reply,
                                            CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                            &fd_list);
    if (CTRLM_HAL_RESULT_SUCCESS == ret && NULL != reply) {
        gint fd = -1;
        GError *error = NULL;
        fd = g_unix_fd_list_get (fd_list, 0, &error);
        if (fd < 0) {
            XLOGD_TELEMETRY("Received invalid voice data file descriptor <-1>, error = <%s>", (error == NULL) ? "" : error->message);
            ret = CTRLM_HAL_RESULT_ERROR;
            g_clear_error (&error);
        } else {
            params->fd = fd;
            XLOGD_INFO("Received valid voice data file descriptor, returning with params->fd = <%d>", params->fd);
        }
    } else {
        XLOGD_ERROR("FAILED!!!");
    }
    if (NULL != reply) { g_variant_unref(reply); }
    if (NULL != fd_list) { g_object_unref(fd_list); }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_StopAudioStream(ctrlm_hal_ble_StopAudioStream_params_t params)
{
    XLOGD_INFO("Enter...");

    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                            "StopAudioStreaming",
                                            NULL,
                                            &reply);

    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetAudioStats(ctrlm_hal_ble_GetAudioStats_params_t *params)
{
    XLOGD_INFO("Enter...");

    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params->ieee_address),
                                            "GetAudioStatus",
                                            NULL,
                                            &reply);

    guint32 error_status, packets_received, packets_expected;
    g_variant_get (reply, "(uuu)", &error_status, &packets_received, &packets_expected);
    params->error_status = error_status;
    params->packets_received = packets_received;
    params->packets_expected = packets_expected;

    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static uint8_t ctrlm_hal_ble_VendorToIrControlBitmask(ctrlm_irdb_vendor_t vendor)
{
    for (auto const &it : irdbVendorMap) {
        if (it.second == vendor) {
           return it.first;
        }
    }
    return 0;
}

static void ctrlm_hal_ble_IR_ResultCB(GDBusProxy   *proxy,
                                      GAsyncResult *res,
                                      gpointer      user_data)
{
    XLOGD_DEBUG("Enter...");
    GError *error = NULL;
    GVariant *reply;
    bool success = false;

    reply = g_dbus_proxy_call_finish (proxy, res, &error);
    if (NULL == reply) {
        // Will return NULL if there's an error reported
        XLOGD_ERROR("error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        success = false;
    } else {
        success = true;
    }
    if (NULL != reply) { g_variant_unref(reply); }

    ctrlm_hal_ble_RcuStatusData_t rcu_status;
    rcu_status.ir_state = success ? CTRLM_IR_STATE_COMPLETE : CTRLM_IR_STATE_FAILED;
    rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_IR_STATE;
    if (NULL != g_ctrlm_hal_ble->main_init.ind_status) {
        // report up to the network
        if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_status(g_ctrlm_hal_ble->main_init.network_id, &rcu_status)) {
            XLOGD_ERROR("RCU status indication failed");
        }
    } else {
        XLOGD_WARN("status callback to the network is NULL");
    }
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_IRSetCode(ctrlm_hal_ble_IRSetCode_params_t params)
{
    XLOGD_INFO("Enter...");

    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    if(!params.ir_codes) {
        XLOGD_ERROR("params.ir_codes is NULL!!!");
        return CTRLM_HAL_RESULT_ERROR_INVALID_PARAMS;
    }

    GVariantBuilder key_array_builder;
    //g_dbus_proxy_call requires that variant parameter be wrapped in a tuple
    g_variant_builder_init(&key_array_builder, G_VARIANT_TYPE("(ya{qay})"));
    g_variant_builder_add(&key_array_builder, "y", (guint8)ctrlm_hal_ble_VendorToIrControlBitmask(params.irdb_vendor));
    g_variant_builder_open(&key_array_builder, G_VARIANT_TYPE("a{qay}"));
    for(const auto &it_key : *params.ir_codes) {
        XLOGD_INFO("key = <0x%X>, it_key.second.size() = <%d>", it_key.first, it_key.second.size());
        ctrlm_hal_ble_IrKeyCodes_t key_code;
        switch (it_key.first) {
            case CTRLM_KEY_CODE_INPUT_SELECT:       //0x34
                key_code = CTRLM_HAL_BLE_IR_KEY_INPUT;
                break;
            case CTRLM_KEY_CODE_AVR_POWER_TOGGLE:   //0x68
                key_code = CTRLM_HAL_BLE_IR_KEY_POWER_SECONDARY;
                break;
            case CTRLM_KEY_CODE_POWER_TOGGLE:       //0x6B
                key_code = CTRLM_HAL_BLE_IR_KEY_POWER_PRIMARY;
                break;
            case CTRLM_KEY_CODE_VOL_UP:             //0x41
                key_code = CTRLM_HAL_BLE_IR_KEY_VOL_UP;
                break;
            case CTRLM_KEY_CODE_VOL_DOWN:           //0x42
                key_code = CTRLM_HAL_BLE_IR_KEY_VOL_DOWN;
                break;
            case CTRLM_KEY_CODE_MUTE:               //0x43
                key_code = CTRLM_HAL_BLE_IR_KEY_MUTE;
                break;
            default:
                XLOGD_WARN("Unhandled key received <0x%X>, ignoring...", it_key.first);
                continue;
        }
        g_variant_builder_open(&key_array_builder, G_VARIANT_TYPE("{qay}"));
        g_variant_builder_add(&key_array_builder, "q", (guint16)key_code);
        g_variant_builder_open(&key_array_builder, G_VARIANT_TYPE("ay"));
        for(const auto &it_code : it_key.second) {
            g_variant_builder_add(&key_array_builder, "y", it_code);
        }
        g_variant_builder_close(&key_array_builder);
        g_variant_builder_close(&key_array_builder);
    }
    g_variant_builder_close(&key_array_builder);

    //g_dbus_proxy_call will consume the floating Variant reference returned by g_variant_builder_end, so no need to unref
    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                            "ProgramIrSignalWaveforms",
                                            g_variant_builder_end(&key_array_builder),
                                            &reply,
                                            CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                            NULL, NULL,
                                            true, (GAsyncReadyCallback)ctrlm_hal_ble_IR_ResultCB);
    
    // indicate preliminary status up to the network
    ctrlm_hal_ble_RcuStatusData_t rcu_status;
    rcu_status.ir_state = (CTRLM_HAL_RESULT_SUCCESS == ret) ? CTRLM_IR_STATE_WAITING : CTRLM_IR_STATE_FAILED;
    rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_IR_STATE;
    if (NULL != g_ctrlm_hal_ble->main_init.ind_status) {
        // report up to the network
        if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_status(g_ctrlm_hal_ble->main_init.network_id, &rcu_status)) {
            XLOGD_ERROR("RCU status indication failed");
        }
    } else {
        XLOGD_WARN("status callback to the network is NULL");
    }
    
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_IRClear(ctrlm_hal_ble_IRClear_params_t params)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                            "EraseIrSignals",
                                            NULL,
                                            &reply,
                                            CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                            NULL, NULL,
                                            true, (GAsyncReadyCallback)ctrlm_hal_ble_IR_ResultCB);
    if (NULL != reply) { g_variant_unref(reply); }

    // indicate preliminary status up to the network
    ctrlm_hal_ble_RcuStatusData_t rcu_status;
    rcu_status.ir_state = (CTRLM_HAL_RESULT_SUCCESS == ret) ? CTRLM_IR_STATE_WAITING : CTRLM_IR_STATE_FAILED;
    rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_IR_STATE;
    if (NULL != g_ctrlm_hal_ble->main_init.ind_status) {
        // report up to the network
        if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_status(g_ctrlm_hal_ble->main_init.network_id, &rcu_status)) {
            XLOGD_ERROR("RCU status indication failed");
        }
    } else {
        XLOGD_WARN("status callback to the network is NULL");
    }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetIrProtocolSupport(ctrlm_hal_ble_IrProtocol_params_t *params)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;

    GVariant  *reply = NULL;
    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    ctrlm_ble_utils_BuildDBusDeviceObjectPath(CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE, params->ieee_address).c_str(),
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL,
                                                    &error );

    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    } else {
        if (CTRLM_HAL_RESULT_SUCCESS == (ret = ctrlm_hal_ble_GetDbusProperty(gdbus_proxy, CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE, "IrSupport", &reply))) {
            guint8 ir_protocol_ = 0;
            GVariant  *v = NULL;
            g_variant_get (reply, "(v)", &v);
            g_variant_get (v, "y", &ir_protocol_);

            // Get supported vendor types from IR protocol bitmask value
            params->num_irdbs_supported = 0;
            for (int bit = 0; bit < 8; bit++) {
                if (ir_protocol_ & (0x1 << bit)) {
                    auto it = irdbVendorMap.find(0x1 << bit);
                    ctrlm_irdb_vendor_t vendor = (it != irdbVendorMap.end()) ? it->second : CTRLM_IRDB_VENDOR_INVALID;
                    params->irdbs_supported[params->num_irdbs_supported] = vendor;
                    params->num_irdbs_supported++;
                }
            }
        }
    }

    if (NULL != reply) { g_variant_unref(reply); }
    g_object_unref(gdbus_proxy);

    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_SetIrProtocolControl(ctrlm_hal_ble_IrProtocol_params_t params)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;

    GVariant  *reply = NULL;
    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    ctrlm_ble_utils_BuildDBusDeviceObjectPath(CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE, params.ieee_address).c_str(),
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL,
                                                    &error );

    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    } else {
        // Convert from vendor type to IR control bitmask value
        if ( (0 == params.num_irdbs_supported) || (NULL == params.irdbs_supported) ) {
            XLOGD_ERROR("Invalid IR control value..");
            g_clear_error (&error);
            return CTRLM_HAL_RESULT_ERROR;
        }

        ret = ctrlm_hal_ble_SetDbusProperty(gdbus_proxy,
                                            CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE,
                                            "IrSupport",
                                            g_variant_new("y", (guint8)ctrlm_hal_ble_VendorToIrControlBitmask(params.irdbs_supported[0])) );
    }

    if (NULL != reply) { g_variant_unref(reply); }
    g_object_unref(gdbus_proxy);

    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_FindMe(ctrlm_hal_ble_FindMe_params_t params)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                            "FindMe",
                                            g_variant_new ("(yi)",
                                                            (guchar)params.level,
                                                            (gint32)params.duration),
                                            &reply);
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_SetBLEConnParams(ctrlm_hal_ble_SetBLEConnParams_params_t params)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                            "SetConnectionParams",
                                            g_variant_new ("(ddii)",
                                                            (gdouble)params.connParams.minInterval,
                                                            (gdouble)params.connParams.maxInterval,
                                                            (gint32)params.connParams.latency,
                                                            (gint32)params.connParams.supvTimeout),
                                            &reply);
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetDaemonLogLevel(daemon_logging_t *logging)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_CONTROLLER,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL,
                                                    &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    } else {
        if (CTRLM_HAL_RESULT_SUCCESS == (ret = ctrlm_hal_ble_GetDbusProperty(gdbus_proxy, CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEBUG, "LogLevels", &reply))) {
            guint32 levels_ = 0;
            GVariant  *v = NULL;
            g_variant_get (reply, "(v)", &v);
            g_variant_get (v, "u", &levels_);
            logging->log_levels = levels_;
            if (NULL != v) { g_variant_unref(v); }
            XLOGD_INFO("log_levels = 0x%X - debug=%s, info=%s, milestone=%s, warning=%s, error=%s, fatal=%s", logging->log_levels,
                (logging->level.debug) ?  "TRUE" : "FALSE",
                (logging->level.info) ?  "TRUE" : "FALSE",
                (logging->level.milestone) ?  "TRUE" : "FALSE",
                (logging->level.warning) ?  "TRUE" : "FALSE",
                (logging->level.error) ?  "TRUE" : "FALSE",
                (logging->level.fatal) ?  "TRUE" : "FALSE"  );
        }
    }

    if (NULL != reply) { g_variant_unref(reply); }
    g_object_unref(gdbus_proxy);

    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_SetDaemonLogLevel(daemon_logging_t logging)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_CONTROLLER,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL,
                                                    &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    } else {
        ret = ctrlm_hal_ble_SetDbusProperty(gdbus_proxy, CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEBUG, "LogLevels", g_variant_new("u", logging.log_levels));
    }

    if (NULL != reply) { g_variant_unref(reply); }
    g_object_unref(gdbus_proxy);

    return ret;
}

static void ctrlm_hal_ble_FwUpgrade_ResultCB(GDBusProxy   *proxy,
                                             GAsyncResult *res,
                                             gpointer      user_data)
{
    XLOGD_DEBUG("Enter...");
    GError *error = NULL;
    GVariant *reply;
    bool success = false;

    reply = g_dbus_proxy_call_finish (proxy, res, &error);
    if (NULL == reply) {
        // Will return NULL if there's an error reported
        XLOGD_TELEMETRY("RCU firmware upgrade request FAILED!! error = <%s>", (error == NULL) ? "" : error->message);
        success = false;
    } else {
        XLOGD_INFO("RCU firmware upgrade request SUCCESSFUL.");
        success = true;
    }
    if (NULL != reply) { g_variant_unref(reply); }

    if (!success) {
        // FW upgrade request failed, send indication up to the network
        ctrlm_hal_ble_RcuStatusData_t rcu_status;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_UPGRADE_ERROR;
        rcu_status.rcu_data.ieee_address = ctrlm_ble_utils_GetIEEEAddressFromObjPath(g_dbus_proxy_get_object_path(proxy));
        errno_t safec_rc = strcpy_s(rcu_status.rcu_data.upgrade_error, sizeof(rcu_status.rcu_data.upgrade_error), (error == NULL) ? "" : error->message);
        ERR_CHK(safec_rc);

        if (NULL != g_ctrlm_hal_ble->main_init.ind_status) {
            // report up to the network
            if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_status(g_ctrlm_hal_ble->main_init.network_id, &rcu_status)) {
                XLOGD_ERROR("RCU status indication failed");
            }
        } else {
            XLOGD_WARN("status callback to the network is NULL");
        }
    }
    g_clear_error (&error);
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_FwUpgrade(ctrlm_hal_ble_FwUpgrade_params_t params)
{
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;

    int fd = -1;

    fd = open(params.file_path.c_str(), O_CLOEXEC|O_RDONLY);
    if (fd < 0) {
        XLOGD_ERROR("Error opening %s", params.file_path.c_str());
        ret = CTRLM_HAL_RESULT_ERROR_INVALID_PARAMS;
    } else {
        XLOGD_INFO("Successfully opened firmware file:  %s, fd = %d", params.file_path.c_str(), fd);
        GUnixFDList *fd_list = NULL;
        fd_list = g_unix_fd_list_new();

        GError *error = NULL;
        if (g_unix_fd_list_append (fd_list, fd, &error) < 0) {
            XLOGD_ERROR("failed appending file descriptor to list, error = <%s>", (error == NULL) ? "" : error->message);
            g_clear_error (&error);
            ret = CTRLM_HAL_RESULT_ERROR;
        } else {
            GVariant  *reply = NULL;
            // g_dbus quirk: when sending a GUniuxFDList as a param to a method call, need to use g_dbus_proxy_call_with_unix_fd_list_sync
            // and put the fd_list in the in_fds param and for the variant parameter, it needs to be this: g_variant_new ("(h)", 0)
            // Anything other than 0 in the variant will not send the fd properly
            ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusUpgradeIfceProxy(params.ieee_address),
                                                    "StartUpgrade",
                                                    g_variant_new ("(h)", 0),
                                                    &reply,
                                                    CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                                    NULL,
                                                    fd_list,
                                                    true, (GAsyncReadyCallback)ctrlm_hal_ble_FwUpgrade_ResultCB);
            if (NULL != reply) { g_variant_unref(reply); }
        }
        if (NULL != fd_list) { g_object_unref(fd_list); }
        //g_unix_fd_list_append() duplicated the fd using dup(), so need to close the one opened here.
        close(fd);
    }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_FwUpgradeCancel(ctrlm_hal_ble_FwUpgradeCancel_params_t params)
{
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;

    GVariant  *reply = NULL;
    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusUpgradeIfceProxy(params.ieee_address),
                                            "CancelUpgrade",
                                            NULL,
                                            &reply,
                                            CTRLM_BLE_G_DBUS_CALL_TIMEOUT_LONG);
    if (CTRLM_HAL_RESULT_SUCCESS == ret) { XLOGD_INFO(", RCU FW upgrade cancel sent SUCCESSFULLY."); }
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetRcuUnpairReason(ctrlm_hal_ble_GetRcuUnpairReason_params_t *params)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    params->reason = CTRLM_BLE_RCU_UNPAIR_REASON_INVALID;

    GVariant  *reply = NULL;
    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    ctrlm_ble_utils_BuildDBusDeviceObjectPath(CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE, params->ieee_address).c_str(),
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL,
                                                    &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    } else {
        if (CTRLM_HAL_RESULT_SUCCESS == (ret = ctrlm_hal_ble_GetDbusProperty(gdbus_proxy, CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE, "UnpairReason", &reply))) {
            guint8 reason_ = 0;
            GVariant  *v = NULL;
            g_variant_get (reply, "(v)", &v);
            g_variant_get (v, "y", &reason_);
            params->reason = (ctrlm_ble_RcuUnpairReason_t)reason_;
            if (NULL != v) { g_variant_unref(v); }
        }
    }
    if (NULL != reply) { g_variant_unref(reply); }
    g_object_unref(gdbus_proxy);

    return ret;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetRcuRebootReason(ctrlm_hal_ble_GetRcuRebootReason_params_t *params)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    params->reason = CTRLM_BLE_RCU_REBOOT_REASON_INVALID;

    GVariant  *reply = NULL;
    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    ctrlm_ble_utils_BuildDBusDeviceObjectPath(CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE, params->ieee_address).c_str(),
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL,
                                                    &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    } else {
        if (CTRLM_HAL_RESULT_SUCCESS == (ret = ctrlm_hal_ble_GetDbusProperty(gdbus_proxy, CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE, "RebootReason", &reply))) {
            guint8 reason_ = 0;
            GVariant  *v = NULL;
            g_variant_get (reply, "(v)", &v);
            g_variant_get (v, "y", &reason_);
            params->reason = (ctrlm_ble_RcuRebootReason_t)reason_;
            if (NULL != v) { g_variant_unref(v); }
        }
    }
    if (NULL != reply) { g_variant_unref(reply); }
    g_object_unref(gdbus_proxy);

    return ret;
}

static uint16_t ctrlm_hal_ble_ConvertUsbKbdCodeToLinux(unsigned char usb_code) {
    return hid_keyboard_to_linux[usb_code] ? hid_keyboard_to_linux[usb_code] : CTRLM_KEY_CODE_INVALID;
}
static unsigned char ctrlm_hal_ble_ConvertLinuxCodeToUsbKdb(uint16_t linux_code) {
    for (unsigned int i = 0; i < sizeof(hid_keyboard_to_linux)/sizeof(hid_keyboard_to_linux[0]); i++) {
        if (hid_keyboard_to_linux[i] == linux_code) {
            return i;
        }
    }
    return 0;
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetRcuLastWakeupKey(ctrlm_hal_ble_GetRcuLastWakeupKey_params_t *params)
{
    XLOGD_INFO("Enter...");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;

    GVariant  *reply = NULL;
    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    ctrlm_ble_utils_BuildDBusDeviceObjectPath(CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE, params->ieee_address).c_str(),
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL,
                                                    &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    } else {
        if (CTRLM_HAL_RESULT_SUCCESS == (ret = ctrlm_hal_ble_GetDbusProperty(gdbus_proxy, CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE, "LastKeypress", &reply))) {
            guint8 key_ = 0;
            GVariant  *v = NULL;
            g_variant_get (reply, "(v)", &v);
            g_variant_get (v, "y", &key_);
            params->key = ctrlm_hal_ble_ConvertUsbKbdCodeToLinux(key_);
            if (NULL != v) { g_variant_unref(v); }
        }
    }
    if (NULL != reply) { g_variant_unref(reply); }
    g_object_unref(gdbus_proxy);

    return ret;
}

static void ctrlm_hal_ble_RcuAction_ResultCB(GDBusProxy   *proxy,
                                             GAsyncResult *res,
                                             gpointer      user_data)
{
    XLOGD_DEBUG("Enter...");
    GError *error = NULL;
    GVariant *reply;

    reply = g_dbus_proxy_call_finish (proxy, res, &error);
    if (NULL == reply) {
        // Will return NULL if there's an error reported
        XLOGD_ERROR("RCU Action FAILED to send!! error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
    } else {
        XLOGD_INFO("RCU Action sent SUCCESSFULLY.");
    }
    if (NULL != reply) { g_variant_unref(reply); }
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_SendRcuAction(ctrlm_hal_ble_SendRcuAction_params_t params)
{
    XLOGD_INFO("Enter... sending RCU action = <%s>", ctrlm_ble_rcu_action_str(params.action));
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;

    GVariant  *reply = NULL;
    if (params.wait_for_reply) {
        // Since this could be called from a factory reset script, we want to wait long enough for the remote to receive 
        // the message.  If not, the factory reset script could delete bluez remote cache before the remote checks in.
        // In practice, I've seen this call take up to 8 seconds to return.
        ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                                "SendRcuAction",
                                                g_variant_new ("(y)",
                                                            (guint8) params.action),
                                                &reply,
                                                CTRLM_BLE_G_DBUS_CALL_TIMEOUT_LONG);
        if (CTRLM_HAL_RESULT_SUCCESS == ret) { XLOGD_INFO("RCU Action sent SUCCESSFULLY."); }
    } else {
        ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                                "SendRcuAction",
                                                g_variant_new ("(y)",
                                                            (guint8) params.action),
                                                &reply,
                                                CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                                NULL, NULL,
                                                true, (GAsyncReadyCallback)ctrlm_hal_ble_RcuAction_ResultCB);
    }
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static void ctrlm_hal_ble_AdvertisingConfig_ResultCB(GDBusProxy   *proxy,
                                             GAsyncResult *res,
                                             gpointer      user_data)
{
    XLOGD_DEBUG (", Enter...");
    GError *error = NULL;
    GVariant *reply;

    reply = g_dbus_proxy_call_finish (proxy, res, &error);
    if (NULL == reply) {
        // Will return NULL if there's an error reported
        XLOGD_ERROR("Advertising Config FAILED to send to RCU!! error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
    } else {
        XLOGD_INFO("Adverting Config sent SUCCESSFULLY.");
    }
    if (NULL != reply) { g_variant_unref(reply); }
}
static ctrlm_hal_result_t ctrlm_hal_ble_req_WriteAdvertisingConfig(ctrlm_hal_ble_WriteRcuWakeupConfig_params_t params)
{
    XLOGD_INFO("Enter... writing advertising config = <%s>", ctrlm_rcu_wakeup_config_str(params.config));
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;

    GVariantBuilder key_array_builder;
    //g_dbus_proxy_call requires that variant parameter be wrapped in a tuple
    g_variant_builder_init(&key_array_builder, G_VARIANT_TYPE("(yay)"));
    g_variant_builder_add(&key_array_builder, "y", (guint8)params.config);
    g_variant_builder_open(&key_array_builder, G_VARIANT_TYPE("ay"));
    if (params.config == CTRLM_RCU_WAKEUP_CONFIG_CUSTOM && params.customList != NULL) {
        for (int i = 0; i < params.customListSize; i++) {
            unsigned int usb_code = ctrlm_hal_ble_ConvertLinuxCodeToUsbKdb(params.customList[i]);
            XLOGD_INFO("usb code = 0x%X, linux code = %d", usb_code, params.customList[i]);
            g_variant_builder_add(&key_array_builder, "y", usb_code);
            g_variant_builder_add(&key_array_builder, "y", 0);  // 0 to send directed advertisment for the key
        }
    }
    g_variant_builder_close(&key_array_builder);

    GVariant  *reply = NULL;
    if (params.wait_for_reply) {
        // Since this could be called from a factory reset script, we want to wait long enough for the remote to receive 
        // the message.  If not, the factory reset script could delete bluez remote cache before the remote checks in.
        // In practice, I've seen this call take up to 8 seconds to return.
        ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                                "WriteAdvertisingConfig",
                                                g_variant_builder_end(&key_array_builder),
                                                &reply,
                                                CTRLM_BLE_G_DBUS_CALL_TIMEOUT_LONG);
        if (CTRLM_HAL_RESULT_SUCCESS == ret) { XLOGD_INFO("RCU advertising config sent SUCCESSFULLY."); }
    } else {
        ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->getDbusDeviceIfceProxy(params.ieee_address),
                                                "WriteAdvertisingConfig",
                                                g_variant_builder_end(&key_array_builder),
                                                &reply,
                                                CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                                NULL, NULL,
                                                true, (GAsyncReadyCallback)ctrlm_hal_ble_AdvertisingConfig_ResultCB);
    }
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}


// -------------------------------------------------------------------------------------------------------------
// END - HAL API Function definitions that are invoked by the network
////////////////////////////////////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// BEGIN - Utility Function Definitions
// -------------------------------------------------------------------------------------------------------------

static void ctrlm_hal_ble_ParseVariantToRcuProperty(std::string prop, GVariant *value, ctrlm_hal_ble_RcuStatusData_t &rcu_status)
{
    gchar *str_variant = NULL;
    guchar char_variant;
    gboolean bool_variant;
    guint32 uint_variant;
    gint32 int_variant;
    errno_t safec_rc = -1;

    rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_UNKNOWN;

    if (0 == prop.compare("Address")) {
        g_variant_get (value, "s", &str_variant);
        // IEEE address should not be changing, plus we get the IEEE address from the proxy object.  So ignore.
        XLOGD_DEBUG("Item '%s' = <%s>, IGNORED...", prop.c_str(), str_variant);
    } else if (0 == prop.compare("Manufacturer")) {
        g_variant_get (value, "s", &str_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), str_variant);
        safec_rc = strcpy_s(rcu_status.rcu_data.manufacturer, sizeof(rcu_status.rcu_data.manufacturer), str_variant);
        ERR_CHK(safec_rc);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_MANUFACTURER;
    } else if (0 == prop.compare("Model")) {
        g_variant_get (value, "s", &str_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), str_variant);
        safec_rc = strcpy_s(rcu_status.rcu_data.model, sizeof(rcu_status.rcu_data.model), str_variant);
        ERR_CHK(safec_rc);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_MODEL;
    } else if (0 == prop.compare("Name")) {
        g_variant_get (value, "s", &str_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), str_variant);
        safec_rc = strcpy_s(rcu_status.rcu_data.name, sizeof(rcu_status.rcu_data.name), str_variant);
        ERR_CHK(safec_rc);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_NAME;
    } else if (0 == prop.compare("SerialNumber")) {
        g_variant_get (value, "s", &str_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), str_variant);
        safec_rc = strcpy_s(rcu_status.rcu_data.serial_number, sizeof(rcu_status.rcu_data.serial_number), str_variant);
        ERR_CHK(safec_rc);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_SERIAL_NUMBER;
    } else if (0 == prop.compare("HardwareRevision")) {
        g_variant_get (value, "s", &str_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), str_variant);
        safec_rc = strcpy_s(rcu_status.rcu_data.hw_revision, sizeof(rcu_status.rcu_data.hw_revision), str_variant);
        ERR_CHK(safec_rc);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_HW_REVISION;
    } else if (0 == prop.compare("FirmwareRevision")) {
        g_variant_get (value, "s", &str_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), str_variant);
        safec_rc = strcpy_s(rcu_status.rcu_data.fw_revision, sizeof(rcu_status.rcu_data.fw_revision), str_variant);
        ERR_CHK(safec_rc);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_FW_REVISION;
    } else if (0 == prop.compare("SoftwareRevision")) {
        g_variant_get (value, "s", &str_variant);
        XLOGD_INFO("Item '%s' = <%s>", prop.c_str(), str_variant);
        safec_rc = strcpy_s(rcu_status.rcu_data.sw_revision, sizeof(rcu_status.rcu_data.sw_revision), str_variant);
        ERR_CHK(safec_rc);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_SW_REVISION;
    } else if (0 == prop.compare("BatteryLevel")) {
        g_variant_get (value, "y", &char_variant);
        XLOGD_INFO("Item '%s' = <%u>", prop.c_str(), char_variant);
        rcu_status.rcu_data.battery_level = char_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_BATTERY_LEVEL;
    } else if (0 == prop.compare("Connected")) {
        g_variant_get (value, "b", &bool_variant);
        XLOGD_INFO("Item '%s' = <%s>", prop.c_str(), bool_variant ? "TRUE":"FALSE");
        rcu_status.rcu_data.connected = bool_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_CONNECTED;
    } else if (0 == prop.compare("AudioGainLevel")) {
        g_variant_get (value, "y", &char_variant);
        rcu_status.rcu_data.audio_gain_level = (uint8_t) (char_variant);
        XLOGD_DEBUG("Item '%s' = <%u>", prop.c_str(), rcu_status.rcu_data.audio_gain_level);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_AUDIO_GAIN_LEVEL;
    } else if (0 == prop.compare("AudioCodecs")) {
        g_variant_get (value, "u", &uint_variant);
        rcu_status.rcu_data.audio_codecs = (uint32_t) uint_variant;
        XLOGD_DEBUG("Item '%s' = <%u>", prop.c_str(), rcu_status.rcu_data.audio_codecs);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_AUDIO_CODECS;
    } else if (0 == prop.compare("AudioStreaming")) {
        g_variant_get (value, "b", &bool_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), bool_variant ? "TRUE":"FALSE");
        rcu_status.rcu_data.audio_streaming = bool_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_AUDIO_STREAMING;
    } else if (0 == prop.compare("Controller")) {
        g_variant_get (value, "o", &str_variant);
        // Ignore this, we don't care about the dbus path to controller interface
        XLOGD_DEBUG("Item '%s' = <%s>, IGNORED...", prop.c_str(), str_variant);
    } else if (0 == prop.compare("IrCode")) {
        g_variant_get (value, "i", &int_variant);
        XLOGD_DEBUG("Item '%s' = <%d>", prop.c_str(), int_variant);
        rcu_status.rcu_data.ir_code = int_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_IR_CODE;
    } else if (0 == prop.compare("TouchMode")) {
        g_variant_get (value, "u", &uint_variant);
        XLOGD_DEBUG("Item '%s' = <%u>", prop.c_str(), uint_variant);
        rcu_status.rcu_data.touch_mode = uint_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_TOUCH_MODE;
    } else if (0 == prop.compare("TouchModeSettable")) {
        g_variant_get (value, "b", &bool_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), bool_variant ? "TRUE":"FALSE");
        rcu_status.rcu_data.touch_mode_settable = bool_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_TOUCH_MODE_SETTABLE;
    } else if (0 == prop.compare("Pairing")) {
        g_variant_get (value, "b", &bool_variant);
        XLOGD_INFO("Item '%s' = <%s>", prop.c_str(), bool_variant ? "TRUE":"FALSE");
        rcu_status.is_pairing = bool_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_IS_PAIRING;
    } else if (0 == prop.compare("PairingCode")) {
        g_variant_get (value, "y", &char_variant);
        XLOGD_INFO("Item '%s' = <%u>", prop.c_str(), char_variant);
        rcu_status.pairing_code = (int)char_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_PAIRING_CODE;
    } else if (0 == prop.compare("State")) {
        g_variant_get (value, "u", &uint_variant);
        rcu_status.state = (uint_variant >= CTRLM_RF_PAIR_STATE_UNKNOWN) ? CTRLM_RF_PAIR_STATE_UNKNOWN : (ctrlm_rf_pair_state_t)uint_variant;
        XLOGD_DEBUG("%s: Item '%s' = <%s>", __FUNCTION__, prop.c_str(), ctrlm_rf_pair_state_str(rcu_status.state));
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_STATE;
    } else if (0 == prop.compare("Upgrading")) {
        g_variant_get (value, "b", &bool_variant);
        XLOGD_DEBUG("Item '%s' = <%s>", prop.c_str(), bool_variant ? "TRUE":"FALSE");
        rcu_status.rcu_data.is_upgrading = bool_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_IS_UPGRADING;
    } else if (0 == prop.compare("Progress")) {
        g_variant_get (value, "i", &int_variant);
        XLOGD_DEBUG("Item '%s' = <%d>", prop.c_str(), int_variant);
        rcu_status.rcu_data.upgrade_progress = int_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_UPGRADE_PROGRESS;
    } else if (0 == prop.compare("UnpairReason")) {
        g_variant_get (value, "y", &char_variant);
        XLOGD_INFO("Item '%s' = <%u>", prop.c_str(), char_variant);
        rcu_status.rcu_data.unpair_reason = ((uint8_t)char_variant >= CTRLM_BLE_RCU_UNPAIR_REASON_INVALID) ? CTRLM_BLE_RCU_UNPAIR_REASON_INVALID : (ctrlm_ble_RcuUnpairReason_t)char_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_UNPAIR_REASON;
    } else if (0 == prop.compare("RebootReason")) {
        g_variant_get (value, "y", &char_variant);
        XLOGD_INFO("Item '%s' = <%u>", prop.c_str(), char_variant);
        rcu_status.rcu_data.reboot_reason = ((uint8_t)char_variant >= CTRLM_BLE_RCU_REBOOT_REASON_INVALID) ? CTRLM_BLE_RCU_REBOOT_REASON_INVALID : (ctrlm_ble_RcuRebootReason_t)char_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_REBOOT_REASON;
    } else if (0 == prop.compare("LastKeypress")) {
        g_variant_get (value, "y", &char_variant);
        rcu_status.rcu_data.last_wakeup_key = ctrlm_hal_ble_ConvertUsbKbdCodeToLinux(char_variant);
        XLOGD_INFO("Item '%s' = <%u>, converted to linux code = <%u>", prop.c_str(), char_variant, rcu_status.rcu_data.last_wakeup_key);
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_LAST_WAKEUP_KEY;
    } else if (0 == prop.compare("AdvertisingConfig")) {
        g_variant_get (value, "y", &char_variant);
        XLOGD_DEBUG("Item '%s' = <%u>", prop.c_str(), char_variant);
        rcu_status.rcu_data.wakeup_config = char_variant;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_WAKEUP_CONFIG;
    } else if (0 == prop.compare("AdvertisingConfigCustomList")) {
        XLOGD_DEBUG("Item '%s' received", prop.c_str());
        GVariantIter *iter;
        guchar key;
        vector<uint16_t> customList;
        g_variant_get (value, "ay", &iter);
        int i = 0, codeIdx = 0;
        while (g_variant_iter_loop (iter, "y", &key)) {
            // Format of this list is the keycode followed by config byte.  We only care about the keycodes (even bytes)
            if (i%2 == 0) {
                // The entire array on the remote gets returned, and keycode of 0 is undefined so ignore them.
                if (key != 0) {
                    rcu_status.rcu_data.wakeup_custom_list[codeIdx] = ctrlm_hal_ble_ConvertUsbKbdCodeToLinux(key);
                    codeIdx++;
                }
            }
            i++;
        }
        g_variant_iter_free (iter);

        rcu_status.rcu_data.wakeup_custom_list_size = codeIdx;
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_WAKEUP_CUSTOM_LIST;
    } else if (0 == prop.compare("IrSupport")) {
        g_variant_get (value, "y", &char_variant);
        XLOGD_INFO("Item '%s' = <0x%x>", prop.c_str(), char_variant);
        rcu_status.rcu_data.num_irdbs_supported = 0;
        for (int i = 0; i < 8; i++) {
            if (char_variant & (0x1 << i)) {
                auto it = irdbVendorMap.find(0x1 << i);
                ctrlm_irdb_vendor_t vendor = (it != irdbVendorMap.end()) ? it->second : CTRLM_IRDB_VENDOR_INVALID;
                rcu_status.rcu_data.irdbs_supported[rcu_status.rcu_data.num_irdbs_supported] = vendor;
                rcu_status.rcu_data.num_irdbs_supported++;
            }
        }
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_IRDBS_SUPPORTED;
    } else {
        XLOGD_WARN("Item '%s' with type '%s' is unhandled signal!!!!!!!", prop.c_str(), g_variant_get_type_string (value));
        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_UNKNOWN;
    }
    if (NULL != str_variant) { g_free(str_variant); }
}

static ctrlm_hal_result_t ctrlm_hal_ble_dbusSendMethodCall (GDBusProxy         *gdbus_proxy,
                                                            const char*         apcMethod,
                                                            GVariant           *params,
                                                            GVariant          **reply,
                                                            unsigned int        dbus_call_timeout,
                                                            GUnixFDList       **out_fds,
                                                            GUnixFDList        *in_fds,
                                                            bool                call_async,
                                                            GAsyncReadyCallback callback)
{
    GError *error = NULL;
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy");
        return CTRLM_HAL_RESULT_ERROR;
    }
    if (true == call_async) {
        g_dbus_proxy_call_with_unix_fd_list (gdbus_proxy,apcMethod, params, G_DBUS_CALL_FLAGS_NONE, -1, in_fds, NULL, callback, NULL);
    } else {
        *reply = g_dbus_proxy_call_with_unix_fd_list_sync (gdbus_proxy, apcMethod, params, G_DBUS_CALL_FLAGS_NONE, dbus_call_timeout, in_fds, out_fds, NULL, &error);
        if (NULL == *reply) {
            // g_dbus_proxy_call_sync will return NULL if there's an error reported
            XLOGD_TELEMETRY("DBUS call failed on interface <%s> call <%s> error = <%s>", g_dbus_proxy_get_interface_name(gdbus_proxy), apcMethod, (error == NULL) ? "" : error->message);
            g_clear_error (&error);
            return CTRLM_HAL_RESULT_ERROR;
        } else {
            XLOGD_DEBUG("DBUS interface <%s> call <%s> succeeded.", g_dbus_proxy_get_interface_name(gdbus_proxy), apcMethod);
        }
    }
    return CTRLM_HAL_RESULT_SUCCESS;
}

static ctrlm_hal_result_t ctrlm_hal_ble_GetDbusProperty(GDBusProxy   *gdbus_proxy,
                                                        const char   *interface,
                                                        const char   *propertyName,
                                                        GVariant    **propertyValue)
{
    XLOGD_DEBUG("Enter");
    GError *error = NULL;
    GVariant  *reply = NULL;

    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy");
        return CTRLM_HAL_RESULT_ERROR;
    }

    reply = g_dbus_proxy_call_sync (gdbus_proxy,
                                    "Get",
                                    g_variant_new ("(ss)",
                                                   interface,
                                                   propertyName),
                                    G_DBUS_CALL_FLAGS_NONE, CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                    NULL, &error);
    if (NULL != reply) {
        XLOGD_DEBUG("reply has type '%s'", g_variant_get_type_string (reply));
        *propertyValue = reply;
    } else {
        XLOGD_ERROR("Failed to retrieve RCU property (%s) !! error = <%s>", propertyName, (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    }
    return CTRLM_HAL_RESULT_SUCCESS;
}

static ctrlm_hal_result_t ctrlm_hal_ble_SetDbusProperty(GDBusProxy   *gdbus_proxy,
                                                        const char   *interface,
                                                        const char   *propertyName,
                                                        GVariant     *value)
{
    XLOGD_DEBUG("Enter");
    GError *error = NULL;
    GVariant  *reply = NULL;

    if (NULL == gdbus_proxy) {
        XLOGD_ERROR ("NULL == gdbus_proxy");
        return CTRLM_HAL_RESULT_ERROR;
    }

    reply = g_dbus_proxy_call_sync (gdbus_proxy,
                                    "Set",
                                    g_variant_new ("(ssv)",
                                                   interface,
                                                   propertyName,
                                                   value),
                                    G_DBUS_CALL_FLAGS_NONE, CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                    NULL, &error);
    if (NULL == reply) {
        XLOGD_ERROR("Failed to set RCU property (%s) !! error = <%s>", propertyName, (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    }
    return CTRLM_HAL_RESULT_SUCCESS;
}

static ctrlm_hal_result_t ctrlm_hal_ble_GetAllRcuProperties(ctrlm_hal_ble_RcuStatusData_t &rcu_status)
{
    XLOGD_INFO("Enter");
    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    unsigned long long ieee_address = rcu_status.rcu_data.ieee_address;

    GDBusProxy *gdbus_proxy = NULL;
    GError *error = NULL;
    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    ctrlm_ble_utils_BuildDBusDeviceObjectPath(CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE, ieee_address).c_str(),
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_PROPERTIES,
                                                    NULL,
                                                    &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        return CTRLM_HAL_RESULT_ERROR;
    }

    GVariant  *reply = NULL;
    reply = g_dbus_proxy_call_sync (gdbus_proxy,
                                    "GetAll",
                                    g_variant_new ("(s)",
                                                   CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE),
                                    G_DBUS_CALL_FLAGS_NONE, CTRLM_BLE_G_DBUS_CALL_TIMEOUT_DEFAULT,
                                    NULL, &error);

    if (NULL != reply) {
        ctrlm_hal_ble_ReadDbusDictRcuProperties(reply, rcu_status);
    } else {
        XLOGD_ERROR("Failed to retrieve all RCU properties!! error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        ret = CTRLM_HAL_RESULT_ERROR;
    }
    if (NULL != reply) { g_variant_unref(reply); }
    g_object_unref(gdbus_proxy);
    return ret;
}

static void ctrlm_hal_ble_ReadDbusDictRcuProperties(GVariant *variant, ctrlm_hal_ble_RcuStatusData_t &rcu_status)
{
    GVariantIter *iter;
    GVariant *value;
    gchar *key;

    g_variant_get (variant, "(a{sv})", &iter);
    while (g_variant_iter_loop (iter, "{sv}", &key, &value)) {
        string prop(key);

        // XLOGD_DEBUG("Item '%s' has type '%s'", key, g_variant_get_type_string (value));
        ctrlm_hal_ble_ParseVariantToRcuProperty(prop, value, rcu_status);
    }
    g_variant_iter_free (iter);
}

static ctrlm_hal_result_t ctrlm_hal_ble_req_GetDevices(std::vector<unsigned long long> &ieee_addresses)
{
    XLOGD_INFO("Enter...");

    ctrlm_hal_result_t ret = CTRLM_HAL_RESULT_SUCCESS;
    GVariant  *reply = NULL;

    ret = ctrlm_hal_ble_dbusSendMethodCall (g_ctrlm_hal_ble->gdbus_proxy_controller_ifce,
                                            "GetDevices",
                                            NULL,
                                            &reply);
    if (CTRLM_HAL_RESULT_SUCCESS == ret && NULL != reply) {

        GVariantIter *iter;
        gchar *objPath;

        g_variant_get (reply, "(ao)", &iter);
        while (g_variant_iter_loop (iter, "o", &objPath)) {
            XLOGD_DEBUG("Device connected having objPath = %s", objPath);
            ieee_addresses.push_back(ctrlm_ble_utils_GetIEEEAddressFromObjPath(string(objPath)));
            // no need to free objPath here as long as we aren't breaking out of the loop prematurely
        }
        g_variant_iter_free (iter);
    }
    if (NULL != reply) { g_variant_unref(reply); }
    return ret;
}

static bool ctrlm_hal_ble_HandleAddedDevice(unsigned long long ieee_address) {
    bool result = false;

    XLOGD_INFO("device <%s>", ctrlm_convert_mac_long_to_string(ieee_address).c_str());
    if (g_ctrlm_hal_ble->rcu_metadata.end() != g_ctrlm_hal_ble->rcu_metadata.find(ieee_address)) {
        XLOGD_WARN("already have metadata for device 0x%llX, delete it and re-initialize.", ieee_address);
        ctrlm_hal_ble_HandleRemovedDevice(ieee_address);
    }
    GDBusProxy *gdbus_proxy_device = NULL;
    GDBusProxy *gdbus_proxy_upgrade = NULL;
    if (true == ctrlm_hal_ble_SetupDeviceDbusProxy(ieee_address, &gdbus_proxy_device)) {
        if (true == ctrlm_hal_ble_SetupUpgradeDbusProxy(ieee_address, &gdbus_proxy_upgrade)) {
            XLOGD_DEBUG("creating metadata for RCU 0x%llX", ieee_address);
            pthread_mutex_lock(&g_ctrlm_hal_ble->rcu_metadata_mutex);
            g_ctrlm_hal_ble->rcu_metadata[ieee_address].gdbus_proxy_device_ifce = gdbus_proxy_device;
            g_ctrlm_hal_ble->rcu_metadata[ieee_address].gdbus_proxy_upgrade_ifce = gdbus_proxy_upgrade;
            pthread_mutex_unlock(&g_ctrlm_hal_ble->rcu_metadata_mutex);
            result = true;
        }
    } 
    if (false == result) {
        XLOGD_ERROR("Failed setting up GDBus proxy for device 0x%llX!!!", ieee_address);
        if (NULL != gdbus_proxy_device) {
            g_object_unref(gdbus_proxy_device);
        }
        if (NULL != gdbus_proxy_upgrade) {
            g_object_unref(gdbus_proxy_upgrade);
        }
    }
    return result;
}
static void ctrlm_hal_ble_HandleRemovedDevice(unsigned long long ieee_address) {
    if (g_ctrlm_hal_ble->rcu_metadata.end() != g_ctrlm_hal_ble->rcu_metadata.find(ieee_address)) {
        pthread_mutex_lock(&g_ctrlm_hal_ble->rcu_metadata_mutex);
        XLOGD_DEBUG("erasing metadata for RCU 0x%llX", ieee_address);

        if (g_ctrlm_hal_ble->rcu_metadata[ieee_address].input_device_fd >= 0) {
            close(g_ctrlm_hal_ble->rcu_metadata[ieee_address].input_device_fd);
        }
        if (NULL != g_ctrlm_hal_ble->rcu_metadata[ieee_address].gdbus_proxy_device_ifce) {
            g_object_unref(g_ctrlm_hal_ble->rcu_metadata[ieee_address].gdbus_proxy_device_ifce);
        }
        if (NULL != g_ctrlm_hal_ble->rcu_metadata[ieee_address].gdbus_proxy_upgrade_ifce) {
            g_object_unref(g_ctrlm_hal_ble->rcu_metadata[ieee_address].gdbus_proxy_upgrade_ifce);
        }
        g_ctrlm_hal_ble->rcu_metadata.erase(ieee_address);
        pthread_mutex_unlock(&g_ctrlm_hal_ble->rcu_metadata_mutex);
    }
}


static bool ctrlm_hal_ble_SetupDeviceDbusProxy(unsigned long long ieee_address, GDBusProxy **proxy)
{
    bool result = true;
    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    XLOGD_DEBUG("Creating GDBus proxy for device 0x%llX", ieee_address);
    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    ctrlm_ble_utils_BuildDBusDeviceObjectPath(CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE, ieee_address).c_str(),
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE,
                                                    NULL, &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        result = false;
    } else {
        if ( 0 > g_signal_connect ( gdbus_proxy, "g-properties-changed",
                                    G_CALLBACK (ctrlm_hal_ble_DBusOnPropertyChangedCB), NULL ) ) {
            XLOGD_ERROR("Failed connecting to signals (%s) on interface %s!!!", "g-properties-changed", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE);
            result = false;
        } else {
            XLOGD_INFO("Successfully connected to signals (%s) on interface %s", "g-properties-changed", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_DEVICE);
        }
    }
    *proxy = gdbus_proxy;
    return result;
}

static bool ctrlm_hal_ble_SetupUpgradeDbusProxy(unsigned long long ieee_address, GDBusProxy **proxy)
{
    bool result = true;
    GError *error = NULL;
    GDBusProxy *gdbus_proxy = NULL;

    XLOGD_DEBUG("Creating GDBus proxy for device 0x%llX", ieee_address);
    gdbus_proxy = g_dbus_proxy_new_for_bus_sync (   G_BUS_TYPE_SYSTEM,
                                                    G_DBUS_PROXY_FLAGS_NONE,
                                                    NULL,
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_NAME,
                                                    ctrlm_ble_utils_BuildDBusDeviceObjectPath(CTRLM_HAL_BLE_SKY_RCU_DBUS_OBJECT_PATH_BASE, ieee_address).c_str(),
                                                    CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_UPGRADE,
                                                    NULL, &error );
    if (NULL == gdbus_proxy) {
        XLOGD_ERROR("NULL == gdbus_proxy, error = <%s>", (error == NULL) ? "" : error->message);
        g_clear_error (&error);
        result = false;
    } else {
        if ( 0 > g_signal_connect ( gdbus_proxy, "g-properties-changed",
                                    G_CALLBACK (ctrlm_hal_ble_DBusOnPropertyChangedCB), NULL ) ) {
            XLOGD_ERROR("Failed connecting to signals (%s) on interface %s!!!", "g-properties-changed", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_UPGRADE);
            result = false;
        } else if ( 0 > g_signal_connect ( gdbus_proxy, "g-signal",
                                    G_CALLBACK (ctrlm_hal_ble_DBusOnSignalReceivedCB), NULL ) ) {
            XLOGD_ERROR("Failed connecting to signals (%s) on interface %s!!!", "g-signal", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_UPGRADE);
            result = false;
        } else {
            XLOGD_INFO("Successfully connected to signals on interface %s", CTRLM_HAL_BLE_SKY_RCU_DBUS_INTERFACE_UPGRADE);
        }
    }
    *proxy = gdbus_proxy;
    return result;
}

static int ctrlm_hal_ble_OpenKeyInputDevice(unsigned long long ieee_address)
{
    int retry = 0;
    do {
        string keyInputBaseDir(KEY_INPUT_DEVICE_BASE_DIR);
        DIR *dir_p = opendir(keyInputBaseDir.c_str());
        if (NULL == dir_p) {
            return -1;
        }
        dirent *file_p;
        while ((file_p = readdir(dir_p)) != NULL) {
            if(strstr(file_p->d_name, KEY_INPUT_DEVICE_BASE_FILE) != NULL) {
                //this is one of the event devices, open it and see if it belongs to this MAC
                string keyInputFilename = keyInputBaseDir + file_p->d_name;
                int input_fd = open(keyInputFilename.c_str(), O_RDONLY|O_NONBLOCK);
                if (input_fd >= 0) {
                    struct libevdev *evdev = NULL;
                    int rc = libevdev_new_from_fd(input_fd, &evdev);
                    if (rc < 0) {
                        XLOGD_ERROR("Failed to init libevdev (%s)", strerror(-rc));   //on failure, rc is negative errno
                    } else {
                        XLOGD_DEBUG("Input device <%s> name: <%s> ID: bus %#x vendor %#x product %#x, phys = <%s>, unique = <%s>",keyInputFilename.c_str(),
                            libevdev_get_name(evdev),libevdev_get_id_bustype(evdev),libevdev_get_id_vendor(evdev),libevdev_get_id_product(evdev),libevdev_get_phys(evdev),libevdev_get_uniq(evdev));
                        unsigned long long evdev_macaddr = ctrlm_convert_mac_string_to_long(libevdev_get_uniq(evdev));
                        if (evdev_macaddr == ieee_address) {
                            XLOGD_INFO("Input Dev Node (%s) for device (0x%llX) FOUND, returning file descriptor: <%d>", keyInputFilename.c_str(), ieee_address, input_fd);

                            if (NULL != evdev) {
                                libevdev_free(evdev);
                                evdev = NULL;
                            }
                            closedir(dir_p);
                            return input_fd;
                        }
                    }
                    close(input_fd);
                    if (NULL != evdev) {
                        libevdev_free(evdev);
                        evdev = NULL;
                    }
                }
            }
        }
        closedir(dir_p);
        retry++;
    } while (retry < 1);

    return -1;
}

// -------------------------------------------------------------------------------------------------------------
// END - Utility Function Definitions
////////////////////////////////////////////////////////////////////////////////////////////////////////////////


////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// BEGIN - Key Monitor Thread
// -------------------------------------------------------------------------------------------------------------
static int ctrlm_hal_ble_HandleKeypress(struct input_event *event, unsigned long long macAddr)
{
    // These are 'seperator' events.  Ignore for now.
    if (event->code == 0) {
        return 0;
    }
    switch (event->code) {
        case CODE_VOICE_KEY:
            if (1 == event->value) {
                XLOGD_INFO("------------------------------------------------------------------------");
                XLOGD_INFO("CODE_VOICE_KEY button PRESSED event for device: 0x%llX", macAddr);
                XLOGD_INFO("------------------------------------------------------------------------");

                if (NULL == g_ctrlm_hal_ble->main_init.req_voice_session_begin) {
                    XLOGD_WARN("req_voice_session_begin is NULL!!");
                } else {
                    ctrlm_hal_ble_ReqVoiceSession_params_t req_params;
                    req_params.ieee_address = macAddr;
                    // Send voice session begin request up to the BLE network
                    if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.req_voice_session_begin(g_ctrlm_hal_ble->main_init.network_id, &req_params)) {
                        XLOGD_ERROR("voice session begin request FAILED");
                    }
                }
            }
            else if (0 == event->value) {
                XLOGD_INFO("------------------------------------------------------------------------");
                XLOGD_INFO("CODE_VOICE_KEY button RELEASED event for device: 0x%llX", macAddr);
                XLOGD_INFO("------------------------------------------------------------------------");

                if (NULL == g_ctrlm_hal_ble->main_init.req_voice_session_end) {
                    XLOGD_WARN("req_voice_session_end is NULL!!");
                } else {
                    ctrlm_hal_ble_ReqVoiceSession_params_t req_params;
                    req_params.ieee_address = macAddr;
                    // Send voice session begin request up to the BLE network
                    if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.req_voice_session_end(g_ctrlm_hal_ble->main_init.network_id, &req_params)) {
                        XLOGD_ERROR("voice session end request FAILED");
                    }
                }
            }
            else if (2 == event->value) {
                // This is the key repeat event sent while holding down the button
            }
            break;
        default: break;
    }

    if (event->value >= 0 && event->value < 3) {
        ctrlm_hal_ble_IndKeypress_params_t req_params;
        req_params.ieee_address = macAddr;
        req_params.event = *event;
        // Send voice session begin request up to the BLE network
        if (CTRLM_HAL_RESULT_SUCCESS != g_ctrlm_hal_ble->main_init.ind_keypress(g_ctrlm_hal_ble->main_init.network_id, &req_params)) {
            XLOGD_ERROR("indicate key press to network FAILED");
        }
    }
    return 0;
}

static void keyMonitorThread_FindRcuInputDevices(ctrlm_hal_ble_global_t *metadata, std::map <unsigned long long, rcu_metadata_t> &rcu_metadata, fd_set &rfds, int &nfds)
{   
    // Since the metadata map can be updated outside this thread, we need to lock with a mutex and then make a copy.
    // But only after getting the fd and device minor ID which need to be written to the metadata.
    // Otherwise, removing/adding an entry to the map while iterating will invalidate the iterator
    pthread_mutex_lock(&metadata->rcu_metadata_mutex);
    for (auto it = metadata->rcu_metadata.begin(); it != metadata->rcu_metadata.end(); it++) {
        if (it->second.input_device_fd < 0) {
            // We have an rcu in the metadata without an input device opened.
            int input_device_fd = -1;
            // Loop through the linux input device nodes to find the one corresponding to this ieee_address
            input_device_fd = ctrlm_hal_ble_OpenKeyInputDevice(it->first);
            if (input_device_fd < 0) {
                // XLOGD_DEBUG("Did not find input device for RCU 0x%llX", it->first);
            } else {
                // add this fd to select
                FD_SET(input_device_fd,  &rfds);
                nfds = MAX(nfds, input_device_fd);
                it->second.input_device_fd = input_device_fd;

                // Get the device minor ID, which gets reported up to the app as deviceid
                struct stat sb;
                if (-1 == fstat(it->second.input_device_fd, &sb)) {
                    int errsv = errno;
                    XLOGD_ERROR("fstat() failed: error = <%d>, <%s>", errsv, strerror(errsv));
                } else {
                    it->second.device_minor_id = minor(sb.st_rdev);
                    if (NULL != metadata->main_init.ind_status) {
                        XLOGD_INFO("it->second.device_minor_id = <%d>, reporting status change up to the network", it->second.device_minor_id);
                        // send deviceid up to the network
                        ctrlm_hal_ble_RcuStatusData_t rcu_status;
                        rcu_status.property_updated = CTRLM_HAL_BLE_PROPERTY_DEVICE_ID;
                        rcu_status.rcu_data.ieee_address = it->first;
                        rcu_status.rcu_data.device_minor_id = it->second.device_minor_id;

                        if (CTRLM_HAL_RESULT_SUCCESS != metadata->main_init.ind_status(metadata->main_init.network_id, &rcu_status)) {
                            XLOGD_ERROR("RCU status indication failed");
                        }
                    }
                }
            }
        } else {
            FD_SET(it->second.input_device_fd,  &rfds);
            nfds = MAX(nfds, it->second.input_device_fd);
        }
    }
    rcu_metadata = metadata->rcu_metadata;
    pthread_mutex_unlock(&metadata->rcu_metadata_mutex);
}

void *ctrlm_hal_ble_KeyMonitorThread(void *data)
{
    ctrlm_hal_ble_global_t *metadata = (ctrlm_hal_ble_global_t *)data;
    std::map <unsigned long long, rcu_metadata_t> rcu_metadata;

    struct input_event event;
    fd_set rfds;
    int nfds = -1;
    errno_t safec_rc = -1;
    bool running = true;
    char msg[CTRLM_BLE_KEY_MSG_QUEUE_MSG_SIZE_MAX];

    // Unblock the caller that launched this thread
    sem_post(&metadata->key_thread_sem);

    XLOGD_INFO("Enter main loop");
    do {
        // Needs to be reinitialized before each call to select() because select() will modify these variables
        FD_ZERO(&rfds);
        FD_SET(metadata->key_thread_msgq,  &rfds);
        nfds = metadata->key_thread_msgq;
        keyMonitorThread_FindRcuInputDevices(metadata, rcu_metadata, rfds, nfds);
        nfds++;

        int ret = select(nfds, &rfds, NULL, NULL, NULL);
        if (ret < 0) {
            int errsv = errno;
            XLOGD_DEBUG("select() failed: error = <%d>, <%s>", errsv, strerror(errsv));
            continue;
        }

        if(FD_ISSET(metadata->key_thread_msgq, &rfds)) {
            ssize_t bytes_read = xr_mq_pop(metadata->key_thread_msgq, msg, sizeof(msg));
            if(bytes_read <= 0) {
                XLOGD_ERROR("mq_receive failed, rc <%d>", bytes_read);
            } else {
                ctrlm_ble_key_queue_msg_header_t *hdr = (ctrlm_ble_key_queue_msg_header_t *) msg;
                switch(hdr->type) {
                    case CTRLM_BLE_KEY_QUEUE_MSG_TYPE_DEVICE_ADDED: {
                        XLOGD_DEBUG("message type CTRLM_BLE_KEY_QUEUE_MSG_TYPE_DEVICE_ADDED, looping to find the input device.");
                        break;
                    }
                    case CTRLM_BLE_KEY_QUEUE_MSG_TYPE_TICKLE: {
                        XLOGD_DEBUG("message type CTRLM_BLE_KEY_QUEUE_MSG_TYPE_TICKLE");
                        ctrlm_ble_key_thread_monitor_msg_t *thread_monitor_msg = (ctrlm_ble_key_thread_monitor_msg_t *) msg;
                        *thread_monitor_msg->response = CTRLM_HAL_THREAD_MONITOR_RESPONSE_ALIVE;
                        break;
                    }
                    case CTRLM_BLE_KEY_QUEUE_MSG_TYPE_TERMINATE: {
                        XLOGD_DEBUG("message type CTRLM_BLE_KEY_QUEUE_MSG_TYPE_TERMINATE");
                        running = false;
                        break;
                    }
                    default: {
                        XLOGD_DEBUG("Unknown message type %u", hdr->type);
                        break;
                    }
                }
            }
        }

        // loop the rcu fds to see if any has data to read
        for (auto it = rcu_metadata.begin(); it != rcu_metadata.end(); it++) {
            if (it->second.input_device_fd >= 0) {
                if (FD_ISSET(it->second.input_device_fd, &rfds)) {
                    safec_rc = memset_s ((void*) &event, sizeof(event), 0, sizeof(event));
                    ERR_CHK(safec_rc);
                    ret = read(it->second.input_device_fd, (void*)&event, sizeof(event));
                    if (ret < 0) {
                        // int errsv = errno;
                        // XLOGD_ERROR("Error reading event: error = <%d>, <%s>", errsv, strerror(errsv));
                    } else {
                        ctrlm_hal_ble_HandleKeypress(&event, it->first);
                    }
                }
            }
        }
    } while (running);

    if (running) {
        XLOGD_ERROR("key monitor thread broke out of loop without being told, an error occurred...");
    } else {
        XLOGD_INFO("thread told to exit...");
    }

    return NULL;
}

// -------------------------------------------------------------------------------------------------------------
// END - Key Monitor Thread
////////////////////////////////////////////////////////////////////////////////////////////////////////////////
