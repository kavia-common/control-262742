################################################################################
# If not stated otherwise in this file or this component's LICENSE file the
# following copyright and licenses apply:
#
# Copyright 2017-2020 Sky UK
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
################################################################################

add_library( utils

                OBJECT

                   bleuuid.cpp
                   bleaddress.cpp
                   bleconnectionparameters.cpp
                   hcisocket.cpp
                   futureaggregator.cpp
                   filedescriptor.cpp
                   statemachine.cpp
                   crc32.cpp
                   fwimagefile.cpp
               #     threadrtsched.cpp
               #     threadrtsched.h

                   bleuuid.h
                   bleaddress.h
                   bleconnectionparameters.h
                   hcisocket.h
                   futureaggregator.h
                   filedescriptor.h
                   statemachine.h
                   crc32.h
                   fwimagefile.h
               #     inputdevice.h
               #     hidrawdevice.h
               #     hidrawdevicemanager.h
                    pendingreply.h
                    slot.h
               )

target_include_directories( utils

               PRIVATE
                    ${CTRLM_INCLUDE_DIRS}
                    ${GLIB_INCLUDE_DIRS}

               )
               