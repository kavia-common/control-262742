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

#ifndef CONFIG_H
#define CONFIG_H

class DEFAULT_CONFIG
{
public:
    static inline const char* json()
    {
    return R"###(
    {
        "timeouts": {
            "discovery": 15000,
            "pair": 15000,
            "setup": 60000,
            "unpair": 20000
        },

        "models": [
            {
                "name": "EC302",
                "pairingNameFormat": "U%03hhu SkyQ EC302",
                "scanNameFormat": "[U][0-9][0-9][0-9] SkyQ EC302",
                "connectNameFormat": "[UP][0-9][0-9][0-9] SkyQ EC302",
                "otaProductName": "EC302-10",
                "filterBytes": [ 19, 21 ],
                "standbyMode": "B",
                "services": {
                    "type": "gatt",
                    "required": [
                        "audioRdk",
                        "battery",
                        "deviceInfo",
                        "findMe",
                        "infrared",
                        "upgrade"
                    ],
                    "optional": [
                        "remoteControl"
                    ]
                }
            },
            {
                "name": "PR1",
                "pairingNameFormat": "%03hhu Platco PR1",
                "scanNameFormat": "Platco PR1",
                "connectNameFormat": "Platco PR1",
                "otaProductName": "PR1-10",
                "filterBytes": [ 19, 21 ],
                "standbyMode": "C",
                "services": {
                    "type": "gatt",
                    "required": [
                        "audioRdk",
                        "battery",
                        "deviceInfo",
                        "findMe",
                        "infrared",
                        "upgrade"
                    ],
                    "optional": [
                        "remoteControl"
                    ]
                }
            },
            {
                "name": "Tatlow RDK",
                "pairingNameFormat": "%03hhu Tatlow RDK",
                "scanNameFormat": "Tatlow RDK",
                "connectNameFormat": "Tatlow RDK",
                "otaProductName": "",
                "filterBytes": [ 19, 21 ],
                "standbyMode": "C",
                "services": {
                    "type": "gatt",
                    "required": [
                        "audioRdk",
                        "battery",
                        "deviceInfo",
                        "findMe",
                        "infrared",
                        "upgrade"
                    ],
                    "optional": [
                    ]
                }
            },
            {
                "name": "Lima M1 RDK",
                "pairingNameFormat": "%03hhu Lima M1 RDK",
                "scanNameFormat": "Lima M1 RDK",
                "connectNameFormat": "Lima M1 RDK",
                "otaProductName": "",
                "filterBytes": [ 19, 21 ],
                "standbyMode": "C",
                "services": {
                    "type": "gatt",
                    "required": [
                            "audioRdk",
                            "battery",
                            "deviceInfo",
                            "findMe",
                            "infrared",
                            "upgrade"
                        ],
                    "optional": [
                    ]
                }
            },
            {
                "name": "LC103",
                "pairingNameFormat": "U%03hhu SkyQ LC103",
                "scanNameFormat": "[U][0-9][0-9][0-9] SkyQ LC103",
                "connectNameFormat": "[UP][0-9][0-9][0-9] SkyQ LC[12]0[23](?:-0P)?",
                "otaProductName": "LC103-10",
                "typeZ": true,
                "connParamUpdateBeforeOtaVersion": "5103.3.2",
                "upgradePauseVersion": "5103.2.4",
                "upgradeStuckVersion": "5103.2.4",
                "filterBytes": [ 22 ],
                "standbyMode": "C",
                "services": {
                    "type": "gatt",
                    "required": [
                        "audioRdk",
                        "battery",
                        "deviceInfo",
                        "findMe",
                        "infrared",
                        "upgrade"
                    ],
                    "optional": [
                        "remoteControl"
                    ]
                }
            },
            {
                "name": "XR100",
                "pairingNameFormat": "U%03hhu-Xumo XR100",
                "scanNameFormat": "U-Xumo XR100",
                "connectNameFormat": "[UP]-Xumo XR100",
                "otaProductName": "XR100-10",
                "filterBytes": [ 22 ],
                "standbyMode": "C",
                "services": {
                    "type": "gatt",
                    "required": [
                        "audioRdk",
                        "battery",
                        "deviceInfo",
                        "findMe",
                        "infrared",
                        "upgrade"
                    ],
                    "optional": [
                        "remoteControl"
                    ]
                }
            },
            {
                "name": "PR3",
                "oui": "FF:FF:FF",
                "pairingNameFormat": "U%03hhu-PR3 EntOS RCU",
                "scanNameFormat": "U-PR3 EntOS RCU",
                "connectNameFormat": "[UP]-PR3 EntOS RCU",
                "otaProductName": "PR3-10",
                "filterBytes": [ 22 ],
                "standbyMode": "C",
                "services": {
                    "type": "gatt",
                    "required": [
                        "audioRdk",
                        "battery",
                        "deviceInfo",
                        "findMe",
                        "infrared",
                        "upgrade"
                    ],
                    "optional": [
                        "remoteControl"
                    ]
                }
            },
            {
                "name": "PR4",
                "oui": "FF:FF:FF",
                "pairingNameFormat": "U%03hhu-PR4 EntOS RCU",
                "scanNameFormat": "U-PR4 EntOS RCU",
                "connectNameFormat": "[UP]-PR4 EntOS RCU",
                "otaProductName": "PR3-10",
                "filterBytes": [ 22 ],
                "standbyMode": "C",
                "services": {
                    "type": "gatt",
                    "required": [
                        "audioRdk",
                        "battery",
                        "deviceInfo",
                        "findMe",
                        "infrared",
                        "upgrade"
                    ],
                    "optional": [
                        "remoteControl"
                    ]
                }
            }
        ]
    }
    )###";
    }
};
#endif
