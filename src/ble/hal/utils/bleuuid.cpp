/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2017-2020 Sky UK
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

/*
 * Changes made by Comcast
 * Copyright 2024 Comcast Cable Communications Management, LLC
 * Licensed under the Apache License, Version 2.0
 */

//
//  bleuuid.cpp
//

#include "bleuuid.h"
#include "ctrlm_log_ble.h"

#include <ctype.h>
#include <cstring>
#include <mutex>
#include <map>

using namespace std;

static bool ble_uuid_names_init(void);

// Variable initialization to add the default uuid names to the map
static bool g_ble_uuid_names_initialized = ble_uuid_names_init();

// This function adds the names for the default uuid's to the map
bool ble_uuid_names_init(void)
{
    XLOGD_INFO("adding default uuid names");
    BleUuid(BleUuid::RdkVoice,                                "RdkVoice");
    BleUuid(BleUuid::SkyQInfrared,                            "Infrared");
    BleUuid(BleUuid::SkyQFirmwareUpgrade,                     "Firmware Upgrade");
    BleUuid(BleUuid::ComcastRemoteControl,                    "Comcast Remote Control");
    BleUuid(BleUuid::AudioCodecs,                             "Audio Codecs");
    BleUuid(BleUuid::AudioGain,                               "Audio Gain");
    BleUuid(BleUuid::AudioControl,                            "Audio Control");
    BleUuid(BleUuid::AudioData,                               "Audio Data");
    BleUuid(BleUuid::InfraredStandby,                         "Infrared Standby");
    BleUuid(BleUuid::InfraredCodeId,                          "Infrared CodeId");
    BleUuid(BleUuid::InfraredSignal,                          "Infrared Signal");
    BleUuid(BleUuid::EmitInfraredSignal,                      "Emit Infrared Signal");
    BleUuid(BleUuid::InfraredSupport,                         "Infrared Support");
    BleUuid(BleUuid::InfraredControl,                         "Infrared Control");
    BleUuid(BleUuid::FirmwareControlPoint,                    "Firmware ControlPoint");
    BleUuid(BleUuid::FirmwarePacket,                          "Firmware Packet");
    BleUuid(BleUuid::RebootReason,                            "Reboot Reason");
    BleUuid(BleUuid::UnpairReason,                            "Unpair Reason");
    BleUuid(BleUuid::RcuAction,                               "RCU Action");
    BleUuid(BleUuid::LastKeypress,                            "Last Key Press");
    BleUuid(BleUuid::AdvertisingConfig,                       "Advertising Config");
    BleUuid(BleUuid::AdvertisingConfigCustomList,             "Advertising Config Custom List");
    BleUuid(BleUuid::AssertReport,                            "Assert Report");
    BleUuid(BleUuid::InfraredSignalReference,                 "Infrared Signal Reference");
    BleUuid(BleUuid::InfraredSignalConfiguration,             "Infrared Signal Configuration");
    BleUuid(BleUuid::FirmwarePacketWindowSize,                "Firmware Packet Window Size");
    BleUuid(BleUuid::GenericAccess,                           "Generic Access");
    BleUuid(BleUuid::GenericAttribute,                        "Generic Attribute");
    BleUuid(BleUuid::ImmediateAlert,                          "Immediate Alert");
    BleUuid(BleUuid::DeviceInformation,                       "Device Information");
    BleUuid(BleUuid::BatteryService,                          "Battery Service");
    BleUuid(BleUuid::HumanInterfaceDevice,                    "Human Interface Device");
    BleUuid(BleUuid::LinkLoss,                                "Link Loss");
    BleUuid(BleUuid::TxPower,                                 "TX Power");
    BleUuid(BleUuid::ScanParameters,                          "Scan Parameters");
    BleUuid(BleUuid::ScanRefresh,                             "Scan Refresh");
    BleUuid(BleUuid::ScanIntervalWindow,                      "Scan Interval Window");
    BleUuid(BleUuid::DeviceName,                              "Device Name");
    BleUuid(BleUuid::Appearance,                              "Appearance");
    BleUuid(BleUuid::ServiceChanged,                          "Service Changed");
    BleUuid(BleUuid::AlertLevel,                              "Alert Level");
    BleUuid(BleUuid::BatteryLevel,                            "Battery Level");
    BleUuid(BleUuid::SystemID,                                "System ID");
    BleUuid(BleUuid::ModelNumberString,                       "Model Number");
    BleUuid(BleUuid::SerialNumberString,                      "Serial Number");
    BleUuid(BleUuid::FirmwareRevisionString,                  "Firmware Revision");
    BleUuid(BleUuid::HardwareRevisionString,                  "Hardware Revision");
    BleUuid(BleUuid::SoftwareRevisionString,                  "Software Revision");
    BleUuid(BleUuid::ManufacturerNameString,                  "Manufacturer Name");
    BleUuid(BleUuid::PnPID,                                   "PnP ID");
    BleUuid(BleUuid::BootKeyboardOutputReport,                "Boot Keyboard Output Report");
    BleUuid(BleUuid::BootMouseInputReport,                    "Boot MouseInput Report");
    BleUuid(BleUuid::HIDInformation,                          "HID Information");
    BleUuid(BleUuid::ReportMap,                               "Report Map");
    BleUuid(BleUuid::HIDControlPoint,                         "HID Control Point");
    BleUuid(BleUuid::Report,                                  "Report");
    BleUuid(BleUuid::ProtocolMode,                            "Protocol Mode");
    BleUuid(BleUuid::IEEERegulatatoryCertificationDataList,   "IEEE Regulatory Certification Data List");
    BleUuid(BleUuid::PeripheralPreferredConnectionParameters, "Peripheral Preferred Connection Parameters");
    BleUuid(BleUuid::ClientCharacteristicConfiguration,       "Client Characteristic Configuration");
    BleUuid(BleUuid::ReportReference,                         "Report Reference");
    return(true);
}

// Generate a 64-bit key from a 128-bit UUID for use in a map by XORing the upper and lower 64-bits
static uint64_t ble_uuid_to_key(uuid_t uuid)
{
    uint64_t *upper = (uint64_t *)&uuid[0];
    uint64_t *lower = (uint64_t *)&uuid[8];
    return(*upper ^ *lower);
}

// If name is not empty, set the name for this uuid. Return the name for this uuid.
static std::string ble_uuid_to_name(uuid_t uuid, const std::string &name = std::string())
{
    // Please note that the following variables are declared static to use a single instance for the process
    static std::map<uint64_t, std::string> g_ble_uuid_names; // Map of hash of uuid to name
    static std::mutex g_ble_uuid_names_mutex;                // Mutex to serialize access to the map

    std::unique_lock<std::mutex> guard(g_ble_uuid_names_mutex);
    if(!name.empty()) {
        #if 0
        char uuidChar[UUID_STR_LEN];
        uuid_unparse_lower(uuid, uuidChar);

        XLOGD_INFO("adding mapping from uuid <%s> to name <%s>", uuidChar, name.c_str());
        #endif

        uint64_t key = ble_uuid_to_key(uuid);
        
        g_ble_uuid_names[key] = name;

        return(name);
    }
    return(g_ble_uuid_names[ble_uuid_to_key(uuid)]);
}

// -----------------------------------------------------------------------------
/*!
    \internal

 */

// The following is the base UUID for all standardised bluetooth APIs
//   {00000000-0000-1000-8000-00805F9B34FB}
#define STANDARD_BASE_UUID   "0000-1000-8000-00805f9b34fb"

// The following is the base UUID for custom defined RDK bluetooth APIs
//   {00000000-bdf0-407c-aaff-d09967f31acd}
#define CUSTOM_RDK_BASE_UUID    "bdf0-407c-aaff-d09967f31acd"


bool BleUuid::ConstructUuid(const uint32_t head, const char *base, uuid_t uuid, const std::string &name)
{
    char buf[UUID_STR_LEN];
    snprintf(buf, sizeof(buf), "%08x-%s", head, base);

    if (uuid_parse(buf, uuid) < 0) {
        XLOGD_ERROR("failed to create uuid from <%s>", buf);
        return false;
    }

    m_name = ble_uuid_to_name(uuid, name);
    return true;
}

// -----------------------------------------------------------------------------
/*!
    Constructs a new null Bluetooth UUID.

 */


BleUuid::BleUuid()
{
    uuid_clear(m_uuid);
}

BleUuid::BleUuid(ServiceType uuid, const std::string &name)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid, name)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(CharacteristicType uuid, const std::string &name)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid, name)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(DescriptorType uuid, const std::string &name)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid, name)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(CustomRdkServiceType uuid, const std::string &name)
{
    if (!ConstructUuid(uuid, CUSTOM_RDK_BASE_UUID, m_uuid, name)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(CustomRdkCharacteristicType uuid, const std::string &name)
{
    if (!ConstructUuid(uuid, CUSTOM_RDK_BASE_UUID, m_uuid, name)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(CustomRdkDescriptorType uuid, const std::string &name)
{
    if (!ConstructUuid(uuid, CUSTOM_RDK_BASE_UUID, m_uuid, name)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(uint16_t uuid, const std::string &name)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid, name)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(uint32_t uuid, const std::string &name)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid, name)) {
        uuid_clear(m_uuid);
    }
}


BleUuid::BleUuid(const string &uuid, const std::string &name)
{
    if (uuid_parse(uuid.c_str(), m_uuid) < 0) {
        XLOGD_ERROR("failed to parse UUID string: <%s>", uuid.c_str());
        uuid_clear(m_uuid);
    } else {
        m_name = ble_uuid_to_name(m_uuid, name);
    }
}

BleUuid::BleUuid(const BleUuid &other)
{
    uuid_copy(m_uuid, other.m_uuid);
    m_name = ble_uuid_to_name(m_uuid);
}


// -----------------------------------------------------------------------------
/*!
    Destroys the Bluetooth UUID.
 */
BleUuid::~BleUuid()
{
    uuid_clear(m_uuid);
}

// -----------------------------------------------------------------------------
/*!
    Returns the name of the service / characteristic or descriptor that the
    uuid corresponds to if known, otherwise an empty string.

 */
string BleUuid::name() const
{
    return(m_name);
}

// -----------------------------------------------------------------------------
/*!
    An override of the QUuid::toString() method that allows for returning a
    string with or without the curly braces around it.  Typically when used with
    BLE the UUID are displayed with braces.

 */
string BleUuid::toString(UuidFormat format) const
{
    char buf[100];
    char uuidChar[UUID_STR_LEN];
    uuid_unparse_lower(m_uuid, uuidChar);

    snprintf(buf, sizeof(buf), "%s%s%s [%s]",
        (format == WithCurlyBraces) ? "{" : "", uuidChar, (format == WithCurlyBraces) ? "}" : "",
        name().c_str());

    return(string(buf));
}

