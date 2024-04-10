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

using namespace std;

// -----------------------------------------------------------------------------
/*!
    \internal

 */

// The following is the base UUID for all standardised bluetooth APIs
//   {00000000-0000-1000-8000-00805F9B34FB}
#define BASE_UUID_w1   0x0000
#define BASE_UUID_w2   0x1000
#define BASE_UUID_b1   0x80
#define BASE_UUID_b2   0x00
#define BASE_UUID_b3   0x00
#define BASE_UUID_b4   0x80
#define BASE_UUID_b5   0x5F
#define BASE_UUID_b6   0x9B
#define BASE_UUID_b7   0x34
#define BASE_UUID_b8   0xFB

// The following is the base UUID for custom defined bluetooth APIs
//   {00000000-BDF0-407C-AAFF-D09967F31ACD}
#define CUSTOM_UUID_w1    0xBDF0
#define CUSTOM_UUID_w2    0x407C
#define CUSTOM_UUID_b1    0xAA
#define CUSTOM_UUID_b2    0xFF
#define CUSTOM_UUID_b3    0xD0
#define CUSTOM_UUID_b4    0x99
#define CUSTOM_UUID_b5    0x67
#define CUSTOM_UUID_b6    0xF3
#define CUSTOM_UUID_b7    0x1A
#define CUSTOM_UUID_b8    0xCD


// -----------------------------------------------------------------------------
/*!
    Constructs a new null Bluetooth UUID.

 */
BleUuid::BleUuid()
    : m_l(0)
{
}

BleUuid::BleUuid(ServiceType uuid)
    : m_l(uuid), m_w{BASE_UUID_w1, BASE_UUID_w2},
      m_b{BASE_UUID_b1, BASE_UUID_b2, BASE_UUID_b3, BASE_UUID_b4,
          BASE_UUID_b5, BASE_UUID_b6, BASE_UUID_b7, BASE_UUID_b8}
{
}

BleUuid::BleUuid(CharacteristicType uuid)
    : m_l(uuid), m_w{BASE_UUID_w1, BASE_UUID_w2},
      m_b{BASE_UUID_b1, BASE_UUID_b2, BASE_UUID_b3, BASE_UUID_b4,
          BASE_UUID_b5, BASE_UUID_b6, BASE_UUID_b7, BASE_UUID_b8}
{
}

BleUuid::BleUuid(DescriptorType uuid)
    : m_l(uuid), m_w{BASE_UUID_w1, BASE_UUID_w2},
      m_b{BASE_UUID_b1, BASE_UUID_b2, BASE_UUID_b3, BASE_UUID_b4,
          BASE_UUID_b5, BASE_UUID_b6, BASE_UUID_b7, BASE_UUID_b8}
{
}

BleUuid::BleUuid(CustomServiceType uuid)
    : m_l(uuid), m_w{CUSTOM_UUID_w1, CUSTOM_UUID_w2},
      m_b{CUSTOM_UUID_b1, CUSTOM_UUID_b2, CUSTOM_UUID_b3, CUSTOM_UUID_b4,
          CUSTOM_UUID_b5, CUSTOM_UUID_b6, CUSTOM_UUID_b7, CUSTOM_UUID_b8}
{
}

BleUuid::BleUuid(CustomCharacteristicType uuid)
    : m_l(uuid), m_w{CUSTOM_UUID_w1, CUSTOM_UUID_w2},
      m_b{CUSTOM_UUID_b1, CUSTOM_UUID_b2, CUSTOM_UUID_b3, CUSTOM_UUID_b4,
          CUSTOM_UUID_b5, CUSTOM_UUID_b6, CUSTOM_UUID_b7, CUSTOM_UUID_b8}
{
}

BleUuid::BleUuid(CustomDescriptorType uuid)
    : m_l(uuid), m_w{CUSTOM_UUID_w1, CUSTOM_UUID_w2},
      m_b{CUSTOM_UUID_b1, CUSTOM_UUID_b2, CUSTOM_UUID_b3, CUSTOM_UUID_b4,
          CUSTOM_UUID_b5, CUSTOM_UUID_b6, CUSTOM_UUID_b7, CUSTOM_UUID_b8}
{
}

BleUuid::BleUuid(uint16_t uuid)
    : m_l(uuid), m_w{BASE_UUID_w1, BASE_UUID_w2},
      m_b{BASE_UUID_b1, BASE_UUID_b2, BASE_UUID_b3, BASE_UUID_b4,
          BASE_UUID_b5, BASE_UUID_b6, BASE_UUID_b7, BASE_UUID_b8}
{
}

BleUuid::BleUuid(uint32_t uuid)
    : m_l(uuid), m_w{BASE_UUID_w1, BASE_UUID_w2},
      m_b{BASE_UUID_b1, BASE_UUID_b2, BASE_UUID_b3, BASE_UUID_b4,
          BASE_UUID_b5, BASE_UUID_b6, BASE_UUID_b7, BASE_UUID_b8}
{
}

bool uuid_from_string( const char* str, uint8_t* out )
{
    char uuid_str[32];
    char* outc = uuid_str;
    for( int i = 0; i < 36; ++i )
    {
        char c = str[i];
        if( i == 8 || i == 13 || i == 18 || i == 23 )
        {
            if( c != '-' )
                return false;
        }
        else
        {
            if( !isxdigit( c ) )
                return false;
            *outc = (char)tolower( c );
            ++outc;
        }
    }

#define UUID_HEXCHRTO_DEC( c ) (unsigned char)( (c) <= '9' ? ( (c) - '0' ) : 10 + (c) - ( (c) <= 'F' ? 'A' : 'a' ) )

    for( int byte = 0; byte < 16; ++byte )
    {
        unsigned char v1 = UUID_HEXCHRTO_DEC( uuid_str[ byte * 2 ] );
        unsigned char v2 = UUID_HEXCHRTO_DEC( uuid_str[ byte * 2 + 1 ] );
        out[byte] = (unsigned char)(( v1 << 4 ) | v2);
    }
#undef UUID_HEXCHRTO_DEC

    return true;
}

BleUuid::BleUuid(const string &uuid)
{
    uint8_t bytes[16];
    
    m_l = 0;

    if (uuid_from_string(uuid.c_str(), bytes)) {
        m_l = (bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | (bytes[3]);
        m_w[0] = (bytes[4] << 8) | (bytes[5]);
        m_w[1] = (bytes[6] << 8) | (bytes[7]);
        memcpy(m_b, bytes+8, sizeof(m_b));
    } else {
        XLOGD_ERROR("failed to parse UUID string: <%s>", uuid.c_str());
    }
}

BleUuid::BleUuid(const BleUuid &uuid)
    : m_l(uuid.m_l)
{
    memcpy(m_w, uuid.m_w, sizeof(m_w));
    memcpy(m_b, uuid.m_b, sizeof(m_b));
}


// -----------------------------------------------------------------------------
/*!
    Destroys the Bluetooth UUID.
 */
BleUuid::~BleUuid()
{
}

// -----------------------------------------------------------------------------
/*!
    Returns \c true if the uuid is in the bluetooth consortium's standard uuid
    range, i.e. it is not a vendor defined uuid.

 */
bool BleUuid::isStandard() const
{
    BleUuid standard((uint16_t)0);
    BleUuid thisBase(*this);
    thisBase.m_l = 0;
    return (standard == thisBase);
}

// -----------------------------------------------------------------------------
/*!
    Returns \c true if the uuid is in the bluetooth consortium's standard uuid
    range, i.e. it is not a vendor defined uuid.

 */
bool BleUuid::isCustomDefined() const
{
    BleUuid custom(ComcastRemoteControl);
    BleUuid thisBase(*this);
    thisBase.m_l = ComcastRemoteControl;
    return (custom == thisBase);
}

// -----------------------------------------------------------------------------
/*!
    Returns the name of the service / characteristic or descriptor that the
    uuid corresponds to if known, otherwise an empty string.

 */
string BleUuid::longName() const
{
    if (isCustomDefined()) {
        switch (m_l) {
            case Voice:                     return string("com.sky.service.skyq_voice");
            case SkyQInfrared:              return string("com.sky.service.skyq_infrared");
            case SkyQFirmwareUpgrade:       return string("com.sky.service.skyq_firmware_upgrade");
            case ComcastRemoteControl:      return string("com.sky.service.comcast_remote_control");

            case AudioCodecs:               return string("com.sky.characteristic.audio_codecs");
            case AudioGain:                 return string("com.sky.characteristic.audio_gain");
            case AudioControl:              return string("com.sky.characteristic.audio_control");
            case AudioData:                 return string("com.sky.characteristic.audio_data");
            case InfraredStandby:           return string("com.sky.characteristic.infrared_standby");
            case InfraredCodeId:            return string("com.sky.characteristic.infrared_code_id");
            case InfraredSignal:            return string("com.sky.characteristic.infrared_signal");
            case EmitInfraredSignal:        return string("com.sky.characteristic.infrared_emit");
            case InfraredSupport:           return string("com.sky.characteristic.infrared_support");
            case InfraredControl:           return string("com.sky.characteristic.infrared_control");
            case FirmwareControlPoint:      return string("com.sky.characteristic.firmware_control_point");
            case FirmwarePacket:            return string("com.sky.characteristic.firmware_packet");
            case UnpairReason:              return string("com.sky.characteristic.unpair_reason");
            case RebootReason:              return string("com.sky.characteristic.reboot_reason");
            case RcuAction:                 return string("com.sky.characteristic.rcu_action");
            case LastKeypress:              return string("com.sky.characteristic.last_keypress");
            case AdvertisingConfig:         return string("com.sky.characteristic.advertising_config");
            case AdvertisingConfigCustomList:         return string("com.sky.characteristic.advertising_config_custom_list");

            case InfraredSignalReference:   return string("com.sky.descriptor.infrared_signal_reference");
            case InfraredSignalConfiguration: return string("com.sky.descriptor.infrared_signal_configuration");
            case FirmwarePacketWindowSize:  return string("com.sky.descriptor.firmware_packet_window_size");

        }

    } else if (isStandard()) {
        switch (m_l) {
            case GenericAccess:             return string("org.bluetooth.service.generic_access");
            case GenericAttribute:          return string("org.bluetooth.service.generic_attribute");
            case ImmediateAlert:            return string("org.bluetooth.service.immediate_alert");
            case DeviceInformation:         return string("org.bluetooth.service.device_information");
            case BatteryService:            return string("org.bluetooth.service.battery_service");
            case HumanInterfaceDevice:      return string("org.bluetooth.service.human_interface_device");
            case LinkLoss:                  return string("org.bluetooth.service.link_loss");
            case TxPower:                   return string("org.bluetooth.service.tx_power");
            case ScanParameters:            return string("org.bluetooth.service.scan_parameters");

            case ScanRefresh:               return string("org.bluetooth.characteristic.scan_refresh");
            case ScanIntervalWindow:        return string("org.bluetooth.characteristic.scan_interval_window");
            case DeviceName:                return string("org.bluetooth.characteristic.gap.device_name");
            case Appearance:                return string("org.bluetooth.characteristic.gap.appearance");
            case ServiceChanged:            return string("org.bluetooth.characteristic.gatt.service_changed");
            case AlertLevel:                return string("org.bluetooth.characteristic.alert_level");
            case BatteryLevel:              return string("org.bluetooth.characteristic.battery_level");
            case SystemID:                  return string("org.bluetooth.characteristic.system_id");
            case ModelNumberString:         return string("org.bluetooth.characteristic.model_number_string");
            case SerialNumberString:        return string("org.bluetooth.characteristic.serial_number_string");
            case FirmwareRevisionString:    return string("org.bluetooth.characteristic.firmware_revision_string");
            case HardwareRevisionString:    return string("org.bluetooth.characteristic.hardware_revision_string");
            case SoftwareRevisionString:    return string("org.bluetooth.characteristic.software_revision_string");
            case ManufacturerNameString:    return string("org.bluetooth.characteristic.manufacturer_name_string");
            case PnPID:                     return string("org.bluetooth.characteristic.pnp_id");
            case BootKeyboardOutputReport:  return string("org.bluetooth.characteristic.boot_keyboard_output_report");
            case BootMouseInputReport:      return string("org.bluetooth.characteristic.boot_mouse_input_report");
            case HIDInformation:            return string("org.bluetooth.characteristic.hid_information");
            case ReportMap:                 return string("org.bluetooth.characteristic.report_map");
            case HIDControlPoint:           return string("org.bluetooth.characteristic.hid_control_point");
            case Report:                    return string("org.bluetooth.characteristic.report");
            case ProtocolMode:              return string("org.bluetooth.characteristic.protocol_mode");
            case IEEERegulatatoryCertificationDataList:
                                            return string("org.bluetooth.characteristic.ieee_11073-20601_regulatory_certification_data_list");
            case PeripheralPreferredConnectionParameters:
                                            return string("org.bluetooth.characteristic.gap.peripheral_preferred_connection_parameters");

            case ClientCharacteristicConfiguration:
                                            return string("org.bluetooth.descriptor.gatt.client_characteristic_configuration");
            case ReportReference:           return string("org.bluetooth.descriptor.report_reference");
        }

    }

    return string();
}

// -----------------------------------------------------------------------------
/*!
    Returns the name of the service / characteristic or descriptor that the
    uuid corresponds to if known, otherwise an empty string.

 */
string BleUuid::name() const
{
    if (isCustomDefined()) {
        switch (m_l) {
            case Voice:                     return string("Voice");
            case SkyQInfrared:              return string("Infrared");
            case SkyQFirmwareUpgrade:       return string("Firmware Upgrade");
            case ComcastRemoteControl:      return string("Comcast Remote Control");

            case AudioCodecs:               return string("Audio Codecs");
            case AudioGain:                 return string("Audio Gain");
            case AudioControl:              return string("Audio Control");
            case AudioData:                 return string("Audio Data");
            case InfraredStandby:           return string("Infrared Standby");
            case InfraredCodeId:            return string("Infrared CodeId");
            case InfraredSignal:            return string("Infrared Signal");
            case EmitInfraredSignal:        return string("Emit Infrared Signal");
            case InfraredSupport:           return string("Infrared Support");
            case InfraredControl:           return string("Infrared Control");
            case FirmwareControlPoint:      return string("Firmware ControlPoint");
            case FirmwarePacket:            return string("Firmware Packet");
            case RebootReason:              return string("Reboot Reason");
            case UnpairReason:              return string("Unpair Reason");
            case RcuAction:                 return string("RCU Action");
            case LastKeypress:              return string("Last Key Press");
            case AdvertisingConfig:         return string("Advertising Config");
            case AdvertisingConfigCustomList:         return string("Advertising Config Custom List");

            case InfraredSignalReference:   return string("Infrared Signal Reference");
            case InfraredSignalConfiguration: return string("Infrared Signal Configuration");
            case FirmwarePacketWindowSize:  return string("Firmware Packet Window Size");

        }

    } else if (isStandard()) {
        switch (m_l) {
            case GenericAccess:             return string("Generic Access");
            case GenericAttribute:          return string("Generic Attribute");
            case ImmediateAlert:            return string("Immediate Alert");
            case DeviceInformation:         return string("Device Information");
            case BatteryService:            return string("Battery Service");
            case HumanInterfaceDevice:      return string("Human Interface Device");
            case LinkLoss:                  return string("Link Loss");
            case TxPower:                   return string("TX Power");
            case ScanParameters:            return string("Scan Parameters");

            case ScanRefresh:               return string("Scan Refresh");
            case ScanIntervalWindow:        return string("Scan Interval Window");
            case DeviceName:                return string("Device Name");
            case Appearance:                return string("Appearance");
            case ServiceChanged:            return string("Service Changed");
            case AlertLevel:                return string("Alert Level");
            case BatteryLevel:              return string("Battery Level");
            case SystemID:                  return string("System ID");
            case ModelNumberString:         return string("Model Number");
            case SerialNumberString:        return string("Serial Number");
            case FirmwareRevisionString:    return string("Firmware Revision");
            case HardwareRevisionString:    return string("Hardware Revision");
            case SoftwareRevisionString:    return string("Software Revision");
            case ManufacturerNameString:    return string("Manufacturer Name");
            case PnPID:                     return string("PnP ID");
            case BootKeyboardOutputReport:  return string("Boot Keyboard Output Report");
            case BootMouseInputReport:      return string("Boot MouseInput Report");
            case HIDInformation:            return string("HID Information");
            case ReportMap:                 return string("Report Map");
            case HIDControlPoint:           return string("HID Control Point");
            case Report:                    return string("Report");
            case ProtocolMode:              return string("Protocol Mode");
            case IEEERegulatatoryCertificationDataList:     return string("IEEE Regulatory Certification Data List");
            case PeripheralPreferredConnectionParameters:   return string("Peripheral Preferred Connection Parameters");

            case ClientCharacteristicConfiguration: return string("Client Characteristic Configuration");
            case ReportReference:           return string("Report Reference");
        }

    }

    return string();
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
    snprintf(buf, sizeof(buf), "%s%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x%s [%s]",
        (format == WithCurlyBraces) ? "{" : "", 
        m_l, m_w[0], m_w[1], m_b[0], m_b[1], m_b[2], m_b[3], m_b[4], m_b[5], m_b[6], m_b[7],
        (format == WithCurlyBraces) ? "}" : "",
        name().c_str());

    return(string(buf));
}

