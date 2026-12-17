# Copyright 2026 Maxim Pavlov (MaxEELabs)
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# SPDX-License-Identifier: Apache-2.0

include_guard(GLOBAL)
include(FetchContent)

# MLA USB v2.18, pinned to an immutable commit and verified archive checksum.
FetchContent_Declare(mla_usb
    URL "https://codeload.github.com/MicrochipTech/mla_usb/zip/d28cc13c6b4a539ed2333348efbde7c6546fbfc6"
    URL_HASH SHA256=43a2dde40588220e75f83a4e97d8630e219f230859e63735b462fd760f5fe9c3
    TIMEOUT 60
    INACTIVITY_TIMEOUT 20
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE)
FetchContent_MakeAvailable(mla_usb)

set(PICNUSB_USB_VID "0x04D8" CACHE STRING "PICnUSB CDC vendor ID")
set(PICNUSB_USB_PID "0x000A" CACHE STRING "PICnUSB CDC product ID")

function(picnusb_enable_cdc target)
    target_sources(${target} PRIVATE
        "${mla_usb_SOURCE_DIR}/src/usb_device.c"
        "${mla_usb_SOURCE_DIR}/src/usb_device_cdc.c")
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../../src/usb"
        "${mla_usb_SOURCE_DIR}/inc")
    target_compile_definitions(${target} PRIVATE
        PICNUSB_USB_VID=${PICNUSB_USB_VID}
        PICNUSB_USB_PID=${PICNUSB_USB_PID})
endfunction()
