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
#define STANDARD_BASE_UUID   "0000-1000-8000-00805f9b34fb"

// The following is the base UUID for custom defined RDK bluetooth APIs
//   {00000000-bdf0-407c-aaff-d09967f31acd}
#define CUSTOM_RDK_BASE_UUID    "bdf0-407c-aaff-d09967f31acd"


static bool ConstructUuid(const uint32_t head, const char *base, uuid_t uuid)
{
    char buf[UUID_STR_LEN];
    snprintf(buf, sizeof(buf), "%08x-%s", head, base);

    if (uuid_parse(buf, uuid) < 0) {
        XLOGD_ERROR("failed to create uuid from <%s>", buf);
        return false;
    }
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

BleUuid::BleUuid(ServiceType uuid)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(CharacteristicType uuid)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(DescriptorType uuid)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(CustomRdkServiceType uuid)
{
    if (!ConstructUuid(uuid, CUSTOM_RDK_BASE_UUID, m_uuid)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(CustomRdkCharacteristicType uuid)
{
    if (!ConstructUuid(uuid, CUSTOM_RDK_BASE_UUID, m_uuid)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(CustomRdkDescriptorType uuid)
{
    if (!ConstructUuid(uuid, CUSTOM_RDK_BASE_UUID, m_uuid)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(uint16_t uuid)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid)) {
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(uint32_t uuid)
{
    if (!ConstructUuid(uuid, STANDARD_BASE_UUID, m_uuid)) {
        uuid_clear(m_uuid);
    }
}


BleUuid::BleUuid(const string &uuid)
{
    if (uuid_parse(uuid.c_str(), m_uuid) < 0) {
        XLOGD_ERROR("failed to parse UUID string: <%s>", uuid.c_str());
        uuid_clear(m_uuid);
    }
}

BleUuid::BleUuid(const BleUuid &other)
{
    uuid_copy(m_uuid, other.m_uuid);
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
    if      (*this == BleUuid(RdkVoice))                                  {return string("RdkVoice");}
    else if (*this == BleUuid(SkyQInfrared))                              {return string("Infrared");}
    else if (*this == BleUuid(SkyQFirmwareUpgrade))                       {return string("Firmware Upgrade");}
    else if (*this == BleUuid(ComcastRemoteControl))                      {return string("Comcast Remote Control");}
    else if (*this == BleUuid(AudioCodecs))                               {return string("Audio Codecs");}
    else if (*this == BleUuid(AudioGain))                                 {return string("Audio Gain");}
    else if (*this == BleUuid(AudioControl))                              {return string("Audio Control");}
    else if (*this == BleUuid(AudioData))                                 {return string("Audio Data");}
    else if (*this == BleUuid(InfraredStandby))                           {return string("Infrared Standby");}
    else if (*this == BleUuid(InfraredCodeId))                            {return string("Infrared CodeId");}
    else if (*this == BleUuid(InfraredSignal))                            {return string("Infrared Signal");}
    else if (*this == BleUuid(EmitInfraredSignal))                        {return string("Emit Infrared Signal");}
    else if (*this == BleUuid(InfraredSupport))                           {return string("Infrared Support");}
    else if (*this == BleUuid(InfraredControl))                           {return string("Infrared Control");}
    else if (*this == BleUuid(FirmwareControlPoint))                      {return string("Firmware ControlPoint");}
    else if (*this == BleUuid(FirmwarePacket))                            {return string("Firmware Packet");}
    else if (*this == BleUuid(RebootReason))                              {return string("Reboot Reason");}
    else if (*this == BleUuid(UnpairReason))                              {return string("Unpair Reason");}
    else if (*this == BleUuid(RcuAction))                                 {return string("RCU Action");}
    else if (*this == BleUuid(LastKeypress))                              {return string("Last Key Press");}
    else if (*this == BleUuid(AdvertisingConfig))                         {return string("Advertising Config");}
    else if (*this == BleUuid(AdvertisingConfigCustomList))               {return string("Advertising Config Custom List");}
    else if (*this == BleUuid(AssertReport))                              {return string("Assert Report");}
    else if (*this == BleUuid(InfraredSignalReference))                   {return string("Infrared Signal Reference");}
    else if (*this == BleUuid(InfraredSignalConfiguration))               {return string("Infrared Signal Configuration");}
    else if (*this == BleUuid(FirmwarePacketWindowSize))                  {return string("Firmware Packet Window Size");}
    else if (*this == BleUuid(GenericAccess))                             {return string("Generic Access");}
    else if (*this == BleUuid(GenericAttribute))                          {return string("Generic Attribute");}
    else if (*this == BleUuid(ImmediateAlert))                            {return string("Immediate Alert");}
    else if (*this == BleUuid(DeviceInformation))                         {return string("Device Information");}
    else if (*this == BleUuid(BatteryService))                            {return string("Battery Service");}
    else if (*this == BleUuid(HumanInterfaceDevice))                      {return string("Human Interface Device");}
    else if (*this == BleUuid(LinkLoss))                                  {return string("Link Loss");}
    else if (*this == BleUuid(TxPower))                                   {return string("TX Power");}
    else if (*this == BleUuid(ScanParameters))                            {return string("Scan Parameters");}
    else if (*this == BleUuid(ScanRefresh))                               {return string("Scan Refresh");}
    else if (*this == BleUuid(ScanIntervalWindow))                        {return string("Scan Interval Window");}
    else if (*this == BleUuid(DeviceName))                                {return string("Device Name");}
    else if (*this == BleUuid(Appearance))                                {return string("Appearance");}
    else if (*this == BleUuid(ServiceChanged))                            {return string("Service Changed");}
    else if (*this == BleUuid(AlertLevel))                                {return string("Alert Level");}
    else if (*this == BleUuid(BatteryLevel))                              {return string("Battery Level");}
    else if (*this == BleUuid(SystemID))                                  {return string("System ID");}
    else if (*this == BleUuid(ModelNumberString))                         {return string("Model Number");}
    else if (*this == BleUuid(SerialNumberString))                        {return string("Serial Number");}
    else if (*this == BleUuid(FirmwareRevisionString))                    {return string("Firmware Revision");}
    else if (*this == BleUuid(HardwareRevisionString))                    {return string("Hardware Revision");}
    else if (*this == BleUuid(SoftwareRevisionString))                    {return string("Software Revision");}
    else if (*this == BleUuid(ManufacturerNameString))                    {return string("Manufacturer Name");}
    else if (*this == BleUuid(PnPID))                                     {return string("PnP ID");}
    else if (*this == BleUuid(BootKeyboardOutputReport))                  {return string("Boot Keyboard Output Report");}
    else if (*this == BleUuid(BootMouseInputReport))                      {return string("Boot MouseInput Report");}
    else if (*this == BleUuid(HIDInformation))                            {return string("HID Information");}
    else if (*this == BleUuid(ReportMap))                                 {return string("Report Map");}
    else if (*this == BleUuid(HIDControlPoint))                           {return string("HID Control Point");}
    else if (*this == BleUuid(Report))                                    {return string("Report");}
    else if (*this == BleUuid(ProtocolMode))                              {return string("Protocol Mode");}
    else if (*this == BleUuid(IEEERegulatatoryCertificationDataList))     {return string("IEEE Regulatory Certification Data List");}
    else if (*this == BleUuid(PeripheralPreferredConnectionParameters))   {return string("Peripheral Preferred Connection Parameters");}
    else if (*this == BleUuid(ClientCharacteristicConfiguration))         {return string("Client Characteristic Configuration");}
    else if (*this == BleUuid(ReportReference))                           {return string("Report Reference");}
    else                                                                  {return string();}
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

